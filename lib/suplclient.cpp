/*
 * Copyright (C) 2026 Chupligin Sergey <neochapay@gmail.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#include "suplclient.h"

#include <QDebug>
#include <QFile>
#include <QRandomGenerator>
#include <QSslConfiguration>

SuplClient::SuplClient(QObject* parent)
    : QObject(parent)
    , m_socket(new QSslSocket(this))
    , m_timeoutTimer(new QTimer(this))
    , m_retryTimer(new QTimer(this))
{
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(m_timeoutMs);
    m_retryTimer->setSingleShot(true);

    connect(m_socket, &QSslSocket::connected, this, &SuplClient::onConnected);
    connect(m_socket, &QSslSocket::encrypted, this, &SuplClient::onEncrypted);
    connect(m_socket, &QSslSocket::readyRead, this, &SuplClient::onReadyRead);
    connect(m_socket, &QSslSocket::errorOccurred, this, &SuplClient::onSocketError);
    connect(m_socket, &QSslSocket::sslErrors, this, &SuplClient::onSslErrors);
    connect(m_timeoutTimer, &QTimer::timeout, this, &SuplClient::onTimeout);
    connect(m_retryTimer, &QTimer::timeout, this, &SuplClient::startRequest);
}

void SuplClient::setServer(const QString& host, quint16 port, bool useTls)
{
    m_host = host;
    m_port = port;
    m_useTls = useTls;
}

void SuplClient::setCaCertificatesPath(const QString& path)
{
    m_caCertificatesPath = path;
}

void SuplClient::setSetId(const QByteArray& setId, SuplCodec::SessionId::SetIdType type)
{
    m_sessionId.hasSetSessionId = true;
    m_sessionId.hasSetId = true;
    m_sessionId.setId = setId;
    m_sessionId.setIdType = type;
    m_sessionId.setSessionId = 0;
}

void SuplClient::setProfile(const SuplCodec::Profile& profile)
{
    m_profile = profile;
}

void SuplClient::setTimeoutMs(int timeoutMs)
{
    m_timeoutMs = qMax(1000, timeoutMs);
    m_timeoutTimer->setInterval(m_timeoutMs);
}

void SuplClient::setMaxRetries(int maxRetries)
{
    m_maxRetries = qMax(0, maxRetries);
}

void SuplClient::setRetryDelayMs(int retryDelayMs)
{
    m_retryDelayMs = qMax(0, retryDelayMs);
}

void SuplClient::requestAssistance()
{
    m_retryCount = 0;
    m_retryTimer->stop();
    startRequest();
}

void SuplClient::startRequest()
{
    if (m_host.isEmpty()) {
        emit errorOccurred(QStringLiteral("SUPL server host is not configured"));
        setState(State::Error);
        return;
    }

    if (m_state == State::Connecting || m_state == State::Connected || m_state == State::WaitingForResponse || m_state == State::WaitingForPos) {
        qDebug() << "SuplClient: request already in progress";
        return;
    }

    m_buffer.clear();
    m_sessionId.hasSlpSessionId = false;
    m_sessionId.slpSessionId.clear();
    m_sessionId.slpId.clear();
    m_sessionId.slpIdType = SuplCodec::SessionId::NoSlpId;
    if (!m_sessionId.hasSetSessionId) {
        m_sessionId.hasSetSessionId = true;
        m_sessionId.hasSetId = true;
        m_sessionId.setIdType = SuplCodec::SessionId::SetIpV4;
        m_sessionId.setId = QByteArray::fromHex("7f000001");
    }
    m_sessionId.setSessionId = static_cast<quint16>(QRandomGenerator::global()->generate() & 0xffff);

    setState(State::Connecting);
    m_timeoutTimer->start(m_timeoutMs);

    QSslConfiguration sslConfig = m_socket->sslConfiguration();
    if (!m_caCertificatesPath.isEmpty() && QFile::exists(m_caCertificatesPath)) {
        const QList<QSslCertificate> certs = QSslCertificate::fromPath(m_caCertificatesPath);
        if (!certs.isEmpty()) {
            sslConfig.setCaCertificates(certs);
        }
    }
    m_socket->setSslConfiguration(sslConfig);

    if (m_useTls) {
        m_socket->connectToHostEncrypted(m_host, m_port);
    } else {
        m_socket->connectToHost(m_host, m_port);
    }
}

void SuplClient::scheduleRetry(const QString& reason)
{
    m_timeoutTimer->stop();
    m_socket->abort();
    m_buffer.clear();

    if (m_retryCount < m_maxRetries) {
        ++m_retryCount;
        qWarning() << "SuplClient: retrying SUPL request" << m_retryCount << "/" << m_maxRetries << ":" << reason;
        setState(State::Idle);
        m_retryTimer->start(m_retryDelayMs);
        return;
    }

    emit errorOccurred(reason);
    setState(State::Error);
}

void SuplClient::close()
{
    m_retryTimer->stop();
    m_timeoutTimer->stop();
    m_socket->disconnectFromHost();
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->abort();
    }
    m_buffer.clear();
    if (m_state != State::Error)
        setState(State::Idle);
}

void SuplClient::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged(m_state);
}

void SuplClient::sendPdu(const QByteArray& pdu)
{
    if (pdu.isEmpty()) {
        emit errorOccurred(QStringLiteral("SUPL: failed to encode PDU"));
        setState(State::Error);
        return;
    }
    qDebug() << "SuplClient: sending PDU" << pdu.size() << "bytes" << pdu.toHex();
    const qint64 written = m_socket->write(pdu);
    if (written != pdu.size()) {
        emit errorOccurred(QStringLiteral("Failed to write SUPL PDU to socket"));
        setState(State::Error);
        close();
        return;
    }
    m_socket->flush();
}

void SuplClient::onConnected()
{
    if (m_useTls)
        return;
    setState(State::Connected);
    sendPdu(SuplCodec::buildSuplStart(m_sessionId, m_profile));
    setState(State::WaitingForResponse);
}

void SuplClient::onEncrypted()
{
    setState(State::Connected);
    sendPdu(SuplCodec::buildSuplStart(m_sessionId, m_profile));
    setState(State::WaitingForResponse);
}

void SuplClient::onReadyRead()
{
    const QByteArray chunk = m_socket->readAll();
    qDebug() << "SuplClient: received bytes" << chunk.toHex();
    m_buffer.append(chunk);

    while (!m_buffer.isEmpty()) {
        SuplCodec::DecodedPdu pdu = SuplCodec::decodePdu(m_buffer);
        if (!pdu.valid || pdu.length == 0) {
            if (m_buffer.size() > 65536) {
                emit errorOccurred(QStringLiteral("SUPL: receive buffer overflow / undecodable PDU"));
                setState(State::Error);
                close();
            }
            return;
        }
        if (static_cast<int>(pdu.length) > m_buffer.size())
            return; // wait for full PDU

        const QByteArray pduBytes = m_buffer.left(pdu.length);
        m_buffer.remove(0, pdu.length);
        handlePdu(SuplCodec::decodePdu(pduBytes));
    }
}

void SuplClient::handlePdu(const SuplCodec::DecodedPdu& pdu)
{
    qDebug() << "SuplClient: received PDU type" << static_cast<int>(pdu.messageType) << "length" << pdu.length;

    if (pdu.sessionId.hasSlpSessionId) {
        m_sessionId.hasSlpSessionId = true;
        m_sessionId.slpSessionId = pdu.sessionId.slpSessionId;
        m_sessionId.slpId = pdu.sessionId.slpId;
        m_sessionId.slpIdType = pdu.sessionId.slpIdType;
    }
    if (pdu.sessionId.hasSetSessionId) {
        m_sessionId.hasSetSessionId = true;
        m_sessionId.setSessionId = pdu.sessionId.setSessionId;
        if (pdu.sessionId.hasSetId) {
            m_sessionId.hasSetId = true;
            m_sessionId.setId = pdu.sessionId.setId;
            m_sessionId.setIdType = pdu.sessionId.setIdType;
        }
    }

    switch (pdu.messageType) {
    case SuplCodec::UlpMessageType::MsSUPLRESPONSE:
        sendPdu(SuplCodec::buildSuplPosInit(m_sessionId, m_profile));
        setState(State::WaitingForPos);
        break;
    case SuplCodec::UlpMessageType::MsSUPLPOS: {
        QByteArray assistance;
        for (const QByteArray& lpp : pdu.lppPayloads)
            assistance.append(lpp);
        if (assistance.isEmpty())
            assistance = pdu.posPayload;

        if (!assistance.isEmpty()) {
            const QString payloadType = !pdu.lppPayloads.isEmpty() ? QStringLiteral("lpp") : QStringLiteral("raw");
            emit assistanceDataReady(assistance, payloadType);
        }

        sendPdu(SuplCodec::buildSuplPosAck(m_sessionId));
        break;
    }
    case SuplCodec::UlpMessageType::MsSUPLEND:
        m_timeoutTimer->stop();
        qDebug() << "SuplClient: SUPLEND statusCode" << pdu.statusCode << "isError" << pdu.isError;
        if (pdu.isError && pdu.statusCode >= 0) {
            emit errorOccurred(QStringLiteral("SUPL session ended with status %1").arg(pdu.statusCode));
            setState(State::Error);
        } else {
            setState(State::Completed);
        }
        close();
        break;
    default:
        qWarning() << "SuplClient: unexpected SUPL message type" << static_cast<int>(pdu.messageType);
        break;
    }
}

void SuplClient::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    if (m_state == State::Completed || m_state == State::Idle || m_state == State::Error)
        return;
    scheduleRetry(m_socket->errorString());
}

void SuplClient::onSslErrors(const QList<QSslError>& errors)
{
    QStringList messages;
    for (const QSslError& error : errors) {
        messages << error.errorString();
    }
    qWarning() << "SuplClient: SSL errors:" << messages;
    m_retryTimer->stop();
    m_timeoutTimer->stop();
    setState(State::Error);
    m_socket->abort();
    emit errorOccurred(messages.join(QStringLiteral("; ")));
}

void SuplClient::onTimeout()
{
    scheduleRetry(QStringLiteral("SUPL request timed out"));
}

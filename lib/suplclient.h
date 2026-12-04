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

#ifndef SUPLCLIENT_H
#define SUPLCLIENT_H

#include <QObject>
#include <QSslSocket>
#include <QTimer>

#include "suplcodec.h"

class SuplClient : public QObject {
    Q_OBJECT
public:
    enum class State {
        Idle,
        Connecting,
        Connected,
        WaitingForResponse,
        WaitingForPos,
        Completed,
        Error,
    };
    Q_ENUM(State)

    explicit SuplClient(QObject* parent = nullptr);

    void setServer(const QString& host, quint16 port, bool useTls = true);
    void setCaCertificatesPath(const QString& path);
    void setSetId(const QByteArray& setId, SuplCodec::SessionId::SetIdType type);
    void setProfile(const SuplCodec::Profile& profile);
    void setTimeoutMs(int timeoutMs);
    void setMaxRetries(int maxRetries);
    void setRetryDelayMs(int retryDelayMs);

    QString host() const { return m_host; }
    quint16 port() const { return m_port; }
    bool useTls() const { return m_useTls; }
    State state() const { return m_state; }

    void requestAssistance();
    void close();

signals:
    void stateChanged(SuplClient::State state);
    void assistanceDataReady(const QByteArray& data, const QString& payloadType);
    void errorOccurred(const QString& errorString);

private slots:
    void onConnected();
    void onEncrypted();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError socketError);
    void onSslErrors(const QList<QSslError>& errors);
    void onTimeout();

private:
    void setState(State state);
    void sendPdu(const QByteArray& pdu);
    void handlePdu(const SuplCodec::DecodedPdu& pdu);

    void startRequest();
    void scheduleRetry(const QString& reason);

    QSslSocket* m_socket = nullptr;
    QTimer* m_timeoutTimer = nullptr;
    QTimer* m_retryTimer = nullptr;
    QString m_host;
    quint16 m_port = 7275;
    bool m_useTls = true;
    QString m_caCertificatesPath;
    int m_timeoutMs = 20000;
    int m_maxRetries = 1;
    int m_retryDelayMs = 2000;
    int m_retryCount = 0;
    State m_state = State::Idle;
    QByteArray m_buffer;
    SuplCodec::SessionId m_sessionId;
    SuplCodec::Profile m_profile;
};

#endif // SUPLCLIENT_H

// SPDX-License-Identifier: LGPL-2.0-or-later

#ifndef HTTPSTUB_H
#define HTTPSTUB_H

#include <QTcpServer>
#include <QTcpSocket>

// Local HTTP server that records one request and answers it with a fixed reply
class HttpStub : public QObject {
    Q_OBJECT
public:
    explicit HttpStub(const QByteArray& status, const QByteArray& body, QObject* parent = nullptr)
        : QObject(parent)
        , m_status(status)
        , m_body(body)
    {
        m_server.listen(QHostAddress::LocalHost);
        connect(&m_server, &QTcpServer::newConnection, this, &HttpStub::onNewConnection);
    }

    QString url(const QString& path) const
    {
        return QStringLiteral("http://127.0.0.1:%1%2").arg(m_server.serverPort()).arg(path);
    }

    QByteArray head;
    QByteArray requestBody;
    int requests = 0;

private slots:
    void onNewConnection()
    {
        QTcpSocket* socket = m_server.nextPendingConnection();
        QByteArray* data = new QByteArray;
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        connect(socket, &QTcpSocket::destroyed, this, [data]() { delete data; });
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, data]() {
            data->append(socket->readAll());
            const qsizetype headEnd = data->indexOf("\r\n\r\n");
            if (headEnd < 0) {
                return;
            }
            const QByteArray requestHead = data->left(headEnd);
            qsizetype length = 0;
            const QList<QByteArray> lines = requestHead.split('\n');
            for (const QByteArray& line : lines) {
                if (line.toLower().startsWith("content-length:")) {
                    length = line.mid(15).trimmed().toLongLong();
                }
            }
            if (data->size() < headEnd + 4 + length) {
                return;
            }
            head = requestHead;
            requestBody = data->mid(headEnd + 4, length);
            ++requests;
            socket->write("HTTP/1.1 " + m_status + "\r\nContent-Type: application/json\r\nContent-Length: "
                + QByteArray::number(m_body.size()) + "\r\nConnection: close\r\n\r\n" + m_body);
            socket->disconnectFromHost();
        });
    }

private:
    QTcpServer m_server;
    QByteArray m_status;
    QByteArray m_body;
};

#endif // HTTPSTUB_H

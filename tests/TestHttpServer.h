#pragma once

#include <QByteArray>
#include <QHostAddress>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

// Servidor HTTP mínimo para testes (nada de internet): responde todo GET com `status` e `body`, ou
// não responde se `respond` for false. Guarda os caminhos pedidos.
class TestHttpServer
{
public:
    int status = 200;
    QByteArray body;
    bool respond = true;
    QStringList paths;

    TestHttpServer()
    {
        QObject::connect(&server_, &QTcpServer::newConnection, &server_, [this] {
            while (QTcpSocket* s = server_.nextPendingConnection()) {
                QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                QObject::connect(s, &QTcpSocket::readyRead, s, [this, s] { onRead(s); });
            }
        });
    }
    bool listen() { return server_.listen(QHostAddress::LocalHost, 0); }
    QUrl base(const QString& prefix = QStringLiteral("/p/")) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server_.serverPort()).arg(prefix));
    }

private:
    void onRead(QTcpSocket* s)
    {
        QByteArray buffer = s->property("request").toByteArray() + s->readAll();
        s->setProperty("request", buffer);
        if (!buffer.contains("\r\n\r\n") || s->property("answered").toBool())
            return;
        s->setProperty("answered", true);
        const QList<QByteArray> first = buffer.left(buffer.indexOf("\r\n")).split(' ');
        paths << QString::fromUtf8(first.value(1));
        if (!respond)
            return;
        QByteArray reply = "HTTP/1.1 " + QByteArray::number(status) + " X\r\n";
        reply += "Content-Type: application/json\r\nContent-Length: " + QByteArray::number(body.size());
        reply += "\r\nConnection: close\r\n\r\n" + body;
        s->write(reply);
        s->disconnectFromHost();
    }

    QTcpServer server_;
};

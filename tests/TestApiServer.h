#pragma once

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QMap>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUrl>

// Servidor HTTP falso para testes de API (nada de internet). Lê o pedido inteiro (cabeçalhos e corpo pelo
// Content-Length), guarda cada um e responde pela rota "MÉTODO /caminho" com a fila de respostas dela (a última se
// repete). Rota com respond = false recebe e fica calada; rota desconhecida responde 404.
class TestApiServer
{
public:
    struct Reply
    {
        int status = 200;
        QByteArray body;
        QByteArray headers; // linhas extras, cada uma terminando em \r\n (ex.: "Location: …\r\n")
        Reply() = default;
        Reply(int s, QByteArray b, QByteArray h = {})
            : status(s)
            , body(std::move(b))
            , headers(std::move(h))
        {
        }
    };
    struct Route
    {
        QList<Reply> replies;
        bool respond = true;
    };
    struct Request
    {
        QByteArray method;
        QString path;
        QMap<QByteArray, QByteArray> headers; // nomes em minúsculas
        QByteArray body;
    };

    QHash<QString, Route> routes;
    QList<Request> requests;

    TestApiServer()
    {
        QObject::connect(&server_, &QTcpServer::newConnection, &server_, [this] {
            while (QTcpSocket* s = server_.nextPendingConnection()) {
                QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
                QObject::connect(s, &QTcpSocket::readyRead, s, [this, s] { onRead(s); });
            }
        });
    }

    bool listen() { return server_.listen(QHostAddress::LocalHost, 0); }
    QUrl base(const QString& prefix = QStringLiteral("/v2/")) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server_.serverPort()).arg(prefix));
    }
    void on(const QString& route, QList<Reply> replies) { routes[route] = Route{std::move(replies), true}; }
    void silent(const QString& route) { routes[route] = Route{{}, false}; }
    int count(const QString& route) const
    {
        int n = 0;
        for (const Request& r : requests)
            n += (QString::fromLatin1(r.method) + QLatin1Char(' ') + r.path) == route ? 1 : 0;
        return n;
    }

private:
    void onRead(QTcpSocket* s)
    {
        if (s->property("answered").toBool()) {
            s->readAll();
            return;
        }
        const QByteArray buffer = s->property("request").toByteArray() + s->readAll();
        s->setProperty("request", buffer);
        const int headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        Request req;
        const QList<QByteArray> lines = buffer.left(headerEnd).split('\n');
        const QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        req.method = first.value(0);
        req.path = QString::fromUtf8(first.value(1));
        for (int i = 1; i < lines.size(); ++i) {
            const QByteArray line = lines[i].trimmed();
            const int colon = line.indexOf(':');
            if (colon > 0)
                req.headers.insert(line.left(colon).trimmed().toLower(), line.mid(colon + 1).trimmed());
        }
        const int length = req.headers.value("content-length", "0").toInt();
        if (buffer.size() - (headerEnd + 4) < length)
            return; // corpo ainda chegando
        req.body = buffer.mid(headerEnd + 4, length);
        s->setProperty("answered", true);
        requests << req;

        const QString key = QString::fromLatin1(req.method) + QLatin1Char(' ') + req.path;
        Reply reply{404, QByteArrayLiteral("{\"detail\":\"not found\"}")};
        auto it = routes.find(key);
        if (it != routes.end()) {
            if (!it->respond)
                return;
            if (!it->replies.isEmpty())
                reply = it->replies.size() > 1 ? it->replies.takeFirst() : it->replies.first();
        }
        QByteArray out = "HTTP/1.1 " + QByteArray::number(reply.status) + " X\r\n";
        out += "Content-Type: application/json\r\nContent-Length: " + QByteArray::number(reply.body.size());
        out += "\r\n" + reply.headers + "Connection: close\r\n\r\n" + reply.body;
        s->write(out);
        s->disconnectFromHost();
    }

    QTcpServer server_;
};

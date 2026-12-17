#include <QtTest>

#include "LospecFetcher.h"
#include "TestHttpServer.h"

class TstLospecFetcher : public QObject
{
    Q_OBJECT
    const QByteArray pico = "{\"name\":\"PICO-8\",\"colors\":[\"000000\",\"1D2B53\"]}";

private slots:
    void downloadsPalette()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.body = pico;
        LospecFetcher f;
        f.setBaseUrl(server.base());
        QSignalSpy done(&f, &LospecFetcher::finished);
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("pico-8"));
        QVERIFY(f.isBusy());
        QVERIFY(done.wait(5000));
        QCOMPARE(failed.size(), 0);
        const auto p = done.at(0).at(0).value<LospecPalette>();
        QCOMPARE(p.name, QStringLiteral("PICO-8"));
        QCOMPARE(p.colors.size(), 2);
        QCOMPARE(server.paths, QStringList{QStringLiteral("/p/pico-8.json")});
        QVERIFY(!f.isBusy());
    }

    void notFoundMessage()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.status = 404;
        server.body = "{}";
        LospecFetcher f;
        f.setBaseUrl(server.base());
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("nada"));
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.at(0).at(0).toString(), QStringLiteral("Não achei a paleta \"nada\" no Lospec."));
    }

    void noServerMessage()
    {
        quint16 port = 0;
        {
            TestHttpServer server;
            QVERIFY(server.listen());
            port = server.base().port();
        } // fechado: ninguém escuta mais nessa porta
        LospecFetcher f;
        f.setBaseUrl(QUrl(QStringLiteral("http://127.0.0.1:%1/p/").arg(port)));
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("pico-8"));
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.at(0).at(0).toString(),
                 QStringLiteral("Não foi possível falar com o Lospec. Verifique a internet."));
    }

    void badBodyMessage()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.body = "<html>oi</html>";
        LospecFetcher f;
        f.setBaseUrl(server.base());
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("pico-8"));
        QVERIFY(failed.wait(5000));
        QCOMPARE(failed.at(0).at(0).toString(), QStringLiteral("O Lospec mandou uma paleta que o ArtLab não entendeu."));
    }

    void secondFetchCancelsFirst()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.body = pico;
        LospecFetcher f;
        f.setBaseUrl(server.base());
        QSignalSpy done(&f, &LospecFetcher::finished);
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("primeira"));
        f.fetch(QStringLiteral("segunda"));
        QVERIFY(done.wait(5000));
        QTest::qWait(200);
        QCOMPARE(done.size(), 1);
        QCOMPARE(failed.size(), 0);
        QCOMPARE(f.slug(), QStringLiteral("segunda"));
    }

    void abortStopsQuietly()
    {
        TestHttpServer server;
        QVERIFY(server.listen());
        server.respond = false;
        LospecFetcher f;
        f.setBaseUrl(server.base());
        QSignalSpy done(&f, &LospecFetcher::finished);
        QSignalSpy failed(&f, &LospecFetcher::failed);
        f.fetch(QStringLiteral("pico-8"));
        QTest::qWait(50);
        f.abort();
        QVERIFY(!f.isBusy());
        QTest::qWait(300);
        QCOMPARE(done.size(), 0);
        QCOMPARE(failed.size(), 0);
    }
};

QTEST_MAIN(TstLospecFetcher)
#include "tst_lospecfetcher.moc"

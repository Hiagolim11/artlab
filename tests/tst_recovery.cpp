#include <QtTest>

#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "Document.h"
#include "PxaFormat.h"
#include "Recovery.h"
#include "Sprite.h"

namespace {

std::unique_ptr<Sprite> makeSprite(QRgb color)
{
    auto sprite = Sprite::create(8, 6);
    QImage cel(8, 6, QImage::Format_ARGB32);
    cel.fill(color);
    sprite->setCel(0, 0, cel);
    return sprite;
}

void writeBytes(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray readBytes(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Sessão "morta": .pxa e .json escritos à mão, sem trava.
void writeOrphan(const QString& dir, const QString& id, const QString& name, const QDateTime& saved)
{
    QString error;
    QVERIFY2(savePxa(*makeSprite(qRgb(1, 2, 3)), dir + QLatin1Char('/') + id + QStringLiteral(".pxa"), &error),
             qPrintable(error));
    const QJsonObject info{{QStringLiteral("version"), 1},
                           {QStringLiteral("original"), QStringLiteral("/projetos/") + name + QStringLiteral(".pxa")},
                           {QStringLiteral("name"), name},
                           {QStringLiteral("saved"), saved.toUTC().toString(Qt::ISODate)}};
    writeBytes(dir + QLatin1Char('/') + id + QStringLiteral(".json"), QJsonDocument(info).toJson());
}

QStringList filesIn(const QString& dir)
{
    return QDir(dir).entryList(QDir::Files | QDir::Hidden);
}

} // namespace

class TstRecovery : public QObject
{
    Q_OBJECT

private slots:
    void saveWritesProjectAndInfo()
    {
        QTemporaryDir tmp;
        const QString dir = tmp.filePath(QStringLiteral("rec"));
        RecoverySession session(dir);
        QVERIFY(session.isActive());
        QVERIFY(!session.id().isEmpty());
        QVERIFY(!session.hasSnapshot());

        QString error;
        QVERIFY2(session.save(*makeSprite(qRgb(200, 10, 20)), QStringLiteral("/x/heroi.pxa"),
                              QStringLiteral("heroi.pxa"), &error),
                 qPrintable(error));
        QVERIFY(session.hasSnapshot());

        auto loaded = loadPxa(dir + QLatin1Char('/') + session.id() + QStringLiteral(".pxa"), &error);
        QVERIFY2(loaded, qPrintable(error));
        QCOMPARE(loaded->size(), QSize(8, 6));
        QCOMPARE(loaded->cel(0, 0).pixel(3, 3), qRgb(200, 10, 20));

        const QJsonObject info =
            QJsonDocument::fromJson(readBytes(dir + QLatin1Char('/') + session.id() + QStringLiteral(".json"))).object();
        QCOMPARE(info.value(QStringLiteral("version")).toInt(), 1);
        QCOMPARE(info.value(QStringLiteral("original")).toString(), QStringLiteral("/x/heroi.pxa"));
        QCOMPARE(info.value(QStringLiteral("name")).toString(), QStringLiteral("heroi.pxa"));
        const QDateTime saved = QDateTime::fromString(info.value(QStringLiteral("saved")).toString(), Qt::ISODate);
        QVERIFY(saved.isValid());
        QVERIFY(qAbs(saved.secsTo(QDateTime::currentDateTimeUtc())) < 60);
    }

    void liveSessionIsNotOrphan()
    {
        QTemporaryDir tmp;
        RecoverySession session(tmp.path());
        QString error;
        QVERIFY(session.save(*makeSprite(qRgb(1, 1, 1)), QString(), QStringLiteral("Sem título"), &error));
        QVERIFY(RecoverySession::orphans(tmp.path()).isEmpty());
        // Procurar órfãos não pode tomar a trava da sessão viva.
        QVERIFY(QFile::exists(tmp.filePath(session.id() + QStringLiteral(".lock"))));
        QVERIFY(RecoverySession::orphans(tmp.path()).isEmpty());
    }

    void deadSessionIsOrphan()
    {
        QTemporaryDir tmp;
        const QDateTime saved = QDateTime::currentDateTimeUtc().addSecs(-300);
        writeOrphan(tmp.path(), QStringLiteral("abc"), QStringLiteral("cena"), saved);

        const QList<RecoveryEntry> list = RecoverySession::orphans(tmp.path());
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].id, QStringLiteral("abc"));
        QCOMPARE(list[0].name, QStringLiteral("cena"));
        QCOMPARE(list[0].originalPath, QStringLiteral("/projetos/cena.pxa"));
        QCOMPARE(list[0].projectFile, tmp.filePath(QStringLiteral("abc.pxa")));
        QCOMPARE(list[0].savedAt.toSecsSinceEpoch(), saved.toSecsSinceEpoch());
        // A trava obtida para testar é solta na hora.
        QVERIFY(!QFile::exists(tmp.filePath(QStringLiteral("abc.lock"))));
    }

    void orphansNewestFirst()
    {
        QTemporaryDir tmp;
        const QDateTime now = QDateTime::currentDateTimeUtc();
        writeOrphan(tmp.path(), QStringLiteral("velho"), QStringLiteral("a"), now.addSecs(-3600));
        writeOrphan(tmp.path(), QStringLiteral("novo"), QStringLiteral("b"), now.addSecs(-60));

        const QList<RecoveryEntry> list = RecoverySession::orphans(tmp.path());
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].id, QStringLiteral("novo"));
        QCOMPARE(list[1].id, QStringLiteral("velho"));
    }

    void cleanExitRemovesFiles()
    {
        QTemporaryDir tmp;
        {
            RecoverySession session(tmp.path());
            QString error;
            QVERIFY(session.save(*makeSprite(qRgb(1, 1, 1)), QString(), QStringLiteral("x"), &error));
            QCOMPARE(filesIn(tmp.path()).size(), 3);
        }
        QCOMPARE(filesIn(tmp.path()), QStringList());
    }

    void clearRemovesSnapshot()
    {
        QTemporaryDir tmp;
        RecoverySession session(tmp.path());
        QString error;
        QVERIFY(session.save(*makeSprite(qRgb(1, 1, 1)), QString(), QStringLiteral("x"), &error));
        session.clear();
        QVERIFY(!session.hasSnapshot());
        QVERIFY(session.isActive());
        QCOMPARE(filesIn(tmp.path()), QStringList{session.id() + QStringLiteral(".lock")});
        // Continua podendo salvar.
        QVERIFY(session.save(*makeSprite(qRgb(1, 1, 1)), QString(), QStringLiteral("x"), &error));
        QVERIFY(session.hasSnapshot());
    }

    void discardRemovesOrphan()
    {
        QTemporaryDir tmp;
        writeOrphan(tmp.path(), QStringLiteral("abc"), QStringLiteral("cena"), QDateTime::currentDateTimeUtc());
        writeBytes(tmp.filePath(QStringLiteral("abc.lock")), QByteArray());
        RecoverySession::discard(tmp.path(), QStringLiteral("abc"));
        QVERIFY(RecoverySession::orphans(tmp.path()).isEmpty());
        QCOMPARE(filesIn(tmp.path()), QStringList());
    }

    void corruptInfoStillListed()
    {
        QTemporaryDir tmp;
        writeBytes(tmp.filePath(QStringLiteral("lixo.json")), QByteArray("{nao é json"));
        const QList<RecoveryEntry> list = RecoverySession::orphans(tmp.path());
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].id, QStringLiteral("lixo"));
        QCOMPARE(list[0].name, QStringLiteral("lixo"));
        QVERIFY(!list[0].savedAt.isValid());
    }

    void unwritableDirIsInactive()
    {
        QTemporaryDir tmp;
        const QString notADir = tmp.filePath(QStringLiteral("arquivo"));
        writeBytes(notADir, QByteArray("x"));
        RecoverySession session(notADir);
        QVERIFY(!session.isActive());
        QString error;
        QVERIFY(!session.save(*makeSprite(qRgb(1, 1, 1)), QString(), QStringLiteral("x"), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!session.hasSnapshot());
    }

    void defaultDirIsRecoveryFolder()
    {
        QVERIFY(RecoverySession::defaultDir().endsWith(QStringLiteral("/recuperacao")));
    }

    void markUnsavedMakesModified()
    {
        Document doc(Sprite::create(4, 4));
        QSignalSpy spy(&doc, &Document::modifiedChanged);
        QVERIFY(!doc.isModified());
        doc.markUnsaved();
        QVERIFY(doc.isModified());
        QCOMPARE(spy.size(), 1);
        doc.markSaved();
        QVERIFY(!doc.isModified());
    }
};

QTEST_MAIN(TstRecovery)
#include "tst_recovery.moc"

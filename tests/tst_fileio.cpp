#include <QtTest>

#include <QFile>
#include <QTemporaryDir>

#include "FileIO.h"

class TstFileIO : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;

    QByteArray readAll(const QString& path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return file.readAll();
    }

private slots:
    void contentUriDetected()
    {
        QVERIFY(isContentUri(QStringLiteral("content://x")));
        QVERIFY(!isContentUri(QStringLiteral("/tmp/a.pxa")));
        QVERIFY(!isContentUri(QStringLiteral("C:/a.pxa")));
    }

    void displayNameOfContentUri()
    {
        QCOMPARE(displayFileName(QStringLiteral(
                     "content://com.android.externalstorage.documents/document/primary%3ADownload%2Fher%C3%B3i.pxa")),
                 QStringLiteral("herói.pxa"));
        const QString drive = displayFileName(
            QStringLiteral("content://com.google.android.apps.docs.storage/document/acc%3D1%3Bdoc%3Dencoded%3Dabc"));
        QVERIFY(!drive.isEmpty());
        QVERIFY(!drive.contains(QLatin1Char('/')));
    }

    void displayNameOfPath()
    {
        QCOMPARE(displayFileName(QStringLiteral("/a/b/c.pxa")), QStringLiteral("c.pxa"));
    }

    void writeModeForPaths()
    {
        QCOMPARE(writeModeFor(QStringLiteral("content://x/document/1")), WriteMode::Direct);
        QCOMPARE(writeModeFor(QStringLiteral("/tmp/a.pxa")), WriteMode::Safe);
        QCOMPARE(writeModeFor(QStringLiteral("C:/a.pxa")), WriteMode::Safe);
    }

    void safeWriteWritesBytes()
    {
        const QString path = dir.filePath(QStringLiteral("safe.bin"));
        QVERIFY(writeFileBytes(path, QByteArray("abc"), WriteMode::Safe));
        QCOMPARE(readAll(path), QByteArray("abc"));
    }

    void directWriteTruncatesLongerFile()
    {
        const QString path = dir.filePath(QStringLiteral("direct.bin"));
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(QByteArray(1000, 'x')), qint64(1000));
        }
        QVERIFY(writeFileBytes(path, QByteArray("0123456789"), WriteMode::Direct));
        QCOMPARE(readAll(path), QByteArray("0123456789"));
    }

    void directWriteFailsOnMissingDir()
    {
        QVERIFY(!writeFileBytes(dir.filePath(QStringLiteral("nao-existe/a.bin")), QByteArray("abc"),
                                WriteMode::Direct));
    }
};

QTEST_MAIN(TstFileIO)
#include "tst_fileio.moc"

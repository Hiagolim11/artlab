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
    void displayNameOfPath()
    {
        QCOMPARE(displayFileName(QStringLiteral("/a/b/c.pxa")), QStringLiteral("c.pxa"));
    }

    void writeReplacesLongerFile()
    {
        const QString path = dir.filePath(QStringLiteral("safe.bin"));
        {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            QCOMPARE(file.write(QByteArray(1000, 'x')), qint64(1000));
        }
        QVERIFY(writeFileBytes(path, QByteArray("abc")));
        QCOMPARE(readAll(path), QByteArray("abc"));
    }

    void writeFailsOnMissingDir()
    {
        QVERIFY(!writeFileBytes(dir.filePath(QStringLiteral("nao-existe/a.bin")), QByteArray("abc")));
    }
};

QTEST_MAIN(TstFileIO)
#include "tst_fileio.moc"

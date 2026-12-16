#include <QtTest>

#include <miniz.h>

#include "PxaFormat.h"
#include "Sprite.h"

namespace {

const QString kCorrupt = QStringLiteral("O arquivo está corrompido ou não é um projeto do ArtLab.");

void writeBytes(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray readBytes(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

// Zip em memória com os arquivos dados (nome → conteúdo).
QByteArray makeZip(const QList<QPair<QByteArray, QByteArray>>& entries)
{
    mz_zip_archive zip{};
    if (!mz_zip_writer_init_heap(&zip, 0, 0))
        return {};
    for (const auto& [name, data] : entries)
        mz_zip_writer_add_mem(&zip, name.constData(), data.constData(), size_t(data.size()), MZ_DEFAULT_COMPRESSION);
    void* buf = nullptr;
    size_t size = 0;
    mz_zip_writer_finalize_heap_archive(&zip, &buf, &size);
    QByteArray out(static_cast<const char*>(buf), qsizetype(size));
    mz_free(buf);
    mz_zip_writer_end(&zip);
    return out;
}

QByteArray minimalJson(int version, int width)
{
    return QStringLiteral(R"({"format":"artlab-pxa","version":%1,"width":%2,"height":4,"palette":[],)"
                          R"("layers":[{"name":"Camada 1","visible":true,"locked":false,"opacity":100}],)"
                          R"("frames":[{"duration":100}],"onion":{"enabled":true,"before":1,"after":1,"opacity":30},"cels":[]})")
        .arg(version)
        .arg(width)
        .toUtf8();
}

} // namespace

class TstPxa : public QObject
{
    Q_OBJECT
    QTemporaryDir dir;
    QString path;

private slots:
    void init() { path = dir.filePath(QStringLiteral("t.pxa")); QFile::remove(path); }

    void roundTripPreservesEverything()
    {
        auto s = Sprite::create(5, 3);
        s->addLayer(QStringLiteral("Brilho"));
        s->addFrame(250);
        s->layer(1).visible = false;
        s->layer(1).locked = true;
        s->layer(1).opacityPercent = 40;
        s->ensureCel(1, 1).setPixel(4, 2, qRgba(1, 2, 3, 77));
        s->onion() = {2, 0, 55, false};
        QList<QRgb> pal = s->palette().colors();
        pal[0] = qRgba(10, 20, 30, 40);
        s->palette().setColors(pal);

        QString err;
        QVERIFY2(savePxa(*s, path, &err), qPrintable(err));
        auto r = loadPxa(path, &err);
        QVERIFY2(r, qPrintable(err));
        QCOMPARE(r->size(), QSize(5, 3));
        QCOMPARE(r->layerCount(), 2);
        QCOMPARE(r->frameCount(), 2);
        QCOMPARE(r->layer(0).name, QStringLiteral("Camada 1"));
        QCOMPARE(r->layer(1).name, QStringLiteral("Brilho"));
        QVERIFY(!r->layer(1).visible);
        QVERIFY(r->layer(1).locked);
        QCOMPARE(r->layer(1).opacityPercent, 40);
        QCOMPARE(r->frame(0).durationMs, 100);
        QCOMPARE(r->frame(1).durationMs, 250);
        QCOMPARE(r->cel(1, 1).pixel(4, 2), qRgba(1, 2, 3, 77));
        QCOMPARE(r->cel(1, 1).pixel(0, 0), 0u);
        QVERIFY(r->cel(0, 0).isNull());
        QVERIFY(r->cel(1, 0).isNull());
        QCOMPARE(r->palette().colors(), s->palette().colors());
        QCOMPARE(r->onion().before, 2);
        QCOMPARE(r->onion().after, 0);
        QCOMPARE(r->onion().opacityPercent, 55);
        QVERIFY(!r->onion().enabled);
    }

    void archiveUsesDocumentedLayout()
    {
        auto s = Sprite::create(2, 2);
        s->ensureCel(0, 0).setPixel(0, 0, qRgba(255, 0, 0, 255));
        QString err;
        QVERIFY(savePxa(*s, path, &err));
        const QByteArray bytes = readBytes(path);
        mz_zip_archive zip{};
        QVERIFY(mz_zip_reader_init_mem(&zip, bytes.constData(), size_t(bytes.size()), 0));
        QVERIFY(mz_zip_reader_locate_file(&zip, "project.json", nullptr, 0) >= 0);
        QVERIFY(mz_zip_reader_locate_file(&zip, "cels/0_0.png", nullptr, 0) >= 0);
        size_t size = 0;
        void* json = mz_zip_reader_extract_file_to_heap(&zip, "project.json", &size, 0);
        const QJsonObject o = QJsonDocument::fromJson(QByteArray(static_cast<const char*>(json), qsizetype(size))).object();
        mz_free(json);
        mz_zip_reader_end(&zip);
        QCOMPARE(o.value("format").toString(), QStringLiteral("artlab-pxa"));
        QCOMPARE(o.value("version").toInt(), 1);
        QCOMPARE(o.value("palette").toArray().first().toString(), QStringLiteral("#000000ff"));
    }

    void garbageFileFailsCleanly()
    {
        writeBytes(path, "nao sou zip");
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void zipWithoutProjectJsonFails()
    {
        writeBytes(path, makeZip({{"x.txt", "oi"}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void truncatedFileFails()
    {
        auto s = Sprite::create(16, 16);
        s->ensureCel(0, 0).fill(qRgba(9, 9, 9, 255));
        QString err;
        QVERIFY(savePxa(*s, path, &err));
        const QByteArray full = readBytes(path);
        writeBytes(path, full.left(full.size() / 2));
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void newerVersionIsRejected()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(999, 4)}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QVERIFY2(err.contains(QStringLiteral("versão mais nova")), qPrintable(err));
        QVERIFY(err.contains(QStringLiteral("999")));
    }

    void minimalValidJsonLoads()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(1, 4)}}));
        QString err;
        auto s = loadPxa(path, &err);
        QVERIFY2(s, qPrintable(err));
        QCOMPARE(s->size(), QSize(4, 4));
    }

    void invalidDimensionsAreRejected()
    {
        writeBytes(path, makeZip({{"project.json", minimalJson(1, 0)}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void celWithWrongSizeIsRejected()
    {
        QImage img(3, 3, QImage::Format_ARGB32);
        img.fill(Qt::red);
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        QByteArray json = minimalJson(1, 4);
        json.replace(R"("cels":[])", R"("cels":[{"layer":0,"frame":0,"file":"cels/0_0.png"}])");
        writeBytes(path, makeZip({{"project.json", json}, {"cels/0_0.png", png}}));
        QString err;
        QVERIFY(!loadPxa(path, &err));
        QCOMPARE(err, kCorrupt);
    }

    void missingFileFails()
    {
        QString err;
        QVERIFY(!loadPxa(dir.filePath(QStringLiteral("nao-existe.pxa")), &err));
        QCOMPARE(err, QStringLiteral("Não foi possível abrir o arquivo."));
    }

    void saveIntoMissingDirFails()
    {
        auto s = Sprite::create(2, 2);
        const QString bad = dir.filePath(QStringLiteral("naoexiste/a.pxa"));
        QString err;
        QVERIFY(!savePxa(*s, bad, &err));
        QCOMPARE(err, QStringLiteral("Não foi possível salvar o arquivo."));
        QVERIFY(!QFile::exists(bad));
    }

    void failedSaveKeepsOldFile()
    {
        auto a = Sprite::create(3, 3);
        a->ensureCel(0, 0).setPixel(1, 1, qRgba(5, 6, 7, 255));
        QString err;
        QVERIFY(savePxa(*a, path, &err));
        const QByteArray before = readBytes(path);
        QVERIFY(!savePxa(*a, dir.path(), &err)); // o caminho é uma pasta
        QCOMPARE(readBytes(path), before);
        auto r = loadPxa(path, &err);
        QVERIFY(r);
        QCOMPARE(r->cel(0, 0).pixel(1, 1), qRgba(5, 6, 7, 255));
    }
};

QTEST_MAIN(TstPxa)
#include "tst_pxa.moc"

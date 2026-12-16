#include <QtTest>

#include "Document.h"
#include "Sprite.h"
#include "StrokeSession.h"

class TstDocument : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;

    void paint(QPoint p)
    {
        StrokeSession s(*doc, 0, 0, qRgba(255, 255, 255, 255), StrokeSession::Mode::Paint);
        s.addPoint(p);
        QVERIFY(s.finish());
    }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(8, 8)); }

    void modifiedFollowsCleanState()
    {
        QSignalSpy spy(doc.get(), &Document::modifiedChanged);
        QVERIFY(!doc->isModified());
        paint({1, 1});
        QVERIFY(doc->isModified());
        doc->markSaved();
        QVERIFY(!doc->isModified());
        doc->undoStack().undo();
        QVERIFY(doc->isModified());
        doc->undoStack().redo();
        QVERIFY(!doc->isModified());
        QVERIFY(spy.count() >= 4);
        QCOMPARE(spy.last().at(0).toBool(), false);
    }

    void displayNameDefaultsToSemTitulo()
    {
        QCOMPARE(doc->displayName(), QStringLiteral("Sem título"));
        doc->setFilePath(QStringLiteral("/x/heroi.pxa"));
        QCOMPARE(doc->filePath(), QStringLiteral("/x/heroi.pxa"));
        QCOMPARE(doc->displayName(), QStringLiteral("heroi.pxa"));
    }

    void pixelsChangedIsEmittedOnUndo()
    {
        paint({3, 4});
        QSignalSpy spy(doc.get(), &Document::pixelsChanged);
        doc->undoStack().undo();
        QVERIFY(spy.count() >= 1);
        const auto args = spy.last();
        QCOMPARE(args.at(0).toInt(), 0);
        QCOMPARE(args.at(1).toInt(), 0);
        QVERIFY(args.at(2).toRect().contains(QPoint(3, 4)));
    }
};

QTEST_MAIN(TstDocument)
#include "tst_document.moc"

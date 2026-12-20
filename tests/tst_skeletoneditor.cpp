#include <QtTest>

#include "Skeleton.h"
#include "SkeletonEditor.h"

namespace {

using J = SkeletonJoint;

QImage opaque(int w, int h)
{
    QImage img(w, h, QImage::Format_ARGB32);
    img.fill(qRgba(90, 60, 40, 255));
    return img;
}

struct Edits
{
    int count = 0;
    SpriteSkeleton last;
    QString text;
};

int partAt(const QImage& parts, int x, int y)
{
    return parts.isNull() ? 0 : parts.constScanLine(y)[x];
}

} // namespace

class TstSkeletonEditor : public QObject
{
    Q_OBJECT

    std::unique_ptr<SkeletonEditor> editor;
    Edits edits;

    void drag(QPoint from, QPoint to)
    {
        QTest::mousePress(editor.get(), Qt::LeftButton, {}, from);
        QTest::mouseMove(editor.get(), (from + to) / 2);
        QTest::mouseMove(editor.get(), to);
        QTest::mouseRelease(editor.get(), Qt::LeftButton, {}, to);
    }

private slots:
    void init()
    {
        editor = std::make_unique<SkeletonEditor>();
        editor->resize(320, 320);
        editor->setBase(opaque(32, 32));
        editor->setSkeleton(defaultSkeleton(QRect(0, 0, 32, 32), SkeletonView::Front, false));
        editor->show();
        QVERIFY(QTest::qWaitForWindowExposed(editor.get()));
        edits = Edits{};
        connect(editor.get(), &SkeletonEditor::edited, this, [this](const SpriteSkeleton& s, const QString& text) {
            ++edits.count;
            edits.last = s;
            edits.text = text;
        });
    }
    void cleanup() { editor.reset(); }

    void dragsJointToPixel()
    {
        const QPoint wrist = editor->skeleton()->joints[size_t(J::RightArm)];
        drag(editor->widgetPoint(wrist), editor->widgetPoint(QPoint(20, 15)));
        QCOMPARE(edits.count, 1);
        QCOMPARE(edits.text, QStringLiteral("Mover junta"));
        QCOMPARE(edits.last.joints[size_t(J::RightArm)], QPoint(20, 15));
        QCOMPARE(editor->skeleton()->joints[size_t(J::RightArm)], QPoint(20, 15));
        // As outras juntas não mudam.
        const SpriteSkeleton original = defaultSkeleton(QRect(0, 0, 32, 32), SkeletonView::Front, false);
        QCOMPARE(edits.last.joints[size_t(J::Neck)], original.joints[size_t(J::Neck)]);
    }

    void pressAwayDoesNothing()
    {
        QTest::mouseClick(editor.get(), Qt::LeftButton, {}, QPoint(3, 3));
        drag(editor->widgetPoint(QPoint(31, 0)), editor->widgetPoint(QPoint(28, 4)));
        QCOMPARE(edits.count, 0);
        QVERIFY(*editor->skeleton() == defaultSkeleton(QRect(0, 0, 32, 32), SkeletonView::Front, false));
    }

    void dragClampsInsideSprite()
    {
        const QPoint wrist = editor->skeleton()->joints[size_t(J::LeftArm)];
        const QPoint start = editor->widgetPoint(wrist);
        drag(start, QPoint(editor->width() - 1, start.y()));
        QCOMPARE(edits.count, 1);
        QCOMPARE(edits.last.joints[size_t(J::LeftArm)].x(), 31);
        QCOMPARE(edits.last.joints[size_t(J::LeftArm)].y(), wrist.y());
    }

    void paintsLineAndErases()
    {
        editor->setMode(SkeletonEditor::Mode::PaintPart);
        editor->setPaintPart(BodyPart::Item);
        editor->setBrushSize(1);
        drag(editor->widgetPoint(QPoint(5, 5)), editor->widgetPoint(QPoint(9, 5)));
        QCOMPARE(edits.count, 1);
        QCOMPARE(edits.text, QStringLiteral("Pintar parte"));
        for (int x = 5; x <= 9; ++x)
            QCOMPARE(partAt(edits.last.manualParts, x, 5), int(BodyPart::Item));
        QCOMPARE(partAt(edits.last.manualParts, 4, 5), 0);
        QCOMPARE(partAt(edits.last.manualParts, 10, 5), 0);
        QCOMPARE(partAt(edits.last.manualParts, 7, 6), 0);

        editor->setMode(SkeletonEditor::Mode::ErasePart);
        QTest::mouseClick(editor.get(), Qt::LeftButton, {}, editor->widgetPoint(QPoint(7, 5)));
        QCOMPARE(edits.count, 2);
        QCOMPARE(edits.text, QStringLiteral("Apagar parte"));
        QCOMPARE(partAt(edits.last.manualParts, 7, 5), 0);
        QCOMPARE(partAt(edits.last.manualParts, 6, 5), int(BodyPart::Item));
    }

    void hoverNamesJoint()
    {
        QStringList names;
        connect(editor.get(), &SkeletonEditor::jointHovered, this, [&names](const QString& n) { names << n; });
        QTest::mouseMove(editor.get(), editor->widgetPoint(editor->skeleton()->joints[size_t(J::Neck)]));
        QTRY_VERIFY(!names.isEmpty());
        QCOMPARE(names.last(), QStringLiteral("pescoço"));
        QTest::mouseMove(editor.get(), QPoint(2, 2));
        QTRY_COMPARE(names.last(), QString());
    }

    void noSkeletonNoEdits()
    {
        editor->setSkeleton(std::nullopt);
        QVERIFY(!editor->skeleton().has_value());
        drag(editor->widgetPoint(QPoint(6, 17)), editor->widgetPoint(QPoint(20, 15)));
        editor->setMode(SkeletonEditor::Mode::PaintPart);
        drag(editor->widgetPoint(QPoint(5, 5)), editor->widgetPoint(QPoint(9, 5)));
        QCOMPARE(edits.count, 0);
        QVERIFY(!editor->skeleton().has_value());
    }
};

QTEST_MAIN(TstSkeletonEditor)
#include "tst_skeletoneditor.moc"

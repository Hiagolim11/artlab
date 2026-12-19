#include <QtTest>

#include "Document.h"
#include "LayerOps.h"
#include "Sprite.h"

class TstLayerOps : public QObject
{
    Q_OBJECT
    std::unique_ptr<Document> doc;
    const QRgb R = qRgba(255, 0, 0, 255);
    const QRgb B = qRgba(0, 0, 255, 255);

    Sprite& s() { return doc->sprite(); }
    int steps() const { return doc->undoStack().count(); }
    QStringList names()
    {
        QStringList n;
        for (int i = 0; i < s().layerCount(); ++i)
            n << s().layer(i).name;
        return n;
    }

private slots:
    void init() { doc = std::make_unique<Document>(Sprite::create(8, 8)); }

    void mergeDownKeepsMatchingLinks()
    {
        Sprite& sp = doc->sprite();
        while (sp.frameCount() < 3)
            sp.addFrame();
        if (sp.layerCount() < 2)
            sp.addLayer(QStringLiteral("cima"));
        auto layers = sp.layersSnapshot();
        layers[0].links = {1, 1, 1}; // embaixo: os três ligados
        sp.restoreLayers(layers);
        const QRgb R = qRgba(255, 0, 0, 255), G = qRgba(0, 255, 0, 255);
        sp.ensureCel(0, 0).setPixel(3, 3, G);
        sp.ensureCel(1, 0).setPixel(0, 0, R); // em cima só o quadro 0 tem pixel; 1 e 2 vazios (iguais)
        QVERIFY(mergeLayerDown(*doc, 1));
        QCOMPARE(sp.layerCount(), 1);
        QCOMPARE(sp.cel(0, 0).pixel(0, 0), R);
        QCOMPARE(sp.cel(0, 1).pixel(0, 0), 0u); // o quadro 1 não pegou o pixel do quadro 0
        QCOMPARE(sp.cel(0, 1).pixel(3, 3), G);
        QVERIFY(!sp.sameCel(0, 0, 1));
        QVERIFY(sp.sameCel(0, 1, 2)); // em cima eram iguais: continuam ligados
        doc->undoStack().undo();
        QVERIFY(sp.sameCel(0, 0, 1));
    }

    void setBlendIsUndoable()
    {
        QVERIFY(!setLayerBlend(*doc, 0, BlendMode::Normal));
        QVERIFY(setLayerBlend(*doc, 0, BlendMode::Overlay));
        QCOMPARE(s().layer(0).blend, BlendMode::Overlay);
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Modo de mistura"));
        QVERIFY(!setLayerBlend(*doc, 0, BlendMode::Overlay));
        QVERIFY(!setLayerBlend(*doc, 5, BlendMode::Screen));
        doc->undoStack().undo();
        QCOMPARE(s().layer(0).blend, BlendMode::Normal);
    }

    void mergeDownUsesBlend()
    {
        s().ensureCel(0, 0).setPixel(0, 0, qRgb(200, 100, 50));
        addLayer(*doc, 0);
        s().ensureCel(1, 0).setPixel(0, 0, qRgb(128, 128, 128));
        QVERIFY(setLayerBlend(*doc, 1, BlendMode::Multiply));
        QVERIFY(mergeLayerDown(*doc, 1));
        const QRgb p = s().cel(0, 0).pixel(0, 0);
        QVERIFY2(qAbs(qRed(p) - 100) <= 1 && qAbs(qGreen(p) - 50) <= 1 && qAbs(qBlue(p) - 25) <= 1,
                 qPrintable(QColor(p).name()));
    }

    // Rótulo por camada, de baixo para cima: nome, "*" se grupo, "^" se dentro de grupo.
    QStringList layout()
    {
        QStringList out;
        for (int i = 0; i < s().layerCount(); ++i)
            out << (s().isGroup(i) ? QStringLiteral("*") : s().groupOf(i) >= 0 ? QStringLiteral("^") : QString())
                       + s().layer(i).name;
        return out;
    }

    void moveSameNamedLayersWithDifferentProps()
    {
        addLayer(*doc, 0);
        QVERIFY(renameLayer(*doc, 0, QStringLiteral("X")));
        QVERIFY(renameLayer(*doc, 1, QStringLiteral("X")));
        QVERIFY(setLayerOpacity(*doc, 0, 40));
        QVERIFY(moveLayer(*doc, 0, 1));
        QCOMPARE(s().layer(1).opacityPercent, 40);
        QCOMPARE(moveLayerStep(*doc, 1, -1), 0);
        QCOMPARE(s().layer(0).opacityPercent, 40);
    }

    void addGroupWrapsLayer()
    {
        QCOMPARE(addGroup(*doc, 0), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1"}));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Novo grupo"));
        QVERIFY(s().cel(1, 0).isNull());
        doc->undoStack().undo();
        QCOMPARE(layout(), (QStringList{"Camada 1"}));
    }

    void addGroupRefusesNesting()
    {
        QCOMPARE(addGroup(*doc, 0), 1);
        QCOMPARE(addGroup(*doc, 0), -1);
        QCOMPARE(addGroup(*doc, 1), -1);
        QCOMPARE(addGroup(*doc, 4), -1);
    }

    void stepIntoAndOutOfGroup()
    {
        addLayer(*doc, 0);
        QCOMPARE(addGroup(*doc, 1), 2);
        QCOMPARE(layout(), (QStringList{"Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(moveLayerStep(*doc, 0, +1), 0); // entra por baixo
        QCOMPARE(layout(), (QStringList{"^Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(doc->undoStack().undoText(), QStringLiteral("Mover camada"));
        QCOMPARE(moveLayerStep(*doc, 0, -1), 0); // sai por baixo
        QCOMPARE(layout(), (QStringList{"Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(moveLayerStep(*doc, 0, -1), -1);
        QCOMPARE(moveLayerStep(*doc, 1, +1), 2); // sai por cima do grupo
        QCOMPARE(layout(), (QStringList{"Camada 1", "*Grupo 1", "Camada 2"}));
        QCOMPARE(moveLayerStep(*doc, 2, -1), 1); // desce para dentro do grupo vazio
        QCOMPARE(layout(), (QStringList{"Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(moveLayerStep(*doc, 2, +1), -1);
    }

    void groupMovesWhole()
    {
        addLayer(*doc, 0);
        QCOMPARE(addGroup(*doc, 0), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "Camada 2"}));
        QCOMPARE(moveLayerStep(*doc, 1, +1), 2);
        QCOMPARE(layout(), (QStringList{"Camada 2", "^Camada 1", "*Grupo 1"}));
        QCOMPARE(moveLayerStep(*doc, 2, -1), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "Camada 2"}));
    }

    void groupJumpsOtherGroup()
    {
        addLayer(*doc, 0);
        QCOMPARE(addGroup(*doc, 0), 1);
        QCOMPARE(addGroup(*doc, 2), 3);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "^Camada 2", "*Grupo 2"}));
        QCOMPARE(moveLayerStep(*doc, 1, +1), 3);
        QCOMPARE(layout(), (QStringList{"^Camada 2", "*Grupo 2", "^Camada 1", "*Grupo 1"}));
        QCOMPARE(moveLayerStep(*doc, 3, -1), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "^Camada 2", "*Grupo 2"}));
    }

    void dragFollowsBorderRules()
    {
        addLayer(*doc, 0);
        QCOMPARE(addGroup(*doc, 0), 1);
        addLayer(*doc, 2);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "Camada 2", "Camada 3"}));
        QCOMPARE(moveLayerTo(*doc, 3, 0), 0); // logo abaixo do último membro: continua solta
        QCOMPARE(layout(), (QStringList{"Camada 3", "^Camada 1", "*Grupo 1", "Camada 2"}));
        QCOMPARE(moveLayerTo(*doc, 3, 2), 2); // entre o grupo e um membro: entra
        QCOMPARE(layout(), (QStringList{"Camada 3", "^Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(moveLayerTo(*doc, 3, 0), 2); // o grupo vai inteiro para o fundo
        QCOMPARE(layout(), (QStringList{"^Camada 1", "^Camada 2", "*Grupo 1", "Camada 3"}));
        QVERIFY(moveLayer(*doc, 1, 0)); // trocar dentro do grupo
        QCOMPARE(layout(), (QStringList{"^Camada 2", "^Camada 1", "*Grupo 1", "Camada 3"}));
    }

    void deleteGroupKeepsLayers()
    {
        QCOMPARE(addGroup(*doc, 0), 1);
        QVERIFY(!deleteLayer(*doc, 0)); // sobraria só a linha do grupo
        QVERIFY(deleteLayer(*doc, 1));
        QCOMPARE(layout(), (QStringList{"Camada 1"}));
        QCOMPARE(s().layer(0).groupId, 0);
    }

    void duplicateGroupCopiesMembers()
    {
        QCOMPARE(addGroup(*doc, 0), 1);
        s().ensureCel(0, 0).setPixel(1, 1, R);
        QCOMPARE(duplicateLayer(*doc, 1), 3);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "*Grupo 1", "^Camada 1", "*Grupo 1 cópia"}));
        QVERIFY(s().layer(3).groupId != s().layer(1).groupId);
        QCOMPARE(s().cel(2, 0).pixel(1, 1), R);
        QCOMPARE(duplicateLayer(*doc, 0), 1); // membro: a cópia fica no grupo
        QCOMPARE(layout(), (QStringList{"^Camada 1", "^Camada 1 cópia", "*Grupo 1", "^Camada 1", "*Grupo 1 cópia"}));
    }

    void newLayerOnGroupGoesInside()
    {
        QCOMPARE(addGroup(*doc, 0), 1);
        QCOMPARE(addLayer(*doc, 1), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(addLayer(*doc, 0), 1);
        QCOMPARE(layout(), (QStringList{"^Camada 1", "^Camada 3", "^Camada 2", "*Grupo 1"}));
        QCOMPARE(addLayer(*doc, 3), 3); // de novo com o grupo selecionado: topo do grupo
        QCOMPARE(layout().at(3), QStringLiteral("^Camada 4"));
    }

    void mergeAcrossGroupsRefused()
    {
        addLayer(*doc, 0);
        QCOMPARE(addGroup(*doc, 1), 2);
        QVERIFY(!mergeLayerDown(*doc, 1)); // membro sobre camada solta
        QVERIFY(!mergeLayerDown(*doc, 2)); // linha do grupo
        QCOMPARE(addLayer(*doc, 1), 2);
        QVERIFY(mergeLayerDown(*doc, 2)); // dentro do mesmo grupo
        QCOMPARE(layout(), (QStringList{"Camada 1", "^Camada 2", "*Grupo 1"}));
    }

    void addNamesAndPlacesAbove()
    {
        QSignalSpy spy(doc.get(), &Document::layersChanged);
        QCOMPARE(addLayer(*doc, 0), 1);
        QCOMPARE(s().layer(1).name, QStringLiteral("Camada 2"));
        QVERIFY(renameLayer(*doc, 1, QStringLiteral("Fundo")));
        QCOMPARE(addLayer(*doc, 1), 2);
        QCOMPARE(s().layer(2).name, QStringLiteral("Camada 2"));
        QCOMPARE(addLayer(*doc, 0), 1); // entre a 0 e a antiga 1
        QCOMPARE(names(), (QStringList{"Camada 1", "Camada 3", "Fundo", "Camada 2"}));
        QCOMPARE(steps(), 4);
        QCOMPARE(spy.count(), 4);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Nova camada"));
    }

    void duplicateCopiesPixelsAndName()
    {
        s().ensureCel(0, 0).setPixel(1, 1, R);
        QCOMPARE(duplicateLayer(*doc, 0), 1);
        QCOMPARE(s().layer(1).name, QStringLiteral("Camada 1 cópia"));
        QCOMPARE(s().cel(1, 0).pixel(1, 1), R);
        s().ensureCel(1, 0).setPixel(2, 2, B);
        QCOMPARE(s().cel(0, 0).pixel(2, 2), 0u);
    }

    void deleteRefusesLastLayer()
    {
        QVERIFY(!deleteLayer(*doc, 0));
        QCOMPARE(steps(), 0);
    }

    void deleteAndUndoRestoresCels()
    {
        s().ensureCel(0, 0).setPixel(1, 1, R);
        addLayer(*doc, 0);
        s().ensureCel(1, 0).setPixel(2, 2, B);
        QVERIFY(deleteLayer(*doc, 0));
        QCOMPARE(s().layerCount(), 1);
        QCOMPARE(s().cel(0, 0).pixel(2, 2), B);
        doc->undoStack().undo();
        QCOMPARE(s().layerCount(), 2);
        QCOMPARE(s().cel(0, 0).pixel(1, 1), R);
        QCOMPARE(s().cel(1, 0).pixel(2, 2), B);
    }

    void renameTrimsAndRefusesEmpty()
    {
        QVERIFY(renameLayer(*doc, 0, QStringLiteral("  Corpo ")));
        QCOMPARE(s().layer(0).name, QStringLiteral("Corpo"));
        QVERIFY(!renameLayer(*doc, 0, QStringLiteral("   ")));
        QVERIFY(!renameLayer(*doc, 0, QStringLiteral("Corpo")));
        QVERIFY(!renameLayer(*doc, 3, QStringLiteral("X")));
    }

    void moveReorders()
    {
        renameLayer(*doc, 0, QStringLiteral("A"));
        addLayer(*doc, 0);
        renameLayer(*doc, 1, QStringLiteral("B"));
        addLayer(*doc, 1);
        renameLayer(*doc, 2, QStringLiteral("C"));
        QVERIFY(moveLayer(*doc, 0, 2));
        QCOMPARE(names(), (QStringList{"B", "C", "A"}));
        QVERIFY(!moveLayer(*doc, 0, 5));
        QVERIFY(!moveLayer(*doc, 1, 1));
        doc->undoStack().undo();
        QCOMPARE(names(), (QStringList{"A", "B", "C"}));
    }

    void visibilityAndLockAreUndoable()
    {
        QVERIFY(setLayerVisible(*doc, 0, false));
        QVERIFY(!s().layer(0).visible);
        QCOMPARE(doc->undoStack().text(0), QStringLiteral("Ocultar camada"));
        QVERIFY(!setLayerVisible(*doc, 0, false));
        doc->undoStack().undo();
        QVERIFY(s().layer(0).visible);
        QVERIFY(setLayerLocked(*doc, 0, true));
        QVERIFY(s().layer(0).locked);
        QCOMPARE(doc->undoStack().text(doc->undoStack().index() - 1), QStringLiteral("Travar camada"));
    }

    void opacityStepsMerge()
    {
        QVERIFY(setLayerOpacity(*doc, 0, 80));
        QVERIFY(setLayerOpacity(*doc, 0, 60));
        QVERIFY(setLayerOpacity(*doc, 0, 40));
        QCOMPARE(steps(), 1);
        QCOMPARE(s().layer(0).opacityPercent, 40);
        doc->undoStack().undo();
        QCOMPARE(s().layer(0).opacityPercent, 100);
        QVERIFY(!setLayerOpacity(*doc, 0, 150));
        QVERIFY(setLayerOpacity(*doc, 0, -5));
        QCOMPARE(s().layer(0).opacityPercent, 0);
    }

    void opacityOnDifferentLayersDoesNotMerge()
    {
        addLayer(*doc, 0);
        setLayerOpacity(*doc, 0, 50);
        setLayerOpacity(*doc, 1, 50);
        QCOMPARE(steps(), 3);
    }

    void mergeDownBlendsWithOpacity()
    {
        s().ensureCel(0, 0).setPixel(1, 1, B);
        addLayer(*doc, 0);
        s().ensureCel(1, 0).setPixel(1, 1, R);
        s().ensureCel(1, 0).setPixel(2, 2, R);
        QVERIFY(mergeLayerDown(*doc, 1));
        QCOMPARE(s().layerCount(), 1);
        QCOMPARE(s().layer(0).name, QStringLiteral("Camada 1"));
        QCOMPARE(s().cel(0, 0).pixel(1, 1), R);
        QCOMPARE(s().cel(0, 0).pixel(2, 2), R);
        QCOMPARE(doc->undoStack().text(doc->undoStack().index() - 1), QStringLiteral("Mesclar com a de baixo"));
        doc->undoStack().undo();
        QCOMPARE(s().layerCount(), 2);
        QCOMPARE(s().cel(0, 0).pixel(1, 1), B);
        QCOMPARE(s().cel(0, 0).pixel(2, 2), 0u);
        QCOMPARE(s().cel(1, 0).pixel(2, 2), R);
    }

    void mergeDownAppliesUpperOpacity()
    {
        addLayer(*doc, 0);
        s().ensureCel(1, 0).setPixel(4, 4, R);
        setLayerOpacity(*doc, 1, 50);
        QVERIFY(mergeLayerDown(*doc, 1));
        const QRgb px = s().cel(0, 0).pixel(4, 4);
        QVERIFY2(qAbs(qAlpha(px) - 128) <= 1, qPrintable(QString::number(qAlpha(px))));
        QCOMPARE(qRed(px), 255);
    }

    void mergeDownIntoEmptyLowerCel()
    {
        addLayer(*doc, 0);
        s().ensureCel(1, 0).setPixel(3, 3, R);
        s().layer(1).visible = false; // a visibilidade da de cima é ignorada
        QVERIFY(mergeLayerDown(*doc, 1));
        QCOMPARE(s().cel(0, 0).pixel(3, 3), R);
    }

    void mergeDownRefusals()
    {
        QVERIFY(!mergeLayerDown(*doc, 0));
        addLayer(*doc, 0);
        s().layer(1).locked = true;
        QVERIFY(!mergeLayerDown(*doc, 1));
        s().layer(1).locked = false;
        s().layer(0).locked = true;
        QVERIFY(!mergeLayerDown(*doc, 1));
    }

    void undoOfStructureEmitsLayersChanged()
    {
        addLayer(*doc, 0);
        QSignalSpy spy(doc.get(), &Document::layersChanged);
        doc->undoStack().undo();
        QCOMPARE(spy.count(), 1);
        doc->undoStack().redo();
        QCOMPARE(spy.count(), 2);
    }

    void snapshotKeepsAllFrames()
    {
        s().addFrame();
        s().ensureCel(0, 1).setPixel(0, 0, R);
        QCOMPARE(duplicateLayer(*doc, 0), 1);
        QCOMPARE(s().cel(1, 1).pixel(0, 0), R);
        doc->undoStack().undo();
        QCOMPARE(s().layerCount(), 1);
        QCOMPARE(s().cel(0, 1).pixel(0, 0), R);
    }

    void addLayerStopsAtLimit()
    {
        while (s().layerCount() < Sprite::kMaxLayers)
            s().addLayer(QStringLiteral("x"));
        QCOMPARE(addLayer(*doc, 0), -1);
        QCOMPARE(duplicateLayer(*doc, 0), -1);
        QCOMPARE(steps(), 0);
        QCOMPARE(s().layerCount(), Sprite::kMaxLayers);
    }
    void addReferenceLayerAtBottom()
    {
        s().addFrame();
        QCOMPARE(addReferenceLayer(*doc, QImage(16, 8, QImage::Format_ARGB32), QStringLiteral("foto")), 0);
        QCOMPARE(names(), (QStringList{"foto", "Camada 1"}));
        QVERIFY(s().layer(0).isReference());
        QVERIFY(!s().layer(1).isReference());
        QCOMPARE(s().layer(0).opacityPercent, 60);
        QVERIFY(s().layer(0).visible);
        QVERIFY(!s().isEditable(0, 0));
        QVERIFY(!s().isEditable(0, 1));
        QVERIFY(s().cel(0, 0).isNull());
        QCOMPARE(doc->undoStack().text(steps() - 1), QStringLiteral("Nova camada de referência"));
        doc->undoStack().undo();
        QCOMPARE(names(), (QStringList{"Camada 1"}));
        doc->undoStack().redo();
        QCOMPARE(addReferenceLayer(*doc, QImage(), QStringLiteral("x")), -1);

        QCOMPARE(duplicateLayer(*doc, 0), 1);
        QVERIFY(s().layer(1).isReference());
        QVERIFY(!mergeLayerDown(*doc, 1)); // referência sobre referência
        QVERIFY(!mergeLayerDown(*doc, 2)); // camada normal sobre referência
    }
};

QTEST_MAIN(TstLayerOps)
#include "tst_layerops.moc"

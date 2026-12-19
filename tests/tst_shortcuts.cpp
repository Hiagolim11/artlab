#include <QtTest>

#include <QSettings>
#include <QStandardPaths>

#include "Shortcuts.h"

class TstShortcuts : public QObject
{
    Q_OBJECT
private slots:
    void initTestCase()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("ArtLab-teste"));
        QCoreApplication::setApplicationName(QStringLiteral("ArtLab-teste"));
        QStandardPaths::setTestModeEnabled(true);
    }
    void init() { QSettings().clear(); }

    void overridesRoundTrip()
    {
        const QList<ShortcutEntry> entries{
            {QStringLiteral("Arquivo › Novo…"), {QKeySequence(QStringLiteral("Ctrl+N"))},
             {QKeySequence(QStringLiteral("Ctrl+Alt+N"))}},
            {QStringLiteral("Ferramentas › Lápis"), {QKeySequence(QStringLiteral("B"))}, {}},
            {QStringLiteral("Editar › Copiar"), {QKeySequence(QStringLiteral("Ctrl+C"))},
             {QKeySequence(QStringLiteral("Ctrl+C"))}},
            {QStringLiteral("Editar › Preferências…"), {QKeySequence(QStringLiteral("Ctrl+,"))},
             {QKeySequence(QStringLiteral("Ctrl+;")), QKeySequence(QStringLiteral("F2"))}},
        };
        saveShortcutOverrides(entries);
        const auto o = loadShortcutOverrides();
        QCOMPARE(o.size(), 3);
        QCOMPARE(o.value(QStringLiteral("Arquivo › Novo…")), QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+Alt+N"))});
        QVERIFY(o.contains(QStringLiteral("Ferramentas › Lápis")));
        QVERIFY(o.value(QStringLiteral("Ferramentas › Lápis")).isEmpty()); // sem atalho
        QVERIFY(!o.contains(QStringLiteral("Editar › Copiar")));          // igual ao padrão: não grava
        QCOMPARE(o.value(QStringLiteral("Editar › Preferências…")),
                 (QList<QKeySequence>{QKeySequence(QStringLiteral("Ctrl+;")), QKeySequence(QStringLiteral("F2"))}));
    }

    void defaultsClearStoredKey()
    {
        ShortcutEntry e{QStringLiteral("Arquivo › Novo…"), {QKeySequence(QStringLiteral("Ctrl+N"))},
                        {QKeySequence(QStringLiteral("Ctrl+Alt+N"))}};
        saveShortcutOverrides({e});
        QCOMPARE(loadShortcutOverrides().size(), 1);
        e.current = e.defaults;
        saveShortcutOverrides({e});
        QVERIFY(loadShortcutOverrides().isEmpty());
        QSettings settings;
        settings.beginGroup(QStringLiteral("shortcuts"));
        QVERIFY(settings.childKeys().isEmpty());
    }
};

QTEST_MAIN(TstShortcuts)
#include "tst_shortcuts.moc"

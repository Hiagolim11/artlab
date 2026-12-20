#include <QtTest>

#include "PromptTranslate.h"

class TstPromptTranslate : public QObject
{
    Q_OBJECT

private slots:
    void phrases_data()
    {
        QTest::addColumn<QString>("pt");
        QTest::addColumn<QString>("en");
        QTest::newRow("gerúndio") << QStringLiteral("andando") << QStringLiteral("walking");
        QTest::newRow("maiúscula + advérbio") << QStringLiteral("Correndo rápido") << QStringLiteral("running fast");
        QTest::newRow("com a espada") << QStringLiteral("atacando com a espada")
                                      << QStringLiteral("attacking with the sword");
        QTest::newRow("3ª pessoa + contração") << QStringLiteral("pula e gira no ar")
                                               << QStringLiteral("jumps and spins in the air");
        QTest::newRow("frase do glossário") << QStringLiteral("lançando uma bola de fogo")
                                            << QStringLiteral("throwing a fireball");
        QTest::newRow("substantivo + adjetivo") << QStringLiteral("espada grande") << QStringLiteral("big sword");
        QTest::newRow("frase longa") << QStringLiteral("golpe de cima para baixo")
                                     << QStringLiteral("strike from top to bottom");
        QTest::newRow("frase completa") << QStringLiteral("o cavaleiro levanta o escudo")
                                        << QStringLiteral("the knight raises the shield");
        QTest::newRow("irregular estar") << QStringLiteral("está pulando") << QStringLiteral("is jumping");
        QTest::newRow("pontuação") << QStringLiteral("pula, gira e cai.") << QStringLiteral("jumps, spins and falls.");
        QTest::newRow("vazio") << QString() << QString();
    }

    void phrases()
    {
        QFETCH(QString, pt);
        QFETCH(QString, en);
        const PromptTranslation t = translatePrompt(pt);
        QCOMPARE(t.english, en);
        QVERIFY2(t.unknown.isEmpty(), qPrintable(t.unknown.join(QLatin1Char(','))));
    }

    void englishPassesThrough()
    {
        const PromptTranslation t = translatePrompt(QStringLiteral("walking forward"));
        QCOMPARE(t.english, QStringLiteral("walking forward"));
        QVERIFY(t.unknown.isEmpty());
    }

    void unknownWordIsKeptAndListed()
    {
        const PromptTranslation t = translatePrompt(QStringLiteral("dançando xablau xablau"));
        QCOMPARE(t.english, QStringLiteral("dancing xablau xablau"));
        QCOMPARE(t.unknown, QStringList{QStringLiteral("xablau")});
    }

    void withoutAccents()
    {
        QCOMPARE(translatePrompt(QStringLiteral("esta pulando")).english, QStringLiteral("is jumping"));
        QCOMPARE(translatePrompt(QStringLiteral("lancando uma bola de fogo")).english,
                 QStringLiteral("throwing a fireball"));
    }

    void nounOfNoun()
    {
        QCOMPARE(translatePrompt(QStringLiteral("espada de gelo")).english, QStringLiteral("ice sword"));
        QCOMPARE(translatePrompt(QStringLiteral("chuva de flechas")).english, QStringLiteral("arrow rain"));
    }

    void nounOrVerbByContext()
    {
        QCOMPARE(translatePrompt(QStringLiteral("ele lança a lança")).english, QStringLiteral("he throws the spear"));
    }

    void reflexiveIsDropped()
    {
        QCOMPARE(translatePrompt(QStringLiteral("ele se agacha")).english, QStringLiteral("he crouches"));
    }

    void articleBeforeVowel()
    {
        QCOMPARE(translatePrompt(QStringLiteral("atira uma flecha")).english, QStringLiteral("shoots an arrow"));
    }

    void numbersPass()
    {
        QCOMPARE(translatePrompt(QStringLiteral("gira 3 vezes")).english, QStringLiteral("spins 3 times"));
        QCOMPARE(translatePrompt(QStringLiteral("gira três vezes")).english, QStringLiteral("spins three times"));
        QCOMPARE(translatePrompt(QStringLiteral("gira duas vezes")).english, QStringLiteral("spins twice"));
    }
};

QTEST_GUILESS_MAIN(TstPromptTranslate)
#include "tst_prompttranslate.moc"

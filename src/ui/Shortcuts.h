#pragma once

#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QString>

// Um comando com atalho personalizável. id = caminho no menu ("Arquivo › Novo…", "Ferramentas › Lápis").
struct ShortcutEntry
{
    QString id;
    QList<QKeySequence> defaults;
    QList<QKeySequence> current;
};

// Atalhos salvos em QSettings (grupo "shortcuts"), só os diferentes do padrão. Lista vazia = sem atalho.
QHash<QString, QList<QKeySequence>> loadShortcutOverrides();
// Regrava o grupo inteiro: entradas iguais ao padrão não ficam guardadas.
void saveShortcutOverrides(const QList<ShortcutEntry>& entries);

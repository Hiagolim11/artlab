#include "Shortcuts.h"

#include <QSettings>

namespace {
const QString kGroup = QStringLiteral("shortcuts");
}

QHash<QString, QList<QKeySequence>> loadShortcutOverrides()
{
    QHash<QString, QList<QKeySequence>> out;
    QSettings settings;
    settings.beginGroup(kGroup);
    for (const QString& id : settings.childKeys()) {
        const QString text = settings.value(id).toString();
        QList<QKeySequence> keys;
        for (const QKeySequence& k : QKeySequence::listFromString(text, QKeySequence::PortableText))
            if (!k.isEmpty())
                keys.append(k);
        out.insert(id, keys);
    }
    return out;
}

void saveShortcutOverrides(const QList<ShortcutEntry>& entries)
{
    QSettings settings;
    settings.remove(kGroup);
    settings.beginGroup(kGroup);
    for (const ShortcutEntry& e : entries)
        if (e.current != e.defaults)
            settings.setValue(e.id, QKeySequence::listToString(e.current, QKeySequence::PortableText));
}

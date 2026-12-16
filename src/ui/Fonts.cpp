#include "Fonts.h"

#include <QFontDatabase>
#include <QtDebug>

QStringList registerBundledFonts()
{
    static const QStringList families = [] {
        QStringList out;
        for (const char* file : {"PixelifySans[wght].ttf", "Jacquard24-Regular.ttf", "JacquardaBastarda9-Regular.ttf"}) {
            const QString path = QStringLiteral(":/fonts/") + QLatin1String(file);
            const int id = QFontDatabase::addApplicationFont(path);
            if (id < 0) {
                qWarning("Fonte não carregada: %s", qPrintable(path));
                continue;
            }
            out += QFontDatabase::applicationFontFamilies(id);
        }
        return out;
    }();
    return families;
}

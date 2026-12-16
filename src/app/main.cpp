#include "MainWindow.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QStyleFactory>
#include <QTimer>
#include <QTranslator>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ArtLab"));
    QApplication::setOrganizationName(QStringLiteral("ArtLab"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    // Diálogos padrão do Qt (cores, arquivos) em português, quando a tradução existir.
    QTranslator qtTranslator;
    if (qtTranslator.load(QStringLiteral("qtbase_pt_BR"), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QApplication::installTranslator(&qtTranslator);

    MainWindow window;
    window.show();
    // Depois que a janela aparece: oferece restaurar o que um travamento deixou.
    QTimer::singleShot(0, &window, &MainWindow::offerRecovery);
    return app.exec();
}

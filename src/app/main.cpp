#include "MainWindow.h"
#include "StartupOptions.h"

#include <QApplication>
#include <QIcon>
#include <QImage>
#include <QLibraryInfo>
#include <QStyleFactory>
#include <QTimer>
#include <QTranslator>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ArtLab"));
    QApplication::setOrganizationName(QStringLiteral("ArtLab"));
    QApplication::setApplicationVersion(QStringLiteral(ARTLAB_VERSION));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    // Ícone da janela em todos os tamanhos, reduzido por vizinho mais próximo (a arte é 16×16 × 16).
    const QImage iconArt(QStringLiteral(":/app/artlab.png"));
    QIcon icon;
    for (int size : {16, 32, 48, 64, 128, 256})
        icon.addPixmap(QPixmap::fromImage(iconArt.scaled(size, size, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
    QApplication::setWindowIcon(icon);

    // Diálogos padrão do Qt (cores, arquivos) em português, quando a tradução existir.
    QTranslator qtTranslator;
    if (qtTranslator.load(QStringLiteral("qtbase_pt_BR"), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QApplication::installTranslator(&qtTranslator);

    const StartupOptions options = parseStartupOptions(QApplication::arguments());

    MainWindow window;
    window.show();

    if (options.smokeTest) {
        // Teste de fumaça dos pacotes: só prova que o programa abre com o que foi empacotado.
        QTimer::singleShot(1000, &app, [&window] { QApplication::exit(window.isVisible() ? 0 : 1); });
        return app.exec();
    }

    // Depois que a janela aparece: primeiro oferece restaurar o que um travamento deixou, depois abre o
    // arquivo pedido (o openFile pergunta sobre o trabalho restaurado antes de trocá-lo).
    QTimer::singleShot(0, &window, [&window, file = options.file] {
        window.offerRecovery();
        if (!file.isEmpty())
            window.openFile(file);
    });
    return app.exec();
}

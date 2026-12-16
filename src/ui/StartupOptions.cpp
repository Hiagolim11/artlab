#include "StartupOptions.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFileInfo>

StartupOptions parseStartupOptions(const QStringList& arguments)
{
    QCommandLineParser parser;
    QCommandLineOption smoke(QStringLiteral("smoke-test"));
    smoke.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(smoke);
    parser.addPositionalArgument(QStringLiteral("arquivo"), QStringLiteral("Projeto ou imagem para abrir."));

    StartupOptions o;
    QStringList positional;
    if (parser.parse(arguments)) {
        o.smokeTest = parser.isSet(smoke);
        positional = parser.positionalArguments();
    } else {
        // Opção desconhecida: ignora as opções e fica com o resto.
        for (const QString& a : arguments.mid(1)) {
            if (a == QLatin1String("--smoke-test"))
                o.smokeTest = true;
            else if (!a.startsWith(QLatin1Char('-')))
                positional << a;
        }
    }
    if (!positional.isEmpty() && !positional.first().isEmpty())
        o.file = QFileInfo(positional.first()).absoluteFilePath();
    return o;
}

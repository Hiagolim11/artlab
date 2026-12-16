#pragma once

#include <QString>
#include <QStringList>

// O que a linha de comando pede ao abrir o programa: `artlab [arquivo]`.
struct StartupOptions {
    QString file;           // caminho absoluto; vazio = nenhum
    bool smokeTest = false; // --smoke-test (oculta): abre, espera ~1 s e sai com 0
};

// arguments[0] é o programa. Opções desconhecidas são ignoradas.
StartupOptions parseStartupOptions(const QStringList& arguments);

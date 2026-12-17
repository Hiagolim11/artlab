#pragma once

#include <QByteArray>
#include <QString>

// Nome para mostrar ao usuário: o nome do arquivo do caminho ("/a/b/c.pxa" → "c.pxa").
QString displayFileName(const QString& path);

// Grava num temporário e troca (QSaveFile): nunca deixa o arquivo pela metade. false se não conseguiu.
bool writeFileBytes(const QString& path, const QByteArray& bytes);

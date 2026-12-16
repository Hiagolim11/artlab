#pragma once

#include <QByteArray>
#include <QString>

// Arquivos que podem vir do seletor do Android: lá o caminho é uma URI "content://…", que não tem
// pasta (não dá para gravar um temporário ao lado e renomear) e cujo nome legível está codificado.

// O caminho é uma URI content: (Android).
bool isContentUri(const QString& path);

// Nome para mostrar ao usuário: o nome do arquivo de um caminho comum, ou o último trecho
// decodificado de uma URI content: ("…primary%3ADownload%2Fher%C3%B3i.pxa" → "herói.pxa").
QString displayFileName(const QString& path);

// Safe: grava num temporário e troca (QSaveFile), nunca deixa o arquivo pela metade.
// Direct: abre o próprio arquivo, trunca e grava (URIs content:, onde não existe temporário).
enum class WriteMode { Safe, Direct };
WriteMode writeModeFor(const QString& path);

// Grava todos os bytes; false se não conseguiu (nada é garantido sobre o arquivo em Direct).
bool writeFileBytes(const QString& path, const QByteArray& bytes, WriteMode mode);

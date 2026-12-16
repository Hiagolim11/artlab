#pragma once

#include <QList>
#include <QRgb>
#include <QString>

// Paletas do GIMP (.gpl) e do Lospec (.hex, uma cor rrggbb por linha), pela extensão do arquivo.
// As cores lidas são opacas; o alfa é descartado ao gravar. Até kMaxPaletteColors cores.

// Vazio em erro, com a mensagem (pt-BR).
QList<QRgb> loadPaletteFile(const QString& path, QString* error);
bool savePaletteFile(const QList<QRgb>& colors, const QString& path, QString* error);

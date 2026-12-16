#pragma once

#include <QString>

// Abre o "Compartilhar" do Android (Intent ACTION_SEND num seletor "Compartilhar") para um arquivo da
// pasta de cache share/, entregue a outros apps pelo FileProvider io.github.hiagolim11.artlab.share.
// false se não deu; fora do Android devolve sempre false.
bool shareFileWithAndroid(const QString& path, const QString& mime);

// MIME pelo nome: .png → image/png, .gif → image/gif, .zip → application/zip;
// outro → application/octet-stream.
QString shareMimeType(const QString& fileName);

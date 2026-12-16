#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>

class Sprite;

constexpr int kMinExportScale = 1;
constexpr int kMaxExportScale = 10;
// Limites de memória: cada imagem gerada (≈ 8192×8192) e, no GIF, a soma dos quadros (todos ficam
// na memória até codificar).
constexpr qint64 kMaxExportPixels = qint64(1) << 26;
constexpr qint64 kMaxGifExportPixels = qint64(1) << 28;

enum class ExportKind { Spritesheet, Gif, PngSequence };

struct ExportOptions
{
    int scale = 1;           // 1–10, vizinho mais próximo
    bool visibleOnly = true; // false = inclui as camadas ocultas
    int firstFrame = 0;      // intervalo inclusivo, a partir de 0
    int lastFrame = -1;      // -1 = último quadro

    bool operator==(const ExportOptions&) const = default;
};

enum class SheetLayout { Row, Column, Grid };

struct SheetOptions
{
    SheetLayout layout = SheetLayout::Row;
    int columns = 4; // só em Grid
    int spacing = 0; // pixels entre as células (não na borda)

    bool operator==(const SheetOptions&) const = default;
};

// Quadros do intervalo, limitado ao sprite; nunca vazio.
QList<int> exportFrameList(const Sprite& sprite, const ExportOptions& options);
// Composto do quadro em ARGB32, ampliado pela escala (limitada a 1–10).
QImage renderExportFrame(const Sprite& sprite, int frame, const ExportOptions& options);

// Posição de cada célula na folha; as colunas da grade ficam entre 1 e count.
QList<QRect> layoutSheet(int count, QSize cell, const SheetOptions& sheet, QSize* sheetSize);
QImage buildSpritesheet(const Sprite& sprite, const ExportOptions& options, const SheetOptions& sheet,
                        QList<QRect>* rects);
// JSON para engines: retângulo e duração de cada quadro exportado, na ordem.
QByteArray spritesheetJson(const Sprite& sprite, const ExportOptions& options, const QList<QRect>& rects,
                           const QString& imageFileName, QSize sheetSize);

// Tamanho da imagem gerada: a folha inteira (Spritesheet) ou um quadro (GIF e PNGs soltos).
QSize exportResultSize(const Sprite& sprite, ExportKind kind, const ExportOptions& options, const SheetOptions& sheet);
// Vazio se a exportação cabe nos limites de memória; senão a mensagem (pt-BR).
QString exportSizeError(const Sprite& sprite, ExportKind kind, const ExportOptions& options, const SheetOptions& sheet);

// "d/nome.png" → d/nome_000.png, d/nome_001.png… (pelo menos 3 dígitos).
QStringList pngSequencePaths(const QString& basePath, int count);

// Gravam com writeFileSafely. Em falha devolvem false e a mensagem (pt-BR) com o nome do arquivo.
// Resultado grande demais (exportSizeError) falha antes de gerar qualquer imagem.
// A spritesheet grava também <nome>.json ao lado do PNG.
bool exportSpritesheet(const Sprite& sprite, const QString& pngPath, const ExportOptions& options,
                       const SheetOptions& sheet, QString* error);
bool exportPngSequence(const Sprite& sprite, const QString& basePath, const ExportOptions& options,
                       QString* error);
// GIF animado com as durações dos quadros, loop infinito e transparência.
bool exportGif(const Sprite& sprite, const QString& path, const ExportOptions& options, QString* error);

// Exportação em memória (para juntar num .zip ou compartilhar): os arquivos com os nomes que teriam
// numa pasta. Spritesheet → <base>.png e <base>.json (o JSON aponta para <base>.png); Gif → <base>.gif;
// PngSequence → <base>_000.png… Grande demais (exportSizeError): lista vazia e a mensagem em error.
struct ExportFile
{
    QString name;
    QByteArray bytes;
};
QList<ExportFile> renderExportFiles(const Sprite& sprite, ExportKind kind, const ExportOptions& options,
                                    const SheetOptions& sheet, const QString& baseName, QString* error);
// Um .zip com os arquivos na raiz (nomes em UTF-8); vazio se não deu para montar.
QByteArray zipExportFiles(const QList<ExportFile>& files);

// Uso interno das exportações (e do GIF): grava bytes com segurança (writeFileBytes; URI content:
// do Android grava direto).
bool writeFileSafely(const QString& path, const QByteArray& bytes, QString* error);

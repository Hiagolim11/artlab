#pragma once

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>

class Sprite;
struct FrameTag;

constexpr int kMinExportScale = 1;
constexpr int kMaxExportScale = 10;
// Limites de memória: cada imagem gerada (≈ 8192×8192) e, no GIF, a soma dos quadros (todos ficam
// na memória até codificar).
constexpr qint64 kMaxExportPixels = qint64(1) << 26;
constexpr qint64 kMaxGifExportPixels = qint64(1) << 28;

// GodotTilemap: o tilemap para o Godot 4 (GodotExport.h); não usa as opções de quadros, escala nem paleta.
enum class ExportKind { Spritesheet, Gif, PngSequence, GodotTilemap };

struct ExportOptions
{
    int scale = 1;           // 1–10, vizinho mais próximo
    bool visibleOnly = true; // false = inclui as camadas ocultas
    int firstFrame = 0;      // intervalo inclusivo, a partir de 0
    int lastFrame = -1;      // -1 = último quadro
    QList<int> frameOrder;   // se não vazia, os quadros nesta ordem (ex.: tag vai e volta no GIF)
    int paletteVariant = -1; // índice em Sprite::paletteVariants(); -1 ou inválido = cores originais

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

// Quadros de frameOrder (só os válidos) ou, sem ela, do intervalo limitado ao sprite; nunca vazio.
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

// Nome de tag seguro para arquivo: letras (com acento), dígitos e "-"; o resto vira "_", sem "_" nas
// pontas. Vazio vira "tag".
QString tagFileName(const QString& tagName);
// Um caminho por tag, na ordem das tags: "d/heroi.gif" → d/heroi_andar.gif; nomes repetidos ganham _2, _3…
QStringList tagExportPaths(const Sprite& sprite, const QString& basePath);
// O original e um caminho por variação de paleta: "d/slime.png" → d/slime.png, d/slime_fogo.png… (nome pela
// regra de tagFileName; vazio vira "Variação N"; repetidos, sem olhar maiúsculas, ganham _2, _3…).
QStringList variantExportPaths(const Sprite& sprite, const QString& basePath);
// Opções para exportar só a tag: o intervalo dela; no GIF, os quadros no sentido da tag.
ExportOptions tagExportOptions(const ExportOptions& base, const FrameTag& tag, ExportKind kind);
// Exporta cada tag num arquivo (tagExportPaths). Confere o tamanho de todas antes de gravar; a mensagem
// de erro cita a tag. written recebe os arquivos principais (folha, GIF ou o primeiro PNG da sequência).
bool exportTags(const Sprite& sprite, ExportKind kind, const QString& basePath, const ExportOptions& options,
                const SheetOptions& sheet, QStringList* written, QString* error);

// Uso interno das exportações (e do GIF): grava bytes com segurança (writeFileBytes).
bool writeFileSafely(const QString& path, const QByteArray& bytes, QString* error);

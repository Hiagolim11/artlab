#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QRgb>

#include <cstdint>
#include <vector>

class Document;

// Degradê da cor a (no início) à cor b (no fim). Linear: ao longo do segmento; radial: pela distância ao início.
enum class GradientShape { Linear, Radial };
// Smooth mistura as cores; BayerN pontilha só com as duas cores pela matriz de Bayer N×N, presa às
// coordenadas da imagem (dois degradês lado a lado casam).
enum class GradientDither { Smooth, Bayer2, Bayer4, Bayer8 };

struct GradientOptions
{
    GradientShape shape = GradientShape::Linear;
    GradientDither dither = GradientDither::Bayer4;
    bool contiguous = true; // a área é a do Balde: cor sob o clique, contígua ou não
    int tolerance = 0;      // 0–100, como no Balde

    bool operator==(const GradientOptions&) const = default;
};

// Posição do pixel no degradê de from a to, de 0 a 1 (limitada). from == to → 0.
double gradientPosition(QPoint pixel, QPoint from, QPoint to, GradientShape shape);
// Cor do pixel na posição: mistura (Smooth) ou a ou b pelo limiar de Bayer, (m + 0,5) / n².
QRgb gradientColor(double position, QPoint pixel, QRgb a, QRgb b, GradientDither dither);

// Degradê sendo arrastado: a área (cor sob o início, recortada pela seleção) é calculada no começo; a prévia é
// desenhada direto na cel e commit() vira um único PaintCommand "Degradê".
class GradientSession
{
public:
    GradientSession(Document& doc, int layer, int frame, QPoint start, QRgb a, QRgb b, const GradientOptions& options);
    ~GradientSession(); // cancela se não houve commit
    GradientSession(const GradientSession&) = delete;
    GradientSession& operator=(const GradientSession&) = delete;

    // Falso com a camada não editável, o início fora do sprite ou nenhuma área.
    bool isActive() const { return active_; }
    // Redesenha até end; constrain trava o ângulo em múltiplos de 45°. end == início mostra a cel original.
    void update(QPoint end, bool constrain);
    bool commit(); // false se nada mudou
    void cancel(); // devolve a cel ao estado do início

private:
    QRgb originalPixel(int x, int y) const;
    void restore();

    Document& doc_;
    int layer_;
    int frame_;
    QPoint start_;
    QRgb a_;
    QRgb b_;
    GradientOptions options_;
    bool active_ = false;
    bool done_ = false;
    bool hadCel_ = false;
    QImage original_;
    std::vector<uint8_t> mask_; // largura × altura do sprite, 1 = pixel da área
    QRect area_;                // retângulo que contém a área
};

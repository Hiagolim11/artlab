#include "Effects.h"

#include <QPainter>
#include <QRadialGradient>
#include <QtMath>
#include <QtDebug>

#include <cmath>
#include <numbers>

namespace {

constexpr double kPi = std::numbers::pi;
const QColor kPlain(0x20, 0x20, 0x20);

// O que faz um efeito mudar com o tempo.
enum Kind : unsigned { Still = 0, Glow = 1, Motion = 2, Particles = 4 };

unsigned liveKinds(EffectsLevel level)
{
    switch (level) {
    case EffectsLevel::Off:
        return 0;
    case EffectsLevel::Reduced:
        return Glow;
    case EffectsLevel::Full:
        break;
    }
    return Glow | Motion | Particles;
}

struct Ctx
{
    QRectF area;
    QRectF sprite;
    double t = 0;
    EffectsLevel level = EffectsLevel::Full;
    const Theme* theme = nullptr;
    bool staticPass = true;
    quint32 seed = 0;

    // Diz se esta passada desenha a parte do tipo `k` e com que instante: partes vivas só na passada
    // animada (instante real); partes paradas só na passada estática (t = 0); partículas paradas somem.
    bool draws(Kind k, double* time) const
    {
        if (k == Still) {
            *time = 0;
            return staticPass;
        }
        const bool live = (liveKinds(level) & k) != 0;
        if (!live && k == Particles)
            return false;
        if (live == staticPass)
            return false;
        *time = live ? t : 0.0;
        return true;
    }
};

quint32 mix(quint32 x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Número "aleatório" fixo em [0, 1) para (semente, índice).
double rnd(quint32 seed, quint32 i)
{
    return mix(seed * 0x9e3779b9U + i * 0x85ebca6bU + 0x27d4eb2fU) / 4294967296.0;
}

double param(const QJsonObject& o, const char* key, double fallback)
{
    const QJsonValue v = o.value(QLatin1String(key));
    return v.isDouble() ? v.toDouble() : fallback;
}

// Bloco de "pixel de arte" (2 px) com a grade alinhada à origem da área.
constexpr int kU = 2;

void px(QPainter& p, int x, int y, const QColor& c, int w = 1, int h = 1)
{
    p.fillRect(x, y, w * kU, h * kU, c);
}

// Desenho em texto: cada caractere é uma cor da tabela (espaço ou '.' = vazio).
// `unit` = tamanho do pixel de arte na tela (2 ou 4 px).
void art(QPainter& p, int x, int y, std::initializer_list<const char*> rows,
         std::initializer_list<std::pair<char, QColor>> colors, int unit = kU)
{
    int row = 0;
    for (const char* r : rows) {
        for (int col = 0; r[col]; ++col) {
            for (const auto& [ch, color] : colors)
                if (r[col] == ch)
                    p.fillRect(x + col * unit, y + row * unit, unit, unit, color);
        }
        ++row;
    }
}

constexpr int kBig = 4; // tochas e velas: pixel de arte de 4 px

int snap(double v)
{
    return int(std::floor(v / kU)) * kU;
}

// ---------------------------------------------------------------------------------------------

void moss(QPainter& p, const Ctx& c, const QJsonObject&)
{
    double t;
    if (!c.draws(Still, &t))
        return;
    const QColor dark(0x22, 0x36, 0x1f), mid(0x2f, 0x4a, 0x2a), light(0x3d, 0x5e, 0x35);
    const int w = int(c.area.width()), h = int(c.area.height());
    for (int x = 0, i = 0; x < w; x += kU, ++i) {
        // Tufos: altura suave entre colunas vizinhas, maior perto dos cantos.
        const double edge = 1.0 - std::min(1.0, std::min(x, w - x) / (w * 0.18));
        const double base = 2 + 4 * edge + 3 * rnd(c.seed, quint32(i / 5)) + 2 * rnd(c.seed, quint32(i));
        const int cells = int(base);
        for (int k = 0; k < cells; ++k) {
            const QColor col = k == cells - 1 ? light : (k < 2 ? dark : mid);
            px(p, x, h - (k + 1) * kU, col);
        }
    }
    // Manchas subindo pelos cantos.
    for (int side = 0; side < 2; ++side) {
        for (int k = 0; k < 40; ++k) {
            const double r1 = rnd(c.seed + 7 + side, quint32(k)), r2 = rnd(c.seed + 11 + side, quint32(k));
            const int x = snap(side == 0 ? r1 * r1 * w * 0.12 : w - kU - r1 * r1 * w * 0.12);
            const int y = snap(h - kU - r2 * r2 * h * 0.35);
            px(p, x, y, r2 > 0.6 ? light : mid);
        }
    }
}

void cobweb(QPainter& p, const Ctx& c, const QJsonObject&)
{
    double t;
    if (!c.draws(Still, &t))
        return;
    QColor silk = c.theme ? c.theme->color(QStringLiteral("text")) : QColor(Qt::white);
    silk.setAlpha(60);
    const double len = std::min(c.area.width(), c.area.height()) * 0.2;
    p.setPen(QPen(silk, 1));
    for (int side = 0; side < 2; ++side) {
        const QPointF corner(side == 0 ? 0 : c.area.width(), 0);
        const double dir = side == 0 ? 1 : -1;
        QList<QPointF> threads;
        for (int k = 0; k < 6; ++k) {
            const double a = (k / 5.0) * kPi / 2;
            const QPointF end = corner + QPointF(dir * std::cos(a) * len, std::sin(a) * len);
            p.drawLine(corner, end);
            threads << QPointF(dir * std::cos(a), std::sin(a));
        }
        for (int ring = 1; ring <= 4; ++ring) {
            const double r = len * ring / 4.6;
            for (int k = 0; k + 1 < threads.size(); ++k) {
                const QPointF a = corner + threads[k] * r, b = corner + threads[k + 1] * r;
                const QPointF mid = (a + b) / 2 + QPointF(0, r * 0.06); // fio cede um pouco
                p.drawLine(a, mid);
                p.drawLine(mid, b);
            }
        }
    }
}

void chain(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    double t;
    if (!c.draws(Motion, &t))
        return;
    const QColor dark(0x3a, 0x32, 0x2c), metal(0x7a, 0x6d, 0x62), light(0xa8, 0x9a, 0x8c), outline(0x0b, 0x09, 0x08);
    const int x = snap(param(o, "x", 0.5) * c.area.width());
    const int length = int(param(o, "length", 120));
    const double phase = rnd(c.seed, 1) * 2 * kPi;
    const double angle = 2.5 * std::sin(2 * kPi * t / 3.2 + phase);
    p.save();
    p.translate(x, 0);
    p.rotate(angle);
    for (int y = -4, i = 0; y < length; y += 10, ++i) {
        if (i % 2 == 0) { // elo de frente: aro com furo no meio
            p.fillRect(-4, y, 8, 2, outline);
            p.fillRect(-4, y + 10, 8, 2, outline);
            p.fillRect(-6, y, 2, 12, outline);
            p.fillRect(4, y, 2, 12, outline);
            p.fillRect(-4, y + 2, 2, 8, metal);
            p.fillRect(2, y + 2, 2, 8, dark);
            p.fillRect(-2, y + 2, 4, 2, light);
            p.fillRect(-2, y + 8, 4, 2, dark);
        } else { // elo de lado
            p.fillRect(-2, y, 4, 12, outline);
            p.fillRect(-1, y + 1, 2, 10, metal);
        }
    }
    // Gancho na ponta.
    p.fillRect(-2, length, 4, 8, outline);
    p.fillRect(-1, length, 2, 6, metal);
    p.fillRect(-6, length + 6, 8, 4, outline);
    p.fillRect(-5, length + 7, 6, 2, light);
    p.restore();
}

void flame(QPainter& p, int x, int y, int frame, int unit)
{
    const QColor outer(0xff, 0x7a, 0x1a), inner(0xff, 0xb3, 0x47), core(0xff, 0xf0, 0xb0);
    if (frame == 0)
        art(p, x, y, {"..c...", "..cc..", ".cyc..", ".cyyc.", "cyyyyc", "cyllyc", "cylllc", ".clly.", "..cc.."},
            {{'c', outer}, {'y', inner}, {'l', core}}, unit);
    else
        art(p, x, y, {"...c..", "..cc..", "..cyc.", ".cyyc.", "cyyyyc", "cylyyc", "clllyc", ".ylly.", "..cc.."},
            {{'c', outer}, {'y', inner}, {'l', core}}, unit);
}

void light(QPainter& p, QPointF center, double radius, QColor color, int alpha)
{
    QRadialGradient g(center, radius);
    color.setAlpha(alpha);
    g.setColorAt(0, color);
    color.setAlpha(alpha / 3);
    g.setColorAt(0.45, color);
    color.setAlpha(0);
    g.setColorAt(1, color);
    p.fillRect(QRectF(center - QPointF(radius, radius), QSizeF(2 * radius, 2 * radius)), g);
}

void torch(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    const int x = int(param(o, "x", 0.5) * c.area.width() / kBig) * kBig;
    const int y = int(param(o, "y", 0.5) * c.area.height() / kBig) * kBig;
    double t;
    if (c.draws(Still, &t)) { // suporte de ferro
        const QColor outline(0x0b, 0x09, 0x08), iron(0x5a, 0x4e, 0x45), light2(0x8a, 0x7c, 0x70);
        art(p, x - 4 * kBig, y, {"oooooooo", "oillllio", ".oiiiio.", "..oiio..", "..oiio..", "..oiio..", "..oiio..",
                                 ".ooiioo.", ".oiiiio.", ".oooooo."},
            {{'o', outline}, {'i', iron}, {'l', light2}}, kBig);
    }
    if (c.draws(Glow, &t)) {
        const double pulse = 0.5 + 0.5 * std::sin(2 * kPi * t / 1.6 + rnd(c.seed, 2) * 6.0);
        light(p, QPointF(x, y - 4 * kBig), 120 + 24 * pulse, QColor(0xff, 0x8c, 0x28), int(70 + 35 * pulse));
        flame(p, x - 3 * kBig, y - 9 * kBig, int(std::floor(t / 0.2 + rnd(c.seed, 3) * 2)) % 2, kBig);
    }
}

void embers(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    double t;
    if (!c.draws(Particles, &t))
        return;
    const int count = std::clamp(int(param(o, "count", 14)), 0, 200);
    const double w = c.area.width(), h = c.area.height();
    for (int i = 0; i < count; ++i) {
        const double period = 4.5 * (0.8 + 0.4 * rnd(c.seed, quint32(i * 4)));
        const double progress = std::fmod(t + rnd(c.seed, quint32(i * 4 + 1)) * period, period) / period;
        const double x0 = rnd(c.seed, quint32(i * 4 + 2)) * w;
        const double x = x0 + 10 * std::sin(2 * kPi * (progress * 1.5 + rnd(c.seed, quint32(i * 4 + 3))));
        const double y = h - progress * h * 0.75;
        const double fade = std::clamp(1.0 - progress * progress, 0.0, 1.0);
        QColor col = progress < 0.4 ? QColor(0xff, 0xd2, 0x7a) : QColor(0xff, 0x8c, 0x28);
        col.setAlphaF(fade);
        QColor halo(0xff, 0x7a, 0x1a);
        halo.setAlphaF(0.25 * fade);
        const int size = i % 3 == 0 ? 2 : 1;
        px(p, snap(x) - kU, snap(y) - kU, halo, size + 2, size + 2);
        px(p, snap(x), snap(y), col, size, size);
    }
}

QRectF frameRect(const Ctx& c, const QJsonObject& o)
{
    const double m = param(o, "margin", 10);
    return c.sprite.adjusted(-m, -m, m, m);
}

void goldFrame(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    if (c.sprite.isEmpty())
        return;
    const QRect r = frameRect(c, o).toAlignedRect();
    const QColor gold = c.theme->color(QStringLiteral("accent2"));
    const QColor deep = c.theme->color(QStringLiteral("line"));
    const QColor edge = c.theme->color(QStringLiteral("edge"));
    const QColor gem = c.theme->color(QStringLiteral("accent"));
    double t;
    if (c.draws(Still, &t)) {
        // Faixa: borda escura, ouro, ouro escuro (de fora para dentro), 8 px.
        auto band = [&](int inset, int width, const QColor& col) {
            const QRect b = r.adjusted(-8 + inset, -8 + inset, 8 - inset, 8 - inset);
            p.fillRect(QRect(b.left(), b.top(), b.width(), width), col);
            p.fillRect(QRect(b.left(), b.bottom() - width + 1, b.width(), width), col);
            p.fillRect(QRect(b.left(), b.top(), width, b.height()), col);
            p.fillRect(QRect(b.right() - width + 1, b.top(), width, b.height()), col);
        };
        band(0, 2, edge);
        band(2, 4, gold);
        band(6, 2, deep);
        // Cantos: placas quadradas com uma gema.
        for (const QPoint& k : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) {
            const QRect plate(k.x() - 10, k.y() - 10, 20, 20);
            p.fillRect(plate, edge);
            p.fillRect(plate.adjusted(2, 2, -2, -2), gold);
            p.fillRect(plate.adjusted(4, 4, -4, -4), deep);
            p.fillRect(plate.adjusted(6, 6, -6, -6), gem);
            p.fillRect(QRect(plate.left() + 6, plate.top() + 6, 2, 2), QColor(0xff, 0xe8, 0xe8));
        }
    }
    if (c.draws(Glow, &t)) { // cintilar dos cantos
        int k = 0;
        for (const QPoint& corner : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) {
            const double s = std::pow(std::max(0.0, std::sin(2 * kPi * t / 2.4 + k * 1.7)), 6);
            ++k;
            if (s < 0.05)
                continue;
            QColor spark(0xff, 0xf6, 0xd0);
            spark.setAlphaF(s);
            const int len = 2 + int(6 * s);
            const int x = corner.x(), y = corner.y();
            p.fillRect(x - 1, y - 1 - len, 2, len, spark);
            p.fillRect(x - 1, y + 1, 2, len, spark);
            p.fillRect(x - 1 - len, y - 1, len, 2, spark);
            p.fillRect(x + 1, y - 1, len, 2, spark);
            p.fillRect(x - 1, y - 1, 2, 2, spark);
        }
    }
}

const char* const kRunes[][7] = {
    {"1....", "1.1..", "11.1.", "1.1..", "11...", "1....", "1...."},
    {"1.1.1", ".111.", "..1..", "..1..", "..1..", "..1..", "..1.."},
    {"..1..", ".1.1.", "1...1", ".1.1.", "..1..", ".1.1.", "1...1"},
    {"111..", "1..1.", "111..", "1.1..", "1..1.", "1...1", "1...1"},
    {"..1..", ".111.", "1.1.1", "..1..", "..1..", "..1..", "..1.."},
    {"1....", "11...", "1.1..", "1..1.", "1.1..", "11...", "1...."},
};

void runes(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    if (c.sprite.isEmpty())
        return;
    double t;
    if (!c.draws(Glow, &t))
        return;
    const QRectF fr = frameRect(c, o).adjusted(-8, -8, 8, 8);
    const int count = std::clamp(int(param(o, "count", 12)), 1, 64);
    const QColor base = c.theme->color(QStringLiteral("accent"));
    const double step = fr.width() / count;
    if (step < 14)
        return; // sem espaço para as runas
    for (int row = 0; row < 2; ++row) {
        const int y = snap(row == 0 ? fr.top() - 22 : fr.bottom() + 8);
        for (int i = 0; i < count; ++i) {
            const int x = snap(fr.left() + step * (i + 0.5) - 5);
            const double glow = 0.5 + 0.5 * std::sin(2 * kPi * t / 2.0 + i * 0.7 + row * 1.3);
            const auto& glyph = kRunes[(i * 7 + row * 3) % 6];
            QColor halo = base;
            halo.setAlphaF(0.12 + 0.18 * glow);
            QColor ink = base;
            ink.setAlphaF(0.45 + 0.55 * glow);
            for (int gy = 0; gy < 7; ++gy)
                for (int gx = 0; gx < 5; ++gx)
                    if (glyph[gy][gx] == '1') {
                        p.fillRect(x + gx * kU - 1, y + gy * kU - 1, kU + 2, kU + 2, halo);
                        px(p, x + gx * kU, y + gy * kU, ink);
                    }
        }
    }
}

void blood(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    const QColor bright = c.theme->colors.value(QStringLiteral("blood"), c.theme->color(QStringLiteral("accent")));
    const QColor dark(0x8e, 0x1f, 0x2a), deep(0x5a, 0x0c, 0x14);
    const int count = std::clamp(int(param(o, "count", 7)), 0, 64);
    const double w = c.area.width(), h = c.area.height();
    auto dripX = [&](int i) { return snap((i + 0.2 + 0.6 * rnd(c.seed, quint32(i * 3))) * w / std::max(1, count)); };
    auto dripLen = [&](int i) { return snap(24 + 80 * rnd(c.seed, quint32(i * 3 + 1))); };
    double t;
    if (c.draws(Still, &t)) {
        // Faixa ondulada no topo.
        for (int x = 0, i = 0; x < w; x += kU, ++i) {
            const int depth = 2 + int(2 * std::sin(i * 0.31) + 2 * rnd(c.seed + 5, quint32(i / 3)));
            for (int k = 0; k < depth; ++k)
                px(p, x, k * kU, k == depth - 1 ? bright : (k == 0 ? deep : dark));
        }
        for (int i = 0; i < count; ++i) {
            const int x = dripX(i), len = dripLen(i);
            for (int y = 0; y < len; y += kU) {
                const bool thin = y > len * 0.7;
                px(p, x - (thin ? 0 : kU), y, dark, thin ? 2 : 3);
                px(p, x - (thin ? 0 : kU), y, bright, thin ? 1 : 2);
            }
            art(p, x - kU, len, {".dd.", "dbbd", "dbbd", ".dd."}, {{'d', dark}, {'b', bright}});
        }
    }
    if (c.draws(Particles, &t)) { // gotas que caem
        for (int i = 0; i < count; ++i) {
            const double period = 3.0;
            const double progress = std::fmod(t + rnd(c.seed, quint32(i * 3 + 2)) * period, period) / period;
            if (progress > 0.7)
                continue; // pausa entre gotas
            const double f = progress / 0.7;
            const int x = dripX(i), y0 = dripLen(i) + 8;
            const int y = snap(y0 + f * f * (h - y0 - 8));
            art(p, x, y, {".b", "bb", "bb", "d."}, {{'b', bright}, {'d', dark}});
        }
    }
}

void ribbon(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    double t;
    if (!c.draws(Still, &t))
        return;
    const QColor body = c.theme->color(QStringLiteral("accent"));
    const QColor dark(0x8e, 0x1f, 0x2a), shine(0xff, 0x8a, 0x92);
    const int x = snap(param(o, "x", 0.9) * c.area.width());
    const int len = 110, wdt = 18;
    p.fillRect(x - 2, 0, wdt + 4, len, QColor(0, 0, 0, 90)); // sombra na parede
    p.fillRect(x, 0, wdt, len, body);
    p.fillRect(x, 0, 2, len, shine);
    p.fillRect(x + wdt - 4, 0, 4, len, dark);
    // Ponta em V.
    for (int k = 0; k < wdt / 2; k += kU) {
        p.fillRect(x + k, len + k, kU, wdt / 2 - k, body);
        p.fillRect(x + wdt - kU - k, len + k, kU, wdt / 2 - k, body);
    }
}

void candles(QPainter& p, const Ctx& c, const QJsonObject& o)
{
    const int count = std::clamp(int(param(o, "count", 3)), 1, 9);
    const int cx = int(param(o, "x", 0.5) * c.area.width() / kBig) * kBig;
    const int base = int(param(o, "y", 0.85) * c.area.height() / kBig) * kBig;
    const QColor wax(0xe8, 0xdc, 0xc0), waxDark(0xb8, 0xa8, 0x88), waxLight(0xff, 0xf6, 0xe0), outline(0x14, 0x0a, 0x08);
    double t;
    for (int i = 0; i < count; ++i) {
        const int x = cx + int(std::lround(i - (count - 1) / 2.0)) * 5 * kBig;
        const int cells = 6 + int(6 * rnd(c.seed, quint32(i))); // altura em pixels de arte
        const int top = base - cells * kBig;
        if (c.draws(Still, &t)) {
            const int h = cells * kBig;
            p.fillRect(x - 2 * kBig, top, 4 * kBig, h, outline);
            p.fillRect(x - 2 * kBig + 2, top + 2, 4 * kBig - 4, h - 2, wax);
            p.fillRect(x - 2 * kBig + 2, top + 2, kBig - 2, h - 2, waxLight);
            p.fillRect(x + kBig, top + 2, kBig - 2, h - 2, waxDark);
            const int drip = 1 + int(3 * rnd(c.seed, quint32(i + 9)));
            p.fillRect(x - kBig, top + 2, kBig, drip * kBig, waxLight); // cera escorrida na frente
            p.fillRect(x - kU / 2, top - kBig, kU, kBig, outline);        // pavio
        }
        if (c.draws(Glow, &t)) {
            const double speed = 0.15 + 0.1 * rnd(c.seed, quint32(i + 20));
            const int frame = int(std::floor(t / speed)) % 2;
            const double pulse = 0.5 + 0.5 * std::sin(2 * kPi * t / 1.3 + i);
            light(p, QPointF(x, top - 3 * kBig), 44 + 10 * pulse, QColor(0xff, 0xb3, 0x47), int(60 + 30 * pulse));
            const QColor o2(0xff, 0x7a, 0x1a), y2(0xff, 0xb3, 0x47), l2(0xff, 0xf0, 0xb0);
            if (frame == 0)
                art(p, x - kBig - kBig / 2, top - 6 * kBig, {".c.", "cyc", "cyc", "yly", ".y."},
                    {{'c', o2}, {'y', y2}, {'l', l2}}, kBig);
            else
                art(p, x - kBig - kBig / 2, top - 6 * kBig, {"c..", ".c.", "cyc", "yly", ".y."},
                    {{'c', o2}, {'y', y2}, {'l', l2}}, kBig);
        }
    }
}

struct EffectDef
{
    const char* type;
    unsigned kinds;
    void (*paint)(QPainter&, const Ctx&, const QJsonObject&);
    bool followsSprite;
};

const EffectDef kEffects[] = {
    {"moss", Still, moss, false},
    {"cobweb", Still, cobweb, false},
    {"chain", Motion, chain, false},
    {"torch", Glow, torch, false},
    {"embers", Particles, embers, false},
    {"goldFrame", Glow, goldFrame, true},
    {"runes", Glow, runes, true},
    {"blood", Particles, blood, false},
    {"ribbon", Still, ribbon, false},
    {"candles", Glow, candles, false},
};

const EffectDef* findEffect(const QString& type)
{
    for (const EffectDef& d : kEffects)
        if (type == QLatin1String(d.type))
            return &d;
    return nullptr;
}

} // namespace

bool isKnownEffect(const QString& type)
{
    return findEffect(type) != nullptr;
}

void Backdrop::setTheme(const Theme& theme)
{
    theme_ = theme;
    hasTheme_ = true;
    spriteDependent_ = false;
    for (const EffectSpec& e : theme_.effects) {
        const EffectDef* d = findEffect(e.type);
        if (!d)
            qWarning("Efeito desconhecido ignorado: %s", qPrintable(e.type));
        else if (d->followsSprite)
            spriteDependent_ = true;
    }
    ++serial_;
}

void Backdrop::clearTheme()
{
    theme_ = Theme();
    hasTheme_ = false;
    spriteDependent_ = false;
    ++serial_;
}

void Backdrop::setLevel(EffectsLevel level)
{
    if (level_ == level)
        return;
    level_ = level;
    ++serial_;
}

bool Backdrop::animates() const
{
    if (!hasTheme_)
        return false;
    const unsigned live = liveKinds(level_);
    for (const EffectSpec& e : theme_.effects)
        if (const EffectDef* d = findEffect(e.type); d && (d->kinds & live))
            return true;
    return false;
}

void Backdrop::paintEffects(QPainter& p, const QRectF& area, const QRectF& sprite, double t, bool staticPass) const
{
    Ctx c;
    c.area = QRectF(QPointF(0, 0), area.size());
    c.sprite = sprite.translated(-area.topLeft());
    c.t = t;
    c.level = level_;
    c.theme = &theme_;
    c.staticPass = staticPass;
    quint32 index = 0;
    for (const EffectSpec& e : theme_.effects) {
        ++index;
        const EffectDef* d = findEffect(e.type);
        if (!d)
            continue;
        c.seed = mix(index * 2654435761U ^ qHash(e.type));
        p.save();
        d->paint(p, c, e.params);
        p.restore();
    }
}

void Backdrop::rebuildCache(const QSize& size, const QRectF& sprite, qreal dpr) const
// `sprite` é o retângulo local do sprite (vazio se nenhum efeito o acompanha).
{
    cache_ = QImage(QSize(qCeil(size.width() * dpr), qCeil(size.height() * dpr)), QImage::Format_RGB32);
    cache_.setDevicePixelRatio(dpr);
    QPainter p(&cache_);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.setRenderHint(QPainter::Antialiasing, false);
    const QRect r(QPoint(0, 0), size);
    p.fillRect(r, theme_.color(QStringLiteral("bg")));
    if (!theme_.backdrop.isNull())
        p.drawTiledPixmap(r, QPixmap::fromImage(theme_.backdrop));
    paintEffects(p, QRectF(r), sprite, 0.0, true);
    cacheSerial_ = serial_;
    cacheSprite_ = sprite;
}

void Backdrop::paint(QPainter& p, const QRect& area, const QRectF& sprite, double t) const
{
    QRegion outside(area);
    if (!sprite.isEmpty())
        outside -= sprite.toAlignedRect();
    if (outside.isEmpty())
        return;
    p.save();
    p.setClipRegion(outside, p.hasClipping() ? Qt::IntersectClip : Qt::ReplaceClip);
    if (!hasTheme_) {
        p.fillRect(area, kPlain);
        p.restore();
        return;
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.setRenderHint(QPainter::Antialiasing, false);
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const QRectF localSprite = sprite.translated(-area.topLeft());
    const QRectF keySprite = spriteDependent_ ? localSprite : QRectF();
    if (cacheSerial_ != serial_ || cache_.deviceIndependentSize().toSize() != area.size()
        || !qFuzzyCompare(cache_.devicePixelRatio(), dpr) || cacheSprite_ != keySprite)
        rebuildCache(area.size(), keySprite, dpr);
    p.drawImage(area.topLeft(), cache_);
    if (liveKinds(level_) != 0) {
        p.translate(area.topLeft());
        paintEffects(p, QRectF(QPointF(0, 0), area.size()), localSprite, t, false);
    }
    p.restore();
}

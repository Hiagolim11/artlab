#include "GifEncoder.h"

#include <QHash>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace {

constexpr int kAlphaThreshold = 128;

void putU16(QByteArray& out, int v)
{
    out.append(char(v & 0xff));
    out.append(char((v >> 8) & 0xff));
}

struct ColorCount
{
    QRgb rgb; // 0x00RRGGBB
    int count;
};

int channel(QRgb c, int ch)
{
    return ch == 0 ? qRed(c) : ch == 1 ? qGreen(c) : qBlue(c);
}

// Reduz as cores a no máximo `maxColors` caixas (median cut, pesado pela contagem).
// Devolve a paleta e o índice de cada cor de entrada.
QList<QRgb> medianCut(std::vector<ColorCount> colors, int maxColors, QHash<QRgb, int>* indexOf)
{
    struct Box
    {
        std::vector<ColorCount> colors;
        int widest = 0;
        int range = 0;
    };
    auto measure = [](Box& b) {
        int lo[3] = {255, 255, 255}, hi[3] = {0, 0, 0};
        for (const ColorCount& c : b.colors)
            for (int ch = 0; ch < 3; ++ch) {
                lo[ch] = std::min(lo[ch], channel(c.rgb, ch));
                hi[ch] = std::max(hi[ch], channel(c.rgb, ch));
            }
        b.range = -1;
        for (int ch = 0; ch < 3; ++ch)
            if (hi[ch] - lo[ch] > b.range) {
                b.range = hi[ch] - lo[ch];
                b.widest = ch;
            }
    };
    std::vector<Box> boxes(1);
    boxes[0].colors = std::move(colors);
    measure(boxes[0]);
    while (int(boxes.size()) < maxColors) {
        int pick = -1;
        for (int i = 0; i < int(boxes.size()); ++i)
            if (boxes[size_t(i)].colors.size() > 1 && (pick < 0 || boxes[size_t(i)].range > boxes[size_t(pick)].range))
                pick = i;
        if (pick < 0)
            break;
        Box& box = boxes[size_t(pick)];
        const int ch = box.widest;
        std::sort(box.colors.begin(), box.colors.end(),
                  [ch](const ColorCount& a, const ColorCount& b) { return channel(a.rgb, ch) < channel(b.rgb, ch); });
        qint64 total = 0;
        for (const ColorCount& c : box.colors)
            total += c.count;
        qint64 acc = 0;
        size_t split = 1;
        for (size_t i = 0; i + 1 < box.colors.size(); ++i) {
            acc += box.colors[i].count;
            split = i + 1;
            if (acc * 2 >= total)
                break;
        }
        Box other;
        other.colors.assign(box.colors.begin() + qsizetype(split), box.colors.end());
        box.colors.erase(box.colors.begin() + qsizetype(split), box.colors.end());
        measure(box);
        measure(other);
        boxes.push_back(std::move(other));
    }
    QList<QRgb> palette;
    for (const Box& b : boxes) {
        qint64 sum[3] = {0, 0, 0}, n = 0;
        for (const ColorCount& c : b.colors) {
            for (int ch = 0; ch < 3; ++ch)
                sum[ch] += qint64(channel(c.rgb, ch)) * c.count;
            n += c.count;
            indexOf->insert(c.rgb, int(palette.size()));
        }
        palette.append(qRgb(int((sum[0] + n / 2) / n), int((sum[1] + n / 2) / n), int((sum[2] + n / 2) / n)));
    }
    return palette;
}

// Bits que gravam o LZW em sub-blocos de até 255 bytes.
class BitWriter
{
public:
    explicit BitWriter(QByteArray& out)
        : out_(out)
    {
    }
    void write(uint32_t code, int bits)
    {
        acc_ |= code << nbits_;
        nbits_ += bits;
        while (nbits_ >= 8) {
            pushByte(uint8_t(acc_ & 0xff));
            acc_ >>= 8;
            nbits_ -= 8;
        }
    }
    void finish()
    {
        if (nbits_ > 0)
            pushByte(uint8_t(acc_ & 0xff));
        flushBlock();
        out_.append(char(0)); // fim dos sub-blocos
    }

private:
    void pushByte(uint8_t b)
    {
        block_.append(char(b));
        if (block_.size() == 255)
            flushBlock();
    }
    void flushBlock()
    {
        if (block_.isEmpty())
            return;
        out_.append(char(block_.size()));
        out_.append(block_);
        block_.clear();
    }

    QByteArray& out_;
    QByteArray block_;
    uint32_t acc_ = 0;
    int nbits_ = 0;
};

void writeLzw(QByteArray& out, const std::vector<uint8_t>& indices, int minCodeSize)
{
    out.append(char(minCodeSize));
    BitWriter bits(out);
    const uint32_t clear = 1u << minCodeSize;
    int codeSize = minCodeSize + 1;
    uint32_t maxCode = clear + 1;
    std::unordered_map<uint32_t, uint32_t> dict;
    dict.reserve(4096);
    bits.write(clear, codeSize);
    int64_t cur = -1;
    for (uint8_t value : indices) {
        if (cur < 0) {
            cur = value;
            continue;
        }
        const uint32_t key = (uint32_t(cur) << 8) | value;
        const auto it = dict.find(key);
        if (it != dict.end()) {
            cur = it->second;
            continue;
        }
        bits.write(uint32_t(cur), codeSize);
        dict.emplace(key, ++maxCode);
        if (maxCode >= (1u << codeSize))
            ++codeSize;
        if (maxCode == 4095) {
            bits.write(clear, codeSize);
            dict.clear();
            codeSize = minCodeSize + 1;
            maxCode = clear + 1;
        }
        cur = value;
    }
    if (cur >= 0)
        bits.write(uint32_t(cur), codeSize);
    bits.write(clear, codeSize);
    bits.write(clear + 1, minCodeSize + 1);
    bits.finish();
}

void writeFrame(QByteArray& out, const GifFrame& frame)
{
    const QImage img = frame.image.convertToFormat(QImage::Format_ARGB32);
    const int w = img.width();
    const int h = img.height();

    QHash<QRgb, int> counts;
    for (int y = 0; y < h; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < w; ++x)
            if (qAlpha(line[x]) >= kAlphaThreshold)
                ++counts[line[x] & 0x00ffffff];
    }

    // Todo quadro reserva o índice transparente: assim o descarte 2 limpa para transparente em
    // qualquer leitor (alguns usam a transparência do quadro anterior para limpar).
    const int maxColors = 255;
    QHash<QRgb, int> indexOf;
    QList<QRgb> palette;
    if (counts.size() <= maxColors) {
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            indexOf.insert(it.key(), int(palette.size()));
            palette.append(it.key());
        }
    } else {
        std::vector<ColorCount> colors;
        colors.reserve(size_t(counts.size()));
        for (auto it = counts.cbegin(); it != counts.cend(); ++it)
            colors.push_back(ColorCount{it.key(), it.value()});
        palette = medianCut(std::move(colors), maxColors, &indexOf);
    }
    const int transIndex = int(palette.size());
    const int used = transIndex + 1;
    int tableBits = 1;
    while ((1 << tableBits) < used)
        ++tableBits;

    // Graphic Control Extension: descarte 2 (restaurar ao fundo) e índice transparente.
    out.append(char(0x21));
    out.append(char(0xf9));
    out.append(char(4));
    out.append(char((2 << 2) | 1));
    putU16(out, gifDelayCentiseconds(frame.durationMs));
    out.append(char(transIndex));
    out.append(char(0));

    // Image Descriptor com tabela local.
    out.append(char(0x2c));
    putU16(out, 0);
    putU16(out, 0);
    putU16(out, w);
    putU16(out, h);
    out.append(char(0x80 | (tableBits - 1)));
    for (int i = 0; i < (1 << tableBits); ++i) {
        const QRgb c = i < palette.size() ? palette.at(i) : 0;
        out.append(char(qRed(c)));
        out.append(char(qGreen(c)));
        out.append(char(qBlue(c)));
    }

    std::vector<uint8_t> indices;
    indices.reserve(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < w; ++x)
            indices.push_back(qAlpha(line[x]) < kAlphaThreshold ? uint8_t(transIndex)
                                                                : uint8_t(indexOf.value(line[x] & 0x00ffffff)));
    }
    writeLzw(out, indices, std::max(2, tableBits));
}

} // namespace

int gifDelayCentiseconds(int ms)
{
    return int(std::clamp<long>(std::lround(ms / 10.0), 1, 65535));
}

QByteArray encodeGif(const QList<GifFrame>& frames)
{
    if (frames.isEmpty())
        return {};
    const QSize size = frames.first().image.size();
    if (size.isEmpty() || size.width() > 65535 || size.height() > 65535)
        return {};
    for (const GifFrame& f : frames)
        if (f.image.size() != size)
            return {};

    QByteArray out("GIF89a");
    putU16(out, size.width());
    putU16(out, size.height());
    out.append(char(0)); // sem tabela global
    out.append(char(0)); // fundo
    out.append(char(0)); // proporção
    // Loop infinito.
    out.append(char(0x21));
    out.append(char(0xff));
    out.append(char(11));
    out.append("NETSCAPE2.0");
    out.append(char(3));
    out.append(char(1));
    putU16(out, 0);
    out.append(char(0));
    for (const GifFrame& f : frames)
        writeFrame(out, f);
    out.append(char(0x3b));
    return out;
}

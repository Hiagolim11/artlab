#pragma once

#include <QImage>
#include <QSize>
#include <QString>

#include <QList>

#include <memory>
#include <optional>
#include <vector>

#include "Blend.h"
#include "Palette.h"
#include "PaletteVariants.h"
#include "Skeleton.h"
#include "SpriteSlices.h"
#include "Tags.h"
#include "Tilemap.h"

struct LayerInfo
{
    QString name;
    bool visible = true;
    bool locked = false;
    int opacityPercent = 100;
    BlendMode blend = BlendMode::Normal;
    // Linha de grupo: não tem pixels; o grupo são as camadas logo abaixo dela com o mesmo groupId.
    bool group = false;
    // No grupo: número único > 0. Numa camada: o número do grupo em que está (0 = solta).
    int groupId = 0;
    // Não nula = camada de referência (ver Reference.h): a imagem vale para todos os quadros e as cels ficam vazias.
    QImage referenceImage;
    // Presente = camada de tilemap: a imagem é a grade desenhada com as peças do sprite, cada peça no quadro dela
    // (o Sprite liga as cels dos quadros que mostram o mesmo e as redesenha ao restaurar).
    std::optional<TilemapGrid> tilemap;

    bool isReference() const { return !referenceImage.isNull(); }
    bool isTilemap() const { return tilemap.has_value(); }
};

struct FrameInfo
{
    int durationMs = 100;
};

struct OnionSettings
{
    int before = 1;
    int after = 1;
    int opacityPercent = 30;
    bool enabled = true;

    bool operator==(const OnionSettings&) const = default;
};

// Documento de pixel art: camadas × quadros, cada par com uma cel (QImage ARGB32 ou nula).
// A camada 0 é a de baixo. Quadros de uma camada podem ter cels ligadas: a mesma imagem, e pintar em uma muda todas.
// Uma camada inteira: propriedades e as cels de todos os quadros (copiar é barato: QImage é compartilhado).
struct LayerData
{
    LayerInfo info;
    std::vector<QImage> cels;
    // Por quadro: 0 = cel própria; o mesmo número > 0 = cels ligadas (ficam com a imagem do primeiro quadro do grupo).
    // Vazio, ou de tamanho diferente de cels, = nenhuma ligação.
    std::vector<int> links = {};
};

// Camadas, quadros, tags, slices, variações de paleta, tileset e esqueleto inteiros, para desfazer operações de quadro.
struct SpriteStructure
{
    std::vector<LayerData> layers;
    std::vector<FrameInfo> frames;
    std::vector<FrameTag> tags;
    std::vector<SpriteSlice> slices;
    std::vector<PaletteVariant> paletteVariants;
    bool paletteLinked = false;
    Tileset tileset;
    std::optional<SpriteSkeleton> skeleton;
};

class Sprite
{
public:
    static constexpr int kMaxSize = 2048;
    // Limites de projeto: operações e a abertura de arquivos recusam passar deles.
    static constexpr int kMaxLayers = 256;
    static constexpr int kMaxFrames = 9999;
    static constexpr qint64 kMaxProjectPixels = qint64(1) << 28; // soma dos pixels das cels não nulas

    // nullptr se largura ou altura estiver fora de [1, kMaxSize].
    static std::unique_ptr<Sprite> create(int width, int height);

    // Cópia profunda: as cels da cópia são outras imagens, com as mesmas ligações.
    Sprite(const Sprite& other);
    Sprite& operator=(const Sprite& other);
    Sprite(Sprite&&) = default;
    Sprite& operator=(Sprite&&) = default;

    int width() const { return size_.width(); }
    int height() const { return size_.height(); }
    QSize size() const { return size_; }

    int layerCount() const { return int(layers_.size()); }
    int frameCount() const { return int(frames_.size()); }

    LayerInfo& layer(int i);
    const LayerInfo& layer(int i) const;
    FrameInfo& frame(int i);
    const FrameInfo& frame(int i) const;

    int addLayer(const QString& name);
    int addFrame(int durationMs = 100);

    // Retrato de todas as camadas, para desfazer operações de estrutura. restoreLayers exige
    // pelo menos uma camada e exatamente frameCount() cels em cada uma.
    std::vector<LayerData> layersSnapshot() const;
    void restoreLayers(std::vector<LayerData> layers);
    // Idem, com os quadros: ao menos uma camada e um quadro; cada camada com frames.size() cels.
    SpriteStructure structureSnapshot() const;
    void restoreStructure(SpriteStructure structure);
    // Idem, trocando também o tamanho (Tamanho da tela, Redimensionar): size em [1, kMaxSize] e cada
    // cel nula ou exatamente desse tamanho.
    void restoreSized(QSize size, SpriteStructure structure);

    // A cel existe e a camada pode ser editada: visível, destravada, não é referência nem linha de grupo, e o
    // grupo dela (se houver) está visível e destravado.
    bool isEditable(int layer, int frame) const;

    // Grupos de um nível (ver LayerInfo::group). restoreLayers e normalizeGroups garantem que as camadas de um
    // grupo ficam logo abaixo dele; uma camada com groupId fora disso vira solta.
    bool isGroup(int layer) const;
    // Índice da linha do grupo da camada, ou -1 (solta, linha de grupo ou índice inválido).
    int groupOf(int layer) const;
    // A camada mais baixa do grupo; a própria linha se o grupo está vazio.
    int groupBottom(int group) const;
    // Visível e, se estiver num grupo, o grupo também.
    bool layerShown(int layer) const;
    void normalizeGroups();

    // Numa cel ligada, ensureCel e setCel mudam a imagem de todos os quadros ligados.
    const QImage& cel(int layer, int frame) const;
    QImage& ensureCel(int layer, int frame);
    bool setCel(int layer, int frame, QImage image);
    // Os quadros da camada com a mesma cel que `frame` (ele incluído), em ordem; só ele se não houver ligação.
    QList<int> linkedFrames(int layer, int frame) const;
    // Os dois quadros têm a mesma cel (ligada); false com índice inválido.
    bool sameCel(int layer, int a, int b) const;

    Palette& palette() { return palette_; }
    const Palette& palette() const { return palette_; }
    // Tags de animação, ordenadas por from e sem sobreposição (FrameOps garante).
    std::vector<FrameTag>& tags() { return tags_; }
    const std::vector<FrameTag>& tags() const { return tags_; }
    // Slices (regiões para a engine), na ordem da lista; setSlices e as operações de tela as mantêm dentro do sprite.
    std::vector<SpriteSlice>& slices() { return slices_; }
    const std::vector<SpriteSlice>& slices() const { return slices_; }
    // Variações de paleta (trocas de cor para mostrar e exportar) e a "Paleta ligada ao desenho": editar uma cor
    // da paleta troca também os pixels dessa cor.
    std::vector<PaletteVariant>& paletteVariants() { return paletteVariants_; }
    const std::vector<PaletteVariant>& paletteVariants() const { return paletteVariants_; }
    bool paletteLinked() const { return paletteLinked_; }
    void setPaletteLinked(bool on) { paletteLinked_ = on; }

    // Peças do tilemap, as mesmas para todas as camadas de tilemap. Mudar uma peça direto aqui não redesenha as
    // camadas: chame refreshTilemap (as operações de TilemapOps e o Document fazem isso).
    Tileset& tileset() { return tileset_; }
    const Tileset& tileset() const { return tileset_; }
    // Redesenha as imagens da camada de tilemap a partir da grade. Sem peça animada é uma imagem só, ligada em
    // todos os quadros; com peças animadas, uma por fase (quadro mod tilesetCycle), ligada entre os quadros da fase.
    void refreshTilemap(int layer);

    // Esqueleto do personagem (Estúdio de Animação). Não muda pixel nenhum; setSkeleton (FrameOps) põe no desfazer.
    std::optional<SpriteSkeleton>& skeleton() { return skeleton_; }
    const std::optional<SpriteSkeleton>& skeleton() const { return skeleton_; }

    OnionSettings& onion() { return onion_; }
    const OnionSettings& onion() const { return onion_; }

private:
    explicit Sprite(QSize size);
    bool validCel(int layer, int frame) const;
    // Acerta as peças e os quadros delas (tamanho, formato, no máximo kMaxTileFrames) e, para cada camada de
    // tilemap, o tamanho e os índices da grade, desenhando uma cel por fase. Sem tamanho de peça, a camada vira comum.
    void normalizeTilemaps();
    // Quadro base preso nos quadros, juntas presas no sprite, partes pintadas de outro tamanho descartadas.
    void normalizeSkeleton();
    // Uma imagem nova por fase da animação das peças, dividida entre os quadros da fase.
    void layoutTilemapCels(int layer);

    QSize size_;
    std::vector<LayerInfo> layers_;
    std::vector<FrameInfo> frames_;
    // [camada][quadro]; quadros ligados apontam para a mesma imagem. Nunca nulo (a imagem é que pode ser nula).
    std::vector<std::vector<std::shared_ptr<QImage>>> cels_;
    Palette palette_;
    OnionSettings onion_;
    std::vector<FrameTag> tags_;
    std::vector<SpriteSlice> slices_;
    std::vector<PaletteVariant> paletteVariants_;
    bool paletteLinked_ = false;
    Tileset tileset_;
    std::optional<SpriteSkeleton> skeleton_;
};

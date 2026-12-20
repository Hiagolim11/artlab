#pragma once

#include <QImage>
#include <QList>
#include <QRect>
#include <QRgb>
#include <QSize>
#include <QString>

#include <optional>
#include <vector>

#include "Tags.h"

class Document;
class Sprite;

// Operações do Estúdio de Animação que não dependem de janela nem de rede.

// Uma animação gerada que ainda não entrou no projeto (fica só na memória até "Adicionar ao projeto").
struct StudioTake
{
    QString name;   // nome da ação ("andar", ou o texto da pessoa), vira o nome da tag
    QString source; // de onde veio (ex.: "PixelLab v3"), só para mostrar
    std::vector<QImage> frames; // cada um do tamanho do sprite
    int frameMs = 100;
    std::optional<double> charged; // gerações cobradas, quando se sabe
};

// O quadro como a pessoa vê, só as camadas visíveis (a imagem de referência não entra).
QImage studioBaseImage(const Sprite& s, int frame);
// Retângulo dos pixels com alfa > 0; nulo se a imagem está vazia.
QRect characterBounds(const QImage& img);
// Recorte para mandar à IA: o personagem com margem de max(4, 25% do maior lado) em cada lado, reduzida até caber
// em maxSide×maxSide. Pode passar da borda da imagem. Nulo se a imagem está vazia ou o personagem não cabe.
QRect aiCropRect(const QImage& base, int maxSide = 256);
// Pedaço r da imagem; o que fica fora dela é transparente.
QImage cropPadded(const QImage& img, const QRect& r);
// Devolve a imagem do resultado numa tela de tamanho canvas, centrada no recorte; o que sai da tela é cortado.
QImage placeResult(const QImage& result, const QRect& crop, QSize canvas);
// Alfa < 128 vira transparente; o resto vira a cor opaca mais perto da paleta (distância RGB com pesos 2, 4, 3).
// Paleta sem cores opacas: só o alfa vira 0 ou 255.
QImage snapToPalette(const QImage& img, const QList<QRgb>& palette);
// Nome de tag sem acento, minúsculo, com "_" no lugar dos espaços, até 32 caracteres; vazio = "animacao";
// se já existe, ganha "_2", "_3"…
QString studioTagName(const QString& action, const std::vector<FrameTag>& tags);
// Põe a tomada no fim do projeto num passo de desfazer "Adicionar animação 'nome'": quadros novos com
// take.frameMs, imagens na camada atual se for de pixels (não grupo, referência, tilemap nem travada), senão numa
// camada nova "Animação" no topo, e uma tag nos quadros novos. Devolve o primeiro quadro novo, ou −1 (nada muda)
// se a tomada está vazia, tem quadro de outro tamanho ou passa dos limites do sprite.
int addTakeToProject(Document& doc, const StudioTake& take, int currentLayer, QString* tagName);

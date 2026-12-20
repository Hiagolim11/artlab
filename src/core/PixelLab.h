#pragma once

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>

#include <optional>
#include <vector>

// Pedidos e respostas da API v2 do PixelLab (https://api.pixellab.ai/v2/), sem rede: o cliente em
// artlab_ui só envia o que sai daqui e entrega a resposta de volta. Mensagens em pt-BR para a pessoa.

enum class PixelLabModel { TextV3, PixMiniMax };

struct PixelLabLimits
{
    int minFrames, maxFrames, step, maxSide;
    qint64 pixelBudget; // largura × altura × quadros; 0 = sem limite
};
PixelLabLimits pixelLabLimits(PixelLabModel m);

// "" quando o pedido cabe nos limites do modelo; senão o motivo, pronto para mostrar.
QString checkAnimationRequest(PixelLabModel m, QSize size, int frames);

struct AnimationRequest
{
    PixelLabModel model = PixelLabModel::TextV3;
    QImage firstFrame;
    QString action; // já em inglês
    int frames = 8;
    bool enhance = false;
};
QString endpointPath(PixelLabModel m); // relativo ao endereço base
QByteArray requestBody(const AnimationRequest& r);

// Gerações que o pedido deve gastar, pela tabela publicada do PixMiniMax; nullopt quando não há tabela.
std::optional<double> estimatedGenerations(PixelLabModel m, QSize size, int frames);

struct PixelLabJob
{
    QString id;
    QString status; // "processing" | "completed" | "failed"
    std::vector<QImage> images;
    std::optional<double> charged; // gerações cobradas, quando a resposta diz
    QString detail;
};
// Lê a resposta do envio ({background_job_id, status}) ou da consulta da tarefa. No PixMiniMax descarta a
// imagem 0, que é o quadro enviado.
std::optional<PixelLabJob> parseJob(const QByteArray& json, PixelLabModel m, QString* error);

struct PixelLabBalance
{
    double remaining = 0, total = 0, usd = 0; // remaining = subscription.generations (o que resta)
    QString plan, status;
};
std::optional<PixelLabBalance> parseBalance(const QByteArray& json, QString* error);

QString pixelLabHttpError(int status, const QByteArray& body);

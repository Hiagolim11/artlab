#include "PixelLab.h"

#include <QBuffer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace {

QString pngBase64(const QImage& img)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.convertToFormat(QImage::Format_ARGB32).save(&buf, "PNG");
    return QString::fromLatin1(bytes.toBase64());
}

QImage decodeImage(const QJsonValue& v)
{
    QString b64;
    if (v.isString())
        b64 = v.toString();
    else
        b64 = v.toObject().value(QStringLiteral("base64")).toString();
    const int comma = b64.indexOf(QLatin1Char(','));
    if (b64.startsWith(QStringLiteral("data:")) && comma >= 0)
        b64 = b64.mid(comma + 1);
    QImage img;
    if (!img.loadFromData(QByteArray::fromBase64(b64.toLatin1())))
        return {};
    return img.convertToFormat(QImage::Format_ARGB32);
}

std::optional<QJsonObject> parseObject(const QByteArray& json, QString* error)
{
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("Resposta do PixelLab que não deu para ler.");
        return std::nullopt;
    }
    return doc.object();
}

// "detail" da FastAPI: texto ou lista de {msg}.
QString detailText(const QJsonValue& v)
{
    if (v.isString())
        return v.toString();
    if (v.isArray()) {
        QStringList parts;
        for (const QJsonValue& item : v.toArray()) {
            const QString msg = item.isObject() ? item.toObject().value(QStringLiteral("msg")).toString()
                                                : item.toString();
            if (!msg.isEmpty())
                parts << msg;
        }
        return parts.join(QStringLiteral("; "));
    }
    return {};
}

} // namespace

PixelLabLimits pixelLabLimits(PixelLabModel m)
{
    if (m == PixelLabModel::TextV3)
        return {4, 16, 2, 256, 524288};
    return {4, 40, 4, 256, 0};
}

QString checkAnimationRequest(PixelLabModel m, QSize size, int frames)
{
    const PixelLabLimits l = pixelLabLimits(m);
    if (frames < l.minFrames || frames > l.maxFrames || frames % l.step != 0)
        return m == PixelLabModel::TextV3 ? QStringLiteral("O modelo v3 pede de 4 a 16 quadros, em número par.")
                                          : QStringLiteral("O PixMiniMax pede de 4 a 40 quadros, em múltiplo de 4.");
    if (size.width() < 1 || size.height() < 1 || size.width() > l.maxSide || size.height() > l.maxSide)
        return QStringLiteral("O personagem tem que caber em 256×256 px.");
    if (l.pixelBudget > 0 && qint64(size.width()) * size.height() * frames > l.pixelBudget)
        return QStringLiteral("Quadros demais para esse tamanho no modelo v3: diminua os quadros.");
    return {};
}

QString endpointPath(PixelLabModel m)
{
    return m == PixelLabModel::TextV3 ? QStringLiteral("animate-with-text-v3") : QStringLiteral("animate-pixminimax");
}

QByteArray requestBody(const AnimationRequest& r)
{
    QJsonObject o;
    o.insert(QStringLiteral("first_frame"),
             QJsonObject{{QStringLiteral("type"), QStringLiteral("base64")},
                         {QStringLiteral("base64"), pngBase64(r.firstFrame)},
                         {QStringLiteral("format"), QStringLiteral("png")}});
    o.insert(r.model == PixelLabModel::TextV3 ? QStringLiteral("action") : QStringLiteral("description"), r.action);
    o.insert(QStringLiteral("frame_count"), r.frames);
    o.insert(QStringLiteral("no_background"), true);
    o.insert(QStringLiteral("enhance_prompt"), r.enhance);
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

std::optional<double> estimatedGenerations(PixelLabModel m, QSize size, int frames)
{
    if (m != PixelLabModel::PixMiniMax || size.width() > 128 || size.height() > 128)
        return std::nullopt;
    if (frames <= 8)
        return 1.0;
    if (frames <= 16)
        return 2.0;
    return 2.0 + std::ceil((frames - 16) / 6.0);
}

std::optional<PixelLabJob> parseJob(const QByteArray& json, PixelLabModel m, QString* error)
{
    const auto obj = parseObject(json, error);
    if (!obj)
        return std::nullopt;
    PixelLabJob job;
    job.id = obj->value(QStringLiteral("background_job_id")).toString();
    if (job.id.isEmpty())
        job.id = obj->value(QStringLiteral("id")).toString();
    job.status = obj->value(QStringLiteral("status")).toString();
    if (job.id.isEmpty() || job.status.isEmpty()) {
        if (error)
            *error = QStringLiteral("Resposta do PixelLab sem a tarefa.");
        return std::nullopt;
    }
    const QJsonObject last = obj->value(QStringLiteral("last_response")).toObject();
    job.detail = detailText(last.value(QStringLiteral("detail")));
    if (job.detail.isEmpty())
        job.detail = detailText(obj->value(QStringLiteral("detail")));
    const QJsonArray images = last.value(QStringLiteral("images")).toArray();
    for (int i = 0; i < images.size(); ++i) {
        if (m == PixelLabModel::PixMiniMax && i == 0)
            continue;
        const QImage img = decodeImage(images.at(i));
        if (img.isNull()) {
            if (error)
                *error = QStringLiteral("O PixelLab mandou uma imagem que não deu para abrir.");
            return std::nullopt;
        }
        job.images.push_back(img);
    }
    const QJsonValue gens = obj->value(QStringLiteral("usage")).toObject().value(QStringLiteral("generations"));
    if (gens.isDouble())
        job.charged = gens.toDouble();
    return job;
}

std::optional<PixelLabBalance> parseBalance(const QByteArray& json, QString* error)
{
    const auto obj = parseObject(json, error);
    if (!obj)
        return std::nullopt;
    PixelLabBalance b;
    const QJsonObject sub = obj->value(QStringLiteral("subscription")).toObject();
    b.remaining = sub.value(QStringLiteral("generations")).toDouble();
    b.total = sub.value(QStringLiteral("total")).toDouble();
    b.plan = sub.value(QStringLiteral("plan")).toString();
    b.status = sub.value(QStringLiteral("status")).toString();
    b.usd = obj->value(QStringLiteral("credits")).toObject().value(QStringLiteral("usd")).toDouble();
    return b;
}

QString pixelLabHttpError(int status, const QByteArray& body)
{
    switch (status) {
    case 401:
        return QStringLiteral("A chave do PixelLab não foi aceita. Confira em Preferências › IA.");
    case 402:
        return QStringLiteral("Seu plano do PixelLab está sem gerações.");
    case 429:
        return QStringLiteral("O PixelLab já está fazendo outra tarefa sua. Espere ela terminar.");
    case 422: {
        const QJsonObject o = QJsonDocument::fromJson(body).object();
        QString detail = detailText(o.value(QStringLiteral("detail")));
        if (detail.isEmpty())
            detail = QStringLiteral("dados inválidos");
        return QStringLiteral("O PixelLab recusou o pedido: ") + detail;
    }
    default:
        return QStringLiteral("O PixelLab respondeu com erro (código %1).").arg(status);
    }
}

QByteArray estimateSkeletonBody(const QImage& image)
{
    const QJsonObject o{{QStringLiteral("image"),
                         QJsonObject{{QStringLiteral("type"), QStringLiteral("base64")},
                                     {QStringLiteral("base64"), pngBase64(image)},
                                     {QStringLiteral("format"), QStringLiteral("png")}}}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

std::optional<SkeletonEstimate> parseSkeletonEstimate(const QByteArray& json, QSize imageSize, QString* error)
{
    SkeletonEstimate estimate;
    bool any = false;
    const auto obj = parseObject(json, nullptr);
    if (obj && imageSize.width() > 0 && imageSize.height() > 0) {
        for (const QJsonValue& value : obj->value(QStringLiteral("keypoints")).toArray()) {
            const QJsonObject k = value.toObject();
            const std::optional<SkeletonJoint> joint = skeletonJointFromLabel(k.value(QStringLiteral("label")).toString());
            const QJsonValue x = k.value(QStringLiteral("x"));
            const QJsonValue y = k.value(QStringLiteral("y"));
            if (!joint || !x.isDouble() || !y.isDouble())
                continue;
            const auto toPixel = [](double f, int size) {
                const double p = std::floor(f * size);
                return int(std::clamp(p, 0.0, double(size - 1)));
            };
            estimate.joints[size_t(*joint)] = QPoint(toPixel(x.toDouble(), imageSize.width()),
                                                     toPixel(y.toDouble(), imageSize.height()));
            any = true;
        }
        const QJsonValue gens = obj->value(QStringLiteral("usage")).toObject().value(QStringLiteral("generations"));
        if (gens.isDouble())
            estimate.charged = gens.toDouble();
    }
    if (!any) {
        if (error)
            *error = QStringLiteral("O PixelLab não achou o esqueleto nesse quadro.");
        return std::nullopt;
    }
    return estimate;
}

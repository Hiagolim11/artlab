#pragma once

#include "PixelLab.h"
#include "StudioOps.h"

#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <functional>
#include <optional>
#include <vector>

class ApiKeyStore;
class Document;
class PixelLabClient;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QToolButton;
class SkeletonEditor;
class StudioPreview;
class TakesList;

// O modo Animar da janela: a partir de um quadro do documento, gera animações (pela IA do PixelLab com texto),
// mostra cada uma como tomada na Prévia e põe a escolhida no projeto. As tomadas ficam só na memória; nada muda no
// documento até "Adicionar ao projeto". O painel Esqueleto marca as juntas do personagem no quadro base; o esqueleto
// é do documento (desfazer e .pxa).
class AnimationStudio : public QWidget
{
    Q_OBJECT
public:
    AnimationStudio(ApiKeyStore* keys, PixelLabClient* client, QWidget* parent = nullptr);
    ~AnimationStudio() override;

    // Limpa as tomadas e cancela a geração em andamento (o resultado dela não entra no documento novo).
    void setDocument(Document* doc);
    void setCurrentLayer(int layer);
    // Tomadas não adicionadas ou geração rodando.
    bool hasPendingWork() const;
    const std::vector<StudioTake>& takes() const { return takes_; }

    // Confirmação do custo antes de cada pedido (padrão: caixa Gerar/Cancelar com "Não perguntar de novo nesta
    // sessão"). false = nada é enviado.
    std::function<bool(const QString& text)> confirmCost;
    std::function<void(const QString& message)> showError;

signals:
    void keyRequested();
    void framesAdded(int firstNewFrame);

protected:
    void showEvent(QShowEvent* ev) override;

private:
    struct AiJob
    {
        AnimationRequest request;
        QRect crop;
        QString name;
        bool snap = true;
        int frameMs = 100;
        quint64 docSerial = 0;
    };
    struct DetectJob
    {
        QRect crop;
        int baseFrame = 0;
        quint64 docSerial = 0;
        SpriteSkeleton fallback; // juntas que a IA não mandar: as do esqueleto atual ou as do molde
    };
    struct Chip
    {
        QString id, label, english;
        QToolButton* button = nullptr;
    };

    void buildUi();
    void onKeyChanged();
    void refreshBase();
    void scheduleBaseRefresh();
    void onPromptChanged(const QString& text);
    void onModelChanged();
    void onChipToggled(QToolButton* button, bool checked);
    void updateAiState();
    QString aiBlockReason() const;
    QString currentAction() const;
    QString currentTakeName() const;
    PixelLabModel currentModel() const;
    void generateAi();
    void startJob(AiJob job);
    void onAnimationReady(const PixelLabJob& job);
    void onAnimationFailed(const QString& message);
    void onCancelled();
    void setRunning(bool running);
    void refreshTakes(int select);
    void showSelectedTake();
    int selectedTake() const;
    void addSelected();
    void deleteSelected();
    void regenerateSelected();

    // Esqueleto.
    void syncSkeleton();
    void updateSkeletonUi();
    QString detectBlockReason() const;
    void editSkeleton(const std::function<void(SpriteSkeleton&)>& change);
    SpriteSkeleton templateSkeleton() const;
    void applyDefaultSkeleton();
    void detectSkeleton();
    void onSkeletonReady(const SkeletonEstimate& estimate);
    void onSkeletonFailed(const QString& message);

    ApiKeyStore* keys_;
    PixelLabClient* client_;
    QPointer<Document> doc_;
    int currentLayer_ = 0;
    quint64 docSerial_ = 0;
    bool skipConfirm_ = false;
    std::optional<PixelLabBalance> balance_;

    QImage base_;
    QRect crop_;
    int baseIndex_ = -1; // quadro de base_
    bool baseDirty_ = true;
    std::optional<DetectJob> detectJob_;
    QString hoverName_;

    std::vector<StudioTake> takes_;
    std::vector<std::optional<AiJob>> takeJobs_; // pedido de cada tomada da IA, para "Gerar de novo"
    std::optional<AiJob> pending_;
    QTimer elapsedTimer_;

    QLabel* balanceLabel_ = nullptr;
    QSpinBox* baseFrame_ = nullptr;
    QComboBox* view_ = nullptr;
    QComboBox* facing_ = nullptr;
    SkeletonEditor* editor_ = nullptr;
    QPushButton* defaultSkeleton_ = nullptr;
    QPushButton* detect_ = nullptr;
    QButtonGroup* tools_ = nullptr;
    QToolButton* moveTool_ = nullptr;
    QToolButton* paintTool_ = nullptr;
    QToolButton* eraseTool_ = nullptr;
    QComboBox* part_ = nullptr;
    QSpinBox* brush_ = nullptr;
    QCheckBox* showParts_ = nullptr;
    QComboBox* itemHand_ = nullptr;
    QCheckBox* itemFront_ = nullptr;
    QLabel* hint_ = nullptr;
    StudioPreview* preview_ = nullptr;
    std::vector<Chip> chips_;
    QLineEdit* prompt_ = nullptr;
    QLineEdit* english_ = nullptr;
    QLabel* unknown_ = nullptr;
    QSpinBox* frames_ = nullptr;
    QComboBox* model_ = nullptr;
    QSpinBox* ms_ = nullptr;
    QCheckBox* enhance_ = nullptr;
    QCheckBox* snap_ = nullptr;
    QPushButton* generateAi_ = nullptr;
    QLabel* aiReason_ = nullptr;
    QWidget* progressBox_ = nullptr;
    QLabel* progress_ = nullptr;
    TakesList* takesList_ = nullptr;
    QPushButton* add_ = nullptr;
    QPushButton* regenerate_ = nullptr;
    QPushButton* delete_ = nullptr;
};

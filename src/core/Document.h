#pragma once

#include <QObject>
#include <QRect>
#include <QUndoStack>

#include <memory>

class Sprite;

// Um sprite aberto: o modelo, a pilha de desfazer e o caminho do arquivo.
class Document : public QObject
{
    Q_OBJECT
public:
    explicit Document(std::unique_ptr<Sprite> sprite, QObject* parent = nullptr);
    ~Document() override;

    Sprite& sprite() { return *sprite_; }
    const Sprite& sprite() const { return *sprite_; }
    QUndoStack& undoStack() { return undoStack_; }

    QString filePath() const { return filePath_; }
    void setFilePath(const QString& path);
    QString displayName() const;

    bool isModified() const { return !undoStack_.isClean(); }
    void markSaved() { undoStack_.setClean(); }

    void notifyPixelsChanged(int layer, int frame, const QRect& rect);
    // Camadas adicionadas, removidas, reordenadas ou com propriedades alteradas.
    void notifyLayersChanged() { emit layersChanged(); }
    // Uma operação de camada vai começar: quem tem edição em andamento (traço, forma, conteúdo
    // solto) a confirma agora, antes do retrato que vai para o desfazer.
    void notifyLayersAboutToChange() { emit layersAboutToChange(); }
    void notifyPaletteChanged() { emit paletteChanged(); }

    // Seleção retangular: vazia = nenhuma; sempre dentro do sprite. Mudar a seleção sozinha não
    // entra no desfazer (operações que mudam pixels e seleção juntos usam SelectionCommand).
    QRect selection() const { return selection_; }
    void setSelection(const QRect& rect);

signals:
    void pixelsChanged(int layer, int frame, const QRect& rect);
    void modifiedChanged(bool modified);
    void filePathChanged(const QString& path);
    void selectionChanged(const QRect& rect);
    void layersChanged();
    void layersAboutToChange();
    void paletteChanged();

private:
    std::unique_ptr<Sprite> sprite_;
    QUndoStack undoStack_;
    QString filePath_;
    QRect selection_;
};

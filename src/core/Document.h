#pragma once

#include <QObject>
#include <QRect>
#include <QRegion>
#include <QUndoStack>

#include <memory>

class Sprite;
struct OnionSettings;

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
    // Fica "modificado" até salvar (ex.: projeto restaurado da recuperação).
    void markUnsaved() { undoStack_.resetClean(); }

    // Numa camada de tilemap, antes de avisar, leva os pixels mudados para as peças, no quadro de cada peça que o
    // quadro `frame` mostra (o pixel que difere da peça vence), e redesenha as outras células com esses quadros de
    // peça, em todas as camadas de tilemap; pixels em célula vazia são apagados e tilePixelsDiscarded é emitido.
    void notifyPixelsChanged(int layer, int frame, const QRect& rect);
    // Camadas adicionadas, removidas, reordenadas ou com propriedades alteradas.
    void notifyLayersChanged() { emit layersChanged(); }
    // Uma operação de camada ou de quadro vai começar: quem tem edição em andamento (traço,
    // forma, conteúdo solto) a confirma agora, antes do retrato que vai para o desfazer.
    void notifyStructureAboutToChange() { emit structureAboutToChange(); }
    // Quadros adicionados, removidos, reordenados ou com duração alterada.
    void notifyFramesChanged() { emit framesChanged(); }
    // O tamanho do sprite mudou (Tamanho da tela, Redimensionar sprite, ou o desfazer deles).
    void notifySizeChanged() { emit sizeChanged(); }

    // Onion skin: configuração da tela salva no projeto; não entra no desfazer.
    // Limita antes/depois a 0–10 e a opacidade a 0–100; igual à atual não faz nada.
    void setOnion(const OnionSettings& onion);
    void notifyPaletteChanged() { emit paletteChanged(); }

    // Seleção de qualquer formato (pixels): vazia = nenhuma; sempre recortada ao sprite. Mudar a seleção
    // sozinha não entra no desfazer (operações que mudam pixels e seleção juntos usam SelectionCommand).
    QRegion selection() const { return selection_; }
    void setSelection(const QRegion& region);
    void setSelection(const QRect& rect) { setSelection(QRegion(rect.normalized())); }

signals:
    void pixelsChanged(int layer, int frame, const QRect& rect);
    void modifiedChanged(bool modified);
    void filePathChanged(const QString& path);
    void selectionChanged(const QRegion& region);
    void layersChanged();
    void structureAboutToChange();
    void framesChanged();
    void sizeChanged();
    void onionChanged();
    void paletteChanged();
    void tilePixelsDiscarded();

private:
    void emitPixelsChanged(int layer, int frame, const QRect& rect); // sem sincronizar peças
    void syncTilemap(int layer, int frame, const QRect& rect);

    std::unique_ptr<Sprite> sprite_;
    QUndoStack undoStack_;
    QString filePath_;
    QRegion selection_;
};

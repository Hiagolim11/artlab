#pragma once

#include <QDialog>
#include <QRgb>
#include <QSize>
#include <QString>

class QComboBox;
class QLineEdit;
class QPushButton;
class QSpinBox;

// Tilemap › Nova camada de tilemap: o tamanho da peça (tileSizeChoices; padrão 16×16).
class NewTilemapLayerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewTilemapLayerDialog(QWidget* parent = nullptr);

    QSize tileSize() const;
    // O sprite já tem peças: mostra o tamanho delas (mesmo fora da lista) e não deixa trocar.
    void lockTileSize(QSize size);

private:
    QComboBox* combo_ = nullptr;
};

// Tilemap › Novo terreno: nome (padrão "Terreno N") e cor da guia.
class NewTerrainDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewTerrainDialog(int number, QWidget* parent = nullptr);

    QString name() const; // sem espaços nas pontas
    QRgb color() const { return color_; }

private:
    void pickColor();

    QLineEdit* name_ = nullptr;
    QPushButton* colorButton_ = nullptr;
    QRgb color_ = qRgb(86, 156, 64);
};

// Painel Tileset › Animar… / Animar terreno…: quantos quadros (2–kMaxTileFrames). Abre na contagem atual, ou em 4
// se a peça está parada.
class TileAnimationDialog : public QDialog
{
    Q_OBJECT
public:
    TileAnimationDialog(int current, const QString& title, QWidget* parent = nullptr);

    int frameCount() const;

private:
    QSpinBox* spin_ = nullptr;
};

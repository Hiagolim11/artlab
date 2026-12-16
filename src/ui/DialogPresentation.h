#pragma once

#include <QSize>

class QDialog;
class QWidget;

// Como um diálogo aparece: janela comum, ou ocupando a tela (modo toque em tela pequena).
enum class DialogStyle { Window, FullScreen };

// FullScreen se touch e a área disponível tem largura < 900 ou altura < 600.
DialogStyle dialogStyleFor(QSize available, bool touch);

// Onde o diálogo monta o conteúdo. No modo toque cria uma QScrollArea ("dialog-body") no layout do
// diálogo (criando um QVBoxLayout se ainda não houver) e devolve o widget de dentro; sem toque devolve o
// próprio diálogo. Uso: `auto* layout = new QVBoxLayout(touchDialogBody(this));` e os botões com
// addDialogButtons, fora da área rolável.
QWidget* touchDialogBody(QDialog* dialog);
void addDialogButtons(QDialog* dialog, QWidget* buttons);

// exec() com a apresentação da tela atual (FullScreen → maximizado) e Voltar (Qt::Key_Back) = reject().
// No modo toque, botões e campos ganham altura de dedo. Uma QMessageBox nunca é maximizada.
int execDialog(QDialog& dialog);

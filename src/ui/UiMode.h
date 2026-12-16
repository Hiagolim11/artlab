#pragma once

// Modo da interface: a janela clássica (docks, menus, atalhos) ou a de toque (TouchShell).
// Preferência em QSettings "interface/modo" (automatica | classica | toque); Automática = toque só no
// Android. Vale ao abrir o programa de novo: a janela é montada uma vez, na criação.
enum class InterfaceMode { Automatic, Classic, Touch };

InterfaceMode loadInterfaceMode();
void saveInterfaceMode(InterfaceMode mode);

// "Desenhar só com a caneta" (QSettings "interface/so_caneta"): o dedo só move e amplia o canvas.
bool loadPenOnly();
void savePenOnly(bool on);

bool isAndroid();
bool resolveTouch(InterfaceMode mode, bool android);

// Estado do processo: a janela atual está no modo toque (diálogos e seletor de cor se adaptam).
bool touchUi();
void setTouchUi(bool on);

class QString;
class QWidget;

// Alvos de toque: botões, caixas de número, listas suspensas, campos de texto e controles deslizantes
// dentro de root ficam com altura mínima de 48 px (kTouchTarget).
void enlargeForTouch(QWidget* root);

// Regras que o tema acrescenta à folha de estilo no modo toque: botões e itens de menu da altura de um
// dedo. (O min-height do tema venceria o setMinimumHeight de enlargeForTouch a cada polimento.)
QString touchStyleSheet();

// Como a MainWindow é montada. Padrão: janela clássica do desktop.
struct MainWindowOptions
{
    bool touch = false;   // TouchShell em vez de docks, menus e barra de ferramentas
    bool android = false; // efeitos começam em Reduzidos; compartilhar e exportação em .zip

    static MainWindowOptions fromSettings(); // {resolveTouch(loadInterfaceMode(), isAndroid()), isAndroid()}
};

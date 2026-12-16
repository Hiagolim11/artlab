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

// Como a MainWindow é montada. Padrão: janela clássica do desktop.
struct MainWindowOptions
{
    bool touch = false;   // TouchShell em vez de docks, menus e barra de ferramentas
    bool android = false; // efeitos começam em Reduzidos; compartilhar e exportação em .zip

    static MainWindowOptions fromSettings(); // {resolveTouch(loadInterfaceMode(), isAndroid()), isAndroid()}
};

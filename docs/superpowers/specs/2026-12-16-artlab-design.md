# ArtLab — Editor de Pixel Art e Animação — Design

Data: 2026-12-16
Status: aprovado pelo dono em 2026-12-16

## 1. Intenção e motivo

Um programa de desktop para **desenhar e animar pixel art**, no mesmo tipo de
ferramenta que o Aseprite. O dono usa para criar sprites e animações dos
próprios jogos (por exemplo, o Ember Siege, um jogo HTML5 para Android).

- **Quem usa:** o próprio dono. Não é um produto comercial e não tem contas de
  usuário.
- **Onde roda:** Windows e Linux primeiro. Mac numa versão futura, a partir do
  mesmo código.
- **O que ele pediu:** uma base "robusta". Isso significa programa nativo de
  verdade, rápido, estável e no nível de editores profissionais.

O sucesso é o dono conseguir, só com este programa, desenhar um personagem,
animar (andar, atacar etc.) e exportar uma spritesheet pronta para o jogo, sem
perder trabalho e sem o programa travar.

## 2. Objetivos, não-objetivos e anti-objetivos

**Objetivos (v1)**
- Desenho pixel a pixel com as ferramentas essenciais.
- Camadas e quadros (timeline), com onion skin e prévia da animação.
- Desfazer/refazer ilimitado.
- Formato de projeto próprio, que reabre exatamente como foi salvo.
- Exportar spritesheet PNG + JSON, GIF animado e PNGs soltos.
- Instaladores e pacotes gerados automaticamente para Windows e Linux.

**Não-objetivos (ficam para depois)**
- Geração por IA, tilemaps, modo de cor indexado, modos de mesclagem de
  camada, tags de animação, scripts/plugins, versão mobile/touch, importar
  `.aseprite`, pressão da caneta controlando o tamanho do pincel.
- Build e distribuição para Mac. O código deve ser portável, mas a v1 não
  publica pacote para Mac.

**Anti-objetivos (seria fracasso mesmo "funcionando")**
- **Perder trabalho do usuário.** Travar e perder o desenho é o pior resultado
  possível.
- **Pixels borrados.** Toda ampliação, na tela e na exportação, usa sempre
  vizinho mais próximo, nunca interpolação.
- **Lentidão ao desenhar.** O traço precisa acompanhar o mouse ou a caneta sem
  atraso perceptível.
- **Copiar a identidade do Aseprite.** Os recursos são parecidos, mas nome,
  ícones e visual são próprios.

## 3. Restrições

- **Linguagem e framework:** C++20 com Qt 6 (Widgets), versão mínima Qt 6.5
  LTS. Escolhido pelo dono.
- **Build:** CMake.
- **Licença do Qt:** LGPL com linkagem dinâmica. É suficiente para uso pessoal
  e não fecha portas.
- **Plataformas v1:** Windows 10+ (x64) e Linux x64.

## 4. Abordagens consideradas

| Abordagem | Prós | Contras |
|---|---|---|
| Web (TypeScript) + Tauri | Leve, familiar (HTML5) | O dono pediu algo mais robusto |
| Web + Electron | Tudo em JS | Pesado (100+ MB) |
| Python + PySide6 | Usa Python, que o dono já usa | Empacotamento frágil, canvas menos fluido |
| Rust + egui/wgpu | Segurança de memória, renderização por GPU | UI menos madura: docks, mesa digitalizadora e diálogos exigem mais trabalho |
| C++ + SDL3 + Dear ImGui | Muito rápido | Aparência de ferramenta de debug, sem menus e diálogos nativos |
| **C++ + Qt 6** ✅ | Maduro (base do Krita); docks, undo, eventos de mesa digitalizadora, HiDPI e diálogos nativos prontos | C++ é mais difícil para o dono manter sozinho; build mais lento |

**Escolhida: C++ com Qt 6.** O dono pediu algo mais robusto que as opções web e
escolheu esta entre as nativas.

## 5. O que o dono vai ver e fazer

```
┌──────┬──────────────────────────┬─────────┐
│Lápis │                          │ Paleta  │
│Borr. │      Canvas com zoom     │ ■■■■■■  │
│Balde │      e grade de pixel    │ Camadas │
│Linha │                          │ ☑ Corpo │
│Seleç.│                          │ ☑ Arma  │
│Conta-│                          │ Prévia  │
│gotas │                          │  ▶ 🧍   │
├──────┴──────────────────────────┴─────────┤
│ Quadros: [1][2][3][4][+]  ▶ fps  onion ☑  │
└───────────────────────────────────────────┘
```

Janela principal com o canvas no centro. Os painéis (ferramentas, paleta,
camadas, prévia e timeline) são docks que podem ser movidos, soltos e
fechados, e o layout fica salvo entre sessões. Dois temas dark fantasy (ver 5.10).

### 5.1 Novo sprite
Diálogo com largura e altura (atalhos 16, 32, 48, 64, 128, 256; máximo 2048×2048)
e fundo transparente ou com cor.

### 5.2 Canvas
- Zoom inteiro de 1× a 64× (roda do mouse, centrado no cursor), sempre por
  vizinho mais próximo. "Ajustar à janela" e 100% por atalho.
- Pan com barra de espaço + arrastar ou com o botão do meio.
- Fundo xadrez para transparência. Grade de pixel visível a partir de 8× (pode
  desligar). Grade customizável (ex.: 16×16) opcional.
- Cursor mostra o contorno do pincel em pixels.
- Mesa digitalizadora funciona como entrada (QTabletEvent). Pressão fica fora
  da v1.

### 5.3 Ferramentas (com atalhos)
| Ferramenta | Atalho | Detalhes |
|---|---|---|
| Lápis | B | Tamanho 1–32, ponta quadrada ou redonda; modo **pixel-perfect** (remove cantos em "L") |
| Borracha | E | Mesmos tamanhos; apaga para transparente |
| Balde | G | Contíguo ou global; tolerância 0–100 |
| Linha | L | Bresenham; Shift trava em ângulos de pixel art (0°, 45°, 90°, 2:1) |
| Retângulo | U | Contorno ou preenchido; Shift = quadrado |
| Elipse | Shift+U | Contorno ou preenchida; Shift = círculo |
| Seleção retangular | M | Copiar, recortar, colar, apagar, mover |
| Mover | V | Move a seleção ou a camada inteira |
| Conta-gotas | I | Alt temporário em qualquer ferramenta de desenho |

- **Espelhamento:** simetria horizontal e/ou vertical com eixo ajustável, para
  lápis, borracha e formas.
- **Cores:** primária (botão esquerdo) e secundária (botão direito). X troca as
  duas.
- Transformações da seleção ou da camada: espelhar horizontal/vertical e girar
  90°.

### 5.4 Paleta
- Paleta padrão de 32 cores. É possível adicionar, remover e reordenar cores.
- Seletor de cor (RGBA + hex).
- Importar e exportar paletas `.gpl` (GIMP) e `.hex`.
- A paleta é salva dentro do projeto.

### 5.5 Camadas
Adicionar, duplicar, apagar, renomear, reordenar (arrastar), visibilidade,
bloqueio, opacidade 0–100%. A mesclagem é sempre normal na v1. Também há
"mesclar com a de baixo".

### 5.6 Quadros e timeline
- Grade com camadas nas linhas e quadros nas colunas. Cada célula ("cel")
  guarda a imagem daquela camada naquele quadro.
- Adicionar quadro (vazio ou duplicado), apagar e reordenar.
- Duração por quadro em ms (padrão 100 ms). Também dá para editar vários
  quadros de uma vez.
- Tocar e pausar (Enter), com loop. Vírgula e ponto vão para o quadro anterior
  e o próximo.
- **Onion skin:** N quadros antes e depois (padrão 1 e 1), com opacidade
  ajustável e cores distintas para antes e depois.
- Painel de **Prévia** separado, que toca a animação em escala inteira
  escolhida, independente do quadro que está sendo editado.

### 5.7 Desfazer/refazer
Ilimitado na sessão (QUndoStack). Cada traço ou operação é um único passo.
Quando possível, os comandos guardam só a região alterada (dirty rect), não a
imagem inteira. Ctrl+Z / Ctrl+Y (e Ctrl+Shift+Z).

### 5.8 Arquivos
- **Formato próprio `.pxa`:** um arquivo zip com `project.json` (versão do
  formato, dimensões, paleta, camadas, quadros, durações, configurações de
  onion skin) e `cels/<camada>_<quadro>.png`. Tem versão para permitir
  migrações futuras.
- **Gravação segura:** salva primeiro num arquivo temporário e depois renomeia
  por cima. Nunca deixa um arquivo pela metade.
- **Autosave de recuperação** a cada 2 minutos numa pasta de recuperação. Ao
  abrir depois de um travamento, o programa oferece restaurar.
- Lista de arquivos recentes. Pergunta antes de fechar com alterações não
  salvas.
- **Importar:** PNG único (vira um sprite), sequência de PNGs (vira quadros) e
  spritesheet PNG com fatiamento por grade.

### 5.9 Exportar
- **Spritesheet PNG:** em linha, em coluna ou em grade (N colunas), com
  espaçamento opcional, mais um **JSON** com o retângulo e a duração de cada
  quadro, para usar em engines.
- **GIF animado:** respeita as durações, tem loop e transparência.
- **PNGs soltos:** um por quadro (`nome_000.png`...).
- Escala inteira de 1× a 10× em todas as exportações, sempre por vizinho mais
  próximo.
- Opção de exportar só as camadas visíveis (padrão) ou um intervalo de
  quadros.

### 5.10 Visual do programa: pixel art dark fantasy, com dois temas
O programa inteiro tem estética **pixel art dark fantasy**, com elementos e
efeitos visuais. O dono escolheu dois temas, que convivem no programa e podem
ser trocados a qualquer momento. Os mockups aprovados estão no canvas
"ArtLab — temas dark fantasy" (claude.ai/artifact/BWfGVJMQZzN9KRcjt8vrH3).

**Tema 1 — Cripta de Pedra (padrão)**
- Parede de tijolos de pedra em pixel art atrás da área de trabalho, com musgo,
  teias de aranha nos cantos e correntes penduradas que balançam.
- Duas tochas na parede com fogo tremulando e luz que pulsa. Brasas sobem do
  chão.
- Painéis como blocos de pedra em relevo, com rebites de ferro nos cantos.
  Títulos de painel em placas entalhadas, com ícone de caveira.
- Destaque âmbar (fogo). Ferramenta e quadro ativos brilham em âmbar.
- Logo com caveira e tochas, em fonte gótica pixelada.

**Tema 2 — Grimório Sangrento**
- Área de trabalho em couro escuro com moldura dourada em volta do canvas,
  cantos dourados que cintilam e uma fileira de runas vermelhas que brilham
  acima e abaixo do canvas.
- Sangue escorrendo do topo, com gotas que caem. Fita marcadora vermelha
  pendurada. Grupos de velas com chama e luz tremulando.
- Painéis de couro com cantoneiras douradas. Títulos em letra gótica, com a
  primeira letra em vermelho.
- Destaques vermelho-sangue e ouro. Ferramenta e quadro ativos pulsam em
  vermelho.

**Em comum**
- Mesmo layout nos dois temas: ferramentas à esquerda, canvas no centro,
  Paleta, Camadas e Pincel à direita, linha de quadros embaixo com a Prévia
  animada à direita dela, e barra de status.
- Botão "Tema: …" na barra de título, menu **Ver › Tema** e
  **Preferências › Aparência** com cartões dos temas. A troca vale na hora, sem
  reiniciar.
- **Efeitos visuais:** Completos (padrão), Reduzidos (só brilhos suaves, sem
  partículas) ou Desligados (interface parada, mesmo visual).
- Os efeitos ficam só na "moldura" do programa. Nunca passam por cima do
  desenho nem alteram suas cores. A grade e o onion skin são recursos do editor,
  não efeitos.
- Efeitos não podem deixar o traço lento (ver anti-objetivos).
- Fontes pixeladas: Jacquard 24 / Jacquarda Bastarda 9 nos títulos e
  Pixelify Sans no texto, todas de licença livre (OFL), incluídas no programa.
- Ícones de ferramentas desenhados em pixel art.

**Como construir (decisão do assistente)**
- Cada tema é um pacote de dados: cores, fontes, folha de estilo Qt (QSS),
  imagens pixel art em "9-slice" para molduras e painéis e uma lista de efeitos
  com parâmetros. Isso permite adicionar temas novos sem mexer no código.
- Os efeitos são desenhados numa camada própria atrás e em volta do canvas
  (QPainter, com animação a ~30 fps). A camada pausa quando a janela está
  minimizada ou os efeitos estão desligados.

### 5.11 Idioma
Interface em português (pt-BR). Todo texto passa por `tr()` para permitir
adicionar inglês depois.

## 6. Desempenho esperado
- Sprite de 256×256 com 20 camadas e 100 quadros: desenhar sem atraso
  perceptível e tocar a 60 fps.
- Abrir e salvar um projeto desse tamanho em menos de 1 segundo.

## 7. Distribuição
GitHub Actions compila a cada push e publica pacotes a cada tag de versão:
- **Windows:** MSVC + `windeployqt`, entregue como zip portátil. Um instalador
  (Inno Setup ou NSIS) é desejável, não obrigatório.
- **Linux:** AppImage.
- O workflow já fica preparado para adicionar o Mac depois.

## 8. Qualidade
Testes automáticos com Qt Test para:
- Modelo do documento (camadas, quadros, cels).
- Desfazer e refazer de cada tipo de operação.
- Algoritmos: preenchimento, linha, elipse, pixel-perfect, espelhamento.
- Ida e volta do formato `.pxa` (salvar → abrir → idêntico).
- Exportações (dimensões, ordem dos quadros, JSON, durações do GIF).

Os testes rodam no CI em Windows e Linux.

## 9. Decisões tomadas pelo assistente (o dono pode mudar)
- Qt Widgets em vez de QML: é mais adequado para editor de desktop com docks.
- Nome provisório do formato: `.pxa`. Nome do programa a definir.
- Só modo de cor RGBA na v1.
- Tamanho máximo do sprite: 2048×2048.
- Atalhos de teclado conforme a tabela acima.
- Interface em pt-BR.
- Formato dos temas como pacotes de dados e camada de efeitos própria (ver 5.10).
- Nome do programa: **ArtLab** (escolhido pelo dono).
- Projeto em repositório próprio e privado: `Hiagolim11/artlab`.

## 10. Deixado para quem construir
- Arquitetura interna das classes, desde que o modelo de documento fique
  separado da UI e seja testável sem janela.
- Biblioteca de zip (ex.: miniz) e de GIF (ex.: gif.h ou giflib), desde que a
  licença permita o uso e elas sejam incluídas no build.
- Algoritmo de quantização de cor para o GIF.
- Estrutura de pastas e organização do CMake.
- Ícones das ferramentas (próprios e simples).

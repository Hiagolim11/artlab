# Resoluções no Novo sprite + tilemap com autotile (Godot)

Data: 2026-12-19. Aprovado pelo dono ("Godot, pode seguir assim").

## Intenção

O dono faz jogos e quer montar cenários no ArtLab: desenhar peças (tiles) e pintar mapas com elas, com
bordas automáticas (autotile), e levar tudo pronto para o Godot 4. Também quer escolher ele mesmo a
resolução de cada sprite novo, com tamanhos comuns de jogos à mão.

Sucesso: ele cria uma camada de tilemap, desenha um terreno (grama, água) no molde de 16 peças, pinta o
mapa com o pincel de terreno e as bordas se acertam sozinhas; exporta e abre no Godot um TileSet com
terreno configurado e uma cena com o mapa.

Anti-objetivos: perder pixels que ele desenhou sem aviso; um arquivo do Godot que não abre; mexer no
fluxo de quem não usa tilemap.

## Parte 1: resoluções no Novo sprite

- Campo "Tamanho:" (QComboBox `sizeCombo`) com grupos (itens de título desabilitados) e os tamanhos:
  - Personagens e objetos: 8×8, 16×16, 24×24, 32×32, 48×48, 64×64, 96×96, 128×128, 256×256, 16×24,
    16×32, 24×32, 32×48, 32×64.
  - Tiles: 8×8, 16×16, 24×24, 32×32, 48×48, 64×64.
  - Telas de jogo: 160×144 (Game Boy), 256×224 (SNES), 256×240 (NES), 320×180, 320×240, 384×216,
    480×270, 640×360.
  - Personalizado: largura e altura livres (os campos de hoje, 1–2048).
- Escolher um tamanho preenche largura e altura; mexer nelas muda o combo para "Personalizado".
- Lembra o último tamanho usado (QSettings `newSprite/width`, `newSprite/height`); padrão 32×32.
- Os botões de atalho de hoje (16…256) saem: o combo os substitui.

## Parte 2: tilemap

### Como o dono usa

1. Camada › "Nova camada de tilemap…": escolhe o tamanho da peça (8, 16, 24, 32, 48, 64). Se o sprite
   já tem peças, o tamanho é o delas e não muda.
2. Painel "Tileset" (dock): mostra as peças. Botões: Nova peça, Peça da seleção, Apagar peça,
   Importar tileset…, Novo terreno…; lista de terrenos.
3. Ferramentas novas: Pincel de peça (carimba a peça escolhida em cada célula; botão direito esvazia) e
   Pincel de terreno (pinta o terreno escolhido; botão direito apaga o terreno, acertando as bordas
   em volta). Só funcionam numa camada de tilemap.
4. As ferramentas normais (lápis, balde, linha…) desenham direto no mapa: o que se pinta numa célula
   muda a peça dela e todas as células com essa peça mudam juntas.
5. Novo terreno…: nome e cor. Cria 15 peças novas já preenchidas com a cor do terreno nos cantos que
   são terreno (o molde é a guia) e carimba o bloco 4×4 no mapa, no primeiro espaço 4×4 vazio. O dono
   redesenha essas peças por cima.
6. Exportar › "Godot 4 (tilemap)": PNG do tileset + `<nome>_tileset.tres` + `<nome>.tscn`.

### Autotile por cantos

Cada célula de terreno tem 4 cantos (TL=1, TR=2, BL=4, BR=8); a máscara escolhe a peça (máscara 0 =
célula vazia; 15 peças para as máscaras 1–15). Pintar uma célula liga os 4 cantos dela; as 8 vizinhas
ganham os cantos compartilhados. Apagar desliga os 4 cantos. Só mudam células vazias ou do mesmo
terreno; peças soltas e de outro terreno ficam como estão. Corresponde ao modo "Match Corners" do Godot.

Molde 4×4 sem emendas (máscaras por linha): `[8,12,6,1] [14,15,13,4] [3,11,7,9] [0,10,5,2]`.

### Modelo

- `Tileset` único por sprite: `tileSize` (QSize; vazio = nenhum), `tiles` (QImage ARGB32 do tamanho da
  peça), `terrains` (nome, cor, `std::array<int,16>` peça por máscara; máscara 0 sempre −1).
  Entra em `SpriteStructure` (desfazer).
- Camada de tilemap: `LayerInfo::tilemap` (opcional) com colunas, linhas (= teto de sprite/peça) e
  células (`int`, −1 = vazia). A imagem da camada é a renderização da grade, uma só para todos os
  quadros (todas as cels ligadas). `Sprite` refaz essa imagem em toda restauração de estrutura.
- Editar pixels numa camada de tilemap (o ponto único é `Document::notifyPixelsChanged`): para cada
  pixel da área avisada que difere da peça, a peça recebe o pixel ("mudança vence"); as outras células
  com a mesma peça são redesenhadas e avisadas. Pixels pintados em célula vazia são descartados e a
  barra de status avisa. Desfazer funciona porque restaurar os pixels antigos é também uma mudança.
- Carimbar peças e pintar terreno mudam a grade: comando de estrutura, um por traço.

### Arquivo .pxa

- `tileset` no JSON: `tileWidth`, `tileHeight`, `count`, `terrains` [{name, color, tiles[16]}]; as
  peças numa folha PNG `tileset.png` de 16 colunas no zip.
- Camada de tilemap: `"tilemap": {columns, rows, cells}`; as cels dela não são gravadas.
- Leitura tolerante: célula fora do intervalo vira −1; terreno com peça inválida ou repetida perde o
  encaixe; tamanho de peça fora de 1–256 descarta o tileset (e as camadas viram camadas comuns vazias).

### Exportação Godot 4.3+

- `<base>_tileset.png`: terrenos lado a lado em blocos 4×4 (no layout do molde), as demais peças
  abaixo, em linhas de `max(8, 4×terrenos)` colunas.
- `<base>_tileset.tres` (format=3): `TileSetAtlasSource` com cada peça, `terrain_set = 0`,
  `terrain` = terreno se ≥3 cantos são terreno, senão −1, e os `terrains_peering_bit/*_corner`;
  `[resource]` com `tile_size`, `terrain_set_0/mode = 1` e os terrenos (nome, cor).
- `<base>.tscn` (format=3): Node2D raiz com um TileMapLayer por camada de tilemap (nome saneado,
  `visible = false` se oculta), `tile_map_data = PackedByteArray(...)`: uint16 versão 0 e, por célula,
  int16 x, int16 y, uint16 fonte 0, uint16 atlas x, uint16 atlas y, uint16 alternativa 0 (little-endian).
- Caminhos relativos (`path="nome_tileset.png"`): o dono põe os 3 arquivos na mesma pasta do projeto.

## Abordagens consideradas

1. **Camada de tilemap com peças editadas no próprio mapa** (escolhida): igual ao Aseprite; o dono
   desenha com as ferramentas que já conhece.
2. Editor de peças separado (janela própria): mais simples de programar, mas o dono desenha fora do
   contexto do mapa e as bordas não aparecem enquanto desenha.
3. Só exportar uma folha fatiada em grade (sem mapa): não ajuda a montar cenários nem o autotile.

## Limites (anotados no README)

- A camada de tilemap é a mesma em todos os quadros (não anima).
- Redimensionar sprite recusa com mensagem se houver camada de tilemap; Tamanho da tela desloca a grade
  em peças inteiras (o deslocamento é arredondado).
- Ligar/desligar cels não vale para camadas de tilemap.
- Paleta ligada recolore as peças também (pelo mesmo caminho dos pixels).

## Decisões de quem constrói (leitura do doc como construtor)

- Peça da seleção: copia da camada atual, no quadro atual, o canto superior esquerdo do retângulo
  da seleção, do tamanho de uma peça (o que passar da borda fica transparente).
- Importar tileset: fatia o PNG em peças do tamanho atual (sem tileset, pergunta o tamanho), pula as
  totalmente transparentes e acrescenta ao fim. Limite de 1024 peças no sprite.
- Apagar peça: células com ela ficam vazias, os índices acima descem um, encaixes de terreno com ela
  viram −1. Pintar terreno numa máscara sem peça deixa a célula vazia.
- Duplicar camada de tilemap copia a grade; Mesclar para baixo recusa se uma das duas é de tilemap;
  apagar a camada mantém o tileset.
- Nome da camada nova: "Tilemap N". O painel Camadas marca a camada de tilemap.
- Exportar: no diálogo de exportação, o tipo "Godot 4 (tilemap)" fica desabilitado sem camada de
  tilemap. O mapa como PNG continua saindo pelas exportações de hoje (a camada é composta como qualquer
  outra).
- Novo terreno numa grade menor que 4×4, ou sem espaço 4×4 vazio: cria as peças e não carimba; a barra
  de status avisa.
- Nomes internos, layout exato do painel e ícones das ferramentas ficam a critério de quem constrói;
  as ferramentas novas não têm atalho padrão (o dono pode definir em Atalhos).

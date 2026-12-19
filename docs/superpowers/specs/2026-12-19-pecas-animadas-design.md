# Peças animadas no tilemap (pela linha do tempo, com exportação Godot)

Data: 2026-12-19. Aprovado pelo dono ("Pela linha do tempo, pode seguir assim"), a partir do desenho
proposto na conversa (Animar…, Animar terreno…, Parar animação; quadro da peça = quadro da linha do tempo;
duração do quadro da linha do tempo; exportação para o Godot).

## Intenção

O dono faz jogos no Godot e monta os cenários no ArtLab com o tilemap (v0.3.0). Quer água, tochas e
outras peças que se mexem: desenhar a animação no próprio mapa, como já anima personagens, e exportar o
TileSet com as peças já animadas para o Godot.

Sucesso: ele escolhe a peça de água no painel Tileset, clica em **Animar…**, pede 4 quadros, passa pelos
quadros 1–4 da linha do tempo pintando a água no mapa (com onion skin), aperta Tocar e vê a água mexer em
todas as células com essa peça; exporta para o Godot e o TileMapLayer já roda a animação.

Anti-objetivos: mudar o que acontece com quem não anima nenhuma peça (mapas, arquivos e exportações de
hoje ficam iguais); perder pixels pintados sem aviso; um `.tres` que o Godot abre com erro.

## Abordagens consideradas

1. **Pela linha do tempo** (escolhida pelo dono): a peça animada tem N quadros; no quadro f da linha do
   tempo o mapa mostra o quadro `f mod N` de cada peça animada. Pinta-se direto no mapa, com onion skin,
   Tocar e Prévia. Custo: no editor todas as peças seguem a velocidade da linha do tempo.
2. Editor próprio no painel Tileset (tira de quadros e velocidade por peça): velocidade independente,
   mas pinta-se fora do mapa, sem onion skin, e é uma tela nova.

## Como o dono usa

1. Painel Tileset, com uma peça escolhida: **Animar…** abre um diálogo com "Quadros da peça" (2–16;
   abre no número atual da peça, ou 4 numa peça parada). Os quadros novos nascem como cópia do último
   quadro da peça; diminuir apaga os quadros do fim.
   - Se o sprite tem menos quadros na linha do tempo que a peça, ganha quadros ligados ao último (as
     outras camadas ficam iguais em todos) até ter N. Tudo num passo só de desfazer ("Animar peça").
2. **Animar terreno…** (com um terreno escolhido): o mesmo diálogo, aplicado às peças do terreno de uma
   vez ("Animar terreno"); peças de outros terrenos não mudam.
3. **Parar animação**: a peça volta a um quadro só (fica o quadro 1) ("Parar animação").
4. No quadro f da linha do tempo, pintar numa célula (qualquer ferramenta de pixel) muda o quadro
   `f mod N` dessa peça; todas as células com a peça mudam juntas, no quadro em que a peça mostra esse
   quadro. Uma peça parada (N = 1) muda igual em todos os quadros, como hoje.
5. Pincel de peça e Pincel de terreno carimbam a peça inteira (todos os quadros); a grade continua a
   mesma em todos os quadros.
6. A miniatura de uma peça animada no painel mostra o quadro da linha do tempo atual e uma marca com o
   número de quadros (ex.: "4").
7. Exportar › Godot 4 (tilemap): as peças animadas saem animadas.

## Regras

- O quadro da peça que aparece no quadro f da linha do tempo é `f mod N`. Mover ou apagar quadros da
  linha do tempo não mexe nos quadros das peças (eles são da posição, não do conteúdo do quadro).
- Duração do quadro k de uma peça (Godot): a duração do quadro `k mod F` da linha do tempo (F = número de
  quadros do sprite), em segundos.
- Limites: até 16 quadros por peça. O limite de 1024 peças continua contando peças, não quadros.
- README: dica de usar um número de quadros na linha do tempo que seja múltiplo do número de quadros das
  peças (ex.: 12 para peças de 3 e de 4), para tudo voltar ao começo junto no editor.

## Modelo

- O tileset guarda, por peça, a lista de quadros (todos ARGB32 do tamanho da peça); o quadro 0 é a peça
  de hoje. Entra em `SpriteStructure` (desfazer) como o resto do tileset.
- A camada de tilemap deixa de ter uma imagem só: o quadro f da linha do tempo mostra a renderização da
  grade com o quadro `f mod N` de cada peça. Quadros com a mesma combinação de quadros de peças podem
  dividir a mesma imagem (sem peça animada, continua uma imagem só para todos, como hoje).
- Pintura (`Document::notifyPixelsChanged(layer, frame, rect)`): a regra "mudança vence" de hoje vale por
  quadro de peça: compara com o quadro `frame mod N` da peça, grava nele e redesenha as células com essa
  peça nos quadros da linha do tempo que mostram esse quadro, em todas as camadas de tilemap. Pixels em
  célula vazia continuam descartados com aviso.
- Apagar peça apaga todos os quadros dela. Nova peça, Da seleção, Importar e as peças guia de terreno
  nascem com um quadro.
- Ligar/desligar cels continuam recusados em camadas de tilemap.

## Arquivo .pxa

- Sem mudança para quem não anima: `tileset.png` continua com o quadro 0 de cada peça.
- Peças animadas: o JSON do tileset ganha a quantidade de quadros por peça (só quando alguma peça anima)
  e os quadros 1… vão numa segunda folha PNG no zip. Uma versão antiga do ArtLab abre o arquivo com as
  peças paradas no quadro 1.
- Leitura tolerante: quantidade fora de 1–16 vira 1 (ou 16); folha extra com tamanho errado descarta os
  quadros extras (as peças ficam paradas) sem recusar o arquivo; continua valendo o limite de pixels do
  tileset (contando os quadros).

## Exportação Godot 4.3+ (conferido no código do Godot 4.4-stable)

- Os quadros de uma peça ficam lado a lado na folha: o Godot lê o quadro i em
  `base + (tamanho + animation_separation) × i` (em células, com `animation_columns = 0`) e reserva essas
  células (`has_room_for_tile`). Desenho da folha: o bloco de hoje (terrenos e peças soltas) é o
  "quadro 0"; o quadro i de cada peça animada vai na mesma posição, deslocado i larguras do bloco para a
  direita (W = largura do bloco em células). A folha fica com W × (maior número de quadros) colunas.
- No `.tres`, para cada peça animada, antes de `x:y/0 = 0`:
  `x:y/animation_separation = Vector2i(W - 1, 0)` e `x:y/animation_frame_k/duration = <segundos>` para
  k = 0…N−1 (o Godot conta os quadros pelas linhas de duração; `animation_frames_count` não é gravado).
  `animation_speed` e `animation_mode` ficam no padrão (não são escritos).
- Peças paradas e o `.tscn` não mudam.

## Decisões de quem constrói (leitura do doc como construtor)

- Diálogo "Animar peça": um spinbox 2–16 e um texto curto; o mesmo diálogo para terreno, com o nome do
  terreno no título.
- Botões novos no painel: "Animar…" e "Parar" ao lado dos de peça; "Animar terreno…" junto de
  "Novo terreno…". Ficam desabilitados quando não há peça ou terreno escolhido, ou quando a peça já está
  parada (Parar).
- Pintar no quadro f quando a peça tem N > F quadros: os quadros f ≥ F da peça só aparecem quando a linha
  do tempo tiver quadros suficientes; não há aviso (é o mesmo que acontece ao apagar quadros).
- Paleta ligada: continua recolorindo as cels de cada quadro da linha do tempo, e cada cel leva a cor ao
  quadro da peça que ela mostra. Peças fora do mapa, ou quadros de peça que nenhum quadro da linha do tempo
  mostra, ficam como estão (como as peças fora do mapa hoje).
- Exportar spritesheet/GIF de um sprite com tilemap animado já sai animado (as cels mudam por quadro).

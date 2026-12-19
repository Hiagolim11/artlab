# Quadros ligados (cels ligadas) — design curto

## Intenção
Em animação, uma pose se repete em vários quadros (segurar a pose, ciclos de caminhada, o fundo parado). Hoje cada
quadro tem a sua cópia e corrigir um pixel obriga a corrigir em todas. Com cels ligadas, os quadros de uma camada
compartilham a mesma imagem: pintar em um muda todos.

## Objetivos
- **Quadro › Duplicar quadro ligado** cria um quadro logo depois do atual em que a cel de cada camada fica ligada à do
  quadro atual.
- **Quadro › Ligar cels**: na camada atual, os quadros selecionados na timeline (dois ou mais) passam a usar a imagem
  do primeiro selecionado. **Quadro › Desligar cels**: cada quadro selecionado ganha a sua cópia. Cada um é um passo de
  desfazer ("Ligar cels", "Desligar cels", "Duplicar quadro ligado").
- Qualquer edição de pixels (lápis, formas, balde, colar, girar, trocar cor…) numa cel ligada aparece em todos os
  quadros ligados a ela, e desfazer volta todos.
- A timeline mostra as cels ligadas vizinhas unidas por um traço entre os pontos.
- O .pxa guarda as ligações (por camada, uma lista "links" com um número por quadro: 0 = própria, o mesmo número =
  ligadas) e continua com um PNG por cel, então versões antigas do ArtLab abrem o arquivo com cópias soltas.
- Mover, apagar e duplicar quadros, mesclar camada abaixo, redimensionar e tamanho da tela mantêm as ligações que
  ainda fazem sentido.

## Não objetivos
Ligar cels de camadas diferentes, ligar arrastando na timeline, mostrar em qual quadro está a "original".

## Abordagens
1. **Imagem compartilhada (escolhida):** cada cel do Sprite é um ponteiro compartilhado para a imagem; quadros ligados
   apontam para a mesma. Quem pinta continua escrevendo na cel e todos veem; os retratos de desfazer guardam as ligações
   como números por quadro.
2. Copiar para os ligados depois de cada edição: precisa lembrar de copiar em todo lugar que pinta; fácil esquecer um.
3. Quadro "referência" que aponta para outro: muda a leitura de cels em todo o programa.

## Decisões
- Ligar cels com conteúdos diferentes: todas ficam com a imagem do primeiro quadro selecionado (como no Aseprite).
- Camada travada, oculta ou de referência: ligar/desligar recusa, como as outras edições.
- Mesclar abaixo: dois quadros continuam ligados só se estavam ligados embaixo e as cels de cima eram iguais.

## Fica para quem implementa
Nomes internos, desenho exato do traço na timeline, textos de status.

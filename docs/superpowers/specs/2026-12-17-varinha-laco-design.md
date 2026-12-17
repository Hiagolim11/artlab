# Varinha mágica e laço — design curto

**Pedido do dono:** "Continue" sobre a lista de sugestões; item 2: **varinha mágica + laço**, para
selecionar uma parte do desenho pelo formato (a capa, o cabelo, um objeto) em vez de um retângulo, e
depois mover, apagar, copiar, espelhar, trocar cor ou contornar só aquela parte.

## O que a pessoa vê

- Duas ferramentas novas na barra, logo depois de **Seleção** (M):
  - **Varinha mágica (W)**: um clique seleciona os pixels da cor clicada na camada atual. Usa as
    opções **Contíguo** e **Tolerância** do painel (as mesmas do Balde).
  - **Laço (Q)**: arrasta-se um contorno à mão livre; ao soltar, o contorno fecha e tudo dentro dele
    (e os pixels por onde a linha passou) fica selecionado. Enquanto arrasta, a linha aparece no canvas.
- Nas três ferramentas de seleção (retângulo, varinha, laço): **Shift** soma à seleção atual e
  **Alt** tira dela. Sem tecla, a seleção nova substitui a anterior.
- **Editar › Inverter seleção** (Ctrl+Shift+I): seleciona tudo que não estava selecionado.
- A seleção de qualquer formato aparece com o mesmo tracejado preto e branco, agora seguindo o
  contorno dos pixels.
- Tudo que já age na seleção passa a respeitar o formato: Copiar, Recortar, Apagar, Mover (arrastar
  com a Seleção ou com Mover), Espelhar, Girar 90°, Contorno e Trocar cor. Pixels de fora do formato
  não mudam e saem transparentes ao copiar.

## Abordagens

1. **Seleção vira uma `QRegion` (escolhida):** o Qt já tem a região de pixels com união, subtração,
   interseção, deslocamento, `contains` e comparação; `QRect` converte sozinho, então o código atual
   segue valendo para retângulos. O contorno tracejado sai de `QPainterPath::addRegion`.
2. Máscara própria (imagem 1 bit): mais simples para operações pixel a pixel, mas reescreve união,
   comparação e desenho que a `QRegion` já dá prontos. Descartada.
3. Manter o retângulo e fazer a varinha selecionar o retângulo em volta: não serve para o pedido
   (separar a capa do corpo). Descartada.

## Regras

- A seleção fica sempre recortada ao sprite. Vazia = nenhuma seleção (as operações valem para o
  sprite inteiro, como hoje).
- Varinha: a cor de referência é a do pixel clicado na cel da camada atual (cel vazia = tudo
  transparente); "combina" usa a mesma regra de tolerância do Balde; contíguo = vizinhos de 4 lados.
  Clique fora do sprite não muda nada.
- Laço: um pixel entra se o seu centro estiver dentro do contorno (regra "não-zero", então laços que
  se cruzam ficam cheios) ou se a linha do laço passou por ele. Um clique sem arrastar com o laço
  desmarca (como no retângulo).
- Mover uma seleção de formato livre leva só os pixels do formato; a seleção vai junto.
- Espelhar e girar: os pixels do formato giram/espelham em torno do retângulo que envolve a seleção, e
  a seleção gira/espelha junto; os pixels de fora do formato ficam onde estão.
- Contorno: fora do formato conta como transparente (igual a fora do retângulo hoje).
- Não-metas: pintar só dentro da seleção, seleção suave (borda com alfa), laço poligonal (clique a
  clique), salvar a seleção no arquivo, varinha olhando todas as camadas.

# Girar em qualquer ângulo (RotSprite) — design curto

## Intenção
Girar a seleção (ou a cel inteira) num ângulo qualquer sem borrar e sem deixar a arte "quebrada" em degraus
irregulares, como o RotSprite faz em editores de pixel art: as linhas finas continuam linhas e nenhuma cor nova
aparece. Hoje o ArtLab só gira 90°.

## Objetivos
- **Imagem › Girar…** abre um diálogo com o ângulo (−180° a 180°, inteiro, positivo = horário, como "Girar 90°
  horário"), um controle deslizante ligado ao campo, o método (**RotSprite (suave)**, padrão, ou **Pixel a pixel**)
  e a prévia do resultado. **Girar** aplica num passo de desfazer "Girar N°".
- Gira em torno do centro do retângulo da seleção (ou do sprite, sem seleção). O que sair do sprite é cortado; onde
  o conteúdo girado não chega fica transparente. A seleção acompanha o formato girado.
- Múltiplos de 90° são exatos (0° não faz nada; ±90° dá o mesmo que os "Girar 90°" de hoje; 180° espelha nos dois
  eixos) com qualquer método.
- Só cores que já estavam no conteúdo (e transparente) aparecem no resultado.

## Não objetivos
Girar arrastando no canvas, ângulos fracionários, centro escolhido pelo usuário, girar todos os quadros de uma vez.

## Abordagens
1. **RotSprite clássico (escolhida):** ampliar 8× com Scale2x três vezes, girar por vizinho mais próximo, voltar ao
   tamanho original amostrando o centro de cada pixel. Sem a imagem 8× inteira na memória: só a 2× fica pronta; os
   níveis 4× e 8× são calculados por amostra (cada amostra lê 25 pixels da 2×).
2. Rotação por cisalhamento (três shears): rápida e sem cores novas, mas serrilha mais as linhas finas.
3. Só vizinho mais próximo: fica como a opção "Pixel a pixel".

## Decisões
- Scale2x: fora da imagem conta como transparente; dois pixels transparentes são iguais seja qual for a cor guardada.
- Tamanho do resultado: o retângulo envolvente do retângulo girado, arredondado para fora; múltiplos de 90° usam a
  mesma posição do "Girar 90°" atual.
- A forma da seleção gira por vizinho mais próximo (a mesma conta), e o conteúdo é desenhado por cima, cortado a ela.

## Fica para quem implementa
Nomes internos, textos de dica, tamanho e zoom da prévia.

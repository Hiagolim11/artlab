# Variações de paleta e paleta ligada — design

## Intenção
Nos jogos, o mesmo inimigo ou item aparece em várias cores (slime verde, vermelho, azul; espada de ferro e de
ouro). Hoje isso exige duplicar o arquivo e trocar cor por cor. O pedido foi um "modo de cor indexada com troca de
paleta" para gerar essas variações sem redesenhar.

## Objetivos
- **Variações de paleta:** o sprite guarda variações com nome ("Vermelho", "Azul"). Cada uma diz, para cada cor da
  paleta, que cor ela vira; o desenho continua o mesmo.
  - **Imagem › Variações de paleta…** abre a lista (Nova, Duplicar, Apagar, nome) e, para a escolhida, uma linha por
    cor da paleta: a cor original e a cor da variação. Clicar na cor da variação escolhe outra; **Restaurar** volta a
    linha para a original. **Aplicar** grava tudo num passo de Desfazer.
  - **Ver › Variação de paleta** escolhe o que o canvas e a Prévia mostram: **Original** ou uma variação. A pintura
    continua com as cores reais, e o conta-gotas também pega a cor real.
  - **Exportar** ganha **Paleta:** Original, uma variação, ou **Cada variação num arquivo** (o original com o nome
    escolhido e cada variação com o nome dela no fim: `slime.png`, `slime_vermelho.png`…). Funciona com spritesheet
    (e o JSON de cada uma), GIF, PNGs soltos e junto com "Cada tag" (`slime_vermelho_andar.png`).
- **Paleta ligada ao desenho** (Imagem, marcável, salva no arquivo): com ela ligada, editar uma cor da paleta (duplo
  clique) troca também os pixels dessa cor em todas as camadas e quadros, como no modo indexado dos outros editores,
  e as variações que trocavam a cor antiga passam a trocar a nova. Tudo num passo de Desfazer.
- O `.pxa` salva as variações e a opção. Variação inválida num arquivo é descartada sozinha.

## Não objetivos
Guardar índices em vez de cores (refazer todas as ferramentas), ciclo de cores animado, limitar a pintura às cores
da paleta, converter uma imagem para a paleta, variações por camada.

## Abordagens
1. **Variações como trocas de cor sobre o desenho em RGBA (escolhida):** o desenho não muda; a troca é aplicada só
   para mostrar e para exportar. Dá o resultado que o jogo precisa sem mexer em nenhuma ferramenta.
2. Modo indexado de verdade (pixels guardam o número da cor): troca de paleta instantânea por natureza, mas todas as
   ferramentas, a composição, os modos de mistura, desfazer, importar e o formato do arquivo teriam de ser refeitos.
3. Só trocar cores na hora de exportar: o mais simples, mas sem ver a variação enquanto desenha.

## Decisões
- A troca é exata (mesma cor e mesma opacidade). Pixel totalmente transparente nunca troca.
- As variações e a opção ficam na estrutura do sprite junto com tags e slices, então Desfazer e a recuperação já as
  carregam.
- A variação guarda só as cores que mudam; cores da paleta sem troca ficam iguais. Trocas de cores que saíram da
  paleta continuam valendo, mas não aparecem no diálogo.
- Paleta ligada: troca os pixels em todas as camadas de desenho, inclusive ocultas e travadas (a paleta manda), mas
  não nas camadas de referência. Duas entradas da paleta com a mesma cor andam juntas.
- No máximo 64 variações; nome vazio vira "Variação N". Na exportação, os nomes viram nome de arquivo pela mesma regra
  das tags, e nomes repetidos ganham `_2`.
- Ao desfazer até uma variação sumir, a visão volta para Original.

## Fica para quem implementa
Nomes internos, layout do diálogo, textos de status, como a lista de cores é desenhada.

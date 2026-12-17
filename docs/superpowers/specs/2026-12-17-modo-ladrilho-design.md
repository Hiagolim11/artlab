# Modo ladrilho — design curto

**Pedido do dono:** item 3 da lista ("siga nessa ordem"): ver o sprite repetido em 3×3 e desenhar
atravessando as bordas, para texturas e chãos que se repetem sem emenda nos jogos.

## O que a pessoa vê

- **Ver › Modo ladrilho** (liga/desliga, começa desligado, não é salvo no arquivo). Ligado, o canvas
  mostra o quadro atual repetido 3×3; o do meio é o sprite de verdade. Os vizinhos aparecem iguais
  ao original (sem escurecer nem contorno), porque o objetivo é enxergar a emenda.
- Lápis, borracha, linha, retângulo e elipse atravessam as bordas: o que sai por um lado entra pelo
  outro. Pode-se começar o traço num vizinho.
- Conta-gotas e balde num vizinho agem no pixel correspondente do sprite. O balde não atravessa as
  bordas (preenche como hoje).
- A barra de status mostra a posição do pixel real (0…largura−1) também sobre os vizinhos.
- Seleção e Mover continuam só no sprite do meio. Onion skin, grade e eixos de espelho só no meio.

## Abordagens

1. **Dobrar os pixels no núcleo (escolhida):** o traço e as formas continuam em coordenadas
   "abertas" (podem passar de 0 ou da largura) e o `brushPixels` dobra cada pixel para dentro com
   módulo. A linha que cruza a borda fica contínua, simetria e pixel-perfect seguem iguais.
2. Dobrar o ponteiro no canvas antes do traço: mais simples, mas uma linha de x=15 a x=17 num sprite
   de 16 viraria 15→1 e riscaria o sprite inteiro. Descartada.
3. Pintar numa imagem 3×3 temporária e somar de volta: pesado e complica Desfazer. Descartada.

## Regras

- Dobra: x' = ((x mod L) + L) mod L, y' igual com A.
- Fora do modo ladrilho nada muda (pixels fora do sprite são descartados).
- Não-metas: balde atravessando bordas, ladrilho só em X ou só em Y, prévia (painel) em 3×3,
  salvar o modo no `.pxa`.

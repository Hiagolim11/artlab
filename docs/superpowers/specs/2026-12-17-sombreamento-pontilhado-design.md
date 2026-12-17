# Sombreamento e pontilhado — design curto

**Pedido do dono:** item 4 da lista ("siga nessa ordem"): sombrear andando pela rampa da paleta e
um lápis de pontilhado (xadrez), dois atalhos clássicos de pixel art.

## O que a pessoa vê

- No painel **Pincel**, uma linha nova **Tinta** com três opções: **Normal** (como hoje),
  **Sombrear** e **Pontilhado**. Vale só para o **Lápis**; borracha, formas e balde não mudam.
- **Sombrear:** passar o lápis troca cada pixel pela cor vizinha na paleta do sprite. Clique
  esquerdo anda uma cor para a **esquerda** da paleta; clique direito, uma para a **direita** (mesma
  convenção do Aseprite). Na ponta da paleta o pixel fica como está. Pixel transparente ou com cor que
  não está na paleta não muda. Cada pixel anda **uma vez por traço**, mesmo passando por cima de novo.
  O passo de Desfazer se chama "Sombrear".
- **Pontilhado:** o lápis só pinta as casas "pretas" de um xadrez fixo na imagem ((x + y) par), com a
  cor do botão (principal ou secundária). As outras casas ficam como estavam.
- Tamanho, ponta, espelho e modo ladrilho continuam valendo nos dois.

## Abordagens

1. **Tinta como opção do Lápis, aplicada no `StrokeSession` (escolhida):** o traço já sabe o pixel
   de antes do traço (`before_`), o que dá "uma vez por traço" de graça; funções puras para a cor
   vizinha e o xadrez.
2. Duas ferramentas novas na barra: mais botões e atalhos para algo que é o mesmo lápis. Descartada.
3. Sombrear como filtro de seleção (Imagem › Escurecer): não é o gesto de pintar que se pede. Descartada.

## Regras

- Rampa = a paleta inteira, na ordem do painel (a primeira ocorrência da cor vale). Não há seleção de
  faixa de cores (não-meta).
- Não-metas: padrões de pontilhado além do xadrez 50%, pontilhado nas formas/balde, sombrear por
  brilho (fora da paleta).

# Trocar cor — design curto

**Pedido do dono:** "Continue" sobre a lista de sugestões, na ordem dada; item 1: **Trocar cor**,
recolorir um personagem ou item (ex.: a capa vermelha vira azul) sem repintar pixel a pixel.

## O que a pessoa vê

- **Imagem › Trocar cor…** (Shift+R, como no Aseprite), logo depois de Contorno, abre o diálogo
  "Trocar cor":
  - **De**: começa na cor principal; o botão abre o seletor de cor.
  - **Para**: começa na cor secundária.
  - **Tolerância** 0–100% (padrão 0 = só a cor exata), a mesma regra do Balde.
  - **Onde**: **Nesta cel** (padrão) / **Em todos os quadros da camada** / **Em todo o sprite**.
  - Botões "Aplicar" e "Cancelar".
- Dentro da seleção, se houver; senão no sprite inteiro.
- Um passo de Desfazer, "Trocar cor", mesmo trocando em vários quadros e camadas.
- Barra de status: "N pixels trocados" (ou "1 pixel trocado"); nada achado: "Nenhum pixel com essa cor."

## Abordagens

1. **Função pura sobre a imagem + operação em `RegionOps` com um comando composto (escolhida):**
   mesma estrutura de Contorno; vários quadros viram vários `PaintCommand` filhos de um só passo.
2. Trocar a cor na paleta e repintar quem usa aquele índice: o ArtLab guarda cores RGBA, não índices.
   Descartada.
3. Ferramenta de pincel "trocar cor" (só onde passa): é outro gesto; dá para fazer depois com a tinta.
   Descartada por agora.

## Regras

- Pixel "bate" quando a maior diferença entre os canais R, G, B e A é ≤ tolerância. Pixels com
  alfa 0 contam como (0,0,0,0), e "De" com alfa 0 também: "transparente" bate com todo transparente.
- O pixel que bate vira exatamente a cor "Para" (alfa 0 vira 0 puro).
- Cels vazias e camadas ocultas ou travadas são puladas.
- Não-metas: trocar várias cores de uma vez, manter o sombreado relativo (deslocar matiz),
  trocar na paleta junto.

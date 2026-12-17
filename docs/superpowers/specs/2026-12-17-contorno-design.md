# Contorno automático — design curto

**Pedido do dono:** item 5 da lista ("siga nessa ordem"): **Imagem › Contorno**, contorno de 1 pixel
em volta do desenho, para destacar personagens e itens no jogo.

## O que a pessoa vê

- **Imagem › Contorno…** (Shift+O, como no Aseprite) abre um diálogo pequeno:
  - **Cor**: começa na cor principal; o botão abre o seletor de cor.
  - **Lado**: **Por fora** (padrão) pinta os pixels transparentes encostados no desenho; **Por dentro**
    pinta os pixels da borda do próprio desenho.
  - **Cantos** (desligado por padrão): ligado, a diagonal também conta (contorno quadrado); desligado,
    só cima/baixo/esquerda/direita (contorno arredondado, o mais comum em sprites).
  - Botões "Aplicar" e "Cancelar".
- Age na camada e no quadro atuais, dentro da seleção se houver, senão na cel inteira — igual a
  Espelhar e Girar. Um passo de Desfazer, "Contorno". Cel vazia ou nada a mudar: nada acontece.

## Abordagens

1. **Função pura `outlined()` + operação em `RegionOps` (escolhida):** reaproveita `regionOf` e
   `pushRegionEdit`, como Espelhar e Girar; a regra fica testável sem interface.
2. Contorno como ferramenta de pincel (pinta contorno onde passa): outro gesto, não o "aplicar no
   desenho" pedido. Descartada.
3. Contorno ao exportar (só no arquivo final): não aparece enquanto se desenha. Descartada.

## Regras

- "Transparente" = alfa 0; qualquer outro alfa conta como desenho.
- Fora da região (seleção ou sprite) conta como transparente: por fora não pinta fora da região; por
  dentro marca os pixels encostados na borda da região.
- A decisão olha só a imagem de antes (um pixel pintado agora não gera contorno do contorno).
- Não-metas: espessura maior que 1, contorno em todos os quadros ou camadas de uma vez, contorno
  só horizontal/vertical.

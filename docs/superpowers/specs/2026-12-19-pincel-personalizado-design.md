# Pincel personalizado — design curto

## Intenção
Desenhar com um pedaço da própria arte como ponta, como nos editores de pixel art: grama, tijolos, folhas, estrelas
e padrões repetidos viram um "carimbo" que o Lápis e as formas espalham pelo caminho, em vez de pintar pixel a pixel.

## Objetivos
- **Editar › Novo pincel da seleção** (Ctrl+B) pega o conteúdo da seleção na cel atual, corta as bordas
  transparentes e vira o pincel; o Lápis fica ativo e a barra de status diz "Pincel personalizado: L×A px".
  Sem seleção, seleção vazia (só transparente) ou maior que 64×64 depois do corte: não muda nada e explica no status.
- No painel Pincel, **Ponta** ganha **Personalizada** (só disponível depois de criar um pincel). Com ela o tamanho fica
  desativado e aparece **Pintar com a cor principal**: desligado, o carimbo usa as cores dele; ligado, só o formato,
  na cor principal.
- O Lápis e Linha/Retângulo/Elipse carimbam o pincel em cada ponto; a Borracha apaga o formato dele. Simetria, modo
  ladrilho e as tintas (pontilhado e sombrear) continuam valendo por pixel; pixels transparentes do pincel não pintam.
- A borda do pincel aparece sob o cursor, como hoje com o pincel quadrado.

## Não objetivos
Salvar pincéis no projeto ou entre sessões, biblioteca de pincéis, girar/espelhar o pincel, pincel no Balde ou no
Degradê.

## Abordagens
1. **Imagem dentro de BrushOptions (escolhida):** uma terceira forma de ponta com a imagem; quem pinta pede, para cada
  ponto, os pixels e as cores (`brushDabs`). Encaixa em Lápis, Borracha e formas com pouca mudança.
2. Um modo de carimbo separado (ferramenta nova): duplica traço, simetria e desfazer.
3. Colar repetido ao arrastar: não junta num só passo de desfazer nem respeita simetria.

## Decisões
- Âncora como no pincel quadrado: do pixel −(L−1)/2 até L/2 em x (e o mesmo em y), em torno do cursor.
- O pincel fica só nesta sessão do programa; ao fechar, volta a ponta quadrada.
- Limite de 64×64 para os traços continuarem rápidos.

## Fica para quem implementa
Nomes internos, textos de dica e a ordem dos controles no painel.

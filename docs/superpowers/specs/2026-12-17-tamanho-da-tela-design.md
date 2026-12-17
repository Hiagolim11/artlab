# Tamanho da tela e Redimensionar sprite — design curto

Primeiro item da lista de melhorias aprovada pelo dono ("siga nessa ordem"). Hoje o tamanho do
sprite só é escolhido no Novo sprite; não há como aumentar a área de desenho nem ampliar a arte.

## Intenção

Ajustar o sprite depois de criado, para usar nos jogos: abrir espaço (um personagem 32×32 que
precisa de 48×48 para uma espada) ou mudar a escala da arte toda (16×16 → 32×32), sem borrar.

## O que o dono vê

- **Imagem › Tamanho da tela…** — largura e altura (1–2048 px) e uma grade 3×3 de âncora (onde a arte
  atual fica: canto, borda ou centro; padrão centro). Mostra o tamanho atual. Aumentar abre espaço
  transparente; diminuir corta o que sai da tela.
- **Imagem › Redimensionar sprite…** — largura e altura em pixels ou a escala em %, com "Manter
  proporção" (ligado). A arte é ampliada ou reduzida pelo vizinho mais próximo (pixels nítidos).
- As duas valem para todas as camadas e quadros, entram no Desfazer (um passo cada) e limpam a
  seleção. O canvas se ajusta à janela de novo; a barra de status mostra o novo tamanho.
- Tamanho igual ao atual não faz nada; passar do limite de pixels do projeto mostra o erro e não muda
  nada.

## Abordagens consideradas

1. **Comando de desfazer que troca tamanho + camadas + quadros (escolhida).** O Sprite ganha um
   "restaurar com tamanho"; o comando guarda o retrato de antes e o de depois, como as operações de
   quadro já fazem. O Document avisa `sizeChanged` e o canvas se reajusta.
2. Trocar o Sprite inteiro dentro do Document. Mais simples no modelo, mas quem guarda referência ao
   Sprite (painéis, reprodução) ficaria apontando para o objeto antigo.
3. Criar um documento novo com o sprite redimensionado. Perde o Desfazer e o caminho do arquivo.

## Regras

- Âncora: deslocamento = (novo − antigo) × coluna / 2 (coluna 0, 1, 2), idem para a linha; divisão
  inteira (centro de 32 → 33 deixa a arte em x = 0).
- Cels vazias continuam vazias; as outras viram imagens do tamanho novo.
- Escala: `QImage::scaled(..., Qt::FastTransformation)` (vizinho mais próximo).
- Fora do escopo: reamostragem suave, recortar pela seleção, tamanho por camada.

## Para quem constrói

Nomes de arquivos, testes e a ordem das tarefas ficam no plano.

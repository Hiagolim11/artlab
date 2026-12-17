# Exportar por tag — design curto

**Pedido do dono:** "Continue" sobre a lista de sugestões; item 3: **exportar por tag**. Com as tags
de animação (andar, pular, atacar), o jogo quase sempre quer um arquivo por animação, ou só uma delas,
sem acertar o intervalo de quadros na mão.

## O que a pessoa vê

No diálogo **Exportar**, a linha **Quadros** ganha uma lista antes dos números:

- **Intervalo** (padrão): como hoje, de/até.
- **Tag: andar (1–4)**, uma por tag: exporta só os quadros da tag; de/até mostram o intervalo e
  ficam travados.
- **Cada tag num arquivo**: um arquivo por tag, com o nome da tag no fim do nome escolhido:
  `heroi.png` → `heroi_andar.png`, `heroi_pular.png`… (a spritesheet leva o `.json` de cada uma; os
  PNGs soltos ficam `heroi_andar_000.png`…). O texto do tamanho diz quantos arquivos saem.
- Sprite sem tags: a lista só tem "Intervalo" e fica desligada.
- Barra de status: "Exportado: 3 arquivos (heroi_andar.png … heroi_pular.png)".

## Abordagens

1. **Escolha na linha Quadros + exportação por tag no núcleo (escolhida):** reaproveita os três
   exportadores; o núcleo só calcula os quadros e o nome de cada tag.
2. Item novo no menu "Exportar tags…" com diálogo próprio: duplica escala, camadas, disposição.
   Descartada.
3. Só o JSON com as tags (já existe): não separa os arquivos, que é o pedido. Descartada.

## Regras

- GIF de uma tag toca no sentido da tag (ao contrário, vai e volta: 1, 2, 3, 2), como a prévia.
  Spritesheet e PNGs soltos ficam na ordem dos quadros (o sentido vai no JSON, como hoje).
- Nome do arquivo: letras (com acento) e números da tag ficam; o resto vira "_"; vazio vira "tag".
  Duas tags com o mesmo nome: a segunda ganha "_2".
- Cada tag é conferida contra os limites de tamanho antes de gravar qualquer arquivo; se uma falhar,
  nada é gravado e a mensagem diz qual tag.
- A escolha (intervalo, tag, cada tag) é lembrada para a próxima exportação da sessão, como o resto;
  se a tag sumiu, volta para Intervalo.
- Não-metas: escolher quais tags entram, pasta por tag, exportar camadas separadas.

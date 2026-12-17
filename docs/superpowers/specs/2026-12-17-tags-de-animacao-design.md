# Tags de animação — design curto

Segundo item da lista aprovada. Um sprite de jogo costuma ter várias animações na mesma linha de
quadros (parado, andar, ataque). Hoje não há como marcar onde cada uma começa e termina, nem tocar só
uma delas, e o JSON exportado não diz isso ao motor do jogo.

## O que o dono vê

- **Faixa de tags** em cima dos números dos quadros, no painel Quadros: cada tag é uma barra colorida
  com o nome, do primeiro ao último quadro dela.
- **Quadro › Nova tag…** cria uma tag nos quadros selecionados (do menor ao maior; Shift+clique nos
  números seleciona vários). O diálogo pede nome, cor e sentido: **Para frente**, **Ao contrário** ou
  **Vai e volta**.
- **Clicar numa barra** abre o mesmo diálogo para editar, com o botão **Apagar tag**.
- **Prévia**: uma lista "Tocar: Tudo / <tags>" toca só a tag escolhida, no sentido dela.
- **Salvar**: as tags ficam no `.pxa`.
- **Exportar spritesheet**: o `.json` ganha `meta.frameTags`, no formato do Aseprite
  (`{"name","from","to","direction","color"}`), que os importadores de Unity, Godot e outros já leem.
  Com um intervalo de quadros, as tags são recortadas e renumeradas para os quadros exportados.
- Criar, editar e apagar tags entram no Desfazer.

## Regras

- Tags não se sobrepõem: criar ou mover uma tag para quadros que já têm outra é recusado com aviso
  ("Esses quadros já têm a tag \"andar\"."). Minha escolha: as animações de um jogo raramente dividem
  quadros, e uma faixa só fica legível.
- Nome vazio vira "Tag N".
- Quadros novos dentro de uma tag (ou logo depois do último quadro dela) a aumentam; apagar quadros a
  diminui, e a tag some quando fica sem quadros; mover um quadro não muda as faixas (a tag marca
  posições).
- Vai e volta toca de ida e volta sem repetir as pontas: 2, 3, 4, 3, 2, 3, 4…

## Abordagens consideradas

1. **Tags dentro do retrato de estrutura do sprite (escolhida).** O desfazer das operações de quadro
   já troca retratos de camadas e quadros; com as tags no mesmo retrato, apagar um quadro e desfazer
   devolve as tags certas sem código extra.
2. Tags numa lista à parte com comando próprio: cada operação de quadro teria de empilhar dois
   comandos e manter os dois em sincronia.
3. Tags só na exportação (um campo no diálogo Exportar): resolve o JSON, mas não a prévia nem a
   organização do projeto.

## Fora do escopo

Tags sobrepostas, exportar uma tag como arquivo separado, tocar a tag no canvas (o canvas continua
tocando todos os quadros), o sentido "vai e volta ao contrário".

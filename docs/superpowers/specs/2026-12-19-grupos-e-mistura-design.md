# Grupos de camadas e modos de mistura — design curto

## Intenção
Sprites de jogo crescem em camadas (corpo, braço, arma, sombra, brilho). Grupos deixam esconder, travar e mover várias de
uma vez e arrumar o painel; modos de mistura deixam pintar sombra e luz em camadas próprias (Multiplicar, Tela,
Sobrepor…) sem estragar as cores de base.

## Objetivos
- **Modo de mistura por camada** no painel Camadas (caixa ao lado da opacidade): Normal, Multiplicar, Tela, Sobrepor,
  Escurecer, Clarear, Subexposição de cor, Superexposição de cor, Luz forte, Luz suave, Diferença, Exclusão, Adição.
  Vale no editor, na prévia, na exportação e ao mesclar abaixo. Um passo de desfazer ("Modo de mistura").
- **Grupos de um nível**: botão **Agrupar** põe a camada atual num grupo novo ("Grupo N", passo "Novo grupo"). O grupo é
  uma linha no painel e na timeline, acima das camadas dele, que aparecem recuadas.
  - Esconder, travar, opacidade e modo de mistura do grupo valem para o conjunto: as camadas do grupo são juntadas
    primeiro e o resultado entra na imagem com a opacidade e o modo do grupo.
  - Não se pinta na linha do grupo.
  - A setinha da linha do grupo recolhe/expande as camadas dele no painel (estado só da tela, não vai pro arquivo).
  - Subir/Descer: uma camada entra no grupo ao passar pela borda dele e sai do mesmo jeito; o grupo se move inteiro e
    pula outro grupo em vez de entrar nele. Arrastar na lista segue as mesmas regras.
  - Apagar o grupo desfaz o grupo e mantém as camadas. Duplicar o grupo duplica as camadas dele. Nova camada com o
    grupo selecionado entra no topo do grupo. Mesclar abaixo só entre camadas do mesmo grupo (ou ambas fora).
- `.pxa`: "blend" (texto) quando não é Normal; "group": true na linha do grupo e "groupId" no grupo e nas camadas dele.
  Versões antigas abrem com o grupo como uma camada vazia.

## Não objetivos
Grupos dentro de grupos, recolher na timeline, modos de cor/matiz/saturação (não separáveis), modo "atravessar".

## Abordagens
1. **Grupo como uma linha da lista de camadas (escolhida):** a lista continua plana; a linha do grupo não tem pixels e
   as camadas dele são as que estão logo abaixo com o mesmo número de grupo. O resto do programa continua indexando
   camadas como hoje.
2. Árvore de camadas: certo para aninhar, mas muda cada lugar que percorre camadas (timeline, cels, arquivo, desfazer).
3. Só um rótulo de grupo por camada, sem linha própria: não dá opacidade/modo do grupo nem um lugar para esconder tudo.

## Decisões
- Modos pelos modos de composição do Qt (fórmulas W3C), na composição e no mesclar.
- O número do grupo é estável (não muda ao mover), então o painel guarda os recolhidos por número.
- Uma camada com número de grupo que não está logo abaixo do grupo dela vira camada solta (o arquivo nunca quebra).

## Fica para quem implementa
Nomes internos, desenho da setinha e do recuo, textos de status.

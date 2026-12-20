# Estúdio de Animação (esqueleto + IA do PixelLab)

Data: 2026-12-20. Pedido do dono: "Faça as duas opções… marcar o esqueleto no sprite, e também utiliza a API key
do Pixel Lab… cada usuário vai ter que usar a própria API key… Integra isso tudo e cria uma área só para isso."

## Intenção

O dono quer que o ArtLab anime sozinho, como o PixelLab: ele joga **um sprite** do personagem pronto, escolhe
uma ação pronta (andar, correr, atacar, rolar, esquivar…) ou escreve um texto, e recebe a animação na linha do
tempo para retocar e usar nos jogos (Godot). O ArtLab é público: qualquer pessoa deve conseguir usar as ações
prontas **sem conta, sem chave e sem internet**; a IA é opcional, com a chave e o plano do PixelLab de cada um.

Sucesso: ele abre o guerreiro, entra no Estúdio de Animação, clica em **Esqueleto padrão**, arruma duas ou três
juntas, escolhe **Andar** e clica em **Gerar aqui**: em segundos aparece uma tomada de 8 quadros andando; clica
em **Adicionar ao projeto** e a animação entra como quadros novos com a tag `andar`. Com a chave colada nas
Preferências, escreve "casting a fire spell", vê "≈ 1 geração", confirma e, um ou dois minutos depois, recebe a
tomada da IA, já com as cores do sprite.

Anti-objetivos:
- gastar geração do plano sem a pessoa ver o custo e clicar;
- mandar a chave para qualquer lugar além de `api.pixellab.ai`, gravá-la no `.pxa` ou em log;
- mexer nos quadros que já existem (o Estúdio só **acrescenta**);
- o ArtLab passar a depender de internet ou de chave para qualquer coisa que já fazia.

## Abordagens consideradas

1. **Esqueleto local + IA do PixelLab com a chave de cada um, numa área própria** (escolhida pelo dono).
2. IA rodando no computador da pessoa (Wan 2.2 via stable-diffusion.cpp): sem chave, mas exige placa de vídeo
   de 8–16 GB, baixa vários GB, leva minutos e não é feita para pixel art. Fica para depois, como outro serviço.
3. Servidor do dono no meio: ninguém precisa de chave, mas o dono paga tudo e precisa de contas, limites e
   cobrança. Descartada.

## A área: Estúdio de Animação

Um modo da janela, ao lado do modo de desenho: botões **Desenhar | Animar** no alto da janela, menu
**Janela › Estúdio de Animação** e atalho **F6** (configurável, como os outros). Entrar no Estúdio troca o
canvas e os painéis de desenho pela tela abaixo; voltar devolve tudo como estava (painéis e zoom). Trabalha sobre
o documento aberto. No modo toque abre como página cheia, sem gestos especiais (as juntas se arrastam com o dedo).

```
 [Desenhar] [Animar]                                           PixelLab: 38 gerações   [⚙ Chave…]
┌─ Esqueleto ───────────────────────┐┌─ Prévia ─────────────┐┌─ Ações ──────────────────────────┐
│ Quadro base [1]  Vista [Lado ▾]    ││                      ││ Prontas:                          │
│ A arte olha para [Direita ▾]       ││  (tomada tocando)    ││  Parado  Andar   Correr  Pular    │
│                                    ││                      ││  Atacar  Rolar   Esquivar         │
│  sprite ampliado, juntas por cima, ││  ▶  ❚❚   8 quadros   ││  Levar dano  Morrer  Comemorar    │
│  partes coloridas (liga/desliga)   ││  Fundo [xadrez ▾]    ││  Minhas ações ▾                   │
│                                    │└──────────────────────┘│ Quadros [8]  ms [100]             │
│ [Esqueleto padrão] [Detectar (IA)] │                        │ Intensidade ───●───               │
│ Mover junta | Pintar parte [▾] |   │                        │ [Gerar aqui — grátis]             │
│ Apagar parte | Mostrar partes ☑    │                        │ [Gerar com IA — ≈ 3 gerações]     │
└────────────────────────────────────┘                        │ Texto livre (IA):                 │
                                                              │ [casting a fire spell         ]   │
                                                              │ Quadros [8] Modelo [v3 ▾] [Gerar] │
                                                              │ Pose livre…                        │
                                                              └───────────────────────────────────┘
┌─ Tomadas ─────────────────────────────────────────────────────────────────────────────────────┐
│ [andar · local · 8q] [andar · IA · 8q] [magia · IA · 8q]  …   [Adicionar ao projeto] [Apagar]   │
└───────────────────────────────────────────────────────────────────────────────────────────────┘
```

- **Quadro base**: a pose de partida é a composição das camadas visíveis desse quadro (como na exportação; a
  camada de referência fica de fora). Quadro vazio: os botões de gerar ficam desligados com o motivo.
- **Vista**: Lado ou Frente. **A arte olha para**: Direita ou Esquerda (só na vista de lado).
- **Tomadas**: cada geração vira uma tomada (nome da ação, origem local/IA, quadros). A selecionada toca na
  Prévia. Ficam na memória enquanto o documento está aberto; fechar o documento ou o programa com tomadas não
  adicionadas pede confirmação. **Gerar de novo** numa tomada da IA usa outra semente.
- **Adicionar ao projeto** (um passo só de desfazer, "Adicionar animação 'andar'"): quadros novos no fim da linha
  do tempo, com a duração da tomada; a imagem vai para a camada atual se ela for de pixels, senão para uma camada
  nova "Animação"; as outras camadas ficam vazias nesses quadros; cria a tag com o nome da ação (sem acento,
  minúsculas; se já existir, `andar_2`…). Depois de adicionar, a tomada sai da lista.

## Esqueleto

- **As 18 juntas humanas do PixelLab**, com os mesmos rótulos (NOSE, NECK, RIGHT/LEFT SHOULDER, ELBOW, ARM =
  pulso, HIP, KNEE, LEG = tornozelo, EYE, EAR), mostradas em português (nariz, pescoço, ombro dir., …). "Direito"
  é o do personagem (na vista de frente fica à esquerda de quem olha); o lado direito é desenhado em uma cor, o
  esquerdo em outra. Usar as mesmas 18 permite mandar o esqueleto para a IA sem conversão.
- **Esqueleto padrão**: põe as juntas pelas proporções de um corpo humano dentro do retângulo dos pixels opacos
  do quadro base, com um molde para cada vista. **Detectar (IA)** usa `POST /v2/estimate-skeleton` (0,1 geração,
  confirmação de custo) e põe as juntas onde a IA achou.
- **Mover junta**: arrasta uma junta (encaixa no centro do pixel).
- **Partes**: cabeça, tronco, braço e antebraço (com a mão) de cada lado, coxa e canela (com o pé) de cada lado,
  e **item** (arma ou objeto na mão; escolhe-se a mão). Ao pôr ou mover juntas, cada pixel opaco que ainda não foi
  pintado à mão vai para o osso mais perto; **Pintar parte** e **Apagar parte** corrigem à mão (pincel de 1–8 px),
  e o que foi pintado à mão fica. **Mostrar partes** pinta cada parte com uma cor translúcida.
- **Ordem de desenho**: na vista de lado, o braço e a perna do lado de longe ficam atrás do tronco; o item fica na
  frente ou atrás (escolha da pessoa). As ações podem trocar a ordem quadro a quadro.
- Mover juntas e pintar partes entram no desfazer do documento. O esqueleto (juntas, partes, quadro base, vista,
  lado, mão do item) é salvo no `.pxa` numa chave nova; o formato continua na versão 1 (versões antigas abrem o
  arquivo e ignoram o esqueleto). Projetos sem esqueleto não mudam em nada.

## Ações prontas (locais, grátis)

- **Motor de pose**: cada osso gira em torno da junta de cima (cinemática direta): o tronco em relação ao mundo
  (com deslocamento e giro do corpo inteiro), cabeça, braços e coxas em relação ao tronco, antebraço em relação ao
  braço, canela em relação à coxa, item preso ao antebraço. Cada parte é girada com o RotSprite que o ArtLab já
  tem (não cria cores novas) e colada na posição nova, na ordem de desenho do quadro.
- **Sem buracos**: nas juntas não pode abrir fresta até 90° de giro (cada parte leva um disco pequeno de pixels
  em volta da junta de cima); onde uma parte saiu de cima de outra, o buraco é preenchido com as cores vizinhas
  da parte de baixo. **Contorno**: "manter" (padrão) ou "refazer" com a cor escolhida, usando o contorno automático.
- **Ações**: Parado, Andar, Correr, Pular, Atacar, Rolar, Esquivar, Levar dano, Morrer, Comemorar, cada uma com
  versão de lado e de frente. São arquivos de dados (JSON) embutidos no programa: quadros-chave em tempo 0–1 com o
  ângulo de cada osso relativo ao pai, o deslocamento do corpo (em fração da altura, para valer em qualquer
  tamanho), o giro do corpo, a ordem de desenho e se repete (laço). As ações são escritas para a arte olhando à
  direita; com a arte olhando à esquerda, o Estúdio espelha os ângulos.
- **Parâmetros**: quadros (2–24; cada ação sugere um número), duração por quadro, intensidade (50–150%: escala o
  quanto os ossos se afastam da pose neutra da ação). Os ângulos das ações substituem os da pose base; o tamanho
  dos ossos é sempre o da arte, então as proporções do personagem ficam.
- Se a animação sai da tela (ex.: Pular), a tomada mostra um aviso com o caminho para **Sprite › Tamanho da tela**.
- **Gerar com IA** numa ação pronta: manda o quadro base, o esqueleto dele e o esqueleto de cada quadro da ação
  para `POST /v2/animate-with-skeleton-v3` (3–15 quadros; 2–4 gerações, mostradas antes). A IA redesenha seguindo
  o movimento, com capa, giro e detalhes que o recorte não faz. Esse pedido exige a **descrição do personagem**
  (campo "Como ele é", em inglês, ex.: "horned knight in black armor with a red cape"), salva junto com o
  esqueleto. Vista e direção mandadas: Lado olhando à direita = `side`/`east`; à esquerda = `side`/`west`;
  Frente = `low top-down`/`south`.

## Pose livre (local)

**Pose livre…** abre, no lugar da lista de ações, uma faixa de quadros-chave: escolhe-se um quadro-chave e
arrastam-se as juntas (cada arrasto gira o osso que termina nela, sem mudar o tamanho dele); o Estúdio preenche os
quadros do meio suavizando os ângulos. **Gerar aqui** cria a tomada; **Salvar como ação** guarda nas **Minhas
ações** (um JSON por ação na pasta de dados do ArtLab, no mesmo formato das prontas), que aparecem para todos os
projetos e também podem ir para a IA.

## IA do PixelLab (opcional, chave de cada um)

- **Chave**: Preferências › IA (e o botão **Chave…** do Estúdio): campo para colar, **Testar** (chama
  `GET /v2/balance` e mostra as gerações que restam) e **Esquecer chave**. Fica no cofre de senhas do sistema
  (Windows: Gerenciador de Credenciais; macOS: Chaves; Linux: Secret Service), pela biblioteca QtKeychain (BSD-3,
  incluída em `third_party` como o miniz). Sem cofre disponível, a chave vale só até fechar o programa, com aviso.
  Vai só em `Authorization: Bearer` para `https://api.pixellab.ai`. Nunca no `.pxa`, na recuperação ou em log.
- Sem chave, o saldo no alto do Estúdio some e os botões de IA mostram "Cole sua chave do PixelLab em Preferências › IA" e o resto funciona igual.
- **Texto livre**: o texto vai como ação para `POST /v2/animate-with-text-v3` (4–16 quadros, pares). Modelo
  alternativo: **PixMiniMax** (`POST /v2/animate-pixminimax`, 4–40 quadros, múltiplos de 4). Opção **Melhorar o
  texto** (o `enhance_prompt` do PixelLab). Com uma ação pronta escolhida e o texto vazio, usa o nome dela em
  inglês ("walking", "running", "sword attack", "rolling", …).
- **Tradução para o inglês** (pedido do dono: "faça o nosso programa traduzir do português para o inglês antes de
  enviar"): a pessoa escreve em português e o ArtLab traduz sozinho, **sem internet e sem outra chave**, com um
  tradutor embutido feito para frases de animação: um glossário (arquivo de dados que cresce sem mexer no código)
  de verbos de movimento em todas as formas usadas em pedidos (andar, andando, anda…), partes do corpo, armas,
  elementos, direções e jeitos ("de cima para baixo", "bola de fogo", "levar dano"…), artigos, preposições e a
  troca de ordem substantivo + adjetivo ("espada grande" → "big sword"). Embaixo do campo aparece, enquanto se
  digita, **"Vai para o PixelLab assim:"** com o inglês num campo editável (o que estiver nele é o que vai); se o
  dono mexer no inglês, ele não é mais sobrescrito até o texto em português mudar. Palavras que o tradutor não
  conhece ficam como estão e aparecem num aviso ("Não sei traduzir: …"). Texto já em inglês passa igual.
  Com **Melhorar o texto** ligado, o PixelLab ainda reescreve o inglês numa descrição de movimento mais rica.
- **Tamanho**: manda só o retângulo do personagem com uma margem para o movimento (no máximo 256×256 e o limite de
  pixels de cada modelo); o resultado volta para a mesma posição na tela. Personagem maior que isso: IA desligada
  com o motivo.
- **Cores**: "Prender às cores do sprite" (ligado por padrão) troca cada pixel do resultado pela cor mais perto da
  paleta do sprite; fundo transparente sempre.
- **Custo**: antes de cada pedido, uma confirmação com o custo estimado (tabela do PixelLab quando ela é
  publicada; senão "o PixelLab informa ao terminar") e o saldo; caixa "não perguntar de novo nesta sessão". Ao
  terminar, a tomada mostra o que foi cobrado (campo `usage`) e o saldo é atualizado.
- **Andamento**: os pedidos de animação são tarefas em segundo plano: o Estúdio consulta
  `GET /v2/background-jobs/{id}` a cada 3 s, mostra o tempo passado e tem **Cancelar**
  (`DELETE /v2/background-jobs/{id}`). Uma tarefa por vez por documento. Desiste depois de 10 min.
  Sair do Estúdio não para a tarefa; fechar o documento ou o programa com tarefa rodando pergunta se cancela.
- **Erros** em português: chave inválida (401), sem gerações no plano (402), pedido recusado (422, com o motivo
  que o PixelLab mandar), muitas tarefas ao mesmo tempo (429), sem internet ou tempo esgotado.

## Etapas (uma entrega e um merge no main por etapa)

1. **A área + IA por texto**: modo Desenhar/Animar, quadro base, Prévia, Tomadas, Adicionar ao projeto, chave no
   cofre, saldo, texto livre (v3 e PixMiniMax) com a tradução para o inglês, cores presas, custo, andamento, erros.
2. **Esqueleto**: 18 juntas, Esqueleto padrão, Mover junta, partes automáticas, Pintar/Apagar parte, item, salvar
   no `.pxa`, desfazer, Detectar (IA).
3. **Ações prontas**: motor de pose sem buracos, as 10 ações nas duas vistas, parâmetros, Gerar aqui, Gerar com
   IA pelo esqueleto. Exemplos: as ações geradas no mago (lado) e no guerreiro (frente) vão para `exemplos/`.
4. **Pose livre**: quadros-chave, preencher o meio, Salvar como ação, Minhas ações.

## Testes

- Núcleo sem rede: tradutor (frases de exemplo e palavras desconhecidas), molde do esqueleto, partes automáticas, cinemática direta, amostragem das ações, ausência de
  frestas nas juntas, espelhamento, montagem dos pedidos e leitura das respostas do PixelLab (JSON de exemplo),
  troca para a paleta, recorte e recolocação.
- Rede com servidor falso local (o endereço base é configurável, como no Lospec): sucesso, tarefa em andamento,
  falha, cancelamento, 401/402/422/429 e tempo esgotado. Nenhum teste chama o PixelLab de verdade.
- Janela: entrar e sair do Estúdio devolve os painéis; Adicionar ao projeto cria quadros, tag e um passo de
  desfazer; `.pxa` com esqueleto ida e volta; arquivo antigo abre igual.

## Fora deste projeto

IA local no computador, servidor próprio, quadrúpedes e esqueletos personalizados (o PixelLab tem, pode vir
depois), 8 direções, criar personagem do zero com IA, som.

## Decisões minhas (para o dono conferir)

- Nome "Estúdio de Animação", botões Desenhar | Animar e atalho F6.
- A ordem das etapas: a IA por texto vem primeiro porque entrega algo usável mais cedo e testa a parte de rede;
  o esqueleto vem logo depois.
- A chave fica no cofre de senhas do sistema (QtKeychain), não num arquivo de configuração.
- Tomadas só na memória (não vão para o `.pxa`).
- As 10 ações prontas da lista acima (o dono pode pedir mais depois; as Minhas ações cobrem o resto).
- Modelo padrão do texto livre: animate-with-text-v3; PixMiniMax como alternativa.

# ArtLab para Android — design

Data: 2026-12-16. Complementa `2026-12-16-artlab-design.md` (o ArtLab de desktop, já publicado na v0.1.0).

## 1. Intenção e motivo

O dono faz jogos e usa o ArtLab para os sprites. Quer continuar desenhando e animando longe do computador,
no celular ou no tablet, e seguir no PC com o mesmo projeto. Pediu "o mesmo ArtLab, só que com
responsividade a telas de toque e feito para o Android".

Sucesso: abrir no celular um `.pxa` feito no PC, desenhar com o dedo (ou caneta), animar, salvar e
exportar sem passar raiva com botões pequenos ou com a tela que não cabe; e o projeto voltar para o PC
intacto.

## 2. Objetivos, não-objetivos e anti-objetivos

**Objetivos**
- APK para Android 9 ou mais novo (arm64), publicado na mesma Release do GitHub que os pacotes de desktop.
- Interface de toque **responsiva**: se reorganiza conforme o tamanho e a orientação da tela (celular em
  pé, celular deitado, tablet), com alvos de toque grandes.
- Gestos no canvas: um dedo desenha; dois dedos dão zoom (pinça) e movem a vista; toque com dois dedos
  desfaz, com três refaz. Caneta desenha, a ponta de borracha apaga.
- Tudo o que o desktop faz continua possível: ferramentas, seleção, camadas, quadros, prévia, onion skin,
  importar, exportar, paletas, temas, recuperação.
- Arquivos pelo seletor do Android (Drive, Downloads, cartão), para o `.pxa` ir e voltar do PC.
- Compartilhar uma exportação (PNG, GIF) direto para outro app.
- Nunca perder trabalho quando o Android fecha o app em segundo plano.

**Não-objetivos (por enquanto)**
- Play Store (exige conta de desenvolvedor e o formato AAB). Fica para depois.
- Pressão da caneta, novos pincéis ou ferramentas que o desktop não tem.
- Abrir um `.pxa` tocando nele no gerenciador de arquivos ("Abrir com ArtLab"); no v1 abre-se pelo
  menu Abrir.
- iPhone/iPad.

**Anti-objetivos (seria fracasso mesmo funcionando)**
- O desktop mudar sem o dono pedir: a interface clássica continua igual por padrão no Windows e no Linux.
- Projeto salvo no celular não abrir igual no PC (o `.pxa` é o mesmo formato, sem variante "mobile").
- Perder um desenho porque o app foi para segundo plano, o celular girou ou o sistema matou o processo.
- Um gesto de zoom deixar um risco no desenho.

## 3. Restrições

- Mesmo código e mesmo Qt 6.8.3 (Widgets) do desktop; o núcleo (`src/core`) não ganha nada específico
  de Android.
- Android 9 (API 28) ou mais novo, ABI arm64-v8a. Nome do pacote `io.github.hiagolim11.artlab`.
- Sem bibliotecas pesadas novas. Java/JNI só onde o Qt não alcança (compartilhar).
- Os testes continuam rodando no desktop (offscreen) e no CI; o que só existe no aparelho é verificado
  por uma fumaça no emulador do CI e por uma lista de conferência que o dono faz no celular (§8).
- Esta máquina de desenvolvimento compila o APK mas não roda emulador (sem KVM); o emulador roda no CI.

## 4. Abordagens consideradas

| Abordagem | Como | Troca |
|---|---|---|
| **A. Mesmo app Widgets com um modo toque responsivo** (escolhida) | Compilar o ArtLab para Android e dar à janela um segundo arranjo, de toque, que reaproveita os mesmos painéis, ações e núcleo | Um só código, paridade total com o desktop, caminho mais curto. Widgets não têm a "cara" nativa do Android (sem animações do Material), mas o ArtLab já tem visual próprio (temas) |
| B. Interface nova em Qt Quick (QML) sobre o núcleo | Refazer janela, painéis e diálogos em QML | A mais "nativa" ao toque; custa refazer toda a interface das fases 2–5 e manter duas |
| C. Portar a janela de desktop como está | Só compilar e aumentar fontes | A mais barata, mas inutilizável no celular: cinco docks, menus e atalhos de teclado |

O dono aprovou A ("faça o mesmo, só que com responsividade a telas de toque e feito para o Android").

## 5. O que o dono vai ver e fazer

### 5.1 Modo de interface
- Preferências › Aparência ganha **Interface: Automática / Clássica / Toque**. Automática = Toque no
  Android e Clássica no desktop. Vale ao abrir o programa de novo (aviso no próprio campo).
- Com Toque escolhido no Windows (tela de toque, Surface) o desktop também usa o modo toque.

### 5.2 Arranjos responsivos (modo toque)
O arranjo é escolhido pelo tamanho da janela, em pixels lógicos (dp no Android), e refeito ao girar:

```
Em pé (largura < 600)         Deitado (altura < 500)               Tablet (largura ≥ 900 e altura ≥ 600)
┌──────────────────────┐      ┌──┬──────────────────────┬──┐      ┌──┬───────────────────┬────────┐
│☰ herói.pxa• ↶ ↷ ▶    │      │☰ │ herói.pxa•  ↶ ↷ ▶    │  │      │☰ │herói.pxa•  ↶ ↷ ▶  │ paleta │
│                      │      │✏ │                      │■■│      │✏ │                   ├────────┤
│       canvas         │      │⌫ │       canvas         │■■│      │⌫ │      canvas       │Camadas │
│                      │      │▭ │                      │■■│      │▭ │                   │Quadros │
│■■■■■■■■■■■■■■ + ⇄    │      │… │                      │⇄ │      │… │                   │Prévia  │
│✏ ⌫ ▭ ◯ ╱ 🪣 💧 ⬚ ✥ … │      └──┴──────────────────────┴──┘      └──┴───────────────────┴────────┘
│Camadas Quadros Prévia│        painéis abrem de lado, por cima      painéis fixos à direita, em abas
└──────────────────────┘
  painéis abrem por baixo, por cima de parte do canvas
```

- **Em pé**: barra de cima, canvas, faixa da paleta (rola para o lado), fileira de ferramentas (rola
  para o lado), abas de painéis. Um painel aberto sobe por baixo e cobre até 60% da altura; o canvas
  continua visível e usável acima dele; tocar na aba de novo (ou Voltar) fecha.
- **Deitado**: ferramentas numa coluna à esquerda, paleta numa coluna à direita, painéis abrem de lado
  (até 50% da largura).
- **Tablet**: ferramentas à esquerda, coluna fixa à direita com a paleta em cima e os painéis em abas
  (Camadas, Quadros, Prévia, Pincel) embaixo; nada cobre o canvas.
- Qualquer outro tamanho usa o arranjo "em pé".
- Alvos de toque com pelo menos 48 px lógicos; espaço de 8 entre eles.
- Barra de cima: ☰ (menu), nome do arquivo com • quando há alterações, Desfazer, Refazer, Tocar/Pausar.
- Painéis: Camadas, Quadros, Prévia e **Pincel** (tamanho, simetria, pixel-perfect — o mesmo painel de
  opções do desktop). Os painéis são os mesmos widgets do desktop, com linhas e botões maiores no modo toque.

### 5.3 Menu ☰
Um menu de toque com Arquivo (Novo, Abrir, Recentes, Salvar, Salvar como, Importar, Exportar,
Compartilhar), Editar, Ver (Ajustar à tela, 100%, Grade, Onion skin, Tema, Efeitos), Preferências e
Sobre. São as mesmas ações do desktop, com itens de 48 px de altura.

### 5.4 Gestos no canvas
- **Um dedo**: usa a ferramenta atual, como o botão esquerdo do mouse. A cor secundária entra pelo botão
  ⇄ (troca principal e secundária).
- **Dois dedos**: pinça muda o zoom em torno do ponto entre os dedos; arrastar move a vista.
- Se o segundo dedo encosta enquanto o primeiro está desenhando, o traço em andamento é **cancelado**
  (sem entrada no desfazer) e vira gesto. Nunca fica risco de um zoom.
- **Toque com dois dedos** (encostar e soltar em menos de 250 ms, movendo no máximo 10 px) = Desfazer.
  **Toque com três dedos** = Refazer.
- **Caneta**: desenha; a ponta de borracha apaga (como no desktop). Opção **"Desenhar só com a caneta"**
  (Preferências): com ela, um dedo move a vista e não desenha, para apoiar a mão na tela.
- Mouse, roda e teclado continuam funcionando (Chromebook, teclado Bluetooth).

### 5.5 Seleção e conteúdo solto
No desktop, Enter confirma e Esc cancela o conteúdo solto. No toque, enquanto há seleção ou conteúdo
solto aparece uma **barra de contexto** acima das ferramentas: Recortar, Copiar, Colar, Girar 90°,
Espelhar ↔, Espelhar ↕, ✓ Confirmar, ✕ Cancelar.

### 5.6 Cores
O seletor de cor padrão do Qt não cabe num celular em pé. No modo toque, os três lugares que pedem cor
(cores principal/secundária, editar cor da paleta, fundo do sprite novo) abrem um **seletor de toque**:
quadrado de saturação/brilho, barra de matiz, barra de transparência, campo hex, cor antiga × nova,
OK e Cancelar, tudo com alvos de 48 px.

### 5.7 Diálogos
Em telas pequenas os diálogos (Novo sprite, Exportar, Fatiar, Preferências, Sobre) abrem em tela cheia,
com o conteúdo rolando e os botões grandes embaixo. No tablet abrem centralizados como no desktop.

### 5.8 Arquivos no Android
- Abrir, Salvar como, Importar, Exportar e paletas usam o **seletor de arquivos do Android** (Drive,
  Downloads, cartão). O título mostra o nome do arquivo, não o endereço interno.
- Gravar num arquivo do seletor não permite o arquivo temporário + troca que o desktop usa: o ArtLab monta
  o arquivo inteiro na memória e grava de uma vez; a cópia de recuperação segue como rede de segurança.
- Exportações que geram vários arquivos (PNGs separados; spritesheet com JSON) saem, no Android, num
  único `.zip` com esses arquivos.
- **Compartilhar** (menu Arquivo): abre a mesma janela de Exportar, sem campo de arquivo e com o botão
  **Compartilhar** no lugar de Exportar; gera o resultado (vários arquivos viram `.zip`) e abre a folha de
  compartilhamento do Android (Drive, WhatsApp, Discord…).
- Recentes guardam os arquivos do seletor; se o Android não deixar mais abrir um deles, aparece
  "Não consegui abrir. Abra de novo por Abrir…" e ele sai da lista.
- Preferências, temas do usuário e recuperação ficam na pasta privada do app.

### 5.9 Ciclo de vida do app
- Ao ir para segundo plano (trocar de app, apagar a tela): grava a cópia de recuperação **na hora** se
  houver alterações, e pausa reprodução, efeitos e animações do fundo.
- Se o Android matar o app, a próxima abertura oferece restaurar (o mesmo mecanismo do desktop).
- Girar a tela troca o arranjo sem perder nada (zoom, seleção, traço não começado).
- **Voltar** (botão ou gesto): fecha o que estiver aberto (painel, menu, diálogo); sem nada aberto,
  funciona como fechar a janela (pergunta se quer salvar alterações) e sai.

### 5.10 Visual
Os dois temas iguais aos do desktop. No Android os efeitos começam no nível **baixo** (bateria);
o dono muda em Preferências.

## 6. Desempenho esperado
- Aparelho alvo: Android 9+, arm64, 3 GB de RAM. Os mesmos limites de tamanho de projeto do desktop.
- Desenhar sem atraso perceptível num sprite 256×256 com 20 camadas; zoom/pan com dois dedos fluido.
- Abrir/salvar o projeto grande (256×256, 20 camadas, 100 quadros) em até ~3 s num celular médio.

## 7. Distribuição
- `ArtLab-<versão>-android-arm64.apk` na mesma Release, montado pelo workflow Pacotes.
- Assinado com uma **chave própria do ArtLab** guardada como segredo do repositório no GitHub (com uma
  cópia de segurança com o dono: sem ela, versões futuras não instalam por cima). Builds de branch, sem
  a chave, saem assinados com a chave de depuração, só para teste.
- Código da versão para o Android = maior×10000 + menor×100 + correção (0.1.0 → 100).
- Ícone: a caveira do ArtLab sobre o fundo escuro (ícone adaptativo do Android).
- Instalar: baixar o APK da Release no celular e permitir "instalar apps desconhecidos" para o navegador
  ou o app de arquivos. README explica.
- Licenças: no Android não há "pasta licenses"; o Sobre ganha **Licenças…**, que mostra os textos.

## 8. Qualidade
- O modo toque roda no desktop, então quase tudo é testado offscreen com toques simulados (QTest):
  escolha de arranjo por tamanho e ao girar; pinça e arrasto mudam zoom e vista; segundo dedo cancela o
  traço sem deixar pixel nem entrada no desfazer; toque com 2/3 dedos desfaz/refaz; "só a caneta";
  barra de contexto e ✓/✕; seletor de cor de toque; exportação em `.zip`; gravação direta; cópia de
  recuperação ao ir para segundo plano; Voltar fecha o que está aberto.
- CI: monta o APK; fumaça num emulador Android (instala, abre, espera, confere que o processo está vivo e
  que não houve falha fatal no log); anexa o APK na Release em tags.
- Lista que o dono confere no celular na primeira versão: abrir e salvar pelo Drive; exportar PNG e GIF;
  compartilhar; girar a tela no meio de um desenho; trocar de app e voltar; caneta (se tiver).

## 9. Decisões tomadas pelo assistente (o dono pode mudar)
- Breakpoints 600 / 500 / 900×600 e alvo de 48 px (convenções do Android).
- Toque com dois dedos = Desfazer, três = Refazer (como em apps de desenho conhecidos).
- Segundo dedo cancela o traço em andamento.
- Exportações de vários arquivos viram `.zip` no Android.
- Modo de interface só muda ao reabrir o programa.
- Efeitos começam no nível baixo no Android.
- Chave de assinatura como segredo do repositório (criada com autorização do dono quando chegar a hora).
- "Abrir com ArtLab" pelo gerenciador de arquivos e Play Store ficam fora do v1.
- Sem teclas modificadoras no toque: as formas não têm a trava de proporção do Shift no v1.
- No modo toque não há barra de status; o zoom aparece por um instante durante a pinça.
- Compartilhar reaproveita a janela de Exportar (modo compartilhar), em vez de uma janela nova.

## 10. Deixado para quem construir
- Como obter o nome de exibição de um arquivo do seletor e manter a permissão dos Recentes no Qt 6.8.
- Detalhes do modelo de projeto Android do Qt (manifest, gradle, ícone adaptativo, FileProvider para
  compartilhar).
- Imagem do emulador e o critério exato da fumaça no CI.
- Tamanhos exatos de fontes e linhas dos painéis no modo toque, dentro do alvo de 48 px.

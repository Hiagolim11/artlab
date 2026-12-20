# ArtLab

Editor de pixel art e animação para Windows e Linux (Mac no futuro),
feito em C++20 com Qt 6, com dois temas no estilo pixel art dark fantasy:
**Cripta de Pedra** e **Grimório Sangrento**.

- Design: [`docs/superpowers/specs/2026-12-16-artlab-design.md`](docs/superpowers/specs/2026-12-16-artlab-design.md)

## Baixar e instalar

As versões ficam na página **Releases** do repositório.

- **Windows, instalador** — `ArtLab-<versão>-setup-x64.exe`. Instala só para o seu usuário
  (sem pedir administrador), cria o atalho no menu Iniciar e faz os arquivos `.pxa` abrirem no ArtLab.
- **Windows, portátil** — `ArtLab-<versão>-windows-x64.zip`. Descompacte em qualquer pasta e abra
  `ArtLab\artlab.exe`. Não precisa instalar nada (o runtime do Visual C++ já vem junto).
- **Linux** — `ArtLab-<versão>-x86_64.AppImage`. Dê permissão de execução e abra:
  `chmod +x ArtLab-*.AppImage && ./ArtLab-*.AppImage`. Roda em distros com glibc 2.35 ou mais nova
  (Ubuntu 22.04, Debian 12, Fedora 36 em diante).

Para abrir um projeto direto: `artlab caminho/do/projeto.pxa`.

### Tela de toque

Num tablet ou notebook com tela de toque, use o modo **Toque** (Editar › Preferências › Interface,
vale ao abrir de novo): botões do tamanho de um dedo, dois dedos tocando juntos desfazem, três refazem
e a pinça amplia.

### Paletas do Lospec

**Arquivo › Importar paleta do Lospec…** troca a paleta do sprite por uma de
[lospec.com/palette-list](https://lospec.com/palette-list): cole o link da página ou só o nome
(`pico-8`, `sweetie-16`). Precisa de internet e só o nome da paleta é enviado. No Linux, o download usa
o OpenSSL do sistema (já vem nas distros comuns).

### Seleção

Além da **Seleção** retangular (M), a **Varinha mágica** (W) seleciona com um clique a área da cor
clicada (usa **Contíguo** e **Tolerância**, como o Balde) e o **Laço** (Q) seleciona o que você
contornar à mão. Com **Shift** a seleção nova soma à atual; com **Alt**, tira. **Editar › Inverter
seleção** (Ctrl+Shift+I) troca o que está dentro pelo que está fora. Copiar, recortar, apagar, mover,
espelhar, girar, contorno e trocar cor respeitam o formato da seleção.

### Trocar cor

**Imagem › Trocar cor…** (Shift+R) troca uma cor por outra: só na cel atual, em todos os quadros da
camada ou no sprite todo, e só dentro da seleção se houver uma. A **Tolerância** pega também as cores
parecidas (em %, como no Balde; 0 = só a cor exata). Camadas ocultas ou travadas ficam como estão.

### Pincel personalizado

Selecione um pedaço da arte (grama, tijolo, folha, estrela…) e use **Editar › Novo pincel da seleção** (Ctrl+B):
ele vira a ponta do Lápis, com as bordas transparentes cortadas (até 64×64). O Lápis e Linha/Retângulo/Elipse
carimbam o desenho pelo caminho, com simetria e modo ladrilho; a Borracha apaga o formato dele. No painel Pincel,
**Ponta › Personalizada** volta a ele depois de usar outra ponta, e **Pintar com a cor principal** usa só o formato,
na cor principal. O pincel vale até fechar o programa.

### Girar em qualquer ângulo

**Imagem › Girar…** gira a seleção (ou a cel inteira) em qualquer ângulo de −180° a 180° (positivo = horário),
em torno do centro dela, com prévia. O método **RotSprite (suave)** amplia o desenho 8× com Scale2x antes de girar
e volta ao tamanho original: as linhas finas continuam limpas e nenhuma cor nova aparece. **Pixel a pixel** é o giro
simples. O que sai do sprite é cortado e a seleção acompanha o formato girado; múltiplos de 90° são exatos.

### Rampa de cores

**Imagem › Gerar rampa de cores…** (ou o botão **Rampa…** no painel Paleta) monta uma rampa do escuro ao
claro a partir da cor principal, com o "hue shifting" da pixel art: as sombras puxam para o azul e as luzes
para o amarelo, e a saturação cai um pouco nas pontas. Escolha quantas cores (2–16), o giro do matiz, a perda
de saturação e a faixa de claridade, olhando a prévia. **Adicionar** põe no fim da paleta só as cores que ainda
não estão nela (até 256), num passo de desfazer. Com número ímpar a cor base fica no meio; cinza continua cinza.

### Degradê

A ferramenta **Degradê** (Shift+G) preenche arrastando da cor primária (no clique) até a secundária (onde soltar);
o botão direito inverte e Shift trava o ângulo. A área é a do Balde (a cor sob o clique, com **Contíguo** e
**Tolerância**), dentro da seleção se houver. No painel Pincel: **Linear** ou **Radial**, e **Pontilhado** 2×2, 4×4
ou 8×8 (só as duas cores, em padrão ordenado que casa entre um degradê e outro) ou **Suave** (cores intermediárias).

### Camada de referência

**Arquivo › Importar › Imagem de referência…** traz uma imagem (rascunho, arte conceitual, foto) numa camada
de referência: ela aparece nítida no editor em qualquer zoom e em todos os quadros, mas **não é exportada** nem
entra na prévia. Fica no fundo (por trás do desenho) com 60% de opacidade; suba-a no painel Camadas para vê-la
por cima. Não se pinta nela, e o **Conta-gotas** pega a cor dela onde o sprite está vazio.

### Exportar por tag

Em **Arquivo › Exportar…**, o campo **Quadros** escolhe o intervalo, **só uma tag** ou **Cada tag num
arquivo**: com `heroi.png`, sai `heroi_andar.png`, `heroi_pular.png`… (cada spritesheet com o seu
`.json`). No GIF, a tag toca no sentido dela (ao contrário ou vai e volta).

### Atalhos

**Editar › Atalhos de teclado…** lista os comandos dos menus e as ferramentas com o atalho de cada um. Procure
pelo nome ou pela tecla, escolha a linha e aperte a combinação nova; se ela já era de outro comando, passa para
este e o diálogo avisa de onde saiu. **Limpar**, **Padrão** e **Restaurar todos** fazem o que dizem. Os atalhos
ficam salvos para as próximas vezes.

### Grupos e modos de mistura

No painel **Camadas**, a caixa de mistura (ao lado de **Agrupar**) escolhe como a camada se junta com as de
baixo: Multiplicar para sombras, Tela ou Adição para brilhos, Sobrepor para dar contraste, e outros. **Agrupar**
põe a camada atual num grupo: esconder, travar, a opacidade e a mistura do grupo valem para todas as camadas dele,
e a seta da linha do grupo recolhe a lista. O grupo é juntado à parte: uma camada em Multiplicar dentro do grupo
escurece só as camadas do grupo que estão abaixo dela. **Subir**/**Descer** na borda de um grupo fazem a camada entrar ou sair dele; o grupo anda
inteiro. Apagar o grupo desfaz o grupo e mantém as camadas.

### Quadros ligados

Para segurar uma pose ou repetir um quadro num ciclo, use **Quadro › Duplicar quadro ligado**: o quadro novo
usa as mesmas cels do atual, e pintar em um muda o outro. **Quadro › Ligar cels** faz os quadros selecionados
na timeline (na camada atual) usarem a imagem do primeiro; **Desligar cels** dá a cada um a sua cópia. Na
timeline, cels ligadas vizinhas aparecem unidas por um traço. O `.pxa` guarda as ligações e continua abrindo
nas versões antigas (com cópias soltas).

### Slices

Slices são regiões com nome que a engine lê no JSON da spritesheet, no mesmo formato do Aseprite (`meta.slices`).
Selecione a área (ou nada, para o sprite inteiro) e use **Editar › Nova slice da seleção**; **Imagem › Slices…**
edita as que já existem. Em cada slice dá para marcar:

- **9-slice (centro):** o retângulo que estica; as bordas em volta ficam do mesmo tamanho (botões e janelas de
  interface).
- **Pivô:** o ponto de origem do sprite na engine, com posições rápidas como **Base ao centro** (os pés).

**Ver › Slices** mostra ou esconde o contorno, o centro e o pivô no canvas. As slices valem para todos os quadros,
mudam junto com **Tamanho da tela** e **Redimensionar sprite**, e no JSON saem multiplicadas pela escala da
exportação.

### Variações de paleta

Uma variação troca cores do desenho sem mexer nele: o mesmo slime em verde, vermelho e azul, ou o herói com outra
roupa. Em **Imagem › Variações de paleta…** crie uma variação (**Nova** ou **Duplicar**) e, na tabela, clique na
coluna **Na variação** ao lado de cada cor da paleta para escolher a cor que a substitui. **Restaurar** volta a cor
escolhida para a original.

- **Ver › Variação de paleta** mostra uma variação no canvas e na Prévia. É só visual: a pintura e o conta-gotas
  usam as cores reais.
- Em **Exportar**, o campo **Paleta** exporta o original, uma variação ou **Cada variação num arquivo**
  (`slime.png`, `slime_vermelho.png`, `slime_azul.png`…; com **Cada tag**, `slime_vermelho_andar.png`).
- **Imagem › Paleta ligada ao desenho:** com a opção marcada, editar uma cor da paleta (duplo clique) troca essa cor
  em todos os pixels do sprite e nas variações, num passo só de Desfazer.

As variações e a opção ficam salvas no `.pxa`.

### Tamanhos do Novo sprite

**Arquivo › Novo…** tem uma lista de tamanhos prontos em grupos: **Personagens e objetos** (8 a 256 px, quadrados e
altos como 16×32 e 32×64), **Tiles** (8 a 64 px) e **Telas de jogo** (160×144 do Game Boy, 256×224 do SNES,
256×240 do NES, 320×180, 320×240, 384×216, 480×270 e 640×360). **Personalizado** é qualquer tamanho de 1 a 2048
px. O diálogo abre no último tamanho usado.

### Tilemap e autotile

Um tilemap monta mapas com peças (tiles) que se repetem: desenhe a peça uma vez e use em todo lugar.

1. **Tilemap › Nova camada de tilemap…** e escolha o tamanho da peça (8, 16, 24, 32, 48 ou 64 px). O tamanho vale
   para o sprite todo; depois que existem peças ele não muda.
2. No painel **Tileset** (aba ao lado de Camadas), crie peças com **Nova**, com **Da seleção** (copia o canto de
   cima à esquerda da seleção) ou com **Importar…**, que fatia uma imagem e pula as peças transparentes.
3. **Pincel de peça** carimba a peça escolhida em cada célula; o botão direito esvazia. As ferramentas comuns
   (lápis, balde, linha…) desenham direto no mapa: pintar numa célula muda a peça, e todas as células com ela mudam
   juntas. Pixels pintados numa célula vazia não ficam (a barra de status avisa).
4. **Tilemap › Novo terreno…** (nome e cor) cria 15 peças guia e carimba no mapa o molde 4×4 com todas elas.
   Redesenhe as peças por cima, mantendo o terreno nos cantos que a guia mostra.
5. **Pincel de terreno** pinta o terreno escolhido e acerta as bordas sozinho (autotile por cantos); o botão direito
   apaga o terreno e acerta as bordas em volta. Peças soltas e de outro terreno não mudam.

Limites: até 1024 peças e 32 terrenos por sprite. Ligar cels e Mesclar para baixo não valem para camadas de
tilemap, e **Redimensionar sprite** recusa sprites com elas (**Tamanho da tela** funciona e move o mapa em peças
inteiras). Tudo fica salvo no `.pxa`.

**Exportar para o Godot (4.3 ou mais novo):** em **Exportar**, escolha **Godot 4 (tilemap)** e um nome, por exemplo
`fase1.tscn`. Saem três arquivos, que devem ficar juntos na mesma pasta do projeto Godot:

- `fase1_tileset.png`: as peças (cada terreno num bloco 4×4, as outras embaixo; com peças animadas, os outros
  quadros ficam em cópias desse bloco à direita);
- `fase1_tileset.tres`: o TileSet com os terrenos no modo **Match Corners**, pronto para pintar com o terreno no
  Godot também;
- `fase1.tscn`: uma cena com um **TileMapLayer** por camada de tilemap (camada oculta sai com `visible = false`).

#### Peças animadas

Água, tochas e lava: uma peça pode ter de 2 a 16 quadros, e o mapa anima seguindo a linha do tempo.

1. Escolha a peça no painel **Tileset** e clique em **Animar…**; diga quantos quadros ela tem. Os quadros novos
   começam iguais ao último. Para um terreno inteiro, escolha o terreno e use **Animar terreno…**: todas as peças
   dele ganham os mesmos quadros.
2. Se a linha do tempo tiver menos quadros que a peça, o ArtLab acrescenta quadros ligados ao último (as camadas
   comuns ficam iguais neles).
3. No quadro f da linha do tempo, a peça mostra o quadro **f mod N** (N = quadros da peça). Vá ao quadro da linha
   do tempo e pinte a peça no mapa: muda aquele quadro dela, em todas as células com ela. As miniaturas do painel
   mostram o quadro atual e a contagem no canto.
4. **Parar** volta a peça para um quadro só (fica o primeiro). Tudo é desfeito com Ctrl+Z e fica salvo no `.pxa`.

Dica: com peças de contagens diferentes (por exemplo 3 e 4), use na linha do tempo um múltiplo de todas (12) para a
animação recomeçar junta. Cada quadro da peça dura o tempo do quadro correspondente da linha do tempo, e a
exportação para o Godot leva a animação junto (as chaves de animação do TileSet já vêm preenchidas).

### Estúdio de Animação

Uma área só para animar o personagem a partir de um desenho. Entre por **Janela › Estúdio de Animação** (F6) ou
pelo botão **Animar** no canto da barra de menus; **Desenhar** (ou F6 de novo) volta ao editor com os painéis como
estavam.

1. Desenhe o personagem num quadro e escolha esse quadro como **quadro base** (no painel Esqueleto).
2. Clique numa ação pronta (andar, correr, pular, atacar, rolar, esquivar, levar dano, morrer, comemorar, parado)
   ou escreva o que ele faz, em português: "lançando uma bola de fogo". O ArtLab traduz para o inglês sozinho,
   sem internet, e mostra a tradução para você conferir (palavras que ele não conhece aparecem num aviso).
3. **Gerar com IA** mostra quantas gerações vai gastar e pede confirmação. A animação chega como uma **tomada**:
   veja na prévia, gere outra, apague ou clique em **Adicionar ao projeto**. Os quadros novos entram no fim da linha
   do tempo com uma tag com o nome da animação, na camada atual (ou numa camada nova "Animação"), e Ctrl+Z desfaz
   tudo de uma vez. Os quadros que já existiam não mudam.

**Esqueleto.** No painel da esquerda você marca as juntas do personagem no quadro base: escolha a **vista**
(de lado ou de frente) e para onde a arte olha, e clique em **Esqueleto padrão** (um molde nas medidas do
personagem) ou em **Detectar (IA)** (o PixelLab acha as juntas por ≈ 0,1 geração, com confirmação). Depois arraste
cada junta até o lugar certo; passando o mouse aparece o nome dela (ombro dir., joelho esq.…). "Direito" é o do
personagem: de frente, fica à esquerda de quem olha; o lado direito aparece em cores quentes e o esquerdo em frias.
O ArtLab divide os pixels em partes (cabeça, tronco, braço, antebraço, coxa, canela) pelo osso mais perto; onde ele
errar, use **Pintar parte** e **Apagar parte** (volta ao automático). Marque também em que mão fica o item (a espada)
e se ele fica na frente. Editar o esqueleto nunca muda um pixel do desenho, cada mudança entra no Ctrl+Z, e o
esqueleto é salvo no `.pxa` e acompanha o quadro base quando você insere, apaga ou move quadros, muda o tamanho da
tela ou redimensiona o sprite.

A IA é a do [PixelLab](https://www.pixellab.ai): cada pessoa usa a própria conta. Cole a chave da API em
**Editar › Preferências… › IA** (ou no botão **Chave…** do Estúdio) e use **Testar** para ver quantas gerações
restam. As gerações saem do plano da sua conta. A chave fica no cofre de senhas do sistema (Gerenciador de
Credenciais no Windows, Chaves no macOS, Secret Service ou KWallet no Linux) e só é enviada ao PixelLab; ela
nunca vai para o `.pxa`. Sem chave ou sem internet, o resto do ArtLab funciona igual.

## Exemplo

Em [`exemplos/mago`](exemplos/mago) (de lado, parado e ataque com espada) e
[`exemplos/guerreiro`](exemplos/guerreiro) (de frente, com oito animações: parado, andar, correr, guarda, ataque,
bloqueio, especial e vitória) há dois personagens dark fantasy: o projeto `.pxa` para abrir no ArtLab, os GIFs e a
spritesheet com JSON para usar no jogo.

![Mago](exemplos/mago/mago_vitrine.gif) ![Guerreiro](exemplos/guerreiro/guerreiro_vitrine.gif)

## Compilar

Precisa de CMake 3.25+, Ninja, um compilador C++20 (GCC 11+, MSVC 2022) e Qt 6.8. No Linux, também da
libsecret (`sudo apt install libsecret-1-dev`), usada pelo cofre da chave do PixelLab.

```bash
export QT_ROOT=~/Qt/6.8.3/gcc_64      # pasta do Qt
cmake --preset dev && cmake --build --preset dev && ctest --preset dev        # desenvolvimento
cmake --preset release && cmake --build --preset release                      # versão otimizada
```

Pacotes na própria máquina:

- Linux: `packaging/linux/make-appimage.sh build/release dist`
- Windows (no prompt do MSVC, com o Inno Setup 6): `packaging/windows/make-packages.ps1 -BuildDir build/release -OutDir dist`

## Gerar uma versão

1. Suba a versão em `CMakeLists.txt` (`project(ArtLab VERSION x.y.z …)`) e faça o commit no `main`.
2. Crie a tag de um destes jeitos:
   - pelo git: `git tag vx.y.z && git push origin vx.y.z`;
   - pelo site (dá no navegador do celular): **Releases › Draft a new release**, em "Choose a tag"
     digite `vx.y.z` e escolha "Create new tag on publish" (alvo `main`), título `ArtLab x.y.z`,
     e **Publish release**.
3. O workflow **Pacotes** compila, testa, monta os três pacotes, confere que cada um abre e
   publica-os na release `vx.y.z` (cria a release se ela ainda não existir). Leva uns 15 minutos.
   Se a tag não bater com a versão do `CMakeLists.txt`, nenhum pacote é publicado.
4. Se essa rodada falhar, dá para refazer sem mexer na tag: **Actions › Pacotes › Run workflow**,
   branch `main`, campo **tag** = `vx.y.z`. Ela monta os pacotes do código da tag e anexa na release.

## Mac depois

O código e o CMake já estão prontos para o Mac (`MACOSX_BUNDLE` e o deploy do Qt pelo `cmake --install`).
Para publicar: descomentar a entrada `macOS` em `.github/workflows/package.yml`, gerar um `artlab.icns`,
montar o `.dmg` e assinar/notarizar o app com uma conta de desenvolvedor da Apple.

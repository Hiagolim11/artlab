# Importar paleta do Lospec — design curto

**Pedido do dono:** item 6 da lista ("siga nessa ordem"): trazer uma paleta do Lospec pelo nome
(slug), pelo endereço `https://lospec.com/palette-list/{slug}.json`.

## O que a pessoa vê

- **Arquivo › Importar paleta do Lospec…**, logo abaixo de "Importar paleta…". Abre um diálogo com um
  campo "Nome ou link da paleta" (aceita `pico-8`, `PICO-8` ou o link da página
  `https://lospec.com/palette-list/pico-8`) e um texto de ajuda. "Importar" fica desligado enquanto o
  campo não for um nome válido.
- Ao importar, a barra de status mostra "Baixando a paleta "pico-8" do Lospec…". Quando chega, a
  paleta do sprite é trocada (um passo de Desfazer, "Importar paleta do Lospec") e a barra mostra
  "Paleta "PICO-8" importada (16 cores)".
- Erros em mensagem, sem travar a janela: paleta que não existe ("Não achei a paleta "x" no Lospec."),
  sem internet ou demora de mais de 15 s ("Não foi possível falar com o Lospec. Verifique a
  internet."), resposta estranha ("O Lospec mandou uma paleta que o ArtLab não entendeu."), mais de
  256 cores (a mesma mensagem dos arquivos de paleta).
- Trocar de documento (novo, abrir) durante o download cancela o download.

## Abordagens

1. **Qt Network (`QNetworkAccessManager`) (escolhida):** já vem no Qt usado no build e os scripts de
   pacote (windeployqt, plugin Qt do linuxdeploy) já levam o módulo e os plugins de TLS. Assíncrono:
   a janela não congela.
2. Chamar `curl` como programa externo: depende do sistema e complica erros. Descartada.
3. Só aceitar o arquivo `.hex` baixado à mão (já existe): não é o pedido. Descartada.

## Regras

- Nome válido: letras minúsculas, números e hífen (`[a-z0-9-]+`), depois de tirar espaços, o
  prefixo do link, uma barra final e `.json`/`.hex`; maiúsculas viram minúsculas.
- Cores: o campo `colors` do JSON, cada uma `rrggbb` (com ou sem `#`), opacas; nome vem de `name`.
- A requisição não manda nada além do nome da paleta; User-Agent "ArtLab/<versão>".
- Não-metas: busca/lista de paletas do Lospec, prévia antes de importar, misturar com a paleta atual.

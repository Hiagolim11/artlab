# Atalhos personalizáveis — design curto

## Intenção
Quem vem do Aseprite, do Photoshop ou tem a mão acostumada quer as próprias teclas. Hoje os atalhos são fixos.

## Objetivos
- **Editar › Atalhos de teclado…** abre uma lista de todos os comandos dos menus e das ferramentas
  ("Arquivo › Novo…", "Ferramentas › Lápis"…) com o atalho de cada um, e uma caixa de busca que filtra pelo nome ou
  pelo atalho.
- Escolher uma linha e apertar a combinação no campo de atalho troca o atalho. **Limpar** tira; **Padrão** volta o da
  linha; **Restaurar todos** volta tudo.
- Se a combinação já é de outro comando, ela passa para o novo e o outro fica sem; o diálogo avisa
  ("Tirado de Editar › Copiar").
- **Aplicar** vale na hora e fica salvo para as próximas vezes; **Cancelar** não muda nada. Só os atalhos diferentes do
  padrão vão para as configurações.
- As dicas das ferramentas mostram o atalho atual ("Lápis (B)").

## Não objetivos
Atalhos de duas combinações seguidas, importar/exportar o mapa de teclas, atalhos para os botões dos painéis.

## Abordagens
1. **Registro montado dos menus (escolhida):** depois de criar os menus, a janela percorre as ações (menos a lista de
   recentes) e as ferramentas, e cada uma ganha um identificador legível ("Arquivo › Novo…"); o padrão é o atalho
   que a ação tinha. Nada muda no jeito de criar ações.
2. Tabela fixa de comandos: tudo num lugar só, mas duplica cada ação e esquece as novas.
3. Arquivo de mapa de teclas editável à mão: poderoso, mas sem interface para quem não quer editar arquivo.

## Decisões
- O identificador é o caminho do menu, então renomear um item no futuro faz o atalho personalizado dele voltar ao padrão.
- Uma combinação por atalho (o campo aceita uma só). Ações com dois atalhos padrão (Refazer, Tocar) mostram os dois
  e, ao trocar, ficam com o novo.

## Fica para quem implementa
Nomes internos, layout do diálogo, textos de status.

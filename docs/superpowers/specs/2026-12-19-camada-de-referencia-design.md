# Camada de referência — design curto

## Intenção
Trazer uma imagem (rascunho, arte conceitual, foto, sprite de outro jogo) para desenhar por cima ou do lado,
vendo-a no editor sem que ela vá para o jogo: não entra na exportação nem na prévia.

## Objetivos
- **Arquivo › Importar › Imagem de referência…** cria uma camada de referência com a imagem.
- A imagem fica na resolução dela (até 4096 px de lado; maior é reduzida), ajustada ao sprite sem distorcer e
  centralizada, e é desenhada suave no zoom atual: num sprite 32×32 em 800% a foto aparece com detalhe.
- Vale em todos os quadros, sem custar memória por quadro.
- Visível/oculta e opacidade como qualquer camada; não se pinta nela (é não editável).
- Abaixo de todas as camadas normais aparece por trás do desenho; em qualquer outra posição, por cima.
- O conta-gotas pega a cor da referência onde o sprite está vazio.
- Fica salva no `.pxa` (e na recuperação); arquivos antigos abrem como antes.

## Não objetivos
Mover, escalar ou girar a referência à mão; referência diferente por quadro; transformar referência em camada normal.

## Abordagens
1. **Imagem na própria camada (escolhida):** `LayerInfo` guarda a imagem; as cels da camada ficam vazias. Não pesa por
   quadro e mantém a resolução. Custo: o canvas desenha a referência à parte (antes ou depois do composto).
2. Imagem reduzida ao tamanho do sprite em cada cel: reaproveita tudo, mas num sprite pequeno a referência vira borrão
   e custa uma cel por quadro no limite de memória e no arquivo.
3. Imagem como fundo do canvas (fora das camadas): simples, mas sem ordem, opacidade ou visibilidade de camada.

## Decisões
- Nova camada de referência entra no fundo (índice 0), opacidade 60%, nome = nome do arquivo; a camada atual continua a
  mesma. Um passo de desfazer: "Nova camada de referência".
- `Mesclar abaixo` recusa quando uma das duas é referência.
- `.pxa`: a camada ganha `"reference": "refs/<camada>.png"`; o tamanho é conferido antes de decodificar.
- Painel Camadas: nome em itálico e dica "Camada de referência: aparece só no editor; não é exportada".

## Fica para quem implementa
Os nomes internos, o filtro de formatos de imagem (os que o Qt lê) e as mensagens de erro, em pt-BR.

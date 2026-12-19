# Gerador de rampa — design curto

## Intenção
Montar paletas de pixel art do jeito que os artistas fazem: a partir de uma cor base, uma rampa do escuro ao claro
com "hue shifting" (as sombras puxam para tons frios, as luzes para tons quentes) e saturação mais alta no meio,
em vez de só escurecer e clarear a mesma cor.

## Objetivos
- **Imagem › Gerar rampa de cores…** (e um botão **Rampa…** no painel Paleta, fora do modo toque) abre um diálogo com:
  cor base (começa na cor primária), número de cores (2–16, padrão 5), giro de matiz (0–90°, padrão 20°), perda de
  saturação nas pontas (0–50%, padrão 10%) e faixa de luminosidade (20–95%, padrão 70%), com a prévia da rampa ao vivo.
- **Adicionar** põe as cores no fim da paleta num passo de desfazer "Adicionar rampa", sem repetir cores que já estão nela
  e sem passar de 256; a barra de status diz quantas entraram.
- Com número ímpar a cor base fica exatamente no meio; cinza continua cinza.

## Não objetivos
Rampas entre duas cores escolhidas, edição cor a cor no diálogo, salvar predefinições.

## Abordagens
1. **HSL com alvo de matiz (escolhida):** escurecer gira a matiz em direção ao azul (240°), clarear em direção ao amarelo
   (60°), pelo caminho mais curto, proporcional à distância do meio. Simples, previsível, dá rampas "de pixel art".
2. Interpolação em Lab/OKLab entre uma sombra e uma luz calculadas: cores mais uniformes, mas mais código e menos
   controle direto.
3. Só luminosidade: fácil, mas é o que o recurso existe para evitar.

## Decisões
- Luminosidade: do mínimo max(5%, L − faixa/2) ao máximo min(95%, L + faixa/2), em linha reta de cada lado da base.
- Giro: a ponta escura gira o valor inteiro do giro (ou até chegar ao alvo); as do meio, proporcionalmente.
- Saturação: S − perda × (distância ao meio ÷ meia rampa), limitada a 0.

## Fica para quem implementa
Nomes internos, textos de dica e o desenho da prévia.

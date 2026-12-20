# Guerreiro dark fantasy (de frente)

O par do [mago](../mago), visto de frente, com as oito ações da folha de conceito animadas de verdade:
parado, andar, correr, guarda, ataque, bloqueio, especial e vitória. Feito com o núcleo do ArtLab
(contorno automático, giro RotSprite do montante, exportação por tag e spritesheet).

![Vitrine](guerreiro_vitrine.gif)

| Arquivo | O que é |
|---|---|
| `guerreiro.pxa` | Projeto para abrir no ArtLab: 80×80, 8 camadas, 41 quadros, uma tag por animação |
| `guerreiro_<tag>.gif` | Cada animação sozinha, ampliada 4×, fundo transparente (um GIF por tag da tabela abaixo) |
| `guerreiro_spritesheet.png` + `.json` | Os 41 quadros em tamanho real (grade de 8 colunas) com as tags no JSON, para o jogo |
| `guerreiro_vitrine.gif` | Todas as animações em sequência, com fundo escuro (só para ver) |
| `previa.png` | Todos os quadros ampliados, uma linha por animação, com duração |

## Animações

| Tag | Quadros | Tempo | O que acontece |
|---|---|---|---|
| `parado` | 0–3 | 180 ms cada | Espada fincada à frente com as duas mãos; respira e as runas piscam |
| `andar` | 4–7 | 150 ms cada | Passo alternado, espada baixa ao lado na mão direita, o outro braço balança |
| `correr` | 8–11 | 100 ms cada | Joelho alto, corpo quica, capa abre e levanta poeira no apoio |
| `guarda` | 12–15 | 160 ms cada | Base larga, montante erguido na diagonal com as duas mãos |
| `ataque` | 16–23 | 800 ms no total | Golpe em diagonal com rastro e faíscas (os mesmos tempos do mago) |
| `bloqueio` | 24–28 | 500 ms no total | Ergue a lâmina atravessada, leva o golpe (faísca), é empurrado e firma |
| `especial` | 29–36 | 810 ms no total | Ergue o montante, a lâmina pega fogo, explode num anel de brasas e apaga |
| `vitoria` | 37–40 | 560 ms no total | Espada fincada ao lado e punho erguido |

O nome da tag `vitoria` vai sem acento para virar nome de arquivo sem problema em qualquer sistema.

## Camadas (de baixo para cima)

Sombra (45%) · Capa · Guerreiro · Rastro · Braços · Ombreiras · Espada · Efeitos

## Ataque

1. pronto (90 ms) · 2. recua (110 ms) · 3. carga com as runas em brasa (170 ms) · 4–5. golpe em diagonal,
do ombro direito para o quadril esquerdo (50 ms cada) · 6. impacto com faíscas (90 ms) · 7. segue (110 ms)
· 8. volta (130 ms)

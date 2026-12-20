# Guerreiro dark fantasy (de frente)

O par do [mago](../mago), visto de frente e com os mesmos movimentos: parado e ataque com espada.
Feito com o núcleo do ArtLab (contorno automático, giro RotSprite do montante, exportação por tag e
spritesheet).

![Vitrine](guerreiro_vitrine.gif)

| Arquivo | O que é |
|---|---|
| `guerreiro.pxa` | Projeto para abrir no ArtLab: 80×72, 8 camadas, 12 quadros, tags `parado` e `ataque` |
| `guerreiro_parado.gif` | Parado (4 quadros, 180 ms): espada fincada à frente com as duas mãos, ampliado 4×, fundo transparente |
| `guerreiro_ataque.gif` | Ataque com o montante (8 quadros, 800 ms no total), ampliado 4×, fundo transparente |
| `guerreiro_spritesheet.png` + `.json` | Os 12 quadros em tamanho real (grade de 4 colunas) com as tags no JSON, para o jogo |
| `guerreiro_vitrine.gif` | Parado duas vezes, ataque e parado de novo, com fundo escuro (só para ver) |
| `previa.png` | Todos os quadros ampliados com nome e duração |

## Camadas (de baixo para cima)

Sombra (45%) · Capa · Guerreiro · Rastro · Braços · Ombreiras · Espada · Efeitos

## Ataque

Os mesmos tempos do mago: 1. pronto (90 ms) · 2. recua (110 ms) · 3. carga com as runas em brasa
(170 ms) · 4–5. golpe em diagonal, do ombro direito para o quadril esquerdo (50 ms cada) · 6. impacto
com faíscas (90 ms) · 7. segue (110 ms) · 8. volta (130 ms)

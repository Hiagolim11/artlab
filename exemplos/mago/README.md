# Mago dark fantasy

Personagem de exemplo feito com o núcleo do ArtLab (contorno automático, giro RotSprite da espada,
exportação por tag e spritesheet).

![Vitrine](mago_vitrine.gif)

| Arquivo | O que é |
|---|---|
| `mago.pxa` | Projeto para abrir no ArtLab: 80×72, 9 camadas, 12 quadros, tags `parado` e `ataque` |
| `mago_parado.gif` | Animação parado (4 quadros, 180 ms), ampliada 4×, fundo transparente |
| `mago_ataque.gif` | Ataque com a espada (8 quadros, 800 ms no total), ampliado 4×, fundo transparente |
| `mago_spritesheet.png` + `.json` | Os 12 quadros em tamanho real (grade de 4 colunas) com as tags no JSON, para o jogo |
| `mago_vitrine.gif` | Parado duas vezes, ataque e parado de novo, com fundo escuro (só para ver) |
| `previa.png` | Todos os quadros ampliados com nome e duração |

## Camadas (de baixo para cima)

Sombra (45%) · Capa · Espada atrás · Mago · Rastro · Braço · Ombro · Espada · Efeitos

A espada fica em "Espada atrás" no quadro de carga, quando passa por trás do capuz. O rastro do golpe
fica numa camada própria, sem contorno, para dar para esconder ou trocar.

## Ataque

1. pronto (90 ms) · 2. recua (110 ms) · 3. carga com as runas acesas (170 ms) · 4–5. golpe de cima
para baixo (50 ms cada) · 6. impacto com faíscas (90 ms) · 7. segue (110 ms) · 8. volta (130 ms)

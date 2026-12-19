# Degradê com pontilhado — design curto

## Intenção
Céus, sombras e brilhos em degradê sem sair da paleta: arrastar da cor primária até a secundária e o ArtLab preenche
com pontilhado ordenado (Bayer), do jeito que se faz à mão em pixel art, ou suave quando a paleta não importa.

## Objetivos
- Ferramenta **Degradê** (Shift+G), na barra logo depois do Balde, com ícone nos dois temas.
- Clique e arraste: o início tem a cor primária, o fim a secundária (botão direito inverte). Shift trava o ângulo em
  múltiplos de 45°. A prévia aparece na cel enquanto arrasta; Esc cancela; soltar vira um passo de desfazer "Degradê".
- Área preenchida: como o Balde, a da cor sob o clique (Contíguo e Tolerância valem), limitada à seleção se houver.
  Numa camada vazia, a cel inteira.
- Opções: forma **Linear** ou **Radial** (centro no clique); **Pontilhado** Suave (cores intermediárias), 2×2, 4×4
  (padrão) ou 8×8. Com pontilhado só entram as duas cores; o padrão segue as coordenadas da imagem, então dois
  degradês lado a lado casam.
- Cor com transparência vale (degradê até o transparente substitui os pixels).

## Não objetivos
Mais de duas cores, degradê pela rampa da paleta, curvas de suavização.

## Abordagens
1. **Sessão como a das formas (escolhida):** desenha direto na cel com a cópia original guardada, como a ShapeSession;
   prévia exata com as outras camadas e um PaintCommand no fim.
2. Prévia numa camada por cima: não respeita a ordem das camadas nem a opacidade.
3. Diálogo com início/fim numéricos: preciso, mas lento para o uso comum.

## Decisões
- Posição do pixel = centro dele; linear = projeção no segmento, radial = distância ao início ÷ comprimento, ambas
  limitadas a 0–1. Clique sem arrastar não muda nada.
- Bayer: matriz recursiva padrão; usa a segunda cor quando posição > (m + 0,5) / n².

## Fica para quem implementa
Nomes internos e textos de dica em pt-BR.

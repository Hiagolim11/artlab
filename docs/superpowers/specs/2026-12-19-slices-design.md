# Slices com 9-slice e pivô — design curto

## Intenção
Nos jogos, a engine precisa saber mais do que o retângulo de cada quadro: onde fica o "pé" do personagem (pivô) e, em
botões e janelas de interface, quais bordas não podem esticar (9-slice). Hoje isso é medido à mão e digitado na
engine. Com slices, o ArtLab guarda essas regiões no projeto e as grava no JSON da spritesheet, no formato que o
Aseprite usa (`meta.slices`) e que os importadores de engine já leem.

## Objetivos
- Uma **slice** é um retângulo com nome e cor no sprite, igual em todos os quadros. Pode ter, opcionalmente:
  - **centro 9-slice**: um retângulo dentro dela; o que fica fora do centro são as bordas que não esticam;
  - **pivô**: um ponto, relativo ao canto da slice, de 0 até a largura/altura (a borda de baixo conta: "pés").
- **Editar › Nova slice da seleção** abre o diálogo de slices já com uma slice nova do tamanho da seleção (sem
  seleção, do sprite inteiro). **Imagem › Slices…** abre o mesmo diálogo para as slices que existem.
- O diálogo **Slices** lista as slices (Nova, Apagar) e edita a escolhida: nome, cor, X/Y/largura/altura, a caixa
  "9-slice" com o retângulo do centro, e a caixa "Pivô" com X/Y e posições rápidas (Centro, Base ao centro, Canto
  superior esquerdo). **Aplicar** grava tudo num passo de Desfazer; **Cancelar** não muda nada.
- **Ver › Slices** (ligado por padrão) desenha no canvas o contorno de cada slice na cor dela, as linhas do centro
  9-slice tracejadas e o pivô como uma cruzinha, com o nome acima quando o zoom deixa.
- O `.pxa` salva as slices. Uma slice inválida num arquivo é descartada e o resto abre normalmente.
- O JSON da spritesheet (inclusive na exportação por tag) ganha `meta.slices` no formato do Aseprite:
  `{name, color: "#rrggbbff", keys: [{frame: 0, bounds, center?, pivot?}]}`, com `center` e `pivot` relativos à
  slice e tudo multiplicado pela escala da exportação.
- **Tamanho da tela** move as slices junto com a arte e corta o que sair da tela (a slice que sai inteira some);
  **Redimensionar sprite** escala as slices na mesma proporção.

## Não objetivos
Slices diferentes por quadro (chaves por quadro do Aseprite), desenhar ou arrastar slices com o mouse no canvas,
exportar cada slice como imagem separada, dados de usuário nas slices.

## Abordagens
1. **Seleção + diálogo numérico (escolhida):** a área vem das ferramentas de seleção que já existem (retângulo,
   varinha, laço → o retângulo que envolve), e os números exatos ficam no diálogo, o que em pixel art é o que se
   quer. Funciona igual no modo toque, sem ferramenta nova nem ícone novo nos dois temas.
2. Ferramenta Slice no canvas (arrastar o retângulo e as alças): mais parecida com o Aseprite, mas exige ícone
   em cada tema, alças no canvas e gestos no modo toque, com bem mais trabalho para o mesmo resultado no JSON.
3. Painel fixo de slices: edição sem diálogo, mas o lado direito já tem quatro painéis.

## Decisões
- As slices ficam na estrutura do sprite junto com as tags, então Desfazer, a sessão de recuperação e as operações
  de tela as carregam sem caminho novo.
- As slices ficam sempre dentro do sprite. Ao aplicar o diálogo, ao abrir arquivo e ao mudar a tela, os valores são
  ajustados: o retângulo é cortado ao sprite (mínimo 1×1), o centro é cortado à slice (some se ficar vazio) e o
  pivô fica entre 0 e a largura/altura.
- Nome vazio vira "Slice N". No máximo 256 slices por sprite.
- No JSON, uma única chave `frame: 0` (no formato do Aseprite, vale para todos os quadros).

## Fica para quem implementa
Nomes internos, layout do diálogo, textos de status, cores sugeridas para slices novas.

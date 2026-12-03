# Compilador GYH

Análises léxica, sintática e semântica da linguagem GYH (versão repaginada: `[dec]`, `[prog]`, `<<`, `<>`, variável com letra maiúscula). Feito à mão, sem ferramentas geradoras.

## Arquivos

- `main.cpp` — chama as análises e imprime o resultado
- `lexico.h` — léxico, simulação do autômato do `automatos.jff` (JFLAP)
- `sintatico.h` — sintático descendente recursivo (TDP sem backtracking) e montagem da árvore
- `arvore.h` — nós da árvore
- `semantico.h` — tabela de símbolos, verificação de tipos e TDS
- `token.h`, `lerArquivo.h` — tokens e leitura do arquivo
- `testes/` — programas de exemplo

## Como rodar

```bash
g++ -std=c++11 -o compilador main.cpp
./compilador testes/fatorial.txt            # léxico + sintático + semântico
./compilador -t testes/fatorial.txt         # só o léxico (lista de tokens)
./compilador -s testes/fatorial_erros.txt   # léxico + sintático (AP2)
./compilador --coercao testes/tipos.gyh     # permite integer -> float
```

A saída também é salva em `output/<nome do arquivo>.txt`.

## Léxico

Cada estado do código tem o mesmo número do estado no diagrama. O token sai do estado final em que o autômato parou, sem comparar texto (ex.: `1 -d-> 32 -e-> 33 -c-> 34 (PCDec)`). Estados com `*` devolvem o último caractere lido. Erro léxico: `Erro Léxico na linha N: Desconhecido "..."`.

## Sintático

Cada não-terminal da gramática é um método da classe `Sintatico` (a gramática fatorada está no comentário do `sintatico.h`). A declaração aceita `A(integer)` e `A[integer]`. Erro sintático: `Erro sintático, esperado X antes de <Token>`; depois o analisador pula até o próximo comando e continua.

## Semântico (AP3)

Só roda se não houver erro léxico nem sintático.

- **Tabela de símbolos**: tabela hash com nome, classe, tipo e linha; operações `inserir`, `verificar` e `remover`. Sem escopo.
- **Erros**: variável não declarada, declaração repetida, tipos diferentes numa operação ou atribuição, divisão por zero e constante fora do limite. Por padrão os tipos devem ser iguais; com `--coercao`, integer vira float.
- **TDS**: atributos sintetizados calculados dos filhos para o pai. Partes constantes são calculadas e o resultado é uma tradução intermediária, mostrada só se não houver erro.

```text
A << 2 + 3 * 4            ->   A = 14
B << A + (10 - 2) * 3     ->   B = (A + 24)
```

Testes da AP3: `semantico_valido.gyh`, `semantico_erros.gyh`, `tds.gyh`, `tipos.gyh` e `limites.gyh`.

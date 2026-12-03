# Compilador GYH — AP1, AP2 e AP3

O compilador faz as análises léxica, sintática e semântica. A AP3 usa a árvore montada pelo sintático para verificar as variáveis, os tipos e fazer a TDS.

Tipo do analisador: **descendente recursivo (TDP sem backtracking)**, feito à mão, sem ferramentas geradoras.

Esta parte usa a versão nova da linguagem (palavras-chave em minúsculo, `[dec]`, `[prog]`, `<<`, `<>`, variável começando com letra maiúscula).

## Arquivos

- `main.cpp` — lê o arquivo, chama o analisador e imprime o resultado
- `sintatico.h` — analisador sintático e montagem da árvore
- `arvore.h` — estrutura dos nós da árvore
- `semantico.h` — tabela de símbolos, verificação de tipos e TDS
- `lexico.h` — analisador léxico (simulação do autômato)
- `automatos.jff` — autômato do léxico no JFLAP
- `lerArquivo.h` — leitura do arquivo caractere por caractere
- `token.h` — classe Token e os tipos de token
- `testes/` — programas de exemplo

## Como rodar

```bash
g++ -std=c++11 -o compilador main.cpp
./compilador testes/fatorial.txt
./compilador testes/fatorial_erros.txt
./compilador -t testes/fatorial.txt
./compilador -s testes/fatorial.txt
./compilador testes/semantico_valido.gyh
./compilador --coercao testes/tipos.gyh
```

A opção `-t` roda só o léxico e imprime a lista de tokens. A opção `-s` roda só o léxico e o sintático, como na AP2. Sem opção, roda as três análises. A opção `--coercao` também roda as três análises, mas permite converter integer para float. Exceto com `-t`, a saída aparece no terminal e em `output/<nome do arquivo>.txt`.

Programa correto com `-s`:

```text
Análise sintática concluída: nenhum erro encontrado.
```

Programa com erros (`testes/fatorial_erros.txt`):

```text
Erro sintático, esperado '(' ou '[' antes de PCInt
Erro Léxico na linha 9: Desconhecido "="
Erro Léxico na linha 13: Desconhecido "="
Análise concluída com erros: 2 léxico(s) e 1 sintático(s).
```

## Tokens

| Lexema | Sigla |
|---|---|
| `dec`, `prog`, `integer`, `float`, `read`, `print`, `if`, `else`, `then`, `while`, `start`, `end` | `PCDec`, `PCProg`, `PCInt`, `PCReal`, `PCLer`, `PCImprimir`, `PCSe`, `PCSenao`, `PCEntao`, `PCEnqto`, `PCIni`, `PCFim` |
| `*`, `/`, `+`, `-` | `OpAritMult`, `OpAritDiv`, `OpAritSoma`, `OpAritSub` |
| `<`, `<=`, `>`, `>=`, `==`, `<>` | `OpRelMenor`, `OpRelMenorIgual`, `OpRelMaior`, `OpRelMaiorIgual`, `OpRelIgual`, `OpRelDif` |
| `and`, `or` | `OpBoolE`, `OpBoolOu` |
| `[`, `]` | `IniDelim`, `FimDelim` |
| `<<` | `Atrib` |
| `(`, `)` | `AbrePar`, `FechaPar` |
| letras ou números começando com letra maiúscula | `Var` |
| dígitos sem ponto / com ponto | `NumInt` / `NumReal` |
| caracteres entre aspas | `Cadeia` |

Comentários com `#` até o fim da linha.

## Autômato do léxico

O `lexico.h` é a simulação do autômato do `automatos.jff`: o número de cada estado no código é o mesmo número do estado no diagrama. O lexema é lido caractere por caractere, cada caractere leva o autômato de um estado para outro (`transicao`) e o tipo do token é o do estado final em que ele parou (`tipoDoEstadoFinal`). Nenhuma palavra é comparada como texto.

Exemplo: `dec` é reconhecido pelo caminho `1 -d-> 32 -e-> 33 -c-> 34 (PCDec)`.

Os estados marcados com `*` são alcançados pela seta "Outro": o caractere lido não faz parte do lexema e é devolvido.

## Gramática

Gramática da GYH já sem recursão à esquerda e fatorada (`{ }` = repete zero ou mais vezes, `[ ]` = opcional):

```text
Programa            -> '[' dec ']' ListaDeclaracoes '[' prog ']' ListaComandos
ListaDeclaracoes    -> Declaracao { Declaracao }
Declaracao          -> Var '(' TipoVar ')' | Var '[' TipoVar ']'
TipoVar             -> integer | float
ListaComandos       -> Comando { Comando }
Comando             -> ComandoAtribuicao | ComandoEntrada | ComandoSaida
                     | ComandoCondicao | ComandoRepeticao | SubAlgoritmo
ComandoAtribuicao   -> Var '<<' ExpressaoAritmetica
ComandoEntrada      -> read Var
ComandoSaida        -> print ( Var | Cadeia )
ComandoCondicao     -> if ExpressaoRelacional then Comando [ else Comando ]
ComandoRepeticao    -> while ExpressaoRelacional then Comando
SubAlgoritmo        -> start ListaComandos end
ExpressaoAritmetica -> TermoAritmetico { ('+' | '-') TermoAritmetico }
TermoAritmetico     -> FatorAritmetico { ('*' | '/') FatorAritmetico }
FatorAritmetico     -> NumInt | NumReal | Var | '(' ExpressaoAritmetica ')'
ExpressaoRelacional -> TermoRelacional { (and | or) TermoRelacional }
TermoRelacional     -> ExpressaoAritmetica OpRel ExpressaoAritmetica
                     | '(' ExpressaoRelacional ')'
```

Cada não-terminal é um método da classe `Sintatico`. A regra a seguir é sempre escolhida olhando o próximo token. O único caso em que um token só não basta é o `(` no `TermoRelacional` (pode abrir uma expressão aritmética ou uma relacional): ali o analisador olha os tokens à frente, sem consumir, até o parêntese fechar.

## Tratamento de erros

- **Erro léxico**: o léxico imprime a mensagem e o resto da linha é descartado, para não gerar erros sintáticos em cima de uma linha que já está errada.
- **Erro sintático**: a mensagem diz o que era esperado e antes de qual token (`esperado '(' ou '[' antes de PCInt`). Depois o analisador descarta tokens até o início do próximo comando (ou da próxima linha, nas declarações) e continua, para apontar os outros erros do programa.


## Análise semântica (AP3)

A análise semântica só começa se não houver erros no léxico nem no sintático. As declarações são percorridas primeiro para montar a tabela de símbolos. Cada entrada é um registro com nome, classe (no GYH, sempre `variavel`), tipo e linha da declaração. A tabela é uma tabela hash (`unordered_map`), então inserir e consultar um nome não exige percorrer a tabela toda. As operações são `inserir` (guarda a declaração), `verificar` (recupera o tipo quando o nome é usado) e `remover` (torna o nome inacessível). Como não há escopo, nenhum nome sai de uso no meio do programa: `remover` só é chamada no fim da análise, para esvaziar a tabela. Uma declaração repetida não substitui a primeira.

Depois, `visitar` percorre os comandos da árvore e `avaliar` calcula os atributos das expressões. As variáveis precisam estar declaradas, inclusive no `read`, no `print` e nas condições. Não tem análise de escopo: a tabela é única para o programa todo.

No modo padrão os operandos numéricos devem ter o mesmo tipo, e o tipo da atribuição deve ser igual ao da variável. Com `--coercao` aceita-se a conversão de integer para float. O contrário não é permitido. A gramática não define essas conversões, então foi adotado o modo estrito por padrão. A divisão de inteiros resulta em um inteiro, truncado em direção a zero. Para calcular constantes, o código usa `long long` (inteiros) e `double` (reais). Divisão por zero com divisor constante e resultados constantes fora do limite são apontados como erros; não são feitas verificações de valores em tempo de execução.

A AP2 usa parênteses nas declarações (`A(integer)`), mas o PDF da gramática repaginada usa colchetes (`A[integer]`). As duas formas são aceitas, sem misturar os delimitadores.

### TDS

A árvore tem os operadores como nós pais e os operandos como filhos. A função `avaliar` devolve um `Atributo` com o tipo, a tradução, se a expressão é constante e o valor (quando constante). São atributos sintetizados, pois o resultado de um nó depende dos seus filhos.

Exemplo de entrada:

```text
[dec]
A(integer)
B(integer)
[prog]
A << 2 + 3 * 4
B << A + (10 - 2) * 3
print B
```

A multiplicação `3 * 4` é calculada primeiro. Depois, a soma `2 + 12` resulta em `14`. No segundo comando, só a parte `(10 - 2) * 3` pode ser calculada, pois A é uma variável.

Tradução:

```text
integer A
integer B
A = 14
B = (A + 24)
print B
```

A tradução é uma representação intermediária para mostrar as ações da TDS, não um executável nem um programa GYH novo. Se houver erro semântico, a tradução não é exibida. O programa não executa os comandos e não tenta descobrir o valor das variáveis durante a compilação.

### Testes da AP3

| Arquivo | O que testa |
|---|---|
| `semantico_valido.gyh` | Tabela de símbolos e expressões inteiras e reais. |
| `semantico_erros.gyh` | Declaração repetida, variável inexistente, tipos diferentes e divisão por zero. |
| `tds.gyh` | Precedência, divisão inteira, colchetes e parênteses, condições e blocos. |
| `tipos.gyh` | Erros no modo estrito; válido com `--coercao`. |
| `limites.gyh` | Constantes fora do limite e divisão por zero. |

Os testes da AP1 e AP2 continuam na pasta `testes/`. Por exemplo, `programa9.gyh` passa no sintático mas usa Num4 sem declarar. `media.txt` tem divisão de float por integer: passa no modo com coerção. Para reproduzir somente as saídas antigas, use `-s`.

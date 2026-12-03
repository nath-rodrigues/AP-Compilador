#ifndef SEMANTICO_H
#define SEMANTICO_H

#include <vector>
#include <unordered_map>
#include <string>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <limits>
#include <cmath>
#include <stdexcept>
#include "arvore.h"

using namespace std;

enum TipoDado { Inteiro, Real, Booleano, TipoErro };

inline string nomeDado(TipoDado tipo){
    switch(tipo){
        case Inteiro:  return "integer";
        case Real:     return "float";
        case Booleano: return "boolean";
        default:       return "erro";
    }
}

// cada entrada da tabela de simbolos eh um registro com os campos que
// qualificam o nome declarado (sem escopo: a tabela eh unica pro programa)
struct Simbolo{
    string nome;
    string classe;   // o que o nome representa; no GYH so existe "variavel"
    TipoDado tipo;
    int linha;       // linha da declaracao
};

// atributos sintetizados da expressao (sobem dos filhos pro pai)
struct Atributo{
    TipoDado tipo;
    string traducao;
    bool constante;
    long long inteiro;  // tbm guarda true (1) e false (0)
    double real;

    Atributo(TipoDado t = TipoErro, string texto = "")
        : tipo(t), traducao(texto), constante(false), inteiro(0), real(0) {}
};

class Semantico{
    private:
        // tabela hash: inserir e buscar levam tempo constante em media, sem
        // percorrer a tabela toda a cada nome encontrado no programa
        unordered_map<string, Simbolo> tabela;
        vector<string> ordem; // ordem das declaracoes, so pra imprimir a tabela
        vector<string> traducao;
        int erros = 0;
        int simplificacoes = 0;
        bool coercao;
        ostream *saidaErro = nullptr;

        void imprimir(const string &msg){
            cout << msg << endl;
            if(saidaErro != nullptr){
                (*saidaErro) << msg << endl;
            }
        }

        void erro(const Token &t, const string &msg){
            erros++;
            imprimir("Erro semântico na linha " + to_string(t.linha) + ": " + msg);
        }

        // ---------- tabela de simbolos ----------

        // procura o nome na tabela; nullptr se nao foi declarado
        Simbolo* buscar(const string &nome){
            auto it = tabela.find(nome);
            return it == tabela.end() ? nullptr : &it->second;
        }

        // Inserir: guarda as informacoes fornecidas pela declaracao
        void inserir(const No &no){
            const Token &t = no.token;
            Simbolo *existente = buscar(t.lexema);
            if(existente != nullptr){
                erro(t, "variável '" + t.lexema + "' já declarada na linha " +
                     to_string(existente->linha));
                return;
            }
            TipoDado tipo = no.filhos[0]->token.tipo == PCInt ? Inteiro : Real;
            tabela[t.lexema] = {t.lexema, "variavel", tipo, t.linha};
            ordem.push_back(t.lexema);
            traducao.push_back(nomeDado(tipo) + " " + t.lexema);
        }

        // Verificar: recupera a informacao do nome quando ele eh usado
        TipoDado verificar(const Token &t){
            Simbolo *s = buscar(t.lexema);
            if(s == nullptr){
                erro(t, "variável '" + t.lexema + "' não declarada");
                return TipoErro;
            }
            return s->tipo;
        }

        // Remover: torna o nome inacessivel quando nao eh mais necessario.
        // Sem escopo no GYH nenhum nome sai de uso durante a analise, entao
        // so eh chamada no fim, pra esvaziar a tabela.
        void remover(const string &nome){
            tabela.erase(nome);
            for(size_t i = 0; i < ordem.size(); i++){
                if(ordem[i] == nome){
                    ordem.erase(ordem.begin() + i);
                    break;
                }
            }
        }

        // fim da analise: os nomes nao sao mais necessarios
        void liberarTabela(){
            vector<string> nomes = ordem;
            for(const string &nome : nomes){
                remover(nome);
            }
        }

        void imprimirTabela(){
            imprimir("\n=== TABELA DE SIMBOLOS ===");
            ostringstream linha;
            linha << left << setw(24) << "Nome" << setw(12) << "Classe" << setw(12) << "Tipo" << "Linha";
            imprimir(linha.str());
            for(const string &nome : ordem){
                const Simbolo &s = tabela[nome];
                linha.str("");
                linha.clear();
                linha << left << setw(24) << s.nome << setw(12) << s.classe
                      << setw(12) << nomeDado(s.tipo) << s.linha;
                imprimir(linha.str());
            }
        }

        // ---------- TDS das expressoes ----------

        string textoReal(double valor){
            ostringstream s;
            s << setprecision(numeric_limits<double>::max_digits10) << valor;
            string texto = s.str();
            if(texto.find_first_of(".eE") == string::npos){
                texto += ".0";
            }
            return texto;
        }

        Atributo promover(Atributo a){
            a.tipo = Real;
            if(a.constante){
                a.real = (double)a.inteiro;
                a.traducao = textoReal(a.real);
            } else {
                a.traducao = "float(" + a.traducao + ")";
            }
            return a;
        }

        // evita overflow ao calcular constantes inteiras
        bool calcularInteiro(TipoToken op, long long a, long long b, long long &r){
            const long long maximo = numeric_limits<long long>::max();
            const long long minimo = numeric_limits<long long>::min();
            switch(op){
                case OpAritSoma:
                    if((b > 0 && a > maximo - b) || (b < 0 && a < minimo - b)) return false;
                    r = a + b;
                    break;
                case OpAritSub:
                    if((b > 0 && a < minimo + b) || (b < 0 && a > maximo + b)) return false;
                    r = a - b;
                    break;
                case OpAritMult:
                    if(a > 0){
                        if((b > 0 && a > maximo / b) || (b < 0 && b < minimo / a)) return false;
                    } else if(a < 0){
                        if((b > 0 && a < minimo / b) || (b < 0 && a < maximo / b)) return false;
                    }
                    r = a * b;
                    break;
                case OpAritDiv:
                    if(b == 0 || (a == minimo && b == -1)) return false;
                    r = a / b;
                    break;
                default:
                    return false;
            }
            return true;
        }

        template<class T>
        bool comparar(TipoToken op, T a, T b){
            switch(op){
                case OpRelMenor:      return a < b;
                case OpRelMenorIgual: return a <= b;
                case OpRelMaior:      return a > b;
                case OpRelMaiorIgual: return a >= b;
                case OpRelIgual:      return a == b;
                case OpRelDif:        return a != b;
                default:              return false;
            }
        }

        Atributo avaliar(const No &no){
            const Token &t = no.token;
            if(t.tipo == Var){
                return Atributo(verificar(t), t.lexema);
            }
            if(t.tipo == NumInt || t.tipo == NumReal){
                Atributo a(t.tipo == NumInt ? Inteiro : Real, t.lexema);
                try{
                    if(a.tipo == Inteiro){
                        a.inteiro = stoll(t.lexema);
                    } else {
                        a.real = stod(t.lexema);
                    }
                } catch(const exception&){
                    erro(t, "número fora do limite: " + t.lexema);
                    return Atributo();
                }
                a.constante = true;
                return a;
            }

            // primeiro resolve os filhos e depois o operador do no atual
            Atributo a = avaliar(*no.filhos[0]);
            Atributo b = avaliar(*no.filhos[1]);
            if(a.tipo == TipoErro || b.tipo == TipoErro){
                return Atributo(); // evita repetir erro em cima de outro erro
            }

            bool logico = t.tipo == OpBoolE || t.tipo == OpBoolOu;
            bool relacional = t.tipo >= OpRelMenor && t.tipo <= OpRelDif;
            if(logico){
                if(a.tipo != Booleano || b.tipo != Booleano){
                    erro(t, "operador lógico exige operandos booleanos");
                    return Atributo();
                }
            } else {
                if(a.tipo != b.tipo && coercao){
                    if(a.tipo == Inteiro && b.tipo == Real) a = promover(a);
                    else if(a.tipo == Real && b.tipo == Inteiro) b = promover(b);
                }
                if(a.tipo != b.tipo || a.tipo == Booleano){
                    erro(t, "tipos incompatíveis em '" + t.lexema + "': " +
                         nomeDado(a.tipo) + " e " + nomeDado(b.tipo));
                    return Atributo();
                }
            }

            Atributo r(relacional || logico ? Booleano : a.tipo,
                       "(" + a.traducao + " " + t.lexema + " " + b.traducao + ")");

            // mesmo com variavel no numerador, da pra detectar divisor constante zero
            if(t.tipo == OpAritDiv && b.constante &&
               ((b.tipo == Inteiro && b.inteiro == 0) || (b.tipo == Real && b.real == 0))){
                erro(t, "divisão por zero");
                return Atributo();
            }

            // se um lado depende de variavel, deixa a conta pra hora da execucao
            if(!a.constante || !b.constante){
                return r;
            }

            if(logico){
                r.inteiro = t.tipo == OpBoolE ? (a.inteiro && b.inteiro) : (a.inteiro || b.inteiro);
            } else if(relacional){
                if(a.tipo == Inteiro){
                    r.inteiro = comparar(t.tipo, a.inteiro, b.inteiro);
                } else {
                    r.inteiro = comparar(t.tipo, a.real, b.real);
                }
            } else if(r.tipo == Inteiro){
                if(!calcularInteiro(t.tipo, a.inteiro, b.inteiro, r.inteiro)){
                    erro(t, "resultado inteiro fora do limite");
                    return Atributo();
                }
            } else {
                switch(t.tipo){
                    case OpAritSoma: r.real = a.real + b.real; break;
                    case OpAritSub:  r.real = a.real - b.real; break;
                    case OpAritMult: r.real = a.real * b.real; break;
                    case OpAritDiv:  r.real = a.real / b.real; break;
                    default: break;
                }
                if(!isfinite(r.real)){
                    erro(t, "resultado real fora do limite");
                    return Atributo();
                }
            }

            r.constante = true;
            simplificacoes++;
            if(r.tipo == Booleano){
                r.traducao = r.inteiro ? "true" : "false";
            } else if(r.tipo == Inteiro){
                r.traducao = to_string(r.inteiro);
            } else {
                r.traducao = textoReal(r.real);
            }
            return r;
        }

        // ---------- comandos ----------

        void emitir(int nivel, const string &texto){
            traducao.push_back(string(nivel * 4, ' ') + texto);
        }

        void visitar(const No &no, int nivel){
            switch(no.token.tipo){
                case Atrib: {
                    const Token &var = no.filhos[0]->token;
                    TipoDado tipo = verificar(var);
                    Atributo expr = avaliar(*no.filhos[1]);
                    if(tipo == TipoErro || expr.tipo == TipoErro) break;
                    if(coercao && tipo == Real && expr.tipo == Inteiro){
                        expr = promover(expr);
                    }
                    if(tipo != expr.tipo){
                        erro(no.token, "atribuição incompatível: '" + var.lexema + "' é " +
                             nomeDado(tipo) + ", expressão é " + nomeDado(expr.tipo));
                    } else {
                        emitir(nivel, var.lexema + " = " + expr.traducao);
                    }
                    break;
                }
                case PCLer:
                    verificar(no.filhos[0]->token);
                    emitir(nivel, "read " + no.filhos[0]->token.lexema);
                    break;
                case PCImprimir: {
                    const Token &t = no.filhos[0]->token;
                    if(t.tipo == Var){
                        verificar(t);
                        emitir(nivel, "print " + t.lexema);
                    } else {
                        emitir(nivel, "print \"" + t.lexema + "\"");
                    }
                    break;
                }
                case PCSe:
                case PCEnqto: {
                    Atributo cond = avaliar(*no.filhos[0]);
                    emitir(nivel, no.token.lexema + " " + cond.traducao + " then");
                    visitar(*no.filhos[1], nivel + 1);
                    if(no.filhos.size() == 3){
                        emitir(nivel, "else");
                        visitar(*no.filhos[2], nivel + 1);
                    }
                    emitir(nivel, no.token.tipo == PCSe ? "endif" : "endwhile");
                    break;
                }
                case PCIni:
                    emitir(nivel, "start");
                    for(const NoPtr &filho : no.filhos){
                        visitar(*filho, nivel + 1);
                    }
                    emitir(nivel, "end");
                    break;
                default:
                    break;
            }
        }

    public:
        Semantico(bool permitirCoercao = false) : coercao(permitirCoercao) {}

        void setSaidaErro(ostream &saida){
            saidaErro = &saida;
        }

        int totalErros(){
            return erros;
        }

        // so recebe a arvore se o lexico e o sintatico terminaram sem erro
        bool analisar(const No &raiz){
            tabela.clear();
            ordem.clear();
            traducao.clear();
            erros = 0;
            simplificacoes = 0;
            for(const NoPtr &no : raiz.filhos[0]->filhos){
                inserir(*no);
            }
            imprimirTabela();
            imprimir("\n=== ANALISE SEMANTICA ===");
            for(const NoPtr &no : raiz.filhos[1]->filhos){
                visitar(*no, 0);
            }
            if(erros != 0){
                imprimir("Total de erros semânticos: " + to_string(erros));
                imprimir("Tradução não gerada.");
                liberarTabela();
                return false;
            }
            imprimir("Nenhum erro semântico encontrado.");
            imprimir("\n=== TDS - TRADUCAO INTERMEDIARIA ===");
            for(const string &linha : traducao){
                imprimir(linha);
            }
            imprimir("Operações constantes simplificadas: " + to_string(simplificacoes));
            liberarTabela();
            return true;
        }
};

#endif

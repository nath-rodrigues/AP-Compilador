#ifndef ARVORE_H
#define ARVORE_H

#include <memory>
#include <vector>
#include <utility>
#include "token.h"

using namespace std;

// guarda o token e os filhos. O token eh copiado pq o sintatico apaga
// os tokens do buffer conforme vai consumindo.
struct No{
    Token token;
    vector<unique_ptr<No>> filhos;

    No(const Token &t) : token(t) {}

    void adicionar(unique_ptr<No> filho){
        filhos.push_back(move(filho));
    }
};

using NoPtr = unique_ptr<No>;

inline NoPtr novoNo(const Token &t){
    return NoPtr(new No(t));
}

inline NoPtr novoNo(TipoToken tipo, const string &nome){
    return novoNo(Token(nome, tipo, 0, 0));
}

// usado nas expressoes: operador no pai, operandos nos filhos
inline NoPtr binario(const Token &op, NoPtr esquerda, NoPtr direita){
    NoPtr no = novoNo(op);
    no->adicionar(move(esquerda));
    no->adicionar(move(direita));
    return no;
}

#endif

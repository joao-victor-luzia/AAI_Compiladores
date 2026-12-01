#ifndef SINTATICO_H
#define SINTATICO_H

#include "lexico.h"

#define MAX_FILHOS 32

/* ============================================================================
 * ARVORE SINTATICA ABSTRATA (AST)
 * Cada no representa uma construcao gramatical do C++ (programa, classe,
 * metodo, atributo, variavel, comando if/while/return, expressao, etc.).
 * ============================================================================ */
typedef enum {
    NO_PROGRAMA,
    NO_CLASSE,
    NO_MODIFICADOR_ACESSO,
    NO_METODO,
    NO_PARAMETRO,
    NO_DECLARACAO_VAR,
    NO_ATRIBUICAO,
    NO_IF,
    NO_WHILE,
    NO_RETURN,
    NO_CHAMADA,
    NO_EXPRESSAO,
    NO_LITERAL,
    NO_IDENTIFICADOR
} TipoNoAST;

typedef struct NoAST {
    TipoNoAST tipo;
    char valor[MAX_LEXEMA];
    char tipoDado[32];
    int linha;
    struct NoAST *filhos[MAX_FILHOS];
    int qtdFilhos;
} NoAST;

/* Executa a analise sintatica descendente recursiva e retorna a raiz da AST */
NoAST* analisarSintatico(const ListaTokens *tokens, int *qtdErros);

/* Exibe a arvore sintatica de forma hierarquica e libera memoria */
void imprimirAST(const NoAST *no, int nivel);
void liberarAST(NoAST *no);

#endif

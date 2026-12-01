#ifndef SEMANTICO_H
#define SEMANTICO_H

#include "lexico.h"
#include "sintatico.h"

/* Executa a analise semantica percorrendo a AST e atualizando/consultando a tabela de simbolos */
int analisarSemantico(const NoAST *raiz, TabelaSimbolos *tabela);

#endif

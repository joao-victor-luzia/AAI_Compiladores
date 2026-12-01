/*
 ============================================================================
 Name        : AAI_Compiladores.c
 Description : Semi-compilador C++ (Analise Lexica, Sintatica e Semantica)
 ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include "lexico.h"
#include "sintatico.h"
#include "semantico.h"

char* lerArquivo(const char *caminho);

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Erro: informe o arquivo a ser analisado!\n");
        printf("Uso: AAI_Compiladores.exe <arquivo.cpp>\n");
        return 1;
    }

    char *codigo = lerArquivo(argv[1]);
    if (codigo == NULL) {
        return 1;
    }

    printf("Arquivo carregado: %s\n", argv[1]);

    /* 1. Analise Lexica (Regex + Tabela de Simbolos) */
    ListaTokens tokens;
    TabelaSimbolos tabela;
    int errosLexicos = analisarLexico(codigo, &tokens, &tabela);
    imprimirTokens(&tokens);

    /* 2. Analise Sintatica (Construcao da AST) */
    int errosSintaticos = 0;
    NoAST *ast = analisarSintatico(&tokens, &errosSintaticos);
    printf("\n=== ARVORE SINTATICA (AST) ===\n");
    imprimirAST(ast, 0);

    /* 3. Analise Semantica (Validacao de tipos, escopos e declaracoes) */
    printf("\n=== ANALISE SEMANTICA ===\n");
    int errosSemanticos = analisarSemantico(ast, &tabela);
    if (errosSemanticos == 0) {
        printf("Nenhum erro semantico encontrado.\n");
    }

    imprimirTabelaSimbolos(&tabela);

    printf("\n=== RESUMO DA COMPILACAO ===\n");
    printf("Erros lexicos   : %d\n", errosLexicos);
    printf("Erros sintaticos: %d\n", errosSintaticos);
    printf("Erros semanticos: %d\n", errosSemanticos);

    liberarAST(ast);
    free(codigo);
    return (errosLexicos + errosSintaticos + errosSemanticos) > 0 ? 1 : 0;
}

char* lerArquivo(const char *caminho) {
    FILE *arquivo = fopen(caminho, "rb");
    if (arquivo == NULL) {
        printf("Erro ao abrir o arquivo!\n");
        return NULL;
    }

    fseek(arquivo, 0, SEEK_END);
    long tamanho = ftell(arquivo);
    rewind(arquivo);

    if (tamanho < 0) {
        printf("Erro ao obter o tamanho do arquivo!\n");
        fclose(arquivo);
        return NULL;
    }

    char *texto = (char*)malloc((size_t)tamanho + 1);
    if (texto == NULL) {
        printf("Erro ao alocar memoria!\n");
        fclose(arquivo);
        return NULL;
    }

    size_t lidos = fread(texto, 1, (size_t)tamanho, arquivo);
    if (ferror(arquivo)) {
        free(texto);
        fclose(arquivo);
        return NULL;
    }

    texto[lidos] = '\0';
    fclose(arquivo);
    return texto;
}

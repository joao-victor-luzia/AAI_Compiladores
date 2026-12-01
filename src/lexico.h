#ifndef LEXICO_H
#define LEXICO_H

#define MAX_LEXEMA 256
#define MAX_TOKENS 2048
#define MAX_SIMBOLOS 512

typedef enum {
    TOKEN_ID,
    TOKEN_PALAVRA_RESERVADA,
    TOKEN_NUM_INT,
    TOKEN_NUM_FLOAT,
    TOKEN_STR,
    TOKEN_CHAR,
    TOKEN_OP_ARIT,
    TOKEN_OP_REL,
    TOKEN_OP_LOG,
    TOKEN_OP_ATRIB,
    TOKEN_DELIM,
    TOKEN_EOF,
    TOKEN_ERRO
} TipoToken;

typedef struct {
    TipoToken tipo;
    char lexema[MAX_LEXEMA];
    int linha;
    int coluna;
} Token;

typedef struct {
    Token itens[MAX_TOKENS];
    int quantidade;
} ListaTokens;

typedef struct {
    char nome[MAX_LEXEMA];
    char categoria[32]; /* "identificador", "classe", "metodo", "variavel", "parametro" */
    char tipoDado[32];  /* "int", "float", "bool", "void", etc. */
    char escopo[64];    /* "global", nome da classe ou metodo */
    int linha;
} Simbolo;

typedef struct {
    Simbolo itens[MAX_SIMBOLOS];
    int quantidade;
} TabelaSimbolos;

/* Inicializa a lista de tokens e a tabela de simbolos */
void inicializarListaTokens(ListaTokens *lista);
void inicializarTabelaSimbolos(TabelaSimbolos *tabela);

/* Operacoes da tabela de simbolos simples */
int inserirSimbolo(TabelaSimbolos *tabela, const char *nome, const char *categoria,
                   const char *tipoDado, const char *escopo, int linha);
int buscarSimbolo(const TabelaSimbolos *tabela, const char *nome, const char *escopo);
void imprimirTabelaSimbolos(const TabelaSimbolos *tabela);

/* Executa a analise lexica usando expressoes regulares (Regex) */
int analisarLexico(const char *codigo, ListaTokens *lista, TabelaSimbolos *tabela);

/* Utilitarios de exibicao */
const char* nomeTipoToken(TipoToken tipo);
void imprimirTokens(const ListaTokens *lista);

#endif

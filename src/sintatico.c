#include "sintatico.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ============================================================================
* ESTADO DO PARSER (Analisador Sintatico Descendente Recursivo)
* ============================================================================ */
typedef struct {
    const ListaTokens *tokens;
    int pos;
    int erros;
} Parser;

static const Token* tokenAtual(const Parser *p) {
    if (p->pos < p->tokens->quantidade) {
        return &p->tokens->itens[p->pos];
    }
    return &p->tokens->itens[p->tokens->quantidade - 1];
}

static const Token* proximoToken(const Parser *p, int offset) {
    int idx = p->pos + offset;
    if (idx < p->tokens->quantidade) {
        return &p->tokens->itens[idx];
    }
    return &p->tokens->itens[p->tokens->quantidade - 1];
}

static void avancar(Parser *p) {
    if (p->pos < p->tokens->quantidade - 1) {
        p->pos++;
    }
}

static int verificar(const Parser *p, TipoToken tipo, const char *lexema) {
    const Token *t = tokenAtual(p);
    if (t->tipo != tipo) return 0;
    if (lexema != NULL && strcmp(t->lexema, lexema) != 0) return 0;
    return 1;
}

static int consumir(Parser *p, TipoToken tipo, const char *lexema, const char *mensagemErro) {
    if (verificar(p, tipo, lexema)) {
        avancar(p);
        return 1;
    }
    const Token *t = tokenAtual(p);
    printf("[ERRO SINTATICO] Linha %d: %s (encontrado '%s')\n",
           t->linha, mensagemErro, t->lexema);
    p->erros++;
    return 0;
}

/* ============================================================================
* LOGICA DA ARVORE SINTATICA (AST)
* 1. criarNo(): aloca um novo no da arvore com tipo, valor, tipoDado e linha.
* 2. adicionarFilho(): conecta um sub-no (ex: metodo, atributo, comando)
*    ao no pai (ex: classe, programa, bloco if/while).
* 3. Cada funcao parseX() abaixo corresponde a uma regra da gramatica e
*    retorna a sub-arvore construida para aquela regra.
* ============================================================================ */
static NoAST* criarNo(TipoNoAST tipo, const char *valor, const char *tipoDado, int linha) {
    NoAST *no = (NoAST*)malloc(sizeof(NoAST));
    if (!no) return NULL;
    no->tipo = tipo;
    snprintf(no->valor, MAX_LEXEMA, "%s", valor ? valor : "");
    snprintf(no->tipoDado, sizeof(no->tipoDado), "%s", tipoDado ? tipoDado : "");
    no->linha = linha;
    no->qtdFilhos = 0;
    return no;
}

static void adicionarFilho(NoAST *pai, NoAST *filho) {
    if (pai && filho && pai->qtdFilhos < MAX_FILHOS) {
        pai->filhos[pai->qtdFilhos++] = filho;
    }
}

static int ehTipoDado(const Token *t) {
    if (t->tipo != TOKEN_PALAVRA_RESERVADA) return 0;
    const char *tipos[] = {"int", "float", "double", "char", "void", "bool", NULL};
    for (int i = 0; tipos[i] != NULL; i++) {
        if (strcmp(t->lexema, tipos[i]) == 0) return 1;
    }
    return 0;
}

/* Declaracoes antecipadas da gramatica */
static NoAST* parseComando(Parser *p);
static NoAST* parseExpressao(Parser *p);

static NoAST* parsePrimario(Parser *p) {
    const Token *t = tokenAtual(p);

    if (t->tipo == TOKEN_NUM_INT || t->tipo == TOKEN_NUM_FLOAT ||
        t->tipo == TOKEN_STR || t->tipo == TOKEN_CHAR ||
        (t->tipo == TOKEN_PALAVRA_RESERVADA &&
         (strcmp(t->lexema, "true") == 0 || strcmp(t->lexema, "false") == 0))) {
        const char *tipoLit = "int";
        if (t->tipo == TOKEN_NUM_FLOAT) tipoLit = "float";
        else if (t->tipo == TOKEN_STR) tipoLit = "string";
        else if (t->tipo == TOKEN_CHAR) tipoLit = "char";
        else if (t->tipo == TOKEN_PALAVRA_RESERVADA) tipoLit = "bool";

        NoAST *lit = criarNo(NO_LITERAL, t->lexema, tipoLit, t->linha);
        avancar(p);
        return lit;
    }

    if (t->tipo == TOKEN_ID) {
        char nome[MAX_LEXEMA];
        int linha = t->linha;
        strcpy(nome, t->lexema);
        avancar(p);

        /* Acesso a membro: obj.membro */
        if (verificar(p, TOKEN_DELIM, ".")) {
            avancar(p);
            if (verificar(p, TOKEN_ID, NULL)) {
                char membro[MAX_LEXEMA];
                snprintf(membro, MAX_LEXEMA, "%.120s.%.120s", nome, tokenAtual(p)->lexema);
                strcpy(nome, membro);
                avancar(p);
            }
        }

        /* Chamada de metodo/funcao: nome(args...) */
        if (verificar(p, TOKEN_DELIM, "(")) {
            NoAST *chamada = criarNo(NO_CHAMADA, nome, "", linha);
            avancar(p);
            while (!verificar(p, TOKEN_DELIM, ")") && !verificar(p, TOKEN_EOF, NULL)) {
                adicionarFilho(chamada, parseExpressao(p));
                if (verificar(p, TOKEN_DELIM, ",")) avancar(p);
                else break;
            }
            consumir(p, TOKEN_DELIM, ")", "Esperado ')' apos argumentos da chamada");
            return chamada;
        }

        return criarNo(NO_IDENTIFICADOR, nome, "", linha);
    }

    if (verificar(p, TOKEN_DELIM, "(")) {
        avancar(p);
        NoAST *expr = parseExpressao(p);
        consumir(p, TOKEN_DELIM, ")", "Esperado ')' na expressao");
        return expr;
    }

    printf("[ERRO SINTATICO] Linha %d: Expressao invalida perto de '%s'\n", t->linha, t->lexema);
    p->erros++;
    avancar(p);
    return criarNo(NO_EXPRESSAO, "erro", "", t->linha);
}

static NoAST* parseExpressao(Parser *p) {
    NoAST *esq = parsePrimario(p);

    while (verificar(p, TOKEN_OP_ARIT, NULL) ||
           verificar(p, TOKEN_OP_REL, NULL) ||
           verificar(p, TOKEN_OP_LOG, NULL)) {
        const Token *op = tokenAtual(p);
        /* Trata operador unario ++ / -- apos identificador */
        if (strcmp(op->lexema, "++") == 0 || strcmp(op->lexema, "--") == 0) {
            NoAST *expr = criarNo(NO_EXPRESSAO, op->lexema, "", op->linha);
            adicionarFilho(expr, esq);
            avancar(p);
            esq = expr;
            continue;
        }
        NoAST *expr = criarNo(NO_EXPRESSAO, op->lexema, "", op->linha);
        avancar(p);
        adicionarFilho(expr, esq);
        adicionarFilho(expr, parsePrimario(p));
        esq = expr;
    }

    return esq;
}

static NoAST* parseDeclaracaoVariavel(Parser *p, const char *tipo, const char *nome, int linha) {
    NoAST *var = criarNo(NO_DECLARACAO_VAR, nome, tipo, linha);
    if (verificar(p, TOKEN_OP_ATRIB, "=")) {
        avancar(p);
        adicionarFilho(var, parseExpressao(p));
    }
    consumir(p, TOKEN_DELIM, ";", "Esperado ';' apos declaracao de variavel");
    return var;
}

static NoAST* parseBloco(Parser *p, NoAST *pai) {
    consumir(p, TOKEN_DELIM, "{", "Esperado '{' para iniciar bloco");
    while (!verificar(p, TOKEN_DELIM, "}") && !verificar(p, TOKEN_EOF, NULL)) {
        NoAST *cmd = parseComando(p);
        if (cmd) adicionarFilho(pai, cmd);
    }
    consumir(p, TOKEN_DELIM, "}", "Esperado '}' para fechar bloco");
    return pai;
}

static NoAST* parseComando(Parser *p) {
    const Token *t = tokenAtual(p);

    /* Declaracao de variavel local: <tipo> <id> (= <expr>)?; */
    if (ehTipoDado(t)) {
        char tipo[32];
        strcpy(tipo, t->lexema);
        int linha = t->linha;
        avancar(p);

        if (!verificar(p, TOKEN_ID, NULL)) {
            consumir(p, TOKEN_ID, NULL, "Esperado identificador apos tipo");
            return NULL;
        }
        char nome[MAX_LEXEMA];
        strcpy(nome, tokenAtual(p)->lexema);
        avancar(p);
        return parseDeclaracaoVariavel(p, tipo, nome, linha);
    }

    /* Estrutura condicional: if (<expr>) { ... } (else { ... })? */
    if (verificar(p, TOKEN_PALAVRA_RESERVADA, "if")) {
        NoAST *noIf = criarNo(NO_IF, "if", "", t->linha);
        avancar(p);
        consumir(p, TOKEN_DELIM, "(", "Esperado '(' apos 'if'");
        adicionarFilho(noIf, parseExpressao(p));
        consumir(p, TOKEN_DELIM, ")", "Esperado ')' apos condicao do 'if'");
        parseBloco(p, noIf);
        if (verificar(p, TOKEN_PALAVRA_RESERVADA, "else")) {
            avancar(p);
            parseBloco(p, noIf);
        }
        return noIf;
    }

    /* Laco de repeticao: while (<expr>) { ... } */
    if (verificar(p, TOKEN_PALAVRA_RESERVADA, "while")) {
        NoAST *noWhile = criarNo(NO_WHILE, "while", "", t->linha);
        avancar(p);
        consumir(p, TOKEN_DELIM, "(", "Esperado '(' apos 'while'");
        adicionarFilho(noWhile, parseExpressao(p));
        consumir(p, TOKEN_DELIM, ")", "Esperado ')' apos condicao do 'while'");
        parseBloco(p, noWhile);
        return noWhile;
    }

    /* Retorno: return <expr>?; */
    if (verificar(p, TOKEN_PALAVRA_RESERVADA, "return")) {
        NoAST *noRet = criarNo(NO_RETURN, "return", "", t->linha);
        avancar(p);
        if (!verificar(p, TOKEN_DELIM, ";")) {
            adicionarFilho(noRet, parseExpressao(p));
        }
        consumir(p, TOKEN_DELIM, ";", "Esperado ';' apos 'return'");
        return noRet;
    }

    /* Atribuicao ou chamada de metodo/funcao */
    if (t->tipo == TOKEN_ID) {
        if (proximoToken(p, 1)->tipo == TOKEN_OP_ATRIB) {
            char nome[MAX_LEXEMA];
            int linha = t->linha;
            strcpy(nome, t->lexema);
            avancar(p); /* consome ID */
            avancar(p); /* consome operador de atribuicao */
            NoAST *atrib = criarNo(NO_ATRIBUICAO, nome, "", linha);
            adicionarFilho(atrib, parseExpressao(p));
            consumir(p, TOKEN_DELIM, ";", "Esperado ';' apos atribuicao");
            return atrib;
        }
        NoAST *expr = parseExpressao(p);
        consumir(p, TOKEN_DELIM, ";", "Esperado ';' apos expressao");
        return expr;
    }

    printf("[ERRO SINTATICO] Linha %d: Comando inesperado '%s'\n", t->linha, t->lexema);
    p->erros++;
    avancar(p);
    return NULL;
}

static NoAST* parseMetodoOuVariavel(Parser *p, const char *tipo, const char *nome, int linha) {
    /* Se houver '(', e um metodo/funcao; caso contrario, e atributo/variavel */
    if (verificar(p, TOKEN_DELIM, "(")) {
        NoAST *metodo = criarNo(NO_METODO, nome, tipo, linha);
        avancar(p);

        while (!verificar(p, TOKEN_DELIM, ")") && !verificar(p, TOKEN_EOF, NULL)) {
            if (ehTipoDado(tokenAtual(p))) {
                char tipoParam[32];
                strcpy(tipoParam, tokenAtual(p)->lexema);
                int linhaParam = tokenAtual(p)->linha;
                avancar(p);
                if (verificar(p, TOKEN_ID, NULL)) {
                    adicionarFilho(metodo, criarNo(NO_PARAMETRO, tokenAtual(p)->lexema, tipoParam, linhaParam));
                    avancar(p);
                } else {
                    consumir(p, TOKEN_ID, NULL, "Esperado nome do parametro");
                }
                if (verificar(p, TOKEN_DELIM, ",")) avancar(p);
                else break;
            } else {
                printf("[ERRO SINTATICO] Linha %d: Tipo de parametro invalido '%s'\n",
                       tokenAtual(p)->linha, tokenAtual(p)->lexema);
                p->erros++;
                break;
            }
        }
        consumir(p, TOKEN_DELIM, ")", "Esperado ')' apos parametros do metodo");

        if (verificar(p, TOKEN_DELIM, "{")) {
            parseBloco(p, metodo);
        } else {
            consumir(p, TOKEN_DELIM, ";", "Esperado '{' ou ';' apos cabecalho do metodo");
        }
        return metodo;
    }

    return parseDeclaracaoVariavel(p, tipo, nome, linha);
}

static NoAST* parseClasse(Parser *p) {
    int linha = tokenAtual(p)->linha;
    avancar(p); /* consome 'class' */

    if (!verificar(p, TOKEN_ID, NULL)) {
        consumir(p, TOKEN_ID, NULL, "Esperado nome da classe apos 'class'");
        return NULL;
    }
    NoAST *classe = criarNo(NO_CLASSE, tokenAtual(p)->lexema, "class", linha);
    avancar(p);

    consumir(p, TOKEN_DELIM, "{", "Esperado '{' na definicao da classe");
    while (!verificar(p, TOKEN_DELIM, "}") && !verificar(p, TOKEN_EOF, NULL)) {
        const Token *t = tokenAtual(p);
        if (t->tipo == TOKEN_PALAVRA_RESERVADA &&
            (strcmp(t->lexema, "public") == 0 ||
             strcmp(t->lexema, "private") == 0 ||
             strcmp(t->lexema, "protected") == 0)) {
            NoAST *mod = criarNo(NO_MODIFICADOR_ACESSO, t->lexema, "", t->linha);
            adicionarFilho(classe, mod);
            avancar(p);
            consumir(p, TOKEN_DELIM, ":", "Esperado ':' apos modificador de acesso");
        } else if (ehTipoDado(t)) {
            char tipo[32];
            strcpy(tipo, t->lexema);
            int l = t->linha;
            avancar(p);
            if (verificar(p, TOKEN_ID, NULL)) {
                char nome[MAX_LEXEMA];
                strcpy(nome, tokenAtual(p)->lexema);
                avancar(p);
                adicionarFilho(classe, parseMetodoOuVariavel(p, tipo, nome, l));
            } else {
                consumir(p, TOKEN_ID, NULL, "Esperado identificador de membro na classe");
            }
        } else {
            printf("[ERRO SINTATICO] Linha %d: Membro invalido na classe '%s'\n", t->linha, t->lexema);
            p->erros++;
            avancar(p);
        }
    }
    consumir(p, TOKEN_DELIM, "}", "Esperado '}' ao final da classe");
    consumir(p, TOKEN_DELIM, ";", "Esperado ';' apos fechamento da classe");
    return classe;
}

NoAST* analisarSintatico(const ListaTokens *tokens, int *qtdErros) {
    Parser p = { tokens, 0, 0 };
    NoAST *raiz = criarNo(NO_PROGRAMA, "Programa", "", 1);

    while (!verificar(&p, TOKEN_EOF, NULL)) {
        const Token *t = tokenAtual(&p);
        if (verificar(&p, TOKEN_PALAVRA_RESERVADA, "class")) {
            adicionarFilho(raiz, parseClasse(&p));
        } else if (ehTipoDado(t)) {
            char tipo[32];
            strcpy(tipo, t->lexema);
            int linha = t->linha;
            avancar(&p);
            if (verificar(&p, TOKEN_ID, NULL)) {
                char nome[MAX_LEXEMA];
                strcpy(nome, tokenAtual(&p)->lexema);
                avancar(&p);
                adicionarFilho(raiz, parseMetodoOuVariavel(&p, tipo, nome, linha));
            } else {
                consumir(&p, TOKEN_ID, NULL, "Esperado identificador apos tipo");
            }
        } else {
            printf("[ERRO SINTATICO] Linha %d: Declaracao global invalida perto de '%s'\n",
                   t->linha, t->lexema);
            p.erros++;
            avancar(&p);
        }
    }

    if (qtdErros) *qtdErros = p.erros;
    return raiz;
}

static const char* nomeNoAST(TipoNoAST tipo) {
    switch (tipo) {
        case NO_PROGRAMA:           return "PROGRAMA";
        case NO_CLASSE:             return "CLASSE";
        case NO_MODIFICADOR_ACESSO: return "ACESSO";
        case NO_METODO:             return "METODO";
        case NO_PARAMETRO:          return "PARAMETRO";
        case NO_DECLARACAO_VAR:     return "VAR";
        case NO_ATRIBUICAO:         return "ATRIBUICAO";
        case NO_IF:                 return "IF";
        case NO_WHILE:              return "WHILE";
        case NO_RETURN:             return "RETURN";
        case NO_CHAMADA:            return "CHAMADA";
        case NO_EXPRESSAO:          return "EXPR";
        case NO_LITERAL:            return "LITERAL";
        case NO_IDENTIFICADOR:      return "ID";
        default:                    return "NO";
    }
}

void imprimirAST(const NoAST *no, int nivel) {
    if (!no) return;
    for (int i = 0; i < nivel; i++) printf("  ");
    if (no->tipoDado[0] != '\0') {
        printf("[%s] %s : %s (L%d)\n", nomeNoAST(no->tipo), no->valor, no->tipoDado, no->linha);
    } else {
        printf("[%s] %s (L%d)\n", nomeNoAST(no->tipo), no->valor, no->linha);
    }
    for (int i = 0; i < no->qtdFilhos; i++) {
        imprimirAST(no->filhos[i], nivel + 1);
    }
}

void liberarAST(NoAST *no) {
    if (!no) return;
    for (int i = 0; i < no->qtdFilhos; i++) {
        liberarAST(no->filhos[i]);
    }
    free(no);
}

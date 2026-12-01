#include "semantico.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    TabelaSimbolos *tabela;
    char escopoAtual[64];
    char tipoRetornoAtual[32];
    int erros;
} ContextoSemantico;

/* Atualiza ou insere simbolo com categoria, tipo e escopo corretos */
static void registrarOuAtualizarSimbolo(ContextoSemantico *ctx, const char *nome,
                                        const char *categoria, const char *tipoDado, int linha) {
    int idxEscopo = buscarSimbolo(ctx->tabela, nome, ctx->escopoAtual);
    if (idxEscopo != -1) {
        if (strcmp(ctx->tabela->itens[idxEscopo].categoria, "identificador") == 0) {
            Simbolo *s = &ctx->tabela->itens[idxEscopo];
            snprintf(s->categoria, sizeof(s->categoria), "%s", categoria);
            snprintf(s->tipoDado, sizeof(s->tipoDado), "%s", tipoDado);
            s->linha = linha;
            return;
        }
        printf("[ERRO SEMANTICO] Linha %d: redeclaracao de '%s' no escopo '%s' (declarado anteriormente na linha %d)\n",
               linha, nome, ctx->escopoAtual, ctx->tabela->itens[idxEscopo].linha);
        ctx->erros++;
        return;
    }

    /* Se o lexico cadastrou como 'identificador' generico em 'global', reutiliza ou cria novo */
    int idxGlobal = buscarSimbolo(ctx->tabela, nome, "global");
    if (idxGlobal != -1 && strcmp(ctx->tabela->itens[idxGlobal].categoria, "identificador") == 0) {
        Simbolo *s = &ctx->tabela->itens[idxGlobal];
        snprintf(s->categoria, sizeof(s->categoria), "%s", categoria);
        snprintf(s->tipoDado, sizeof(s->tipoDado), "%s", tipoDado);
        snprintf(s->escopo, sizeof(s->escopo), "%s", ctx->escopoAtual);
        s->linha = linha;
        return;
    }

    inserirSimbolo(ctx->tabela, nome, categoria, tipoDado, ctx->escopoAtual, linha);
}

static const Simbolo* resolverSimbolo(const ContextoSemantico *ctx, const char *nome) {
    int idx = buscarSimbolo(ctx->tabela, nome, ctx->escopoAtual);
    if (idx != -1) return &ctx->tabela->itens[idx];

    idx = buscarSimbolo(ctx->tabela, nome, NULL);
    if (idx != -1 && strcmp(ctx->tabela->itens[idx].categoria, "identificador") != 0) {
        return &ctx->tabela->itens[idx];
    }
    return NULL;
}

static const char* inferirTipoExpressao(ContextoSemantico *ctx, const NoAST *no) {
    if (!no) return "desconhecido";

    if (no->tipo == NO_LITERAL) {
        return no->tipoDado;
    }

    if (no->tipo == NO_IDENTIFICADOR) {
        const Simbolo *s = resolverSimbolo(ctx, no->valor);
        if (!s) {
            printf("[ERRO SEMANTICO] Linha %d: identificador '%s' nao declarado\n",
                   no->linha, no->valor);
            ctx->erros++;
            return "desconhecido";
        }
        return s->tipoDado;
    }

    if (no->tipo == NO_CHAMADA) {
        /* Para chamadas como obj.metodo(), extrai o nome apos '.' se houver */
        const char *nomeFunc = strchr(no->valor, '.');
        nomeFunc = nomeFunc ? (nomeFunc + 1) : no->valor;

        const Simbolo *s = resolverSimbolo(ctx, nomeFunc);
        if (!s) {
            printf("[ERRO SEMANTICO] Linha %d: funcao/metodo '%s' nao declarado\n",
                   no->linha, no->valor);
            ctx->erros++;
            return "desconhecido";
        }
        for (int i = 0; i < no->qtdFilhos; i++) {
            inferirTipoExpressao(ctx, no->filhos[i]);
        }
        return s->tipoDado;
    }

    if (no->tipo == NO_EXPRESSAO) {
        if (no->qtdFilhos == 1) {
            return inferirTipoExpressao(ctx, no->filhos[0]);
        }
        if (no->qtdFilhos >= 2) {
            const char *t1 = inferirTipoExpressao(ctx, no->filhos[0]);
            const char *t2 = inferirTipoExpressao(ctx, no->filhos[1]);
            if (strcmp(no->valor, "==") == 0 || strcmp(no->valor, "!=") == 0 ||
                strcmp(no->valor, "<") == 0 || strcmp(no->valor, ">") == 0 ||
                strcmp(no->valor, "<=") == 0 || strcmp(no->valor, ">=") == 0 ||
                strcmp(no->valor, "&&") == 0 || strcmp(no->valor, "||") == 0) {
                return "bool";
            }
            if (strcmp(t1, "float") == 0 || strcmp(t2, "float") == 0 ||
                strcmp(t1, "double") == 0 || strcmp(t2, "double") == 0) {
                return "float";
            }
            return t1;
        }
    }

    return "desconhecido";
}

static int tiposCompativeis(const char *destino, const char *origem) {
    if (strcmp(destino, "desconhecido") == 0 || strcmp(origem, "desconhecido") == 0) return 1;
    if (strcmp(destino, origem) == 0) return 1;
    if ((strcmp(destino, "float") == 0 || strcmp(destino, "double") == 0) &&
        strcmp(origem, "int") == 0) {
        return 1;
    }
    return 0;
}

static void visitarAST(ContextoSemantico *ctx, const NoAST *no) {
    if (!no) return;

    switch (no->tipo) {
        case NO_PROGRAMA:
            for (int i = 0; i < no->qtdFilhos; i++) {
                visitarAST(ctx, no->filhos[i]);
            }
            break;

        case NO_CLASSE: {
            char escopoAnterior[64];
            strcpy(escopoAnterior, ctx->escopoAtual);
            registrarOuAtualizarSimbolo(ctx, no->valor, "classe", "class", no->linha);
            snprintf(ctx->escopoAtual, sizeof(ctx->escopoAtual), "%.63s", no->valor);
            for (int i = 0; i < no->qtdFilhos; i++) {
                visitarAST(ctx, no->filhos[i]);
            }
            strcpy(ctx->escopoAtual, escopoAnterior);
            break;
        }

        case NO_METODO: {
            char escopoAnterior[64];
            char retornoAnterior[32];
            strcpy(escopoAnterior, ctx->escopoAtual);
            strcpy(retornoAnterior, ctx->tipoRetornoAtual);

            registrarOuAtualizarSimbolo(ctx, no->valor, "metodo", no->tipoDado, no->linha);
            snprintf(ctx->escopoAtual, sizeof(ctx->escopoAtual), "%.63s", no->valor);
            snprintf(ctx->tipoRetornoAtual, sizeof(ctx->tipoRetornoAtual), "%.31s", no->tipoDado);

            for (int i = 0; i < no->qtdFilhos; i++) {
                visitarAST(ctx, no->filhos[i]);
            }
            strcpy(ctx->escopoAtual, escopoAnterior);
            strcpy(ctx->tipoRetornoAtual, retornoAnterior);
            break;
        }

        case NO_PARAMETRO:
            registrarOuAtualizarSimbolo(ctx, no->valor, "parametro", no->tipoDado, no->linha);
            break;

        case NO_DECLARACAO_VAR:
            registrarOuAtualizarSimbolo(ctx, no->valor, "variavel", no->tipoDado, no->linha);
            if (no->qtdFilhos > 0) {
                const char *tipoExpr = inferirTipoExpressao(ctx, no->filhos[0]);
                if (!tiposCompativeis(no->tipoDado, tipoExpr)) {
                    printf("[ERRO SEMANTICO] Linha %d: tipo incompativel na inicializacao de '%s' (%s = %s)\n",
                           no->linha, no->valor, no->tipoDado, tipoExpr);
                    ctx->erros++;
                }
            }
            break;

        case NO_ATRIBUICAO: {
            const Simbolo *s = resolverSimbolo(ctx, no->valor);
            if (!s) {
                printf("[ERRO SEMANTICO] Linha %d: variavel '%s' nao declarada\n",
                       no->linha, no->valor);
                ctx->erros++;
            } else if (no->qtdFilhos > 0) {
                const char *tipoExpr = inferirTipoExpressao(ctx, no->filhos[0]);
                if (!tiposCompativeis(s->tipoDado, tipoExpr)) {
                    printf("[ERRO SEMANTICO] Linha %d: atribuicao incompativel para '%s' (%s = %s)\n",
                           no->linha, no->valor, s->tipoDado, tipoExpr);
                    ctx->erros++;
                }
            }
            break;
        }

        case NO_IF:
        case NO_WHILE:
            for (int i = 0; i < no->qtdFilhos; i++) {
                if (i == 0) inferirTipoExpressao(ctx, no->filhos[i]);
                else visitarAST(ctx, no->filhos[i]);
            }
            break;

        case NO_RETURN:
            if (strcmp(ctx->tipoRetornoAtual, "void") == 0 && no->qtdFilhos > 0) {
                printf("[ERRO SEMANTICO] Linha %d: metodo 'void' nao deve retornar valor\n", no->linha);
                ctx->erros++;
            } else if (no->qtdFilhos > 0) {
                const char *tipoRet = inferirTipoExpressao(ctx, no->filhos[0]);
                if (!tiposCompativeis(ctx->tipoRetornoAtual, tipoRet)) {
                    printf("[ERRO SEMANTICO] Linha %d: tipo de retorno incompativel (esperado '%s', obtido '%s')\n",
                           no->linha, ctx->tipoRetornoAtual, tipoRet);
                    ctx->erros++;
                }
            }
            break;

        case NO_CHAMADA:
        case NO_EXPRESSAO:
            inferirTipoExpressao(ctx, no);
            break;

        default:
            break;
    }
}

int analisarSemantico(const NoAST *raiz, TabelaSimbolos *tabela) {
    ContextoSemantico ctx;
    ctx.tabela = tabela;
    strcpy(ctx.escopoAtual, "global");
    strcpy(ctx.tipoRetornoAtual, "void");
    ctx.erros = 0;

    visitarAST(&ctx, raiz);
    return ctx.erros;
}

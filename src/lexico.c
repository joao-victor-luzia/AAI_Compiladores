#include "lexico.h"
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * MOTOR DE REGEX SIMPLES (suporta: literais, '.', '[...]', '[^...]', '*', '+',
 * '?', '*?', '()', '|', e escapes '\+', '\*', '\.', '\\', '\n', '\t', '\r',
 * '\s', '\S', etc.) para casar padroes no inicio da entrada restante.
 * ============================================================================ */

static int matchHere(const char *pat, const char *text, const char **endMatch);

static int isWhitespaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

static int matchEscape(char esc, char c) {
    switch (esc) {
        case 'n': return c == '\n';
        case 't': return c == '\t';
        case 'r': return c == '\r';
        case 's': return isWhitespaceChar(c);
        case 'S': return c != '\0' && !isWhitespaceChar(c);
        default:  return c == esc;
    }
}

static int matchClass(const char *pat, char c, const char **nextPat) {
    int negate = 0;
    int matched = 0;
    const char *p = pat + 1; /* pula '[' */

    if (c == '\0') return 0;

    if (*p == '^') {
        negate = 1;
        p++;
    }

    while (*p != '\0' && *p != ']') {
        if (*p == '\\' && *(p + 1) != '\0') {
            p++;
            if (matchEscape(*p, c)) matched = 1;
            p++;
        } else if (*(p + 1) == '-' && *(p + 2) != '\0' && *(p + 2) != ']') {
            char start = *p;
            char end = *(p + 2);
            if ((unsigned char)c >= (unsigned char)start &&
                (unsigned char)c <= (unsigned char)end) {
                matched = 1;
            }
            p += 3;
        } else {
            if (c == *p) matched = 1;
            p++;
        }
    }

    if (*p == ']') p++;
    *nextPat = p;
    return negate ? !matched : matched;
}

static const char* skipAtom(const char *pat) {
    if (*pat == '(') {
        int depth = 1;
        pat++;
        while (*pat != '\0' && depth > 0) {
            if (*pat == '\\' && *(pat + 1) != '\0') {
                pat += 2;
                continue;
            }
            if (*pat == '[') {
                pat++;
                while (*pat != '\0' && *pat != ']') {
                    if (*pat == '\\' && *(pat + 1) != '\0') pat++;
                    pat++;
                }
                if (*pat == ']') pat++;
                continue;
            }
            if (*pat == '(') depth++;
            else if (*pat == ')') depth--;
            pat++;
        }
        return pat;
    }
    if (*pat == '[') {
        pat++;
        if (*pat == '^') pat++;
        while (*pat != '\0' && *pat != ']') {
            if (*pat == '\\' && *(pat + 1) != '\0') pat++;
            pat++;
        }
        if (*pat == ']') pat++;
        return pat;
    }
    if (*pat == '\\' && *(pat + 1) != '\0') {
        return pat + 2;
    }
    return pat + 1;
}

static int matchSingleAtom(const char *pat, const char *text, const char **endAtom) {
    if (*text == '\0') return 0;

    if (*pat == '.') {
        if (*text == '\n') return 0;
        *endAtom = text + 1;
        return 1;
    }
    if (*pat == '[') {
        const char *dummy = NULL;
        if (matchClass(pat, *text, &dummy)) {
            *endAtom = text + 1;
            return 1;
        }
        return 0;
    }
    if (*pat == '\\' && *(pat + 1) != '\0') {
        if (matchEscape(*(pat + 1), *text)) {
            *endAtom = text + 1;
            return 1;
        }
        return 0;
    }
    if (*pat == *text) {
        *endAtom = text + 1;
        return 1;
    }
    return 0;
}

/* Tenta casar uma alternativa (sem '|' no nivel atual) */
static int matchSeq(const char *pat, const char *text, const char **endMatch) {
    if (*pat == '\0' || *pat == '|' || *pat == ')') {
        *endMatch = text;
        return 1;
    }

    const char *afterAtom = skipAtom(pat);
    char quant = *afterAtom;
    int nonGreedy = 0;
    const char *restPat = afterAtom;

    if (quant == '*' || quant == '+' || quant == '?') {
        restPat++;
        if (quant == '*' && *restPat == '?') {
            nonGreedy = 1;
            restPat++;
        }
    } else {
        quant = '\0';
    }

    /* Grupo (...) */
    if (*pat == '(') {
        /* Extrai subpadrao do grupo */
        char sub[512];
        size_t len = (size_t)(afterAtom - pat - 2);
        if (len >= sizeof(sub)) len = sizeof(sub) - 1;
        memcpy(sub, pat + 1, len);
        sub[len] = '\0';

        if (quant == '\0') {
            const char *afterGroup = NULL;
            if (matchHere(sub, text, &afterGroup)) {
                return matchSeq(restPat, afterGroup, endMatch);
            }
            return 0;
        }
        if (quant == '?') {
            const char *afterGroup = NULL;
            if (matchHere(sub, text, &afterGroup) && matchSeq(restPat, afterGroup, endMatch)) {
                return 1;
            }
            return matchSeq(restPat, text, endMatch);
        }
        /* '*' ou '+' em grupo */
        const char *cur = text;
        int count = 0;
        const char *positions[256];
        positions[0] = text;
        while (count < 255) {
            const char *next = NULL;
            if (!matchHere(sub, cur, &next) || next == cur) break;
            cur = next;
            positions[++count] = cur;
        }
        int minCount = (quant == '+') ? 1 : 0;
        if (nonGreedy) {
            for (int i = minCount; i <= count; i++) {
                if (matchSeq(restPat, positions[i], endMatch)) return 1;
            }
        } else {
            for (int i = count; i >= minCount; i--) {
                if (matchSeq(restPat, positions[i], endMatch)) return 1;
            }
        }
        return 0;
    }

    /* Atomo simples com quantificador */
    if (quant == '\0') {
        const char *afterSingle = NULL;
        if (matchSingleAtom(pat, text, &afterSingle)) {
            return matchSeq(restPat, afterSingle, endMatch);
        }
        return 0;
    }

    if (quant == '?') {
        const char *afterSingle = NULL;
        if (matchSingleAtom(pat, text, &afterSingle) && matchSeq(restPat, afterSingle, endMatch)) {
            return 1;
        }
        return matchSeq(restPat, text, endMatch);
    }

    /* '*' ou '+' */
    const char *cur = text;
    int count = 0;
    while (1) {
        const char *next = NULL;
        if (!matchSingleAtom(pat, cur, &next)) break;
        cur = next;
        count++;
        if (nonGreedy && count >= (quant == '+' ? 1 : 0)) {
            if (matchSeq(restPat, cur, endMatch)) return 1;
        }
    }

    int minCount = (quant == '+') ? 1 : 0;
    if (nonGreedy) {
        if (minCount == 0 && matchSeq(restPat, text, endMatch)) return 1;
        return 0;
    }

    /* Guloso: tenta do maior casamento ate o menor */
    while (count >= minCount) {
        if (matchSeq(restPat, text + count, endMatch)) return 1;
        count--;
    }
    return 0;
}

static int matchHere(const char *pat, const char *text, const char **endMatch) {
    const char *p = pat;
    while (1) {
        const char *bestEnd = NULL;
        if (matchSeq(p, text, &bestEnd)) {
            *endMatch = bestEnd;
            return 1;
        }
        /* Avanca para a proxima alternativa '|' no mesmo nivel de parenteses */
        int depth = 0;
        while (*p != '\0') {
            if (*p == '\\' && *(p + 1) != '\0') {
                p += 2;
                continue;
            }
            if (*p == '[') {
                p++;
                while (*p != '\0' && *p != ']') {
                    if (*p == '\\' && *(p + 1) != '\0') p++;
                    p++;
                }
                if (*p == ']') p++;
                continue;
            }
            if (*p == '(') depth++;
            else if (*p == ')') {
                if (depth == 0) break;
                depth--;
            } else if (*p == '|' && depth == 0) {
                break;
            }
            p++;
        }
        if (*p == '|') {
            p++;
        } else {
            break;
        }
    }
    return 0;
}

static int regexMatchInicio(const char *regex, const char *texto, int *tamanhoMatch) {
    const char *fim = NULL;
    if (matchHere(regex, texto, &fim) && fim > texto) {
        *tamanhoMatch = (int)(fim - texto);
        return 1;
    }
    return 0;
}

/* ============================================================================
 * REGRAS LEXICAS BASEADAS NA DOCUMENTACAO (PDF)
 * ============================================================================ */

typedef struct {
    int ignorar;
    TipoToken tipo;
    const char *regex;
} RegraLexica;

static const RegraLexica REGRAS[] = {
    /* Espaco em branco (WS) - ignorado */
    { 1, TOKEN_EOF,       "[ \\t\\n\\r]+" },
    /* Comentarios de linha e de bloco (COMENT) - ignorados */
    { 1, TOKEN_EOF,       "//[^\\n]*|/\\*[\\s\\S]*?\\*/" },
    /* Numero Real / Ponto Flutuante (NUM_FLOAT) - antes de NUM_INT */
    { 0, TOKEN_NUM_FLOAT, "[0-9]+\\.[0-9]+" },
    /* Numero Inteiro (NUM_INT) */
    { 0, TOKEN_NUM_INT,   "[0-9]+" },
    /* Literal String (STR) */
    { 0, TOKEN_STR,       "\"[^\"\\n]*\"" },
    /* Literal Caractere (CHAR) */
    { 0, TOKEN_CHAR,      "'[^'\\n]'" },
    /* Delimitadores compostos '->' e '::' antes de '-' e ':' */
    { 0, TOKEN_DELIM,     "->|::" },
    /* Operador Logico e Bitwise (compostos primeiro) */
    { 0, TOKEN_OP_LOG,    "&&|\\|\\||<<|>>" },
    /* Operador Relacional */
    { 0, TOKEN_OP_REL,    "==|!=|<=|>=|<|>" },
    /* Operador de Atribuicao (compostos antes de OP_ARIT simples) */
    { 0, TOKEN_OP_ATRIB,  "=|\\+=|-=|\\*=|/=|%=" },
    /* Operador Aritmetico */
    { 0, TOKEN_OP_ARIT,   "\\+\\+|--|\\+|-|\\*|/|%" },
    /* Operador Logico e Bitwise simples */
    { 0, TOKEN_OP_LOG,    "!|&|\\||\\^|~" },
    /* Delimitador / Pontuacao */
    { 0, TOKEN_DELIM,     "\\(|\\)|\\{|\\}|\\[|\\]|;|,|\\.|:" },
    /* Identificador (ID) - depois verifica tabela de palavras reservadas */
    { 0, TOKEN_ID,        "[a-zA-Z_][a-zA-Z0-9_]*" }
};

static const char *PALAVRAS_RESERVADAS[] = {
    "int", "float", "double", "char", "void", "bool", "short", "long",
    "signed", "unsigned", "auto", "wchar_t",
    "if", "else", "switch", "case", "default", "while", "do", "for",
    "break", "continue", "return", "goto",
    "class", "struct", "union", "enum", "public", "private", "protected",
    "friend", "virtual", "this", "namespace", "using", "template", "typename",
    "const", "static", "extern", "mutable", "volatile", "inline", "new",
    "delete", "sizeof", "typedef", "try", "catch", "throw",
    "true", "false", "nullptr",
    NULL
};

static int ehPalavraReservada(const char *lexema) {
    for (int i = 0; PALAVRAS_RESERVADAS[i] != NULL; i++) {
        if (strcmp(lexema, PALAVRAS_RESERVADAS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

void inicializarListaTokens(ListaTokens *lista) {
    lista->quantidade = 0;
}

void inicializarTabelaSimbolos(TabelaSimbolos *tabela) {
    tabela->quantidade = 0;
}

int buscarSimbolo(const TabelaSimbolos *tabela, const char *nome, const char *escopo) {
    for (int i = 0; i < tabela->quantidade; i++) {
        if (strcmp(tabela->itens[i].nome, nome) == 0 &&
            (escopo == NULL || strcmp(tabela->itens[i].escopo, escopo) == 0)) {
            return i;
        }
    }
    return -1;
}

int inserirSimbolo(TabelaSimbolos *tabela, const char *nome, const char *categoria,
                   const char *tipoDado, const char *escopo, int linha) {
    int idx = buscarSimbolo(tabela, nome, escopo);
    if (idx != -1) {
        return idx;
    }
    if (tabela->quantidade >= MAX_SIMBOLOS) {
        return -1;
    }
    Simbolo *s = &tabela->itens[tabela->quantidade];
    snprintf(s->nome, MAX_LEXEMA, "%s", nome);
    snprintf(s->categoria, sizeof(s->categoria), "%s", categoria);
    snprintf(s->tipoDado, sizeof(s->tipoDado), "%s", tipoDado);
    snprintf(s->escopo, sizeof(s->escopo), "%s", escopo);
    s->linha = linha;
    return tabela->quantidade++;
}

int analisarLexico(const char *codigo, ListaTokens *lista, TabelaSimbolos *tabela) {
    inicializarListaTokens(lista);
    inicializarTabelaSimbolos(tabela);

    int pos = 0;
    int linha = 1;
    int coluna = 1;
    int erros = 0;
    int numRegras = (int)(sizeof(REGRAS) / sizeof(REGRAS[0]));

    while (codigo[pos] != '\0') {
        int casou = 0;

        for (int r = 0; r < numRegras; r++) {
            int len = 0;
            if (regexMatchInicio(REGRAS[r].regex, &codigo[pos], &len)) {
                if (!REGRAS[r].ignorar && lista->quantidade < MAX_TOKENS - 1) {
                    Token *tok = &lista->itens[lista->quantidade++];
                    int copyLen = len < MAX_LEXEMA - 1 ? len : MAX_LEXEMA - 1;
                    memcpy(tok->lexema, &codigo[pos], (size_t)copyLen);
                    tok->lexema[copyLen] = '\0';
                    tok->linha = linha;
                    tok->coluna = coluna;

                    if (REGRAS[r].tipo == TOKEN_ID && ehPalavraReservada(tok->lexema)) {
                        tok->tipo = TOKEN_PALAVRA_RESERVADA;
                    } else {
                        tok->tipo = REGRAS[r].tipo;
                        if (tok->tipo == TOKEN_ID) {
                            inserirSimbolo(tabela, tok->lexema, "identificador", "indefinido", "global", linha);
                        }
                    }
                }

                /* Atualiza linha e coluna */
                for (int i = 0; i < len; i++) {
                    if (codigo[pos + i] == '\n') {
                        linha++;
                        coluna = 1;
                    } else {
                        coluna++;
                    }
                }
                pos += len;
                casou = 1;
                break;
            }
        }

        if (!casou) {
            printf("[ERRO LEXICO] Linha %d, Coluna %d: caractere invalido '%c'\n",
                   linha, coluna, codigo[pos]);
            if (lista->quantidade < MAX_TOKENS - 1) {
                Token *tok = &lista->itens[lista->quantidade++];
                tok->tipo = TOKEN_ERRO;
                tok->lexema[0] = codigo[pos];
                tok->lexema[1] = '\0';
                tok->linha = linha;
                tok->coluna = coluna;
            }
            erros++;
            coluna++;
            pos++;
        }
    }

    /* Adiciona token EOF */
    if (lista->quantidade < MAX_TOKENS) {
        Token *eof = &lista->itens[lista->quantidade++];
        eof->tipo = TOKEN_EOF;
        strcpy(eof->lexema, "EOF");
        eof->linha = linha;
        eof->coluna = coluna;
    }

    return erros;
}

const char* nomeTipoToken(TipoToken tipo) {
    switch (tipo) {
        case TOKEN_ID:                return "ID";
        case TOKEN_PALAVRA_RESERVADA: return "PALAVRA_RESERVADA";
        case TOKEN_NUM_INT:           return "NUM_INT";
        case TOKEN_NUM_FLOAT:         return "NUM_FLOAT";
        case TOKEN_STR:               return "STR";
        case TOKEN_CHAR:              return "CHAR";
        case TOKEN_OP_ARIT:           return "OP_ARIT";
        case TOKEN_OP_REL:            return "OP_REL";
        case TOKEN_OP_LOG:            return "OP_LOG";
        case TOKEN_OP_ATRIB:          return "OP_ATRIB";
        case TOKEN_DELIM:             return "DELIM";
        case TOKEN_EOF:               return "EOF";
        case TOKEN_ERRO:              return "ERRO";
        default:                      return "DESCONHECIDO";
    }
}

void imprimirTokens(const ListaTokens *lista) {
    printf("\n=== TOKENS RECONHECIDOS (%d) ===\n", lista->quantidade);
    for (int i = 0; i < lista->quantidade; i++) {
        const Token *t = &lista->itens[i];
        printf("L%-3d C%-3d | %-18s | %s\n",
               t->linha, t->coluna, nomeTipoToken(t->tipo), t->lexema);
    }
}

void imprimirTabelaSimbolos(const TabelaSimbolos *tabela) {
    printf("\n=== TABELA DE SIMBOLOS (%d) ===\n", tabela->quantidade);
    printf("%-20s | %-15s | %-12s | %-15s | %s\n",
           "Nome", "Categoria", "Tipo", "Escopo", "Linha");
    printf("----------------------------------------------------------------------------\n");
    for (int i = 0; i < tabela->quantidade; i++) {
        const Simbolo *s = &tabela->itens[i];
        printf("%-20s | %-15s | %-12s | %-15s | %d\n",
               s->nome, s->categoria, s->tipoDado, s->escopo, s->linha);
    }
}

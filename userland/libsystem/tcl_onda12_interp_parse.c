/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), interpretador, parte 2 (onda 12): o analisador (Tcl_Parse e os
 * Tcl_Token com as regras de palavras, chaves, aspas, $var, $a(i), ${x}, [cmd], {*} e comentários) e a
 * avaliação (Tcl_EvalEx, Tcl_EvalObjEx, Tcl_EvalObjv, a busca do comando com o unknown, o limite de
 * aninhamento, os traces de execução e o registro do erro no errorInfo). Avalia direto sobre os tokens,
 * sem compilar para bytecode. Código original do mOS.
 */
#include "tcl_onda12_int.h"

/* ================================================================ classes de caracteres */
static int eh_espaco(char c) { return c == ' ' || c == '\t' || c == '\v' || c == '\f' || c == '\r'; }
static int eh_nome_var(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
}

/* ================================================================ tokens */
static void parse_init(Tcl_Interp *interp, const char *s, int n, Tcl_Parse *p) {
    p->commentStart = NULL; p->commentSize = 0;
    p->commandStart = NULL; p->commandSize = 0;
    p->numWords = 0;
    p->tokenPtr = p->staticTokens; p->numTokens = 0; p->tokensAvailable = NUM_STATIC_TOKENS;
    p->string = s; p->end = s + n; p->interp = interp;
    p->errorType = TCL_PARSE_SUCCESS; p->term = s + n; p->incomplete = 0;
}
static Tcl_Token *novo_token(Tcl_Parse *p) {
    if (p->numTokens >= p->tokensAvailable) {
        int nc = p->tokensAvailable * 2;
        Tcl_Token *n = (Tcl_Token *)Tcl_Alloc((unsigned)(nc * (int)sizeof(Tcl_Token)));
        memcpy(n, p->tokenPtr, (size_t)p->numTokens * sizeof(Tcl_Token));
        if (p->tokenPtr != p->staticTokens) Tcl_Free((char *)p->tokenPtr);
        p->tokenPtr = n;
        p->tokensAvailable = nc;
    }
    Tcl_Token *t = &p->tokenPtr[p->numTokens++];
    memset(t, 0, sizeof *t);
    return t;
}
void Tcl_FreeParse(Tcl_Parse *p) {
    if (p->tokenPtr != p->staticTokens) Tcl_Free((char *)p->tokenPtr);
    p->tokenPtr = p->staticTokens;
    p->numTokens = 0;
    p->tokensAvailable = NUM_STATIC_TOKENS;
}
static void erro_parse(Tcl_Parse *p, int tipo, const char *msg, const char *term, int incompleto) {
    p->errorType = tipo;
    p->term = term;
    if (incompleto) p->incomplete = 1;
    if (p->interp && msg) Tcl_SetObjResult(p->interp, Tcl_NewStringObj(msg, -1));
}

/* modos de ParseTokens: onde a sequência de tokens para */
#define M_PALAVRA 1   /* palavra sem aspas: para em espaço e terminador */
#define M_ASPAS   2   /* para em " */
#define M_INDICE  3   /* índice de array: para em ) */
#define M_SUBST   4   /* subst: vai até o fim */

static int parse_cmd_aninhado(Tcl_Parse *p, const char *s, const char *fim, const char **depois);
static int parse_var_nome(Tcl_Parse *p, const char *s, const char *fim);

/* Gera os tokens de uma palavra (ou de um trecho de subst) a partir de s; devolve onde parou ou NULL no erro. */
static const char *parse_tokens(Tcl_Parse *p, const char *s, const char *fim, int modo, int aninhado, int substFl) {
    while (s < fim) {
        char c = *s;
        if (modo == M_PALAVRA && (eh_espaco(c) || c == '\n' || c == ';' || (aninhado && c == ']'))) break;
        if (modo == M_ASPAS && c == '"') break;
        if (modo == M_INDICE && c == ')') break;
        if (c == '$' && (substFl & TCL_SUBST_VARIABLES)) {
            int idx = p->numTokens;
            if (parse_var_nome(p, s, fim) != TCL_OK) return NULL;
            s += p->tokenPtr[idx].size;
            continue;
        }
        if (c == '[' && (substFl & TCL_SUBST_COMMANDS)) {
            int idx = p->numTokens;
            Tcl_Token *t = novo_token(p);
            t->type = TCL_TOKEN_COMMAND;
            t->start = s;
            const char *depois;
            if (parse_cmd_aninhado(p, s + 1, fim, &depois) != TCL_OK) return NULL;
            t = &p->tokenPtr[idx];
            t->size = (int)(depois - s);
            s = depois;
            continue;
        }
        if (c == '\\' && (substFl & TCL_SUBST_BACKSLASHES)) {
            if (s + 1 >= fim) {                       /* barra no fim: vale como o próprio caractere */
                Tcl_Token *t = novo_token(p);
                t->type = TCL_TOKEN_TEXT; t->start = s; t->size = 1;
                s++;
                continue;
            }
            if (s[1] == '\n' && modo == M_PALAVRA) break;   /* barra-nova linha separa palavras */
            int n;
            char buf[TCL_UTF_MAX + 1];
            Tcl_UtfBackslash(s, &n, buf);
            if (s + n > fim) n = (int)(fim - s);
            Tcl_Token *t = novo_token(p);
            t->type = TCL_TOKEN_BS; t->start = s; t->size = n;
            s += n;
            continue;
        }
        /* texto literal até o próximo caractere especial */
        const char *ini = s;
        while (s < fim) {
            c = *s;
            if (modo == M_PALAVRA && (eh_espaco(c) || c == '\n' || c == ';' || (aninhado && c == ']'))) break;
            if (modo == M_ASPAS && c == '"') break;
            if (modo == M_INDICE && c == ')') break;
            if ((c == '$' && (substFl & TCL_SUBST_VARIABLES)) || (c == '[' && (substFl & TCL_SUBST_COMMANDS)) ||
                (c == '\\' && (substFl & TCL_SUBST_BACKSLASHES))) break;
            s++;
        }
        Tcl_Token *t = novo_token(p);
        t->type = TCL_TOKEN_TEXT; t->start = ini; t->size = (int)(s - ini);
    }
    return s;
}

/* [ ... ]: comandos aninhados até o ] que fecha; *depois aponta logo após o ]. */
static int parse_cmd_aninhado(Tcl_Parse *p, const char *s, const char *fim, const char **depois) {
    for (;;) {
        Tcl_Parse sub;
        if (Tcl_ParseCommand(p->interp, s, (int)(fim - s), 1, &sub) != TCL_OK) {
            p->errorType = sub.errorType;
            p->term = sub.term;
            p->incomplete = sub.incomplete;
            Tcl_FreeParse(&sub);
            return TCL_ERROR;
        }
        s = sub.commandStart + sub.commandSize;
        Tcl_FreeParse(&sub);
        if (sub.term < fim && *sub.term == ']' && !sub.incomplete) {
            *depois = sub.term + 1;
            return TCL_OK;
        }
        if (s >= fim) {
            erro_parse(p, TCL_PARSE_MISSING_BRACKET, "missing close-bracket", fim, 1);
            return TCL_ERROR;
        }
    }
}

/* $nome, $ns::nome, $a(i), ${nome}: um token VARIABLE seguido do nome (TEXT) e dos tokens do índice.
 * Um $ sem nome vira um TEXT de 1 byte. */
static int parse_var_nome(Tcl_Parse *p, const char *s, const char *fim) {
    int idx = p->numTokens;
    Tcl_Token *t = novo_token(p);
    t->type = TCL_TOKEN_VARIABLE;
    t->start = s;
    const char *q = s + 1;
    if (q < fim && *q == '{') {
        q++;
        const char *ini = q;
        while (q < fim && *q != '}') q++;
        if (q >= fim) {
            erro_parse(p, TCL_PARSE_MISSING_VAR_BRACE, "missing close-brace for variable name", s, 1);
            return TCL_ERROR;
        }
        Tcl_Token *n = novo_token(p);
        n->type = TCL_TOKEN_TEXT; n->start = ini; n->size = (int)(q - ini);
        q++;
    } else {
        const char *ini = q;
        while (q < fim) {
            if (eh_nome_var((unsigned char)*q)) { q++; continue; }
            if (*q == ':' && q + 1 < fim && q[1] == ':') { q += 2; while (q < fim && *q == ':') q++; continue; }
            break;
        }
        if (q == ini && !(q < fim && *q == '(')) {    /* só o $ */
            t = &p->tokenPtr[idx];
            t->type = TCL_TOKEN_TEXT; t->size = 1; t->numComponents = 0;
            return TCL_OK;
        }
        Tcl_Token *n = novo_token(p);
        n->type = TCL_TOKEN_TEXT; n->start = ini; n->size = (int)(q - ini);
        if (q < fim && *q == '(') {
            const char *abre = q;
            q = parse_tokens(p, q + 1, fim, M_INDICE, 0, TCL_SUBST_ALL);
            if (!q) return TCL_ERROR;
            if (q >= fim || *q != ')') {
                erro_parse(p, TCL_PARSE_MISSING_PAREN, "missing )", abre, 1);
                return TCL_ERROR;
            }
            q++;
        }
    }
    t = &p->tokenPtr[idx];
    t->size = (int)(q - s);
    t->numComponents = p->numTokens - idx - 1;
    return TCL_OK;
}

int Tcl_ParseVarName(Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *p, int append) {
    if (numBytes < 0) numBytes = start ? (int)strlen(start) : 0;
    if (!append) parse_init(interp, start, numBytes, p);
    if (numBytes == 0 || *start != '$') {
        erro_parse(p, TCL_PARSE_SYNTAX, NULL, start, 0);
        return TCL_ERROR;
    }
    if (parse_var_nome(p, start, start + numBytes) != TCL_OK) {
        Tcl_FreeParse(p);
        return TCL_ERROR;
    }
    return TCL_OK;
}

/* { ... }: texto literal; só barra-nova linha vira um token BS. */
static int parse_chaves(Tcl_Parse *p, const char *s, const char *fim, const char **depois) {
    int nivel = 1, n0 = p->numTokens;
    const char *q = s + 1, *ini = q;
    while (q < fim) {
        char c = *q;
        if (c == '{') { nivel++; q++; continue; }
        if (c == '}') {
            if (--nivel == 0) break;
            q++;
            continue;
        }
        if (c == '\\') {
            if (q + 1 < fim && q[1] == '\n') {
                if (q > ini) { Tcl_Token *t = novo_token(p); t->type = TCL_TOKEN_TEXT; t->start = ini; t->size = (int)(q - ini); }
                int n;
                char b[TCL_UTF_MAX + 1];
                Tcl_UtfBackslash(q, &n, b);
                if (q + n > fim) n = (int)(fim - q);
                Tcl_Token *t = novo_token(p);
                t->type = TCL_TOKEN_BS; t->start = q; t->size = n;
                q += n;
                ini = q;
                continue;
            }
            q += (q + 1 < fim) ? 2 : 1;
            continue;
        }
        q++;
    }
    if (q >= fim) {
        erro_parse(p, TCL_PARSE_MISSING_BRACE, "missing close-brace", s, 1);
        return TCL_ERROR;
    }
    if (q > ini || p->numTokens == n0) {
        Tcl_Token *t = novo_token(p);
        t->type = TCL_TOKEN_TEXT; t->start = ini; t->size = (int)(q - ini);
    }
    *depois = q + 1;
    return TCL_OK;
}
int Tcl_ParseBraces(Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *p, int append,
                    const char **termPtr) {
    if (numBytes < 0) numBytes = start ? (int)strlen(start) : 0;
    if (!append) parse_init(interp, start, numBytes, p);
    const char *depois;
    if (numBytes == 0 || *start != '{' || parse_chaves(p, start, start + numBytes, &depois) != TCL_OK) {
        if (numBytes == 0 || *start != '{') erro_parse(p, TCL_PARSE_SYNTAX, NULL, start, 0);
        Tcl_FreeParse(p);
        return TCL_ERROR;
    }
    if (termPtr) *termPtr = depois;
    return TCL_OK;
}
static int parse_aspas(Tcl_Parse *p, const char *s, const char *fim, int aninhado, const char **depois) {
    int n0 = p->numTokens;
    const char *q = parse_tokens(p, s + 1, fim, M_ASPAS, aninhado, TCL_SUBST_ALL);
    if (!q) return TCL_ERROR;
    if (q >= fim) {
        erro_parse(p, TCL_PARSE_MISSING_QUOTE, "missing \"", s, 1);
        return TCL_ERROR;
    }
    if (p->numTokens == n0) {
        Tcl_Token *t = novo_token(p);
        t->type = TCL_TOKEN_TEXT; t->start = s + 1; t->size = 0;
    }
    *depois = q + 1;
    return TCL_OK;
}
int Tcl_ParseQuotedString(Tcl_Interp *interp, const char *start, int numBytes, Tcl_Parse *p, int append,
                          const char **termPtr) {
    if (numBytes < 0) numBytes = start ? (int)strlen(start) : 0;
    if (!append) parse_init(interp, start, numBytes, p);
    const char *depois;
    if (numBytes == 0 || *start != '"') {
        erro_parse(p, TCL_PARSE_SYNTAX, NULL, start, 0);
        Tcl_FreeParse(p);
        return TCL_ERROR;
    }
    if (parse_aspas(p, start, start + numBytes, 0, &depois) != TCL_OK) { Tcl_FreeParse(p); return TCL_ERROR; }
    if (termPtr) *termPtr = depois;
    return TCL_OK;
}

/* espaço entre palavras (inclui barra-nova linha) */
static const char *pula_espaco(const char *s, const char *fim) {
    for (;;) {
        while (s < fim && eh_espaco(*s)) s++;
        if (s + 1 < fim && s[0] == '\\' && s[1] == '\n') {
            s += 2;
            while (s < fim && (*s == ' ' || *s == '\t')) s++;
            continue;
        }
        return s;
    }
}

int Tcl_ParseCommand(Tcl_Interp *interp, const char *start, int numBytes, int nested, Tcl_Parse *p) {
    if (!start && numBytes) {
        if (interp) Tcl_SetObjResult(interp, Tcl_NewStringObj("can't parse a NULL pointer", -1));
        return TCL_ERROR;
    }
    if (numBytes < 0) numBytes = start ? (int)strlen(start) : 0;
    parse_init(interp, start, numBytes, p);
    const char *s = start, *fim = start + numBytes;
    /* espaço, linhas vazias e comentários antes do comando */
    for (;;) {
        s = pula_espaco(s, fim);
        if (s < fim && *s == '\n') { s++; continue; }
        if (s < fim && *s == '#') {
            if (!p->commentStart) p->commentStart = s;
            while (s < fim) {
                if (*s == '\\' && s + 1 < fim) { s += 2; continue; }
                if (*s == '\n') { s++; break; }
                s++;
            }
            p->commentSize = (int)(s - p->commentStart);
            continue;
        }
        break;
    }
    p->commandStart = s;
    for (;;) {
        s = pula_espaco(s, fim);
        if (s >= fim) break;
        if (*s == '\n' || *s == ';') break;
        if (nested && *s == ']') break;
        int idx = p->numTokens;
        Tcl_Token *w = novo_token(p);
        w->type = TCL_TOKEN_WORD;
        w->start = s;
        int expande = 0;
        if (fim - s > 3 && s[0] == '{' && s[1] == '*' && s[2] == '}' && !eh_espaco(s[3]) && s[3] != '\n' &&
            s[3] != ';' && !(nested && s[3] == ']')) {
            expande = 1;
            s += 3;
        }
        const char *depois = s;
        if (*s == '"') {
            if (parse_aspas(p, s, fim, nested, &depois) != TCL_OK) goto erro;
            if (depois < fim && !eh_espaco(*depois) && *depois != '\n' && *depois != ';' &&
                !(nested && *depois == ']') && !(depois + 1 < fim && depois[0] == '\\' && depois[1] == '\n')) {
                erro_parse(p, TCL_PARSE_QUOTE_EXTRA, "extra characters after close-quote", depois, 0);
                goto erro;
            }
        } else if (*s == '{') {
            if (parse_chaves(p, s, fim, &depois) != TCL_OK) goto erro;
            if (depois < fim && !eh_espaco(*depois) && *depois != '\n' && *depois != ';' &&
                !(nested && *depois == ']') && !(depois + 1 < fim && depois[0] == '\\' && depois[1] == '\n')) {
                erro_parse(p, TCL_PARSE_BRACE_EXTRA, "extra characters after close-brace", depois, 0);
                goto erro;
            }
        } else {
            depois = parse_tokens(p, s, fim, M_PALAVRA, nested, TCL_SUBST_ALL);
            if (!depois) goto erro;
            if (p->numTokens == idx + 1) {             /* palavra vazia (ex.: \ no fim) */
                Tcl_Token *t = novo_token(p);
                t->type = TCL_TOKEN_TEXT; t->start = s; t->size = 0;
            }
        }
        w = &p->tokenPtr[idx];
        w->size = (int)(depois - w->start);
        w->numComponents = p->numTokens - idx - 1;
        if (expande) w->type = TCL_TOKEN_EXPAND_WORD;
        else if (w->numComponents == 1 && p->tokenPtr[idx + 1].type == TCL_TOKEN_TEXT) w->type = TCL_TOKEN_SIMPLE_WORD;
        p->numWords++;
        s = depois;
    }
    /* terminador */
    if (s < fim && (*s == '\n' || *s == ';')) {
        p->term = s;
        p->commandSize = (int)(s + 1 - p->commandStart);
    } else if (s < fim && nested && *s == ']') {
        p->term = s;
        p->commandSize = (int)(s - p->commandStart);
    } else {
        p->term = fim;
        p->commandSize = (int)(fim - p->commandStart);
        if (nested) {
            erro_parse(p, TCL_PARSE_MISSING_BRACKET, "missing close-bracket", fim, 1);
            goto erro;
        }
    }
    return TCL_OK;
erro:
    Tcl_FreeParse(p);
    if (!p->commandStart) p->commandStart = start;
    p->commandSize = (int)(fim - p->commandStart);
    return TCL_ERROR;
}

int Tcl_CommandComplete(const char *cmd) {
    const char *s = cmd, *fim = cmd + strlen(cmd);
    while (s < fim) {
        Tcl_Parse p;
        if (Tcl_ParseCommand(NULL, s, (int)(fim - s), 0, &p) != TCL_OK) return !p.incomplete;
        s = p.commandStart + p.commandSize;
        Tcl_FreeParse(&p);
        if (p.commandSize == 0 && s < fim) s++;
    }
    return 1;
}

/* ================================================================ substituição dos tokens */
/* Junta um pedaço ao acumulador: o primeiro pedaço entra como objeto (sem copiar), os outros como texto. */
static void junta(Tcl_Obj **acc, Tcl_Obj *pedaco) {
    if (!*acc) { *acc = pedaco; Tcl_IncrRefCount(pedaco); return; }
    if (Tcl_IsShared(*acc)) {
        Tcl_Obj *d = Tcl_DuplicateObj(*acc);
        Tcl_DecrRefCount(*acc);
        *acc = d;
        Tcl_IncrRefCount(d);
    }
    int n;
    const char *s = Tcl_GetStringFromObj(pedaco, &n);
    Tcl_AppendToObj(*acc, s, n);
}
static void junta_txt(Tcl_Obj **acc, const char *s, int n) {
    if (!*acc) { *acc = Tcl_NewStringObj(s, n); Tcl_IncrRefCount(*acc); return; }
    if (Tcl_IsShared(*acc)) {
        Tcl_Obj *d = Tcl_DuplicateObj(*acc);
        Tcl_DecrRefCount(*acc);
        *acc = d;
        Tcl_IncrRefCount(d);
    }
    Tcl_AppendToObj(*acc, s, n);
}

/* Avalia count tokens. modoSubst: 1 = regras do subst para break/continue/return. Deixa o objeto em *out
 * (referência contada) e devolve o código; *parou = 1 se um break do subst encerrou a substituição. */
static int avalia_tokens(Tcl_Interp *interp, Tcl_Token *tk, int count, int modoSubst, Tcl_Obj **out, int *parou) {
    Tcl_Obj *acc = NULL;
    int code = TCL_OK;
    for (int i = 0; i < count; i++) {
        Tcl_Token *t = &tk[i];
        switch (t->type) {
        case TCL_TOKEN_TEXT:
            junta_txt(&acc, t->start, t->size);
            break;
        case TCL_TOKEN_BS: {
            char b[TCL_UTF_MAX + 2];
            int n = Tcl_UtfBackslash(t->start, NULL, b);
            junta_txt(&acc, b, n);
            break;
        }
        case TCL_TOKEN_COMMAND: {
            code = mos_tcl12i_eval_str(interp, t->start + 1, t->size - 2, 0);
            if (modoSubst) {
                if (code == TCL_BREAK) { *parou = 1; code = TCL_OK; goto fim; }
                if (code == TCL_CONTINUE) { code = TCL_OK; Tcl_ResetResult(interp); break; }
                if (code != TCL_ERROR) code = TCL_OK;
            }
            if (code != TCL_OK) goto fim;
            Tcl_Obj *r = Tcl_GetObjResult(interp);
            Tcl_IncrRefCount(r);
            Tcl_ResetResult(interp);
            junta(&acc, r);
            Tcl_DecrRefCount(r);
            break;
        }
        case TCL_TOKEN_VARIABLE: {
            Tcl_Token *nome = t + 1;
            Tcl_Obj *idx = NULL, *v;
            char nb[200], *n1 = nb;
            if (nome->size >= (int)sizeof nb) n1 = Tcl_Alloc((unsigned)nome->size + 1);
            memcpy(n1, nome->start, (size_t)nome->size);
            n1[nome->size] = 0;
            if (t->numComponents > 1) {
                int par = 0;
                code = avalia_tokens(interp, nome + 1, t->numComponents - 1, modoSubst, &idx, &par);
                if (code != TCL_OK || par) {
                    if (n1 != nb) Tcl_Free(n1);
                    if (par) *parou = 1;
                    if (idx) Tcl_DecrRefCount(idx);
                    goto fim;
                }
                if (!idx) { idx = Tcl_NewObj(); Tcl_IncrRefCount(idx); }
            }
            v = Tcl_GetVar2Ex(interp, n1, idx ? Tcl_GetString(idx) : NULL, TCL_LEAVE_ERR_MSG);
            if (n1 != nb) Tcl_Free(n1);
            if (idx) Tcl_DecrRefCount(idx);
            if (!v) {
                code = TCL_ERROR;
                goto fim;
            }
            junta(&acc, v);
            i += t->numComponents;
            break;
        }
        case TCL_TOKEN_WORD:
        case TCL_TOKEN_SIMPLE_WORD:
        case TCL_TOKEN_EXPAND_WORD: {
            Tcl_Obj *w = NULL;
            int par = 0;
            code = avalia_tokens(interp, t + 1, t->numComponents, modoSubst, &w, &par);
            if (w) { if (code == TCL_OK) junta(&acc, w); Tcl_DecrRefCount(w); }
            if (code != TCL_OK) goto fim;
            if (par) { *parou = 1; goto fim; }
            i += t->numComponents;
            break;
        }
        default:
            Tcl_Panic("Tcl_EvalTokens: token de tipo %d inesperado", t->type);
        }
    }
fim:
    if (code != TCL_OK) {
        if (acc) Tcl_DecrRefCount(acc);
        *out = NULL;
        return code;
    }
    if (!acc) { acc = Tcl_NewObj(); Tcl_IncrRefCount(acc); }
    *out = acc;
    return TCL_OK;
}
int Tcl_EvalTokensStandard(Tcl_Interp *interp, Tcl_Token *tokenPtr, int count) {
    Tcl_Obj *o;
    int par = 0;
    int code = avalia_tokens(interp, tokenPtr, count, 0, &o, &par);
    if (code == TCL_OK) { Tcl_SetObjResult(interp, o); Tcl_DecrRefCount(o); }
    return code;
}
Tcl_Obj *Tcl_EvalTokens(Tcl_Interp *interp, Tcl_Token *tokenPtr, int count) {
    Tcl_Obj *o;
    int par = 0;
    if (avalia_tokens(interp, tokenPtr, count, 0, &o, &par) != TCL_OK) return NULL;
    Tcl_ResetResult(interp);
    return o;                                   /* já com a referência do chamador */
}
const char *Tcl_ParseVar(Tcl_Interp *interp, const char *start, const char **termPtr) {
    Tcl_Parse p;
    if (Tcl_ParseVarName(interp, start, -1, &p, 0) != TCL_OK) return NULL;
    if (termPtr) *termPtr = start + p.tokenPtr->size;
    if (p.tokenPtr->type == TCL_TOKEN_TEXT) { Tcl_FreeParse(&p); return "$"; }
    int code = Tcl_EvalTokensStandard(interp, p.tokenPtr, p.numTokens);
    Tcl_FreeParse(&p);
    if (code != TCL_OK) return NULL;
    return Tcl_GetString(Tcl_GetObjResult(interp));
}
Tcl_Obj *Tcl_SubstObj(Tcl_Interp *interp, Tcl_Obj *obj, int flags) {
    int n;
    Tcl_IncrRefCount(obj);
    const char *s = Tcl_GetStringFromObj(obj, &n);
    Tcl_Parse p;
    parse_init(interp, s, n, &p);
    const char *q = parse_tokens(&p, s, s + n, M_SUBST, 0, flags & TCL_SUBST_ALL);
    if (!q) {
        Tcl_FreeParse(&p);
        Tcl_DecrRefCount(obj);
        return NULL;
    }
    Tcl_Obj *r;
    int par = 0;
    int code = avalia_tokens(interp, p.tokenPtr, p.numTokens, 1, &r, &par);
    Tcl_FreeParse(&p);
    Tcl_DecrRefCount(obj);
    if (code != TCL_OK) return NULL;
    Tcl_ResetResult(interp);
    r->refCount--;                              /* devolve com refCount 0, como Tcl_SubstObj */
    return r;
}

/* ================================================================ traces de execução */
static Tcl_Obj *texto_cmd(int objc, Tcl_Obj *const objv[]) {
    Tcl_Obj *l = Tcl_NewListObj(objc, objv);
    Tcl_GetString(l);
    return l;
}
/* Roda o script de um trace de execução (trace add execution): script cmd ?code result? op */
static int roda_trace_exec(Interp *iPtr, ExecCmdTrace *t, Tcl_Obj *cmdStr, int code, const char *op) {
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, Tcl_GetString(t->script), -1);
    Tcl_DStringAppendElement(&ds, Tcl_GetString(cmdStr));
    if (op[0] == 'l') {
        char b[24];
        snprintf(b, sizeof b, "%d", code);
        Tcl_DStringAppendElement(&ds, b);
        Tcl_DStringAppendElement(&ds, Tcl_GetString(Tcl_GetObjResult(interp)));
    }
    Tcl_DStringAppendElement(&ds, op);
    Tcl_InterpState st = Tcl_SaveInterpState(interp, code);
    t->ativo++;
    int r = Tcl_EvalEx(interp, Tcl_DStringValue(&ds), Tcl_DStringLength(&ds), 0);
    t->ativo--;
    Tcl_DStringFree(&ds);
    if (r == TCL_ERROR) { Tcl_DiscardInterpState(st); return TCL_ERROR; }
    Tcl_RestoreInterpState(interp, st);
    return TCL_OK;
}
/* fase: 1 enter, 2 leave, 4 enterstep, 8 leavestep. Devolve TCL_ERROR se um trace falhou. */
int mos_tcl12i_exec_traces(Interp *iPtr, Command *c, int fase, int objc, Tcl_Obj *const objv[], int code) {
    static const char *const nomes[] = {"enter", "leave", "enterstep", "leavestep"};
    const char *op = nomes[fase == 1 ? 0 : fase == 2 ? 1 : fase == 4 ? 2 : 3];
    Tcl_Obj *cmdStr = NULL;
    int r = TCL_OK;
    c->refCount++;
    for (ExecCmdTrace *t = c->execTraces; t && r == TCL_OK; t = t->prox) {
        if (!(t->flags & fase) || t->ativo || !t->script) continue;
        if (!cmdStr) { cmdStr = texto_cmd(objc, objv); Tcl_IncrRefCount(cmdStr); }
        r = roda_trace_exec(iPtr, t, cmdStr, code, op);
    }
    c->refCount--;
    if (cmdStr) Tcl_DecrRefCount(cmdStr);
    return r;
}
/* traces de passo dos comandos em execução mais externos */
static int traces_passo(Interp *iPtr, int fase, int objc, Tcl_Obj *const objv[], int code) {
    for (PassoAtivo *pa = iPtr->passos; pa; pa = pa->prox) {
        if (pa->nivel >= iPtr->numLevels) continue;
        int r = mos_tcl12i_exec_traces(iPtr, pa->cmd, fase, objc, objv, code);
        if (r != TCL_OK) return r;
    }
    return TCL_OK;
}
/* traces do interpretador (Tcl_CreateTrace / Tcl_CreateObjTrace) */
static int traces_interp(Interp *iPtr, Command *c, const char *cmd, int len, int objc, Tcl_Obj *const objv[]) {
    if (!iPtr->execTraces) return TCL_OK;
    Tcl_Interp *interp = (Tcl_Interp *)iPtr;
    char *texto = NULL;
    int r = TCL_OK;
    iPtr->execTraceAtivo++;
    for (ExecTrace *t = iPtr->execTraces; t; t = t->prox) {
        if (t->apagado || (t->nivel > 0 && iPtr->numLevels > t->nivel)) continue;
        if (!texto) {
            if (cmd) {
                if (len < 0) len = (int)strlen(cmd);
                texto = Tcl_Alloc((unsigned)len + 1);
                memcpy(texto, cmd, (size_t)len);
                texto[len] = 0;
            } else {
                Tcl_Obj *l = texto_cmd(objc, objv);
                int n;
                const char *s = Tcl_GetStringFromObj(l, &n);
                texto = Tcl_Alloc((unsigned)n + 1);
                memcpy(texto, s, (size_t)n + 1);
                Tcl_DecrRefCount(l);
            }
        }
        if (t->procStr) {
            const char **argv = (const char **)Tcl_Alloc((unsigned)((objc + 1) * (int)sizeof(char *)));
            for (int i = 0; i < objc; i++) argv[i] = Tcl_GetString(objv[i]);
            argv[objc] = NULL;
            t->procStr(t->cdStr, interp, iPtr->numLevels, texto, c->proc, c->clientData, objc, argv);
            Tcl_Free((char *)argv);
        } else {
            r = t->proc(t->cd, interp, iPtr->numLevels, texto, (Tcl_Command)c, objc, objv);
            if (r != TCL_OK) break;
        }
    }
    if (--iPtr->execTraceAtivo == 0) {
        for (ExecTrace **pp = &iPtr->execTraces; *pp;) {
            ExecTrace *t = *pp;
            if (t->apagado) {
                *pp = t->prox;
                if (t->delProc) t->delProc(t->cd);
                Tcl_Free((char *)t);
            } else pp = &t->prox;
        }
    }
    if (texto) Tcl_Free(texto);
    return r;
}
Tcl_Trace Tcl_CreateObjTrace(Tcl_Interp *interp, int level, int flags, Tcl_CmdObjTraceProc *proc, ClientData cd,
                             Tcl_CmdObjTraceDeleteProc *delProc) {
    Interp *iPtr = IP(interp);
    ExecTrace *t = (void *)Tcl_Alloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->nivel = level; t->flags = flags; t->proc = proc; t->cd = cd; t->delProc = delProc;
    t->prox = iPtr->execTraces;
    iPtr->execTraces = t;
    return (Tcl_Trace)t;
}
Tcl_Trace Tcl_CreateTrace(Tcl_Interp *interp, int level, Tcl_CmdTraceProc *proc, ClientData cd) {
    Interp *iPtr = IP(interp);
    ExecTrace *t = (void *)Tcl_Alloc(sizeof *t);
    memset(t, 0, sizeof *t);
    t->nivel = level; t->procStr = proc; t->cdStr = cd;
    t->prox = iPtr->execTraces;
    iPtr->execTraces = t;
    return (Tcl_Trace)t;
}
void Tcl_DeleteTrace(Tcl_Interp *interp, Tcl_Trace trace) {
    Interp *iPtr = IP(interp);
    for (ExecTrace **pp = &iPtr->execTraces; *pp; pp = &(*pp)->prox) {
        if (*pp != (ExecTrace *)trace) continue;
        ExecTrace *t = *pp;
        if (iPtr->execTraceAtivo) { t->apagado = 1; return; }
        *pp = t->prox;
        if (t->delProc) t->delProc(t->cd);
        Tcl_Free((char *)t);
        return;
    }
}

/* ================================================================ invocação de um comando */
static Tcl_Obj *g_unknown_padrao;
int mos_tcl12i_invoca(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], const char *cmd, int len, int flags) {
    Interp *iPtr = IP(interp);
    if (iPtr->flags & I_APAGADO) {
        Tcl_ResetResult(interp);
        mos_tcl12i_msg(interp, "attempt to call eval in deleted interpreter");
        Tcl_SetErrorCode(interp, "TCL", "IDELETE", "attempt to call eval in deleted interpreter", (char *)NULL);
        return TCL_ERROR;
    }
    if (objc == 0) return TCL_OK;
    if (iPtr->numLevels >= iPtr->maxNesting) {
        Tcl_ResetResult(interp);
        mos_tcl12i_msg(interp, "too many nested evaluations (infinite loop?)");
        Tcl_SetErrorCode(interp, "TCL", "LIMIT", "STACK", (char *)NULL);
        return TCL_ERROR;
    }
    if (Tcl_LimitReady(interp) && Tcl_LimitCheck(interp) != TCL_OK) return TCL_ERROR;
    Command *c = NULL;
    if (flags & TCL_EVAL_INVOKE) {
        Tcl_HashEntry *h = Tcl_FindHashEntry(&iPtr->ocultos, Tcl_GetString(objv[0]));
        if (h) c = Tcl_GetHashValue(h);
        if (!c) {
            Tcl_ResetResult(interp);
            mos_tcl12i_msg(interp, "invalid hidden command name \"%s\"", Tcl_GetString(objv[0]));
            Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "HIDDENTOKEN", Tcl_GetString(objv[0]), (char *)NULL);
            return TCL_ERROR;
        }
    } else {
        c = (Command *)Tcl_GetCommandFromObj(interp, objv[0]);
    }
    if (!c) {
        /* comando desconhecido: o handler do namespace (namespace unknown) ou o ::unknown */
        Namespace *ns = mos_tcl12i_ns_atual(iPtr);
        Tcl_Obj *h = ns->unknown ? ns->unknown : iPtr->globalNs->unknown;
        if (!h) {
            if (!g_unknown_padrao) { g_unknown_padrao = Tcl_NewStringObj("::unknown", -1); Tcl_IncrRefCount(g_unknown_padrao); }
            h = g_unknown_padrao;
        }
        int nh;
        Tcl_Obj **hv;
        Tcl_IncrRefCount(h);
        Tcl_ListObjGetElements(NULL, h, &nh, &hv);
        Command *uc = (nh > 0 && iPtr->nUnknown == 0) ? (Command *)Tcl_GetCommandFromObj(interp, hv[0]) : NULL;
        if (!uc) {
            Tcl_DecrRefCount(h);
            Tcl_ResetResult(interp);
            mos_tcl12i_msg(interp, "invalid command name \"%s\"", Tcl_GetString(objv[0]));
            Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "COMMAND", Tcl_GetString(objv[0]), (char *)NULL);
            return TCL_ERROR;
        }
        Tcl_Obj **nv = (Tcl_Obj **)Tcl_Alloc((unsigned)((nh + objc) * (int)sizeof(Tcl_Obj *)));
        for (int i = 0; i < nh; i++) { nv[i] = hv[i]; Tcl_IncrRefCount(nv[i]); }
        for (int i = 0; i < objc; i++) { nv[nh + i] = objv[i]; Tcl_IncrRefCount(nv[i + nh]); }
        iPtr->nUnknown++;
        int code = mos_tcl12i_invoca(interp, nh + objc, nv, NULL, 0, flags & ~TCL_EVAL_INVOKE);
        iPtr->nUnknown--;
        for (int i = 0; i < nh + objc; i++) Tcl_DecrRefCount(nv[i]);
        Tcl_Free((char *)nv);
        Tcl_DecrRefCount(h);
        return code;
    }
    iPtr->emUso++;
    c->refCount++;
    iPtr->numLevels++;
    int code = TCL_OK;
    int nUnk = iPtr->nUnknown;
    iPtr->nUnknown = 0;
    if (iPtr->execTraces && !iPtr->execTraceAtivo) code = traces_interp(iPtr, c, cmd, len, objc, objv);
    if (code == TCL_OK && iPtr->passos) code = traces_passo(iPtr, 4, objc, objv, 0);
    if (code == TCL_OK && c->execTraces) code = mos_tcl12i_exec_traces(iPtr, c, 1, objc, objv, 0);
    if (code == TCL_OK && (c->flags & CMD_APAGADO)) {
        mos_tcl12i_msg(interp, "invalid command name \"%s\"", Tcl_GetString(objv[0]));
        code = TCL_ERROR;
    }
    if (code == TCL_OK) {
        PassoAtivo pa;
        int temPasso = 0;
        if (c->execTraces) {
            for (ExecCmdTrace *t = c->execTraces; t; t = t->prox) if (t->flags & 12) temPasso = 1;
            if (temPasso) { pa.cmd = c; pa.nivel = iPtr->numLevels; pa.prox = iPtr->passos; iPtr->passos = &pa; c->refCount++; }
        }
        iPtr->cmdCount++;
        Tcl_ResetResult(interp);
        code = c->objProc(c->objClientData, interp, objc, objv);
        if (temPasso) { iPtr->passos = pa.prox; c->refCount--; }
        if (c->execTraces && !(c->flags & CMD_APAGADO)) {
            if (mos_tcl12i_exec_traces(iPtr, c, 2, objc, objv, code) != TCL_OK) code = TCL_ERROR;
        }
        if (iPtr->passos && traces_passo(iPtr, 8, objc, objv, code) != TCL_OK) code = TCL_ERROR;
    }
    iPtr->nUnknown = nUnk;
    iPtr->numLevels--;
    if (--c->refCount <= 0 && (c->flags & CMD_APAGADO)) mos_tcl12i_cmd_libera(c);
    if (*iPtr->result) (void)Tcl_GetObjResult(interp);   /* resultado de string legado vira objeto */
    mos_tcl12i_solta_interp(iPtr);
    return code;
}

/* ================================================================ avaliação de scripts */
int mos_tcl12i_fim_topo(Interp *iPtr, int code) {
    if (iPtr->numLevels != 0) return code;
    if (code == TCL_RETURN) code = mos_tcl12i_atualiza_return(iPtr);
    if (code != TCL_OK && code != TCL_ERROR && !(iPtr->flags & I_PERMITE_EXC))
        code = mos_tcl12i_codigo_inesperado(iPtr, code);
    iPtr->flags &= ~I_PERMITE_EXC;
    return code;
}
#define NV_PILHA 16
int mos_tcl12i_eval_str(Tcl_Interp *interp, const char *script, int n, int flags) {
    Interp *iPtr = IP(interp);
    if (n < 0) n = (int)strlen(script);
    CallFrame *salvo = iPtr->varFramePtr;
    if (flags & TCL_EVAL_GLOBAL) iPtr->varFramePtr = &iPtr->rootFrame;
    iPtr->emUso++;
    Tcl_ResetResult(interp);
    const char *s = script, *fim = script + n;
    const char *cmdIni = NULL;
    int cmdLen = 0, code = TCL_OK;
    Tcl_Parse p;
    while (s < fim) {
        if (Tcl_ParseCommand(interp, s, (int)(fim - s), 0, &p) != TCL_OK) {
            code = TCL_ERROR;
            cmdIni = p.commandStart;
            cmdLen = (int)(fim - cmdIni);     /* como o Tcl: o erro de parse mostra o resto do script (o log corta em 150) */
            if (cmdLen < 0) cmdLen = 0;
            Tcl_LogCommandInfo(interp, script, cmdIni, cmdLen);
            iPtr->flags &= ~I_ERR_REGISTRADO;
            break;
        }
        cmdIni = p.commandStart;
        cmdLen = p.commandSize;
        if (cmdLen > 0 && (cmdIni[cmdLen - 1] == '\n' || cmdIni[cmdLen - 1] == ';') && p.term == cmdIni + cmdLen - 1) cmdLen--;
        if (p.numWords > 0) {
            Tcl_Obj *pilha[NV_PILHA], **ov = pilha;
            int cap = NV_PILHA, oc = 0;
            Tcl_Token *t = p.tokenPtr;
            for (int w = 0; w < p.numWords && code == TCL_OK; w++) {
                Tcl_Obj *o;
                if (t->type == TCL_TOKEN_SIMPLE_WORD) {
                    o = Tcl_NewStringObj(t[1].start, t[1].size);
                    Tcl_IncrRefCount(o);
                } else {
                    int par = 0;
                    code = avalia_tokens(interp, t + 1, t->numComponents, 0, &o, &par);
                    if (code != TCL_OK) break;
                }
                if (t->type == TCL_TOKEN_EXPAND_WORD) {
                    int ne;
                    Tcl_Obj **ev;
                    if (Tcl_ListObjGetElements(interp, o, &ne, &ev) != TCL_OK) {
                        Tcl_DecrRefCount(o);
                        code = TCL_ERROR;
                        break;
                    }
                    if (oc + ne + (p.numWords - w) > cap) {
                        int nc = oc + ne + (p.numWords - w) + 8;
                        Tcl_Obj **novo = (Tcl_Obj **)Tcl_Alloc((unsigned)(nc * (int)sizeof(Tcl_Obj *)));
                        memcpy(novo, ov, (size_t)oc * sizeof(Tcl_Obj *));
                        if (ov != pilha) Tcl_Free((char *)ov);
                        ov = novo;
                        cap = nc;
                    }
                    for (int k = 0; k < ne; k++) { ov[oc++] = ev[k]; Tcl_IncrRefCount(ev[k]); }
                    Tcl_DecrRefCount(o);
                } else {
                    if (oc >= cap) {
                        int nc = cap * 2 + p.numWords;
                        Tcl_Obj **novo = (Tcl_Obj **)Tcl_Alloc((unsigned)(nc * (int)sizeof(Tcl_Obj *)));
                        memcpy(novo, ov, (size_t)oc * sizeof(Tcl_Obj *));
                        if (ov != pilha) Tcl_Free((char *)ov);
                        ov = novo;
                        cap = nc;
                    }
                    ov[oc++] = o;
                }
                t += t->numComponents + 1;
            }
            if (code == TCL_OK) code = mos_tcl12i_invoca(interp, oc, ov, cmdIni, cmdLen, flags & ~TCL_EVAL_GLOBAL);
            for (int k = 0; k < oc; k++) Tcl_DecrRefCount(ov[k]);
            if (ov != pilha) Tcl_Free((char *)ov);
            if (code != TCL_OK) {
                if (code == TCL_ERROR) Tcl_LogCommandInfo(interp, script, cmdIni, cmdLen);
                iPtr->flags &= ~I_ERR_REGISTRADO;
                Tcl_FreeParse(&p);
                break;
            }
        }
        s = p.commandStart + p.commandSize;
        Tcl_FreeParse(&p);
        if (p.commandSize == 0) break;
    }
    int antes = code;
    code = mos_tcl12i_fim_topo(iPtr, code);
    if (code == TCL_ERROR && antes != TCL_ERROR && cmdIni) {
        Tcl_LogCommandInfo(interp, script, cmdIni, cmdLen);
        iPtr->flags &= ~I_ERR_REGISTRADO;
    }
    iPtr->varFramePtr = salvo;
    mos_tcl12i_solta_interp(iPtr);
    return code;
}
int Tcl_EvalEx(Tcl_Interp *interp, const char *script, int numBytes, int flags) {
    return mos_tcl12i_eval_str(interp, script, numBytes, flags);
}
int Tcl_Eval(Tcl_Interp *interp, const char *script) {
    int code = mos_tcl12i_eval_str(interp, script, -1, 0);
    (void)Tcl_GetStringResult(interp);          /* o resultado também em interp->result, para código antigo */
    return code;
}
int Tcl_GlobalEval(Tcl_Interp *interp, const char *script) {
    Interp *iPtr = IP(interp);
    CallFrame *salvo = iPtr->varFramePtr;
    iPtr->varFramePtr = &iPtr->rootFrame;
    int code = Tcl_Eval(interp, script);
    iPtr->varFramePtr = salvo;
    return code;
}
int Tcl_VarEvalVA(Tcl_Interp *interp, va_list ap) {
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    for (;;) {
        const char *s = va_arg(ap, const char *);
        if (!s) break;
        Tcl_DStringAppend(&ds, s, -1);
    }
    int code = Tcl_Eval(interp, Tcl_DStringValue(&ds));
    Tcl_DStringFree(&ds);
    return code;
}
int Tcl_VarEval(Tcl_Interp *interp, ...) {
    va_list ap;
    va_start(ap, interp);
    int code = Tcl_VarEvalVA(interp, ap);
    va_end(ap);
    return code;
}
static int eval_objv(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int flags) {
    Interp *iPtr = IP(interp);
    CallFrame *salvo = iPtr->varFramePtr;
    if (flags & TCL_EVAL_GLOBAL) iPtr->varFramePtr = &iPtr->rootFrame;
    iPtr->emUso++;
    int code = mos_tcl12i_invoca(interp, objc, objv, NULL, 0, flags & ~TCL_EVAL_GLOBAL);
    int antes = code;
    code = mos_tcl12i_fim_topo(iPtr, code);
    if (code == TCL_ERROR && !(iPtr->flags & I_ERR_REGISTRADO) && objc > 0) {
        Tcl_Obj *l = texto_cmd(objc, objv);
        int n;
        const char *s = Tcl_GetStringFromObj(l, &n);
        Tcl_LogCommandInfo(interp, s, s, n);
        Tcl_DecrRefCount(l);
    }
    (void)antes;
    iPtr->flags &= ~I_ERR_REGISTRADO;
    iPtr->varFramePtr = salvo;
    mos_tcl12i_solta_interp(iPtr);
    return code;
}
int Tcl_EvalObjv(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int flags) {
    return eval_objv(interp, objc, objv, flags);
}
int Tcl_EvalObjEx(Tcl_Interp *interp, Tcl_Obj *obj, int flags) {
    static const Tcl_ObjType *tipoLista;
    if (!tipoLista) tipoLista = Tcl_GetObjType("list");
    int code;
    Tcl_IncrRefCount(obj);
    if (obj->typePtr == tipoLista && obj->bytes == NULL) {
        /* lista pura: cada elemento é uma palavra, sem reanalisar */
        int n;
        Tcl_Obj **ev;
        Tcl_ListObjGetElements(NULL, obj, &n, &ev);
        Tcl_Obj *pilha[NV_PILHA], **cp = n <= NV_PILHA ? pilha : (Tcl_Obj **)Tcl_Alloc((unsigned)(n * (int)sizeof(Tcl_Obj *)));
        for (int i = 0; i < n; i++) { cp[i] = ev[i]; Tcl_IncrRefCount(cp[i]); }
        Tcl_ResetResult(interp);
        code = eval_objv(interp, n, cp, flags);
        for (int i = 0; i < n; i++) Tcl_DecrRefCount(cp[i]);
        if (cp != pilha) Tcl_Free((char *)cp);
    } else {
        int n;
        const char *s = Tcl_GetStringFromObj(obj, &n);
        code = mos_tcl12i_eval_str(interp, s, n, flags);
    }
    Tcl_DecrRefCount(obj);
    return code;
}
int Tcl_EvalObj(Tcl_Interp *interp, Tcl_Obj *obj) { return Tcl_EvalObjEx(interp, obj, 0); }
int Tcl_GlobalEvalObj(Tcl_Interp *interp, Tcl_Obj *obj) { return Tcl_EvalObjEx(interp, obj, TCL_EVAL_GLOBAL); }

/* ================================================================ comandos ocultos (interp invokehidden) */
int mos_tcl12_invoca_oculto(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int global) {
    return eval_objv(interp, objc, objv, TCL_EVAL_INVOKE | (global ? TCL_EVAL_GLOBAL : 0));
}
Tcl_Obj *mos_tcl12_lista_ocultos(Tcl_Interp *interp) {
    Tcl_Obj *l = Tcl_NewObj();
    Tcl_HashSearch hs;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&IP(interp)->ocultos, &hs); h; h = Tcl_NextHashEntry(&hs))
        Tcl_ListObjAppendElement(NULL, l, Tcl_NewStringObj(Tcl_GetHashKey(&IP(interp)->ocultos, h), -1));
    return l;
}

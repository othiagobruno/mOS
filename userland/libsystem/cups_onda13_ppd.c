/*
 * mOS libSystem — o resto do ppd.h sobre as estruturas públicas do ppd_file_t: escolhas marcadas, coleta e emissão
 * do código PostScript/JCL por seção e ordem, conflitos com opções instaláveis, atributos localizados, limites de
 * tamanho personalizado, a conformidade, e cupsGet/ResolveConflicts pelas restrições (UIConstraints) do PPD.
 * Sem PPD (o ppdOpen do mOS não acha arquivo sem impressora) as funções devolvem 0/NULL como o CUPS.
 */
#include "cups_onda13.h"

static ppd_conform_t cups13_conformidade = PPD_CONFORM_RELAXED;
void ppdSetConformance(ppd_conform_t c) { cups13_conformidade = c; }

/* ---------------------------------------------------------------- busca nas estruturas */
static ppd_option_t *opcao_grupo(ppd_group_t *g, const char *kw) {
    for (int i = 0; i < g->num_options; i++) if (!strcasecmp(g->options[i].keyword, kw)) return &g->options[i];
    for (int i = 0; i < g->num_subgroups; i++) { ppd_option_t *o = opcao_grupo(&g->subgroups[i], kw); if (o) return o; }
    return 0;
}
static ppd_option_t *acha_opcao(ppd_file_t *p, const char *kw) {
    if (!p || !kw) return 0;
    for (int i = 0; i < p->num_groups; i++) { ppd_option_t *o = opcao_grupo(&p->groups[i], kw); if (o) return o; }
    return 0;
}
static ppd_choice_t *marcada(ppd_option_t *o) {
    if (!o) return 0;
    for (int i = 0; i < o->num_choices; i++) if (o->choices[i].marked) return &o->choices[i];
    return 0;
}
static ppd_attr_t *acha_attr(ppd_file_t *p, const char *nome, const char *spec) {
    if (!p || !nome) return 0;
    for (int i = 0; i < p->num_attrs; i++) {
        ppd_attr_t *a = p->attrs[i];
        if (a && !strcasecmp(a->name, nome) && (!spec || !strcasecmp(a->spec, spec))) return a;
    }
    return 0;
}
typedef void (*cups13_visita)(ppd_option_t *o, void *ctx);
static void visita_grupo(ppd_group_t *g, cups13_visita f, void *ctx) {
    for (int i = 0; i < g->num_options; i++) f(&g->options[i], ctx);
    for (int i = 0; i < g->num_subgroups; i++) visita_grupo(&g->subgroups[i], f, ctx);
}
static void visita(ppd_file_t *p, cups13_visita f, void *ctx) {
    for (int i = 0; i < p->num_groups; i++) visita_grupo(&p->groups[i], f, ctx);
}

int ppdIsMarked(ppd_file_t *p, const char *kw, const char *escolha) {
    ppd_choice_t *c = marcada(acha_opcao(p, kw));
    return c && escolha && !strcmp(c->choice, escolha);
}

/* ---------------------------------------------------------------- coleta e emissão */
typedef struct { ppd_section_t secao; float min; ppd_choice_t **v; int n, cap; } cups13_coleta;
static void coleta_uma(ppd_option_t *o, void *ctx) {
    cups13_coleta *c = ctx;
    ppd_choice_t *m = marcada(o);
    if (!m || o->order < c->min) return;
    if (o->section != c->secao && !(c->secao == PPD_ORDER_ANY && o->section == PPD_ORDER_ANY)) return;
    if (c->n == c->cap) {
        c->cap = c->cap ? c->cap * 2 : 8;
        ppd_choice_t **t = realloc(c->v, sizeof *t * (size_t)c->cap);
        if (!t) return;
        c->v = t;
    }
    c->v[c->n++] = m;
}
int ppdCollect2(ppd_file_t *p, ppd_section_t secao, float min, ppd_choice_t ***out) {
    if (out) *out = 0;
    if (!p || !out) return 0;
    cups13_coleta c = {secao, min, 0, 0, 0};
    visita(p, coleta_uma, &c);
    /* em ordem crescente de OrderDependency, estável */
    for (int i = 1; i < c.n; i++) {
        ppd_choice_t *t = c.v[i];
        int j = i - 1;
        while (j >= 0 && c.v[j]->option->order > t->option->order) { c.v[j + 1] = c.v[j]; j--; }
        c.v[j + 1] = t;
    }
    if (!c.n) { free(c.v); return 0; }
    *out = c.v;
    return c.n;
}
int ppdCollect(ppd_file_t *p, ppd_section_t secao, ppd_choice_t ***out) { return ppdCollect2(p, secao, 0.0f, out); }

typedef struct { char *b; size_t n, cap; } cups13_texto;
static void acresce(cups13_texto *t, const char *s) {
    size_t L = strlen(s);
    if (t->n + L + 1 > t->cap) {
        size_t c = (t->n + L + 1) * 2;
        char *x = realloc(t->b, c);
        if (!x) return;
        t->b = x;
        t->cap = c;
    }
    memcpy(t->b + t->n, s, L + 1);
    t->n += L;
}
char *ppdEmitString(ppd_file_t *p, ppd_section_t secao, float min) {
    ppd_choice_t **v;
    int n = ppdCollect2(p, secao, min, &v);
    if (!n) return 0;
    cups13_texto t = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        ppd_choice_t *c = v[i];
        const char *cod = c->code ? c->code : "";
        int cru = secao == PPD_ORDER_EXIT || secao == PPD_ORDER_JCL;
        if (!cru) {
            char cab[160];
            acresce(&t, "[{\n");
            snprintf(cab, sizeof cab, "%%%%BeginFeature: *%s %s\n", c->option->keyword, c->choice);
            acresce(&t, cab);
        }
        acresce(&t, cod);
        if (*cod && cod[strlen(cod) - 1] != '\n') acresce(&t, "\n");
        if (!cru) acresce(&t, "%%EndFeature\n} stopped cleartomark\n");
    }
    free(v);
    if (!t.b) t.b = strdup("");
    return t.b;
}
static int escreve_arq(FILE *f, const char *s) {
    size_t L = strlen(s);
    return fwrite(s, 1, L, f) == L ? 0 : -1;
}
int ppdEmitAfterOrder(ppd_file_t *p, FILE *f, ppd_section_t secao, int limite, float min) {
    if (!p || !f) return -1;
    char *s = ppdEmitString(p, secao, limite ? min : 0.0f);
    if (!s) return 0;
    int r = escreve_arq(f, s);
    free(s);
    return r;
}
int ppdEmit(ppd_file_t *p, FILE *f, ppd_section_t secao) { return ppdEmitAfterOrder(p, f, secao, 0, 0.0f); }
int ppdEmitFd(ppd_file_t *p, int fd, ppd_section_t secao) {
    if (!p || fd < 0) return -1;
    char *s = ppdEmitString(p, secao, 0.0f);
    if (!s) return 0;
    size_t L = strlen(s), feito = 0;
    int r = 0;
    while (feito < L) {
        ssize_t w = write(fd, s + feito, L - feito);
        if (w < 0) { if (errno == EINTR || errno == EAGAIN) continue; r = -1; break; }
        feito += (size_t)w;
    }
    free(s);
    return r;
}
#define UEL "\033%-12345X"
int ppdEmitJCL(ppd_file_t *p, FILE *f, int job, const char *usuario, const char *titulo) {
    if (!p || !f || !p->jcl_begin || !p->jcl_ps) return 0;
    if (!strncmp(p->jcl_begin, UEL "@", 10)) {
        if (escreve_arq(f, UEL)) return -1;
        /* repete os comandos do JCLBegin, menos JOB e ENTER, que o CUPS reescreve */
        const char *l = p->jcl_begin + 9;
        while (*l) {
            const char *fim = strchr(l, '\n');
            size_t L = fim ? (size_t)(fim - l) + 1 : strlen(l);
            if (strncmp(l, "@PJL JOB", 8) && strncmp(l, "@PJL ENTER", 10)) {
                if (fwrite(l, 1, L, f) != L) return -1;
                if (!fim) escreve_arq(f, "\n");
            }
            l += L;
        }
        char t[65], u[65], linha[300];
        const char *b = titulo ? strrchr(titulo, '/') : 0;
        b = b ? b + 1 : titulo ? titulo : "";
        size_t k = 0;
        for (; *b && k + 1 < sizeof t; b++) t[k++] = (*b == '"' || (unsigned char)*b < ' ') ? ' ' : *b;
        t[k] = 0;
        k = 0;
        for (const char *s = usuario ? usuario : ""; *s && k + 1 < sizeof u; s++) u[k++] = (*s == '"' || (unsigned char)*s < ' ') ? ' ' : *s;
        u[k] = 0;
        snprintf(linha, sizeof linha, "@PJL JOB NAME = \"%s\" DISPLAY = \"%d %s %s\"\n", t, job, u, t);
        if (escreve_arq(f, linha)) return -1;
    } else if (escreve_arq(f, p->jcl_begin)) return -1;
    ppdEmit(p, f, PPD_ORDER_JCL);
    return escreve_arq(f, p->jcl_ps);
}
int ppdEmitJCLEnd(ppd_file_t *p, FILE *f) {
    if (!p || !f) return 0;
    if (!p->jcl_end) {
        if (!p->num_filters) return fwrite("\004", 1, 1, f) == 1 ? 0 : -1;
        return 0;
    }
    if (!strncmp(p->jcl_end, UEL "@", 10)) {
        if (escreve_arq(f, UEL "@PJL\n") || escreve_arq(f, "@PJL RDYMSG DISPLAY = \"\"\n")) return -1;
        return escreve_arq(f, p->jcl_end + 9);
    }
    return escreve_arq(f, p->jcl_end);
}

/* ---------------------------------------------------------------- restrições */
static int escolha_ativa(ppd_file_t *p, const char *op, const char *esc) {
    ppd_choice_t *m = marcada(acha_opcao(p, op));
    if (!m) return 0;
    if (*esc) return !strcasecmp(m->choice, esc);
    return strcasecmp(m->choice, "None") && strcasecmp(m->choice, "False") && strcasecmp(m->choice, "Off");
}
static int instalavel(ppd_file_t *p, const char *op) {
    for (int i = 0; i < p->num_groups; i++)
        if (!strcasecmp(p->groups[i].name, "InstallableOptions") && opcao_grupo(&p->groups[i], op)) return 1;
    return 0;
}
int ppdInstallableConflict(ppd_file_t *p, const char *op, const char *esc) {
    if (!p || !op || !esc) return 0;
    for (int i = 0; i < p->num_consts; i++) {
        ppd_const_t *c = &p->consts[i];
        if (!strcasecmp(c->option1, op) && (!*c->choice1 || !strcasecmp(c->choice1, esc)) &&
            instalavel(p, c->option2) && escolha_ativa(p, c->option2, c->choice2)) return 1;
        if (!strcasecmp(c->option2, op) && (!*c->choice2 || !strcasecmp(c->choice2, esc)) &&
            instalavel(p, c->option1) && escolha_ativa(p, c->option1, c->choice1)) return 1;
    }
    return 0;
}
/* a escolha de 'op' numa lista de opções, senão a marcada no PPD */
static const char *escolha_de(ppd_file_t *p, const char *op, int n, cups_option_t *o) {
    const char *v = cupsGetOption(op, n, o);
    if (v) return v;
    ppd_choice_t *m = marcada(acha_opcao(p, op));
    return m ? m->choice : 0;
}
static int casa(const char *restr, const char *v) {
    if (!v) return 0;
    if (*restr) return !strcasecmp(restr, v);
    return strcasecmp(v, "None") && strcasecmp(v, "False") && strcasecmp(v, "Off");
}
static int conflitos_em(ppd_file_t *p, const char *op, const char *esc, int n, cups_option_t *o, cups_option_t **out) {
    int k = 0;
    if (out) *out = 0;
    for (int i = 0; i < p->num_consts; i++) {
        ppd_const_t *c = &p->consts[i];
        const char *outro = 0;
        if (!strcasecmp(c->option1, op) && casa(c->choice1, esc) && casa(c->choice2, escolha_de(p, c->option2, n, o))) outro = c->option2;
        else if (!strcasecmp(c->option2, op) && casa(c->choice2, esc) && casa(c->choice1, escolha_de(p, c->option1, n, o))) outro = c->option1;
        if (outro && out && !cupsGetOption(outro, k, *out)) k = cupsAddOption(outro, escolha_de(p, outro, n, o), k, out);
        else if (outro && !out) k++;
    }
    return k;
}
int cupsGetConflicts(ppd_file_t *p, const char *op, const char *esc, cups_option_t **o) {
    if (o) *o = 0;
    if (!p || !op || !esc || !o) return 0;
    return conflitos_em(p, op, esc, 0, 0, o);
}
int cupsResolveConflicts(ppd_file_t *p, const char *op, const char *esc, int *n, cups_option_t **o) {
    if (!p || !n || !o || (op == 0) != (esc == 0)) return 0;
    if (op) *n = cupsAddOption(op, esc, *n, o);
    /* para cada opção em conflito com a pedida, tenta outra escolha dela que não conflite com nada */
    for (int volta = 0; volta < 100; volta++) {
        int mudou = 0, resta = 0;
        for (int i = 0; i < p->num_consts && !mudou; i++) {
            ppd_const_t *c = &p->consts[i];
            const char *v1 = escolha_de(p, c->option1, *n, *o), *v2 = escolha_de(p, c->option2, *n, *o);
            if (!casa(c->choice1, v1) || !casa(c->choice2, v2)) continue;
            resta = 1;
            /* troca a que não foi pedida */
            const char *alvo = op && !strcasecmp(c->option1, op) ? c->option2 : c->option1;
            ppd_option_t *ao = acha_opcao(p, alvo);
            if (!ao) return 0;
            for (int j = 0; j < ao->num_choices; j++) {
                const char *cand = ao->choices[j].choice;
                int nn = 0;
                cups_option_t *teste = 0;
                for (int k = 0; k < *n; k++) nn = cupsAddOption((*o)[k].name, (*o)[k].value, nn, &teste);
                nn = cupsAddOption(alvo, cand, nn, &teste);
                int ok = conflitos_em(p, alvo, cand, nn, teste, 0) == 0;
                cupsFreeOptions(nn, teste);
                if (ok) { *n = cupsAddOption(alvo, cand, *n, o); mudou = 1; break; }
            }
            if (!mudou) return 0;
        }
        if (!resta) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- localização */
extern cups_lang_t *cupsLangDefault(void);
static ppd_attr_t *localizado(ppd_file_t *p, const char *kw, const char *spec) {
    cups_lang_t *l = cupsLangDefault();
    char ll[32], nome[128];
    snprintf(ll, sizeof ll, "%s", l ? l->language : "");
    if (*ll) {
        snprintf(nome, sizeof nome, "%s.%s", ll, kw);
        ppd_attr_t *a = acha_attr(p, nome, spec);
        if (a) return a;
        char *u = strchr(ll, '_');
        if (u) {
            *u = 0;
            snprintf(nome, sizeof nome, "%s.%s", ll, kw);
            if ((a = acha_attr(p, nome, spec))) return a;
        }
    }
    return acha_attr(p, kw, spec);
}
ppd_attr_t *ppdLocalizeAttr(ppd_file_t *p, const char *kw, const char *spec) {
    if (!p || !kw) return 0;
    return localizado(p, kw, spec);
}
const char *ppdLocalizeMarkerName(ppd_file_t *p, const char *nome) {
    if (!p || !nome) return 0;
    ppd_attr_t *a = localizado(p, "cupsMarkerName", nome);
    return a ? a->text : 0;
}
const char *ppdLocalizeIPPReason(ppd_file_t *p, const char *motivo, const char *esquema, char *b, size_t n) {
    if (!b || n < 1) return 0;
    *b = 0;
    if (!p || !motivo) return 0;
    ppd_attr_t *a = localizado(p, "cupsIPPReason", motivo);
    if (!a) return 0;
    if (!esquema || !strcmp(esquema, "text")) {
        /* texto: o do atributo e as linhas de texto do valor, sem as URIs */
        snprintf(b, n, "%s", a->text);
        const char *v = a->value;
        while (v && *v) {
            while (*v == ' ' || *v == '\t' || *v == '\n') v++;
            const char *fim = v;
            while (*fim && *fim != ' ' && *fim != '\t' && *fim != '\n') fim++;
            if (fim > v && !memchr(v, ':', (size_t)(fim - v))) {
                size_t L = strlen(b);
                if (L && L + 1 < n) b[L++] = ' ', b[L] = 0;
                snprintf(b + L, n - L, "%.*s", (int)(fim - v), v);
            }
            v = fim;
        }
        return b;
    }
    /* esquema de URI: a primeira URI do valor com esse esquema */
    size_t el = strlen(esquema);
    for (const char *v = a->value; v && *v;) {
        while (*v == ' ' || *v == '\t' || *v == '\n') v++;
        const char *fim = v;
        while (*fim && *fim != ' ' && *fim != '\t' && *fim != '\n') fim++;
        if ((size_t)(fim - v) > el && !strncmp(v, esquema, el) && v[el] == ':') {
            snprintf(b, n, "%.*s", (int)(fim - v), v);
            return b;
        }
        v = fim;
    }
    return 0;
}

/* ---------------------------------------------------------------- tamanhos */
int ppdPageSizeLimits(ppd_file_t *p, ppd_size_t *min, ppd_size_t *max) {
    if (!p || !p->variable_sizes || !min || !max) {
        if (min) memset(min, 0, sizeof *min);
        if (max) memset(max, 0, sizeof *max);
        return 0;
    }
    memset(min, 0, sizeof *min);
    memset(max, 0, sizeof *max);
    snprintf(min->name, sizeof min->name, "Custom");
    snprintf(max->name, sizeof max->name, "Custom");
    min->width = p->custom_min[0];
    min->length = p->custom_min[1];
    max->width = p->custom_max[0];
    max->length = p->custom_max[1];
    min->left = max->left = p->custom_margins[0];
    min->bottom = max->bottom = p->custom_margins[1];
    min->right = min->width - p->custom_margins[2];
    min->top = min->length - p->custom_margins[3];
    max->right = max->width - p->custom_margins[2];
    max->top = max->length - p->custom_margins[3];
    return 1;
}

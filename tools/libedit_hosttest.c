/*
 * Teste de host da API nativa do libedit do mOS (userland/libsystem/libedit_mos.c): history(3), el_*(3) e tok_*(3).
 * O mesmo programa roda contra o libedit do macOS (o oráculo) e contra o arquivo do mOS; as duas saídas têm de ser
 * iguais linha a linha. A saída do oráculo fica em tools/libedit_hosttest.esperado (gerada no macOS 26 com
 * tools/libedit_hosttest.sh --oraculo), para o teste rodar também no Linux.
 *   oráculo: cc -w tools/libedit_hosttest.c -ledit -o /tmp/le_o && /tmp/le_o /tmp/le_dir
 *   mOS:     cc -w -DMOS_HOST_TEST tools/libedit_hosttest.c userland/libsystem/libedit_mos.c -o /tmp/le_m && /tmp/le_m /tmp/le_dir
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wchar.h>
#include <locale.h>
#ifndef MOS_HOST_TEST
#include <histedit.h>
#else
/* contra o mOS o teste não depende do <histedit.h> do host (o Linux pode não ter): as declarações e os valores
 * abaixo são os do <histedit.h> do SDK do macOS */
typedef struct editline EditLine;
typedef struct { const char *buffer, *cursor, *lastchar; } LineInfo;
typedef struct { const wchar_t *buffer, *cursor, *lastchar; } LineInfoW;
typedef struct history History;
typedef struct { int num; const char *str; } HistEvent;
typedef struct tokenizer Tokenizer;
enum { CC_NORM = 0 };
enum { EL_PROMPT, EL_TERMINAL, EL_EDITOR, EL_SIGNAL, EL_BIND, EL_TELLTC, EL_SETTC, EL_ECHOTC, EL_SETTY, EL_ADDFN,
       EL_HIST, EL_EDITMODE, EL_RPROMPT, EL_GETCFN, EL_CLIENTDATA, EL_UNBUFFERED, EL_PREP_TERM, EL_GETTC,
       EL_GETFP, EL_SETFP, EL_REFRESH, EL_PROMPT_ESC, EL_RPROMPT_ESC, EL_RESIZE };
#define EL_BUILTIN_GETCFN (NULL)
enum { H_FUNC, H_SETSIZE, H_GETSIZE, H_FIRST, H_LAST, H_PREV, H_NEXT, H_SET, H_CURR, H_ADD, H_ENTER, H_APPEND,
       H_END, H_NEXT_STR, H_PREV_STR, H_NEXT_EVENT, H_PREV_EVENT, H_LOAD, H_SAVE, H_CLEAR, H_SETUNIQUE,
       H_GETUNIQUE, H_DEL, H_NEXT_EVDATA, H_DELDATA, H_REPLACE };
EditLine *el_init(const char *, FILE *, FILE *, FILE *);
void el_end(EditLine *);
void el_reset(EditLine *);
const char *el_gets(EditLine *, int *);
int el_getc(EditLine *, char *);
void el_push(EditLine *, const char *);
int el_parse(EditLine *, int, const char **);
int el_set(EditLine *, int, ...);
int el_get(EditLine *, int, ...);
int el_source(EditLine *, const char *);
const LineInfo *el_line(EditLine *);
int el_insertstr(EditLine *, const char *);
void el_deletestr(EditLine *, int);
const wchar_t *el_wgets(EditLine *, int *);
int el_wgetc(EditLine *, wchar_t *);
void el_wpush(EditLine *, const wchar_t *);
const LineInfoW *el_wline(EditLine *);
History *history_init(void);
void history_end(History *);
int history(History *, HistEvent *, int, ...);
Tokenizer *tok_init(const char *);
void tok_end(Tokenizer *);
void tok_reset(Tokenizer *);
int tok_line(Tokenizer *, const LineInfo *, int *, const char ***, int *, int *);
int tok_str(Tokenizer *, const char *, int *, const char ***);
#endif

static const char *dir;
static char path_buf[1024];
static const char *pth(const char *n) { snprintf(path_buf, sizeof path_buf, "%s/%s", dir, n); return path_buf; }

static void ev_show_nostr(const char *what, int r, HistEvent *ev) { printf("%-22s r=%d num=%d\n", what, r, ev->num); }
#define HN(what, ...) do { HistEvent ev_; memset(&ev_, 0, sizeof ev_); int r_ = history(h, &ev_, __VA_ARGS__); ev_show_nostr(what, r_, &ev_); } while (0)
static void ev_show(const char *what, int r, HistEvent *ev) {
    printf("%-22s r=%d num=%d str=[%s]\n", what, r, ev->num, ev->str ? ev->str : "(nulo)");
}
#define H(what, ...) do { HistEvent ev_; memset(&ev_, 0, sizeof ev_); int r_ = history(h, &ev_, __VA_ARGS__); ev_show(what, r_, &ev_); } while (0)

static void dump_file(const char *name) {
    FILE *f = fopen(pth(name), "r");
    printf("arquivo %s:", name);
    if (!f) { printf(" (não existe)\n"); return; }
    printf("\n");
    char b[512];
    while (fgets(b, sizeof b, f)) printf("  |%s", b);
    fclose(f);
}

static void write_file(const char *name, const char *s) {
    FILE *f = fopen(pth(name), "w");
    fputs(s, f);
    fclose(f);
}

static void hist_tests(void) {
    printf("== history\n");
    History *h = history_init();
    printf("init %s\n", h ? "ok" : "nulo");
    H("getsize vazio", H_GETSIZE);
    H("first vazio", H_FIRST);
    H("last vazio", H_LAST);
    H("curr vazio", H_CURR);
    H("next vazio", H_NEXT);
    H("prev vazio", H_PREV);
    HN("enter a (max 0)", H_ENTER, "a");
    HN("enter b (max 0)", H_ENTER, "b");
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("setsize -1", H_SETSIZE, -1);
    H("setsize 3", H_SETSIZE, 3);
    H("getsize", H_GETSIZE);
    H("enter c", H_ENTER, "c");
    H("enter d", H_ENTER, "d");
    H("enter e", H_ENTER, "e");
    H("enter f", H_ENTER, "f");
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("next", H_NEXT);
    H("next", H_NEXT);
    H("next (fim)", H_NEXT);
    H("curr", H_CURR);
    H("prev", H_PREV);
    H("prev", H_PREV);
    H("prev (início)", H_PREV);
    H("last", H_LAST);
    H("set 5", H_SET, 5);
    H("set 99", H_SET, 99);
    H("curr", H_CURR);
    H("next_event 4", H_NEXT_EVENT, 4);
    H("prev_event 6", H_PREV_EVENT, 6);
    H("next_event 42", H_NEXT_EVENT, 42);
    H("first", H_FIRST);
    H("prev_str d", H_PREV_STR, "d");
    H("next_str e", H_NEXT_STR, "e");
    H("next_str zz", H_NEXT_STR, "zz");
    H("prev_str zz", H_PREV_STR, "zz");
    H("first", H_FIRST);
    H("add +x", H_ADD, "+x");
    H("curr", H_CURR);
    H("append +y", H_APPEND, "+y");
    H("curr", H_CURR);
    H("getsize", H_GETSIZE);
    H("del 5", H_DEL, 5);
    H("del 77", H_DEL, 77);
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("getunique", H_GETUNIQUE);
    H("setunique 1", H_SETUNIQUE, 1);
    H("getunique", H_GETUNIQUE);
    H("enter g", H_ENTER, "g");
    H("enter g (dup)", H_ENTER, "g");
    H("getsize", H_GETSIZE);
    H("setunique 0", H_SETUNIQUE, 0);
    H("enter g (dup)", H_ENTER, "g");
    H("getsize", H_GETSIZE);
    H("setsize 10", H_SETSIZE, 10);
    H("enter linha", H_ENTER, "com espaço\te tab\\barra\n");
    H("enter acento", H_ENTER, "ação \x01 fim");
    H("enter vazio", H_ENTER, "");
    H("save", H_SAVE, pth("h1"));
    dump_file("h1");
    H("clear", H_CLEAR);
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("load", H_LOAD, pth("h1"));
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("next", H_NEXT);
    H("next", H_NEXT);
    H("last", H_LAST);
    H("load inexistente", H_LOAD, pth("nao-existe"));
    write_file("h2", "linha um\nlinha dois\n");
    H("load sem cabeçalho", H_LOAD, pth("h2"));
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    write_file("h3", "_HiStOrY_V2_\nx\\040y\nz\\\\w\n\nfim\n");
    H("clear", H_CLEAR);
    H("load h3", H_LOAD, pth("h3"));
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("next", H_NEXT);
    H("next", H_NEXT);
    H("next", H_NEXT);
    H("save dir inexistente", H_SAVE, pth("sem/dir"));
    /* dados por entrada */
    H("clear", H_CLEAR);
    H("enter p", H_ENTER, "p");
    H("enter q", H_ENTER, "q");
    H("first", H_FIRST);
    {
        HistEvent ev; void *d = (void *)0x1234;
        int r = history(h, &ev, H_REPLACE, "Q2", d);
        ev_show("replace Q2", r, &ev);
        d = 0;
        r = history(h, &ev, H_NEXT_EVDATA, ev.num, &d);
        printf("%-22s r=%d num=%d str=[%s] d=%lx\n", "next_evdata", r, ev.num, ev.str, (long)d);
        d = 0;
        r = history(h, &ev, H_DELDATA, 0, &d);
        printf("%-22s r=%d num=%d str=[%s] d=%lx\n", "deldata 0", r, ev.num, ev.str ? ev.str : "(nulo)", (long)d);
    }
    H("getsize", H_GETSIZE);
    H("first", H_FIRST);
    H("op 99", 99);
    history_end(h);
    /* H_END libera o History (é o history_end): depois dele o ponteiro não vale mais */
    h = history_init();
    HN("enter x", H_ENTER, "x");
    H("end (op)", H_END);

    /* tamanho padrão: só cabe uma */
    h = history_init();
    HN("enter 1", H_ENTER, "1");
    HN("enter 2", H_ENTER, "2");
    HN("enter 3", H_ENTER, "3");
    H("getsize", H_GETSIZE);
    H("last", H_LAST);
    history_end(h);
}

static void tok_show(const char *s) {
    Tokenizer *t = tok_init(NULL);
    int ac = -1; const char **av = 0;
    int r = tok_str(t, s, &ac, &av);
    printf("tok [%s] r=%d ac=%d", s, r, ac);
    for (int i = 0; r == 0 && i < ac; i++) printf(" <%s>", av[i]);
    printf("\n");
    tok_end(t);
}

static void tok_tests(void) {
    printf("== tok\n");
    tok_show("");
    tok_show("   ");
    tok_show("um dois  três");
    tok_show("  a\tb\nc  ");
    tok_show("'aspas simples' \"duplas aqui\" mi'st'o");
    tok_show("a\\ b c\\\\d");
    tok_show("\"esc \\\" dentro\" 'sem \\ esc'");
    tok_show("abre 'nunca fecha");
    tok_show("abre \"nunca fecha");
    tok_show("barra no fim\\");
    tok_show("\"dupla com barra no fim\\");
    tok_show("a\\\nb");
    tok_show("'sim\nples' \"du\npla\"");
    tok_show("\"a\\\nb\" c");
    tok_show("\"a\\xb\" \"c\\\\d\" \"e\\'f\"");
    tok_show("'g\\h' i\\'j");
    tok_show("''");
    tok_show("\"\"x");
    tok_show("x#y");
    /* separadores próprios */
    Tokenizer *t = tok_init(",");
    int ac; const char **av;
    int r = tok_str(t, "a,b,,c d", &ac, &av);
    printf("tok sep=, r=%d ac=%d", r, ac);
    for (int i = 0; i < ac; i++) printf(" <%s>", av[i]);
    printf("\n");
    /* continua acumulando sem reset */
    r = tok_str(t, "e,f", &ac, &av);
    printf("tok sem reset r=%d ac=%d", r, ac);
    for (int i = 0; i < ac; i++) printf(" <%s>", av[i]);
    printf("\n");
    tok_reset(t);
    r = tok_str(t, "g", &ac, &av);
    printf("tok com reset r=%d ac=%d", r, ac);
    for (int i = 0; i < ac; i++) printf(" <%s>", av[i]);
    printf("\n");
    tok_end(t);
    /* tok_line com cursor */
    const char *lin = "abc def  ghi";
    for (int pos = 0; pos <= (int)strlen(lin); pos++) {
        t = tok_init(NULL);
        LineInfo li = { lin, lin + pos, lin + strlen(lin) };
        int cc = -9, co = -9;
        r = tok_line(t, &li, &ac, &av, &cc, &co);
        printf("tok_line pos=%d r=%d ac=%d cc=%d co=%d\n", pos, r, ac, cc, co);
        tok_end(t);
    }
}

static char *prompt_fn(EditLine *e) { (void)e; return (char *)"pr> "; }
static int my_getc_calls;
static int my_getc(EditLine *e, char *c) {
    (void)e;
    static const char *src = "via getcfn\nsegunda\n";
    static int i;
    my_getc_calls++;
    if (!src[i]) return 0;
    *c = src[i++];
    return 1;
}
static unsigned char my_fn(EditLine *e, int ch) { (void)e; (void)ch; return CC_NORM; }

static void show_gets(EditLine *el, const char *what) {
    int n = -7;
    const char *s = el_gets(el, &n);
    printf("%-18s n=%d s=[", what, n);
    if (s) for (const char *p = s; *p; p++) { if (*p == '\n') printf("\\n"); else putchar(*p); }
    else printf("(nulo)");
    printf("]\n");
}

static void el_tests(void) {
    printf("== el\n");
    write_file("in1", "primeira linha\nsegunda\n\nsem fim");
    FILE *fin = fopen(pth("in1"), "r");
    FILE *fout = fopen(pth("out1"), "w");
    FILE *ferr = fopen(pth("err1"), "w");
    EditLine *el = el_init("progteste", fin, fout, ferr);
    printf("el_init %s\n", el ? "ok" : "nulo");
    printf("set prompt r=%d\n", el_set(el, EL_PROMPT, prompt_fn));
    printf("set editor emacs r=%d\n", el_set(el, EL_EDITOR, "emacs"));
    printf("set editor vi r=%d\n", el_set(el, EL_EDITOR, "vi"));
    printf("set editor outro r=%d\n", el_set(el, EL_EDITOR, "nano"));
    const char *ed = 0;
    printf("get editor r=%d [%s]\n", el_get(el, EL_EDITOR, &ed), ed ? ed : "(nulo)");
    printf("set signal r=%d\n", el_set(el, EL_SIGNAL, 1));
    int iv = -5;
    printf("get signal r=%d v=%d\n", el_get(el, EL_SIGNAL, &iv), iv);
    iv = -5;
    printf("get editmode r=%d v=%d\n", el_get(el, EL_EDITMODE, &iv), iv);
    printf("set editmode 0 r=%d\n", el_set(el, EL_EDITMODE, 0));
    iv = -5;
    printf("get editmode r=%d v=%d\n", el_get(el, EL_EDITMODE, &iv), iv);
    printf("set editmode 1 r=%d\n", el_set(el, EL_EDITMODE, 1));
    printf("set bind r=%d\n", el_set(el, EL_BIND, "^R", "em-inc-search-prev", NULL));
    printf("set addfn r=%d\n", el_set(el, EL_ADDFN, "minha", "ajuda", my_fn));
    printf("set bind minha r=%d\n", el_set(el, EL_BIND, "^X", "minha", NULL));
    History *h = history_init();
    printf("set hist r=%d\n", el_set(el, EL_HIST, history, h));
    int dado = 7; void *cd = 0;
    printf("set clientdata r=%d\n", el_set(el, EL_CLIENTDATA, &dado));
    printf("get clientdata r=%d ok=%d\n", el_get(el, EL_CLIENTDATA, &cd), cd == &dado);
    iv = -5;
    printf("get unbuffered r=%d v=%d\n", el_get(el, EL_UNBUFFERED, &iv), iv);
    FILE *fp = 0;
    printf("get fp 0 r=%d ok=%d\n", el_get(el, EL_GETFP, 0, &fp), fp == fin);
    fp = 0;
    printf("get fp 1 r=%d ok=%d\n", el_get(el, EL_GETFP, 1, &fp), fp == fout);
    fp = 0;
    printf("get fp 2 r=%d ok=%d\n", el_get(el, EL_GETFP, 2, &fp), fp == ferr);
    fp = 0;
    printf("get fp 3 r=%d\n", el_get(el, EL_GETFP, 3, &fp));
    char *(*pf)(EditLine *) = 0;
    printf("get prompt r=%d ok=%d\n", el_get(el, EL_PROMPT, &pf), (void *)pf == (void *)prompt_fn);
    printf("op 99 set r=%d\n", el_set(el, 99, 0));

    show_gets(el, "gets 1");
    const LineInfo *li = el_line(el);
    printf("line len=%d cursor=%d\n", (int)(li->lastchar - li->buffer), (int)(li->cursor - li->buffer));
    show_gets(el, "gets 2");
    el_push(el, "empurrado\n");
    show_gets(el, "gets push");
    show_gets(el, "gets 3");
    char c = 0;
    int r = el_getc(el, &c);
    printf("getc r=%d c=%c\n", r, c);
    show_gets(el, "gets 4 (sem \\n)");
    show_gets(el, "gets eof");
    r = el_getc(el, &c);
    printf("getc eof r=%d\n", r);
    el_push(el, "xy");
    r = el_getc(el, &c);
    printf("getc push r=%d c=%c\n", r, c);
    show_gets(el, "gets resto push");
    li = el_line(el);
    printf("insert r=%d\n", el_insertstr(el, "abc"));
    li = el_line(el);
    printf("line [%.*s] cursor=%d\n", (int)(li->lastchar - li->buffer), li->buffer, (int)(li->cursor - li->buffer));
    el_deletestr(el, 2);
    li = el_line(el);
    printf("line [%.*s] cursor=%d\n", (int)(li->lastchar - li->buffer), li->buffer, (int)(li->cursor - li->buffer));
    printf("insert vazio r=%d\n", el_insertstr(el, ""));
    el_reset(el);

    /* el_parse e el_source */
    const char *a1[] = { "bind", "-e", NULL };
    const char *a2[] = { "progteste:bind", "-v", NULL };
    const char *a3[] = { "outroprog:bind", NULL };
    const char *a4[] = { "naoexiste", "x", NULL };
    const char *a5[] = { "edit", "off", NULL };
    const char *a6[] = { "history", "size", "5", NULL };
    const char *a7[] = { "settc", NULL };
    const char *a8[] = { "echotc", "co", NULL };
    printf("parse bind r=%d\n", el_parse(el, 2, a1));
    printf("parse prog:bind r=%d\n", el_parse(el, 2, a2));
    printf("parse outro:bind r=%d\n", el_parse(el, 1, a3));
    printf("parse naoexiste r=%d\n", el_parse(el, 2, a4));
    printf("parse edit off r=%d\n", el_parse(el, 2, a5));
    iv = -5;
    el_get(el, EL_EDITMODE, &iv);
    printf("editmode depois r=%d\n", iv);
    /* "history size N" fica fora: no macOS 26 o el_parse devolve 1 e o tamanho não muda; o mOS aplica o H_SETSIZE */
    (void)a6;
    printf("parse settc r=%d\n", el_parse(el, 1, a7));
    (void)a8;
    write_file("rc1", "# comentário\nbind -e\nprogteste:edit on\n\noutroprog:bind -v\n");
    printf("source rc1 r=%d\n", el_source(el, pth("rc1")));
    write_file("rc2", "bind -e\ncomando_ruim\nbind -v\n");
    printf("source rc2 r=%d\n", el_source(el, pth("rc2")));
    printf("source inexistente r=%d\n", el_source(el, pth("nao-existe")));
    setenv("HOME", dir, 1);
    unsetenv("EDITRC");
    printf("source NULL sem editrc r=%d\n", el_source(el, NULL));
    write_file(".editrc", "bind -e\n");
    printf("source NULL com ~/.editrc r=%d\n", el_source(el, NULL));
    unlink(pth(".editrc"));
    setenv("EDITRC", pth("rc1"), 1);
    printf("source NULL com EDITRC r=%d\n", el_source(el, NULL));
    unsetenv("EDITRC");

    /* getcfn próprio */
    printf("set getcfn r=%d\n", el_set(el, EL_GETCFN, my_getc));
    show_gets(el, "gets getcfn");
    printf("getcfn chamadas=%d\n", my_getc_calls);
    r = el_getc(el, &c);
    printf("getc getcfn r=%d c=%c\n", r, c);
    printf("set getcfn builtin r=%d\n", el_set(el, EL_GETCFN, EL_BUILTIN_GETCFN));
    show_gets(el, "gets builtin eof");
    el_end(el);
    history_end(h);
    fclose(fout);
    fclose(ferr);
    fclose(fin);
    dump_file("out1");
    dump_file("err1");

    /* largo */
    write_file("in2", "a\xc3\xa7\xc3\xa3o\nz\n\xc3\xa7\xc3\xa9\n");
    fin = fopen(pth("in2"), "r");
    fout = fopen(pth("out2"), "w");
    el = el_init("largo", fin, fout, fout);
    int n = -1;
    const wchar_t *w = el_wgets(el, &n);
    printf("wgets n=%d", n);
    for (int i = 0; w && w[i]; i++) printf(" %x", (unsigned)w[i]);
    printf("\n");
    const LineInfoW *lw = el_wline(el);
    printf("wline len=%d\n", (int)(lw->lastchar - lw->buffer));
    el_wpush(el, L"\x00e9t\x00e9\n");
    w = el_wgets(el, &n);
    printf("wgets push n=%d", n);
    for (int i = 0; w && w[i]; i++) printf(" %x", (unsigned)w[i]);
    printf("\n");
    show_gets(el, "gets depois de w");
    wchar_t wc = 0;
    r = el_wgetc(el, &wc);
    printf("wgetc eof r=%d\n", r);
    el_end(el);
    fclose(fin);
    fclose(fout);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setlocale(LC_CTYPE, "en_US.UTF-8");
    dir = argc > 1 ? argv[1] : "/tmp";
    hist_tests();
    tok_tests();
    el_tests();
    printf("fim\n");
    return 0;
}

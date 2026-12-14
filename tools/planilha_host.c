/* mOS — teste de host do motor da Planilha (kernel/apps/planilha_motor.h): aritmética, precedência, vírgula decimal,
 * intervalos, funções, erros, ciclo, ajuste de referências ao copiar e ao inserir/apagar, ordenação, CSV e formato nativo.
 *
 * Compilar e rodar (da raiz do repositório):
 *   cc -O2 -Wall -Wextra -Wno-unused-function -DMOS_HOST_TEST -o /tmp/planilha_host tools/planilha_host.c && /tmp/planilha_host
 */
#include "../kernel/apps/planilha_motor.h"
#include <stdio.h>

static int ok, bad;

static void check_str(const char *what, const char *got, const char *want) {
    if (!strcmp(got, want)) ok++;
    else { bad++; printf("FALHA: %s: obtido \"%s\", esperado \"%s\"\n", what, got, want); }
}
static void check_int(const char *what, long got, long want) {
    if (got == want) ok++;
    else { bad++; printf("FALHA: %s: obtido %ld, esperado %ld\n", what, got, want); }
}

static pl_sheet_t *S;
static double fixed_now(void) { return pl_serial(2026, 12, 13) + 0.5; }   /* 13/12/2026 12:00 */

/* "B3" → linha/coluna */
static void rc(const char *name, int *r, int *c) { if (!pl_ref_at(name, r, c, NULL, NULL)) { printf("nome ruim %s\n", name); *r = *c = 0; } }
static void put(const char *cell, const char *src) { int r, c; rc(cell, &r, &c); pl_set(S, r, c, src); }
static const char *show(const char *cell) {
    static char out[256];
    int r, c;
    rc(cell, &r, &c);
    pl_display(S, r, c, out, sizeof out);
    return out;
}
static const char *src_of(const char *cell) {
    int r, c;
    rc(cell, &r, &c);
    pl_cell_t *cl = pl_get(S, r, c);
    return cl && cl->src ? cl->src : "";
}
/* avalia uma fórmula em Z500 (célula fora do caminho) e devolve o texto exibido */
static const char *ev(const char *f) {
    put("Z500", f);
    pl_recalc(S);
    return show("Z500");
}
#define T(f, want) check_str(f, ev(f), want)

int main(void) {
    S = pl_new(PL_ROWS, PL_COLS);
    S->now = fixed_now;

    /* --- entrada de números em pt-BR */
    double v;
    int f;
    check_int("parse 1.234,56", pl_parse_number("1.234,56", &v, &f) && v == 1234.56, 1);
    check_int("parse 3.25 (ponto)", pl_parse_number("3.25", &v, &f) && v == 3.25, 1);
    check_int("parse R$ com formato", pl_parse_number("R$ 10,50", &v, &f) && v == 10.5 && f == PLF_MOEDA, 1);
    check_int("parse 50%", pl_parse_number("50%", &v, &f) && v == 0.5 && f == PLF_PCT, 1);
    check_int("parse 1.5.6 recusa", pl_parse_number("1.5.6", &v, &f), 0);
    check_int("parse texto recusa", pl_parse_number("abc", &v, &f), 0);

    /* --- aritmética e precedência */
    T("=1+2*3", "7");
    T("=(1+2)*3", "9");
    T("=2^3^2", "64");
    T("=-2^2", "4");
    T("=10/4", "2,5");
    T("=1,5+1,25", "2,75");
    T("=1.5*2", "3");
    T("=50%*10", "5");
    T("=1/3", "0,3333333333");
    T("=1/0", "#DIV/0!");
    T("=\"a\"&\"b\"&1,5", "ab1,5");
    T("=2>1", "VERDADEIRO");
    T("=\"abc\"=\"ABC\"", "VERDADEIRO");
    T("=3<>3", "FALSO");
    T("=1e3+1", "1001");

    /* --- referências e intervalos */
    put("A1", "10"); put("A2", "20"); put("A3", "30"); put("A4", "texto"); put("A5", "");
    put("B1", "1,5"); put("B2", "=A1*B1"); put("B3", "=$A$1+A2");
    pl_recalc(S);
    check_str("B2 = A1*B1", show("B2"), "15");
    check_str("B3 = $A$1+A2", show("B3"), "30");
    T("=SOMA(A1:A5)", "60");
    T("=SUM(A1:A3;B1)", "61,5");
    T("=SOMA(A1,A2)", "30");              /* sem ";": vírgula separa argumentos dentro de função */
    T("=SOMA(1,5;1)", "2,5");
    T("=SOMA(1,5)", "1,5");               /* entre dígitos, a vírgula é decimal */
    T("=MÉDIA(A1:A4)", "20");
    T("=média(A1:A3)", "20");
    T("=MIN(A1:A3)", "10");
    T("=MAX(A1:A3)", "30");
    T("=CONT.NÚM(A1:A5)", "3");
    T("=CONT.VALORES(A1:A5)", "4");
    T("=COUNTA(A1:A4)", "4");
    T("=A4+1", "#VALOR!");
    T("=MEDIA(A5:A6)", "#DIV/0!");
    T("=FOO(1)", "#NOME?");
    T("=A1+", "#ERRO!");

    /* --- lógicas e condicionais */
    T("=SE(A1>5;\"grande\";\"pequeno\")", "grande");
    T("=IF(A1>50,\"g\",\"p\")", "p");
    T("=SE(A1=0;1;1/A1)", "0,1");
    T("=E(A1>5;A2>5)", "VERDADEIRO");
    T("=OU(A1>50;A2>50)", "FALSO");
    T("=NÃO(VERDADEIRO)", "FALSO");

    /* --- matemáticas */
    T("=ARRED(2,675;2)", "2,68");
    T("=ROUND(-1234,5;-2)", "-1200");
    T("=ABS(-3)", "3");
    T("=RAIZ(16)", "4");
    T("=RAIZ(-1)", "#NÚM!");
    T("=POTÊNCIA(2;10)", "1024");
    T("=INT(-2,5)", "-3");
    T("=MOD(-7;3)", "2");
    T("=MOD(1;0)", "#DIV/0!");

    /* --- datas */
    T("=HOJE()", "13/12/2026");
    T("=AGORA()", "13/12/2026 12:00");
    T("=HOJE()+1", "14/12/2026");
    put("C1", "25/12/2026");
    pl_recalc(S);
    check_str("data digitada", show("C1"), "25/12/2026");
    T("=C1-HOJE()", "12");

    /* --- texto */
    T("=CONCATENAR(\"a\";A1;\"-\";B1)", "a10-1,5");
    T("=CONCAT(A1:A3)", "102030");
    T("=MAIÚSCULA(\"ação\")", "AÇÃO");
    T("=LOWER(\"ÉPOCA\")", "época");
    T("=NÚM.CARACT(\"ação\")", "4");
    T("=ESQUERDA(\"planilha\";4)", "plan");
    T("=DIREITA(\"planilha\";3)", "lha");
    T("=LEFT(\"x\")", "x");

    /* --- SOMASE, CONT.SE, PROCV */
    put("D1", "maçã"); put("E1", "3");
    put("D2", "pera"); put("E2", "5");
    put("D3", "maçã"); put("E3", "7");
    put("D4", "uva");  put("E4", "11");
    pl_recalc(S);
    T("=SOMASE(D1:D4;\"maçã\";E1:E4)", "10");
    T("=SUMIF(E1:E4;\">4\")", "23");
    T("=CONT.SE(D1:D4;\"maçã\")", "2");
    T("=COUNTIF(D1:D4;\"p*\")", "1");
    T("=CONT.SE(E1:E4;\"<>5\")", "3");
    T("=PROCV(\"uva\";D1:E4;2;FALSO)", "11");
    T("=PROCV(\"kiwi\";D1:E4;2;0)", "#N/D");
    T("=PROCV(\"uva\";D1:E4;3;0)", "#REF!");
    put("F1", "0"); put("G1", "ruim"); put("F2", "5"); put("G2", "bom"); put("F3", "8"); put("G3", "ótimo");
    pl_recalc(S);
    T("=PROCV(6;F1:G3;2)", "bom");
    T("=VLOOKUP(9;F1:G3;2;TRUE)", "ótimo");

    /* --- ciclo */
    put("H1", "=H2+1"); put("H2", "=H3+1"); put("H3", "=H1+1"); put("H4", "=H1*2"); put("H5", "=H5");
    pl_recalc(S);
    check_str("ciclo H1", show("H1"), "#CIRC!");
    check_str("ciclo H3", show("H3"), "#CIRC!");
    check_str("depende do ciclo", show("H4"), "#CIRC!");
    check_str("autorreferência", show("H5"), "#CIRC!");
    put("H3", "1");
    pl_recalc(S);
    check_str("ciclo desfeito", show("H1"), "3");

    /* --- cadeia longa: 500 células, sem recursão */
    {
        pl_sheet_t *L = pl_new(PL_ROWS, PL_COLS);
        pl_set(L, 0, 0, "1");
        char t[32];
        for (int r = 1; r < 500; r++) { snprintf(t, sizeof t, "=A%d+1", r); pl_set(L, r, 0, t); }
        pl_recalc(L);
        char out[64];
        pl_display(L, 499, 0, out, sizeof out);
        check_str("cadeia de 500", out, "500");
        /* grade cheia: 500 x 52 fórmulas */
        for (int r = 0; r < 500; r++)
            for (int c = 1; c < 52; c++) { snprintf(t, sizeof t, "=A%d*%d", r + 1, c); pl_set(L, r, c, t); }
        pl_recalc(L);
        pl_display(L, 499, 51, out, sizeof out);
        check_str("grade 500x52", out, "25500");
        pl_free(L);
    }

    /* --- ajuste de referências ao copiar */
    {
        char *s = pl_shift_refs("=A1+$B$2+C$3+$D4+SOMA(A1:B2)", 2, 1, PL_ROWS, PL_COLS);
        check_str("copiar desloca relativas", s, "=B3+$B$2+D$3+$D6+SOMA(B3:C4)");
        free(s);
        s = pl_shift_refs("=A1+\"A1\"", -1, 0, PL_ROWS, PL_COLS);
        check_str("copiar para fora vira #REF!", s, "=#REF!+\"A1\"");
        free(s);
        s = pl_shift_refs("=CONT.SE(A1:A3;\">1\")", 1, 0, PL_ROWS, PL_COLS);
        check_str("nome de função intacto", s, "=CONT.SE(A2:A4;\">1\")");
        free(s);
        pl_clip_t *k = pl_clip_copy(S, 1, 1, 1, 1);   /* B2 = A1*B1 */
        pl_clip_paste(S, k, 2, 1);                   /* em B3 */
        pl_clip_free(k);
        check_str("colar fórmula", src_of("B3"), "=A2*B2");
        pl_recalc(S);
        check_str("colar fórmula: valor", show("B3"), "300");
    }

    /* --- preencher para baixo */
    put("J1", "=I1*2"); put("I1", "1"); put("I2", "2"); put("I3", "3");
    pl_fill_down(S, 0, 9, 2, 9);
    pl_recalc(S);
    check_str("preencher para baixo", src_of("J3"), "=I3*2");
    check_str("preencher: valor", show("J3"), "6");

    /* --- inserir e apagar linhas/colunas */
    {
        pl_sheet_t *M = pl_new(PL_ROWS, PL_COLS);
        pl_sheet_t *save = S;
        S = M;
        put("A1", "1"); put("A2", "2"); put("A3", "3"); put("B1", "=SOMA(A1:A3)"); put("B2", "=A3*10");
        pl_insert(M, 0, 1, 2);                        /* duas linhas antes da 2 */
        pl_recalc(M);
        check_str("inserir linhas: intervalo cresce", src_of("B1"), "=SOMA(A1:A5)");
        check_str("inserir linhas: ref anda", src_of("B4"), "=A5*10");
        check_str("inserir linhas: valor", show("B1"), "6");
        pl_delete(M, 0, 4, 1);                        /* apaga a linha 5 (A5 = 3) */
        pl_recalc(M);
        check_str("apagar linha: ref vira #REF!", src_of("B4"), "=#REF!*10");
        check_str("apagar linha: intervalo encolhe", src_of("B1"), "=SOMA(A1:A4)");
        check_str("apagar linha: valor", show("B1"), "3");
        pl_insert(M, 1, 0, 1);                        /* coluna antes de A */
        check_str("inserir coluna", src_of("C1"), "=SOMA(B1:B4)");
        pl_delete(M, 1, 0, 1);
        check_str("apagar coluna", src_of("B1"), "=SOMA(A1:A4)");
        S = save;
        pl_free(M);
    }

    /* --- ordenar */
    {
        pl_sheet_t *O = pl_new(PL_ROWS, PL_COLS);
        pl_sheet_t *save = S;
        S = O;
        put("A1", "pera"); put("B1", "5");
        put("A2", "uva");  put("B2", "2");
        put("A3", "maçã"); put("B3", "9");
        put("A4", "");     put("B4", "1");
        put("C1", "=B1*2"); put("C2", "=B2*2"); put("C3", "=B3*2");
        pl_recalc(O);
        pl_sort(O, 0, 0, 3, 2, 1, 0);
        pl_recalc(O);
        check_str("ordenar crescente 1", show("B1"), "1");
        check_str("ordenar crescente 4", show("B4"), "9");
        check_str("ordenar leva a fórmula", src_of("C4"), "=B4*2");
        check_str("ordenar: valor da fórmula", show("C4"), "18");
        pl_sort(O, 0, 0, 3, 2, 0, 1);
        pl_recalc(O);
        check_str("ordenar texto decrescente", show("A1"), "uva");
        check_str("vazia vai para o fim", show("A4"), "");
        S = save;
        pl_free(O);
    }

    /* --- formatos */
    {
        char out[64];
        pl_fmt_value(1234.5, PLF_MOEDA, out, sizeof out); check_str("moeda", out, "R$ 1.234,50");
        pl_fmt_value(-1234567.891, PLF_NUM, out, sizeof out); check_str("número 2 casas", out, "-1.234.567,89");
        pl_fmt_value(0.125, PLF_PCT, out, sizeof out); check_str("porcentagem", out, "12,5%");
        pl_fmt_value(pl_serial(2024, 2, 29), PLF_DATA, out, sizeof out); check_str("data", out, "29/02/2024");
        pl_fmt_value(1e20, PLF_AUTO, out, sizeof out); check_str("científico", out, "1E+20");
        put("K1", "50%");
        pl_recalc(S);
        check_str("entrada 50% vira porcentagem", show("K1"), "50%");
        put("K2", "R$ 3,5");
        pl_recalc(S);
        check_str("entrada R$ vira moeda", show("K2"), "R$ 3,50");
    }

    /* --- CSV */
    {
        pl_sheet_t *C = pl_new(PL_ROWS, PL_COLS);
        const char *csv = "nome;valor;obs\r\n\"Silva; João\";1.234,5;\"diz \"\"oi\"\"\"\r\nAna;2;\"linha 1\nlinha 2\"\r\n";
        pl_load_csv(C, csv, (int)strlen(csv));
        char out[128];
        pl_display(C, 1, 0, out, sizeof out); check_str("csv: aspas com ;", out, "Silva; João");
        check_int("csv: número pt-BR", (long)(C->c[1 * C->nc + 1]->num * 10), 12345);
        pl_display(C, 1, 2, out, sizeof out); check_str("csv: aspas duplas", out, "diz \"oi\"");
        pl_display(C, 2, 2, out, sizeof out); check_str("csv: quebra de linha dentro de aspas", out, "linha 1\nlinha 2");
        int n;
        char *back = pl_save_csv(C, ';', &n);
        check_str("csv: gravar", back, "nome;valor;obs\r\n\"Silva; João\";1234,5;\"diz \"\"oi\"\"\"\r\nAna;2;\"linha 1\nlinha 2\"\r\n");
        free(back);
        const char *csv2 = "a,b\n1.5,\"2,5\"\n";
        pl_load_csv(C, csv2, (int)strlen(csv2));
        check_int("csv vírgula: separador detectado", C->c[1 * C->nc + 0]->num == 1.5 && C->c[1 * C->nc + 1]->num == 2.5, 1);
        pl_free(C);
    }

    /* --- formato nativo: fórmulas, formatos e larguras voltam */
    {
        pl_cell_t *cl = pl_at(S, 0, 0);
        cl->bold = 1; cl->fill = 0xFFFFEE88u; cl->align = PLA_CENTRO;
        S->colw[3] = 140;
        put("L1", "linha\tcom tab\ne quebra");
        int n;
        char *t = pl_save_native(S, &n);
        pl_sheet_t *N = pl_new(10, 10);
        N->now = fixed_now;
        check_int("nativo: carrega", pl_load_native(N, t, n), 1);
        char a[128], b[128];
        int same = N->nr == S->nr && N->nc == S->nc;
        for (int r = 0; r < S->nr && same; r++)
            for (int c = 0; c < S->nc && same; c++) {
                pl_display(S, r, c, a, sizeof a);
                pl_display(N, r, c, b, sizeof b);
                if (strcmp(a, b)) { same = 0; printf("  diferença em %d,%d: \"%s\" x \"%s\"\n", r, c, a, b); }
            }
        check_int("nativo: mesmos valores", same, 1);
        check_int("nativo: formatação", N->c[0]->bold == 1 && N->c[0]->fill == 0xFFFFEE88u && N->c[0]->align == PLA_CENTRO, 1);
        check_int("nativo: largura", N->colw[3], 140);
        free(t);
        pl_free(N);
    }

    /* --- área de transferência em TSV */
    {
        int n;
        char *t = pl_range_text(S, 0, 0, 1, 1, '\t', "\n", &n);
        check_str("tsv copiar", t, "10\t1,5\n20\t15");
        free(t);
        pl_sheet_t *P = pl_new(PL_ROWS, PL_COLS);
        int w, h = pl_read_delim(P, "1\t2\n3\t=A1+B2\n", 13, '\t', 4, 4, &w);
        pl_recalc(P);
        char out[64];
        pl_display(P, 5, 5, out, sizeof out);
        check_int("tsv colar: tamanho", h * 10 + w, 22);
        check_str("tsv colar: fórmula", out, "0");          /* F6 = A1+B2, as duas vazias */
        pl_free(P);
    }

    pl_free(S);
    printf("planilha_host: %d verificações ok, %d falha(s)\n", ok, bad);
    return bad ? 1 : 0;
}

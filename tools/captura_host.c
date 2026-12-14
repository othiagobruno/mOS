/* teste de host da Captura de Tela (kernel/ui/captura_motor.h): seleção, recorte, nome do arquivo,
 * miniatura, cantos da janela, passo da gravação e preferências.
 * gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/ui tools/captura_host.c -o captura_host && ./captura_host */
#include <stdio.h>
#include <string.h>
#include "captura_motor.h"

static int ok, falhas;
#define CHECK(c) do { if (c) ok++; else { falhas++; printf("FALHA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static int igual(cm_rect r, int x, int y, int w, int h) { return r.x == x && r.y == y && r.w == w && r.h == h; }

int main(void) {
    /* arrastar em qualquer direção dá o mesmo retângulo; clique parado vira 1×1 */
    CHECK(igual(cm_normaliza(10, 20, 110, 70), 10, 20, 100, 50));
    CHECK(igual(cm_normaliza(110, 70, 10, 20), 10, 20, 100, 50));
    CHECK(igual(cm_normaliza(110, 20, 10, 70), 10, 20, 100, 50));
    CHECK(igual(cm_normaliza(5, 5, 5, 5), 5, 5, 1, 1));

    /* recorte pela tela */
    CHECK(igual(cm_recorta((cm_rect){-10, -10, 50, 50}, 100, 100), 0, 0, 40, 40));
    CHECK(igual(cm_recorta((cm_rect){80, 90, 50, 50}, 100, 100), 80, 90, 20, 10));
    CHECK(igual(cm_recorta((cm_rect){0, 0, 100, 100}, 100, 100), 0, 0, 100, 100));
    CHECK(cm_recorta((cm_rect){200, 0, 10, 10}, 100, 100).w == 0);
    CHECK(cm_recorta((cm_rect){-30, 0, 10, 10}, 100, 100).h == 0);

    /* nome do arquivo, com o sufixo do Finder para repetidos */
    char n[128];
    cm_nome(n, sizeof n, "Captura de Tela", 2026, 12, 14, 9, 5, 3, 1, "png");
    CHECK(!strcmp(n, "Captura de Tela 2026-12-14 às 09.05.03.png"));
    cm_nome(n, sizeof n, "Captura de Tela", 2026, 1, 2, 23, 59, 0, 2, "png");
    CHECK(!strcmp(n, "Captura de Tela 2026-01-02 às 23.59.00 (2).png"));

    /* miniatura: cabe em 200×130, mantém a proporção, não amplia */
    int tw, th;
    cm_mini_tam(1440, 900, 200, 130, &tw, &th);
    CHECK(tw == 200 && th == 125);
    cm_mini_tam(600, 1200, 200, 130, &tw, &th);
    CHECK(th == 130 && tw == 65);
    cm_mini_tam(50, 40, 200, 130, &tw, &th);
    CHECK(tw == 50 && th == 40);
    cm_mini_tam(4000, 1, 200, 130, &tw, &th);
    CHECK(tw == 200 && th == 1);
    cm_mini_tam(0, 10, 200, 130, &tw, &th);
    CHECK(tw == 1 && th == 1);

    /* cantos da janela: o canto de fora é transparente, o meio e as bordas retas são opacos */
    CHECK(cm_canto_alpha(0, 0, 300, 200, 10) == 0);
    CHECK(cm_canto_alpha(299, 199, 300, 200, 10) == 0);
    CHECK(cm_canto_alpha(299, 0, 300, 200, 10) == 0);
    CHECK(cm_canto_alpha(0, 199, 300, 200, 10) == 0);
    CHECK(cm_canto_alpha(150, 100, 300, 200, 10) == 255);
    CHECK(cm_canto_alpha(150, 0, 300, 200, 10) == 255);
    CHECK(cm_canto_alpha(0, 100, 300, 200, 10) == 255);
    CHECK(cm_canto_alpha(10, 10, 300, 200, 10) == 255);
    CHECK(cm_canto_alpha(0, 0, 300, 200, 0) == 255);
    {   /* a borda do arco é parcial: algum pixel entre 0 e 255, e simétrica nos quatro cantos */
        int parcial = 0, simetrico = 1;
        for (int y = 0; y < 10; y++)
            for (int x = 0; x < 10; x++) {
                int a = cm_canto_alpha(x, y, 300, 200, 10);
                if (a > 0 && a < 255) parcial = 1;
                if (a != cm_canto_alpha(299 - x, y, 300, 200, 10) || a != cm_canto_alpha(x, 199 - y, 300, 200, 10)) simetrico = 0;
            }
        CHECK(parcial);
        CHECK(simetrico);
    }

    /* passo da gravação: quadro até ~640×480 */
    CHECK(cm_grav_passo(640, 480) == 1);
    CHECK(cm_grav_passo(1440, 900) == 3);
    CHECK(cm_grav_passo(1920, 1080) == 3);
    CHECK(cm_grav_passo(2560, 1600) == 4);
    CHECK(cm_grav_passo(300, 2000) == 5);
    CHECK(cm_grav_passo(1, 1) == 1);
    CHECK(1440 / cm_grav_passo(1440, 900) <= 640);

    /* preferências: padrão, ida e volta, valores fora da faixa e lixo */
    cm_prefs p, q;
    cm_prefs_padrao(&p);
    CHECK(p.destino == CM_MESA && p.timer == 0 && p.miniatura && p.lembrar && !p.ponteiro && p.modo == 3);
    p.destino = CM_PREVIEW; p.timer = 2; p.miniatura = 0; p.ponteiro = 1; p.modo = 5;
    char b[200];
    int len = cm_prefs_escreve(b, sizeof b, &p);
    cm_prefs_le(b, len, &q);
    CHECK(q.destino == CM_PREVIEW && q.timer == 2 && !q.miniatura && q.lembrar && q.ponteiro && q.modo == 5);
    const char *ruim = "destino=9\ntimer=-1\nmodo=0\nlixo\n=3\nminiatura=\nponteiro=7";
    cm_prefs_le(ruim, (int)strlen(ruim), &q);
    CHECK(q.destino == CM_MESA && q.timer == 0 && q.modo == 3 && q.miniatura == 1 && q.ponteiro == 1);
    cm_prefs_le("", 0, &q);
    CHECK(q.destino == CM_MESA && q.miniatura == 1);
    const char *sem_fim = "timer=1";                 /* sem \n no fim e sem terminador depois do tamanho */
    cm_prefs_le(sem_fim, 7, &q);
    CHECK(q.timer == 1);

    printf("captura_host: %d ok, %d falha(s)\n", ok, falhas);
    return falhas != 0;
}

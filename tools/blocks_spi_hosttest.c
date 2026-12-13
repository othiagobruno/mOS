/*
 * mOS — teste de host de userland/libsystem/blocks_spi.c contra o libclosure do macOS (_Block_signature,
 * _Block_has_signature, _Block_size, _Block_layout, _Block_extended_layout, _Block_use_stret, _Block_isDeallocating,
 * _Block_tryRetain), com blocos de verdade do clang (-fblocks): globais, na pilha e copiados para o heap, com e sem
 * capturas de objeto. Só no macOS. Os nomes do mOS entram como mos_* (tools/blocks_spi_hosttest.sh).
 */
#include <stdio.h>
#include <string.h>
#include <Block.h>

const char *_Block_signature(void *);
int _Block_has_signature(void *);
size_t Block_size(void *);
const char *_Block_layout(void *);
const char *_Block_extended_layout(void *);
int _Block_use_stret(void *);
int _Block_isDeallocating(const void *);
int _Block_tryRetain(const void *);
const char *mos__Block_signature(void *);
int mos__Block_has_signature(void *);
size_t mos_Block_size(void *);
const char *mos__Block_layout(void *);
const char *mos__Block_extended_layout(void *);
int mos__Block_use_stret(void *);
int mos__Block_isDeallocating(const void *);
int mos__Block_tryRetain(const void *);

static int falhas, total;
#define CHECK(c, ...) do { total++; if (!(c)) { falhas++; printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int streq(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }

typedef struct { double a, b, c, d; } grande_t;
static void confere(const char *nome, void *b) {
    CHECK(streq(mos__Block_signature(b), _Block_signature(b)), "%s signature %s / %s", nome, mos__Block_signature(b), _Block_signature(b));
    CHECK(mos__Block_has_signature(b) == _Block_has_signature(b), "%s has_signature", nome);
    CHECK(mos_Block_size(b) == Block_size(b), "%s size %zu / %zu", nome, mos_Block_size(b), Block_size(b));
    CHECK(mos__Block_layout(b) == _Block_layout(b), "%s layout", nome);
    CHECK(streq(mos__Block_extended_layout(b), _Block_extended_layout(b)), "%s extended_layout", nome);
    CHECK(mos__Block_use_stret(b) == _Block_use_stret(b), "%s use_stret", nome);
    CHECK(mos__Block_isDeallocating(b) == _Block_isDeallocating(b), "%s isDeallocating", nome);
}

int main(void) {
    int x = 3;
    __block int y = 4;
    const char *s = "abc";
    void (^global)(void) = ^{ };
    int (^capt)(int) = ^(int a) { return a + x; };
    int (^byref)(void) = ^{ return ++y; };
    grande_t (^stret)(double) = ^(double v) { grande_t g = {v, v, v, (double)x}; return g; };
    const char *(^ptr)(void) = ^{ return s; };
    void *bs[] = {(void *)global, (void *)capt, (void *)byref, (void *)stret, (void *)ptr};
    const char *nomes[] = {"global", "captura", "byref", "stret", "ponteiro"};
    for (int i = 0; i < 5; i++) {
        confere(nomes[i], bs[i]);
        void *h = Block_copy(bs[i]);
        confere(nomes[i], h);
        if (i == 0) { CHECK(mos__Block_tryRetain(h) == 1, "global tryRetain"); continue; }   /* o do macOS escreve no
                                                       * bloco global (memória só de leitura) e cai: não compara */
        int r1 = _Block_tryRetain(h);
        int r2 = mos__Block_tryRetain(h);
        CHECK(r1 == r2, "%s tryRetain", nomes[i]);
        if (r1) Block_release(h);
        if (r2) Block_release(h);
        Block_release(h);
    }
    printf("blocks_spi_hosttest: %d/%d ok\n", total - falhas, total);
    return falhas != 0;
}

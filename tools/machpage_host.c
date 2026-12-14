/* Host: tamanho e endereço da memória Mach (kernel/include/machpage.h) com página de 4 KiB (x86_64) e de 16 KiB
 * (arm64 traduzido). Com 4 KiB as contas têm de ser as de antes do machpage.h; com 16 KiB nada fica no meio de
 * uma página guest.
 * gcc -O2 -Wall -Wextra -I kernel/include tools/machpage_host.c -o /tmp/machpage_host && /tmp/machpage_host */
#include <stdio.h>
#include "machpage.h"

typedef unsigned long long u64;
static int falhas, total;
static void check(int c, const char *m) { total++; if (!c) { printf("FALHA: %s\n", m); falhas++; } }

/* as fórmulas antigas de machipc.c (só 4 KiB), para conferir que o x86_64 não mudou */
static void old_entry(u64 a0, u64 a1, int create, u64 *size, u64 *first, u64 *npages, u64 *moff, u64 *msize) {
    *size = (a0 + 0xFFF) & ~0xFFFULL;
    *first = create ? 0 : (a1 & ~0xFFFULL);
    *npages = create ? (*size ? *size : 4096) / 4096 : (((a1 + (*size ? *size : 4096) + 0xFFF) & ~0xFFFULL) - *first) / 4096;
    *moff = create ? 0 : (a1 & 0xFFF);
    *msize = *size ? *size : 4096;
}

int main(void) {
    /* x86_64: igual ao código antigo numa grade de casos */
    static const u64 sizes[] = {0, 1, 0x28, 0xFFF, 0x1000, 0x1001, 0x3FFF, 0x4000, 0x4001, 0x12345};
    static const u64 offs[] = {0, 0x28, 0xFFF, 0x1000, 0x41788ca06000ULL, 0x41788ca06123ULL, 0x41788ca04000ULL};
    int iguais = 1;
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++)
        for (unsigned j = 0; j < sizeof offs / sizeof *offs; j++)
            for (int c = 0; c < 2; c++) {
                u64 s, f, n, mo, ms;
                old_entry(sizes[i], offs[j], c, &s, &f, &n, &mo, &ms);
                mp_entry_t e = mp_entry(sizes[i], offs[j], c, 4096);
                if (e.size != s || e.first != f || e.npages != n || e.moff != mo || e.msize != ms) iguais = 0;
                /* vm_map antigo */
                u64 start = offs[j] & 0xFFFF, len = sizes[i];
                u64 pf = start / 4096, np = ((start & 0xFFF) + len + 0xFFF) / 4096;
                for (u64 obj = 0; obj < 24; obj += 3) {
                    mp_map_t m = mp_map(start, len, obj, 4096);
                    int old_ok = len && pf + np <= obj;
                    if ((m.shared != 0) != old_ok) iguais = 0;
                    if (old_ok && (m.pfirst != pf || m.npages != np || m.shared != np || m.delta != (start & 0xFFF))) iguais = 0;
                }
            }
    check(iguais, "x86_64 (4 KiB): make_memory_entry e vm_map iguais às fórmulas antigas");
    check(mp_place(0x41788ca06000ULL, 4096) == 0x41788ca06000ULL, "x86_64: o cursor não anda");

    /* arm64: o caso do VS Code — entrada de 0x28 bytes */
    const u64 G = 16384;
    mp_entry_t e = mp_entry(0x28, 0, 1, G);
    mp_map_t m0;
    check(e.size == G && e.npages == 4 && e.msize == G && e.moff == 0, "arm64: entrada nova de 0x28 bytes = uma página guest (4 x 4 KiB)");
    e = mp_entry(0x28, 0x41788ca06000ULL, 0, G);
    check(e.first == 0x41788ca04000ULL && e.npages == 4 && e.moff == 0x2000 && e.size == G && e.msize == 0x2000,
          "arm64: entrada de memória já mapeada começa na página guest do offset");
    m0 = mp_map(e.moff, e.msize, e.npages, G);
    check(m0.shared == 4 && m0.delta == 0x2000, "arm64: vm_map da entrada toda (tamanho 0) cabe no objeto");
    e = mp_entry(0, 0, 1, G);
    check(e.size == 0 && e.npages == 4 && e.msize == G, "arm64: tamanho 0 vale uma página guest");
    e = mp_entry(0x4001, 0x3FF0, 0, G);
    check(e.first == 0 && e.npages == 8 && e.moff == 0x3FF0, "arm64: pedido que cruza a página guest leva as duas");

    mp_map_t m = mp_map(0, 0x28, 4, G);
    check(m.pfirst == 0 && m.npages == 4 && m.shared == 4 && m.delta == 0, "arm64: vm_map da entrada de 0x28 mapeia a página guest toda");
    m = mp_map(0x2000, 0x28, 4, G);
    check(m.pfirst == 0 && m.npages == 4 && m.shared == 4 && m.delta == 0x2000, "arm64: offset no meio da página guest: base alinhada + delta");
    m = mp_map(0, 0x28, 1, G);
    check(m.shared == 1 && m.npages == 4, "arm64: objeto de 4 KiB (de um x86_64): 1 compartilhada, 3 zeradas");
    m = mp_map(0, 0x1001, 1, G);
    check(m.shared == 0, "arm64: bytes pedidos além do objeto: recusa");
    m = mp_map(0, 0, 4, G);
    check(m.shared == 0, "arm64: comprimento 0: recusa");
    m = mp_map(0x8000, 0x10, 4, G);
    check(m.shared == 0, "arm64: começa depois do objeto: recusa");

    check(mp_place(0x41788ca06000ULL, G) == 0x41788ca08000ULL, "arm64: cursor em 4 KiB sobe à página guest seguinte");
    check(mp_place(0x41788ca08000ULL, G) == 0x41788ca08000ULL, "arm64: cursor já alinhado fica");
    /* depois de mapear: [at, at + npages*4096) é inteiro de páginas guest, e o deallocate do guest
     * (desce até a página guest, sobe o fim) não sai dele */
    {
        u64 at = mp_place(0x41788ca06000ULL, G), end = at + m.npages * 4096;
        m = mp_map(0, 0x28, 4, G);
        end = at + m.npages * 4096;
        u64 dlo = mp_down(at + m.delta, G), dhi = mp_up(at + m.delta + 0x28, G);
        check(dlo == at && dhi == end, "arm64: vm_deallocate do guest fica dentro do mapeamento");
    }

    printf("machpage_host: %d/%d verificações ok, %d FALHA(S)\n", total - falhas, total, falhas);
    return falhas ? 1 : 0;
}

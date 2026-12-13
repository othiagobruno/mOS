/*
 * mOS libSystem — libc++abi: operator new/delete com std::__type_descriptor_t (alocação tipada do clang da Apple).
 * O descritor de tipo (um inteiro de 64 bits) só escolhe o bucket no allocator tipado da Apple; aqui cada forma
 * chama o operator new/delete correspondente sem descritor (cxxabi.c), com o mesmo esquema de alinhamento.
 */
typedef unsigned long size_t_;
typedef unsigned long long tdesc_t;
void *malloc(size_t_ n);

void *cxx_new(size_t_ n) __asm__("_Znwm");
void *cxx_new_arr(size_t_ n) __asm__("_Znam");
void *cxx_new_nt(size_t_ n, const void *nt) __asm__("_ZnwmRKSt9nothrow_t");
void *cxx_new_arr_nt(size_t_ n, const void *nt) __asm__("_ZnamRKSt9nothrow_t");
void *cxx_new_al(size_t_ n, size_t_ al) __asm__("_ZnwmSt11align_val_t");
void *cxx_new_arr_al(size_t_ n, size_t_ al) __asm__("_ZnamSt11align_val_t");
void cxx_del(void *p) __asm__("_ZdlPv");
void cxx_del_arr(void *p) __asm__("_ZdaPv");
void cxx_del_sz(void *p, size_t_ n) __asm__("_ZdlPvm");
void cxx_del_arr_sz(void *p, size_t_ n) __asm__("_ZdaPvm");
void cxx_del_al(void *p, size_t_ al) __asm__("_ZdlPvSt11align_val_t");
void cxx_del_arr_al(void *p, size_t_ al) __asm__("_ZdaPvSt11align_val_t");
void cxx_del_sz_al(void *p, size_t_ n, size_t_ al) __asm__("_ZdlPvmSt11align_val_t");
void cxx_del_arr_sz_al(void *p, size_t_ n, size_t_ al) __asm__("_ZdaPvmSt11align_val_t");

/* new alinhado sem exceção: o mesmo esquema do aligned_new de cxxabi.c (abaixo de 16 é o malloc direto; acima, o
 * ponteiro original fica logo antes do bloco), para o operator delete alinhado liberar certo; NULL se faltar memória */
static void *novo_alinhado_nt(size_t_ n, size_t_ al) {
    if (al < 16) return malloc(n ? n : 1);
    unsigned char *raw = malloc(n + al + sizeof(void *));
    if (!raw) return 0;
    unsigned long p = ((unsigned long)raw + sizeof(void *) + al - 1) & ~(al - 1);
    ((void **)p)[-1] = raw;
    return (void *)p;
}

#define NEW(nome, simb, args, corpo) void *nome args __asm__(simb); void *nome args { corpo }
#define DEL(nome, simb, args, corpo) void nome args __asm__(simb); void nome args { corpo }

NEW(tn, "_ZnwmSt19__type_descriptor_t", (size_t_ n, tdesc_t d), (void)d; return cxx_new(n);)
NEW(tn_nt, "_ZnwmSt19__type_descriptor_tRKSt9nothrow_t", (size_t_ n, tdesc_t d, const void *nt), (void)d; return cxx_new_nt(n, nt);)
NEW(tn_al, "_ZnwmSt19__type_descriptor_tSt11align_val_t", (size_t_ n, tdesc_t d, size_t_ al), (void)d; return cxx_new_al(n, al);)
NEW(tn_al_nt, "_ZnwmSt19__type_descriptor_tSt11align_val_tRKSt9nothrow_t", (size_t_ n, tdesc_t d, size_t_ al, const void *nt),
    (void)d; (void)nt; return novo_alinhado_nt(n, al);)
NEW(ta, "_ZnamSt19__type_descriptor_t", (size_t_ n, tdesc_t d), (void)d; return cxx_new_arr(n);)
NEW(ta_nt, "_ZnamSt19__type_descriptor_tRKSt9nothrow_t", (size_t_ n, tdesc_t d, const void *nt), (void)d; return cxx_new_arr_nt(n, nt);)
NEW(ta_al, "_ZnamSt19__type_descriptor_tSt11align_val_t", (size_t_ n, tdesc_t d, size_t_ al), (void)d; return cxx_new_arr_al(n, al);)
NEW(ta_al_nt, "_ZnamSt19__type_descriptor_tSt11align_val_tRKSt9nothrow_t", (size_t_ n, tdesc_t d, size_t_ al, const void *nt),
    (void)d; (void)nt; return novo_alinhado_nt(n, al);)

DEL(td, "_ZdlPvSt19__type_descriptor_t", (void *p, tdesc_t d), (void)d; cxx_del(p);)
DEL(td_nt, "_ZdlPvSt19__type_descriptor_tRKSt9nothrow_t", (void *p, tdesc_t d, const void *nt), (void)d; (void)nt; cxx_del(p);)
DEL(td_al, "_ZdlPvSt19__type_descriptor_tSt11align_val_t", (void *p, tdesc_t d, size_t_ al), (void)d; cxx_del_al(p, al);)
DEL(td_al_nt, "_ZdlPvSt19__type_descriptor_tSt11align_val_tRKSt9nothrow_t", (void *p, tdesc_t d, size_t_ al, const void *nt),
    (void)d; (void)nt; cxx_del_al(p, al);)
DEL(td_sz, "_ZdlPvSt19__type_descriptor_tm", (void *p, tdesc_t d, size_t_ n), (void)d; cxx_del_sz(p, n);)
DEL(td_sz_al, "_ZdlPvSt19__type_descriptor_tmSt11align_val_t", (void *p, tdesc_t d, size_t_ n, size_t_ al), (void)d; cxx_del_sz_al(p, n, al);)
DEL(tda, "_ZdaPvSt19__type_descriptor_t", (void *p, tdesc_t d), (void)d; cxx_del_arr(p);)
DEL(tda_nt, "_ZdaPvSt19__type_descriptor_tRKSt9nothrow_t", (void *p, tdesc_t d, const void *nt), (void)d; (void)nt; cxx_del_arr(p);)
DEL(tda_al, "_ZdaPvSt19__type_descriptor_tSt11align_val_t", (void *p, tdesc_t d, size_t_ al), (void)d; cxx_del_arr_al(p, al);)
DEL(tda_al_nt, "_ZdaPvSt19__type_descriptor_tSt11align_val_tRKSt9nothrow_t", (void *p, tdesc_t d, size_t_ al, const void *nt),
    (void)d; (void)nt; cxx_del_arr_al(p, al);)
DEL(tda_sz, "_ZdaPvSt19__type_descriptor_tm", (void *p, tdesc_t d, size_t_ n), (void)d; cxx_del_arr_sz(p, n);)
DEL(tda_sz_al, "_ZdaPvSt19__type_descriptor_tmSt11align_val_t", (void *p, tdesc_t d, size_t_ n, size_t_ al), (void)d; cxx_del_arr_sz_al(p, n, al);)

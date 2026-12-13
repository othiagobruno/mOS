/*
 * mOS libSystem — libkeymgr (/usr/lib/system/libkeymgr.dylib, <keymgr.h>): ponteiros "do processo" guardados por
 * chave, cada um com o seu trava. O libgcc antigo e o runtime de exceções do GCC (KEYMGR_GCC3_DW2_OBJ_LIST,
 * KEYMGR_EH_GLOBALS_KEY...) e alguns plugins ainda chamam:
 *
 *   _keymgr_get_and_lock_processwide_ptr(key)          trava a chave e devolve o ponteiro (cria a chave se faltar)
 *   _keymgr_get_and_lock_processwide_ptr_2(key, &p)    o mesmo, com código de erro
 *   _keymgr_set_and_unlock_processwide_ptr(key, p)     grava e destrava (cria a chave se faltar)
 *   _keymgr_unlock_processwide_ptr(key)                destrava sem gravar
 *   _keymgr_set_lockmode_processwide_ptr(key, modo)    NM_ALLOW_RECURSION (1) / NM_RECURSION_ILLEGAL (2)
 *   _keymgr_get_lockmode_processwide_ptr(key), _keymgr_get_lock_count_processwide_ptr(key), _init_keymgr()
 *
 * Como no libkeymgr: a trava aceita recursão da mesma thread por padrão; com NM_RECURSION_ILLEGAL a segunda trava
 * da mesma thread devolve EDEADLK; destravar sem ser o dono devolve EPERM.
 * Código próprio.
 */
#include "sys.h"

void *pthread_self(void);
int sched_yield(void);
void *calloc(size_t n, size_t s);

enum { NM_ALLOW_RECURSION = 1, NM_RECURSION_ILLEGAL = 2 };
enum { K_EPERM = 1, K_ENOMEM = 12, K_EDEADLK = 11 };

typedef struct key_el {
    struct key_el *next;
    u32 key;
    u32 mode;
    void *ptr;
    void *owner;            /* thread que tem a trava (0: livre) */
    volatile int spin;      /* protege owner/count */
    int count;              /* quantas vezes o dono travou */
} key_el_t;

static key_el_t *g_keys;
static volatile int g_list_lock;

static void spin_lock(volatile int *l) { while (__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) sched_yield(); }
static void spin_unlock(volatile int *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }

/* acha (ou cria) o elemento da chave */
static key_el_t *elem(u32 key, int create) {
    spin_lock(&g_list_lock);
    key_el_t *e = g_keys;
    while (e && e->key != key) e = e->next;
    if (!e && create) {
        e = calloc(1, sizeof *e);
        if (e) {
            e->key = key;
            e->mode = NM_ALLOW_RECURSION;
            e->next = g_keys;
            g_keys = e;
        }
    }
    spin_unlock(&g_list_lock);
    return e;
}

/* trava a chave para a thread atual; 0 ou EDEADLK */
static int trava(key_el_t *e) {
    void *me = pthread_self();
    for (;;) {
        spin_lock(&e->spin);
        if (!e->owner) { e->owner = me; e->count = 1; spin_unlock(&e->spin); return 0; }
        if (e->owner == me) {
            if (e->mode & NM_RECURSION_ILLEGAL) { spin_unlock(&e->spin); return K_EDEADLK; }
            e->count++;
            spin_unlock(&e->spin);
            return 0;
        }
        spin_unlock(&e->spin);
        sched_yield();
    }
}

static int destrava(key_el_t *e) {
    void *me = pthread_self();
    spin_lock(&e->spin);
    if (e->owner != me || e->count <= 0) { spin_unlock(&e->spin); return K_EPERM; }
    if (--e->count == 0) e->owner = 0;
    spin_unlock(&e->spin);
    return 0;
}

int _keymgr_get_and_lock_processwide_ptr_2(u32 key, void **result) {
    key_el_t *e = elem(key, 1);
    if (!e) { if (result) *result = 0; return K_ENOMEM; }
    int r = trava(e);
    if (result) *result = r ? 0 : e->ptr;
    return r;
}

void *_keymgr_get_and_lock_processwide_ptr(u32 key) {
    void *p = 0;
    return _keymgr_get_and_lock_processwide_ptr_2(key, &p) ? 0 : p;
}

/* O libkeymgr aceita set_and_unlock numa chave nunca travada (cria e só grava): o libgcc faz isso no começo. */
int _keymgr_set_and_unlock_processwide_ptr(u32 key, void *ptr) {
    key_el_t *e = elem(key, 1);
    if (!e) return K_ENOMEM;
    spin_lock(&e->spin);
    void *me = pthread_self();
    if (e->owner && e->owner != me) { spin_unlock(&e->spin); return K_EPERM; }
    e->ptr = ptr;
    if (e->owner == me && --e->count == 0) e->owner = 0;
    spin_unlock(&e->spin);
    return 0;
}

int _keymgr_unlock_processwide_ptr(u32 key) {
    key_el_t *e = elem(key, 0);
    return e ? destrava(e) : K_EPERM;
}

int _keymgr_set_lockmode_processwide_ptr(u32 key, u32 mode) {
    key_el_t *e = elem(key, 1);
    if (!e) return K_ENOMEM;
    spin_lock(&e->spin);
    e->mode = mode;
    spin_unlock(&e->spin);
    return 0;
}

unsigned long _keymgr_get_lockmode_processwide_ptr(u32 key) {
    key_el_t *e = elem(key, 0);
    return e ? e->mode : 0;
}

int _keymgr_get_lock_count_processwide_ptr(u32 key) {
    key_el_t *e = elem(key, 0);
    if (!e) return 0;
    spin_lock(&e->spin);
    int n = e->owner ? e->count : 0;
    spin_unlock(&e->spin);
    return n;
}

void _init_keymgr(void) {}

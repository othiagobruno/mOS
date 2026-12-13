/*
 * mOS libSystem — a API do coletor de lixo da libobjc (<objc/objc-auto.h>) e os nomes antigos que a libobjc ainda
 * exporta.
 *
 * O GC do Objective-C saiu no macOS 10.8; desde então a libobjc da Apple mantém esses símbolos com o comportamento
 * de "GC desligado" que o próprio objc-auto.h documenta: as atribuições com barreira viram atribuição simples, as
 * comparações-e-trocas viram a troca atômica comum, objc_collectableZone devolve nil e o resto "não faz nada". É o
 * mesmo aqui: o mOS nunca teve GC, então não há o que coletar nem threads para registrar. Os poucos corpos que só
 * retornam são exatamente a semântica documentada da API, não marcadores.
 *
 * objc_retainedObject/objc_unretainedObject/objc_unretainedPointer (<objc/objc.h>) são as conversões de ponteiro
 * do tempo do GC: sem ARC no meio, são a identidade (o __bridge_transfer que objc_retainedObject representa não
 * muda a contagem; quem chama assume a referência).
 */
#include "objc.h"
#include "libc.h"

id class_createInstance(cx_class_t *c, u64 extra);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
BOOL class_respondsToSelector(cx_class_t *c, SEL s);

/* ---------------------------------------------------------------- coleta: não há coletor */
void objc_collect(unsigned long options) { (void)options; }                 /* "it does nothing" */
void objc_collect_init(int (*callback)(void)) { (void)callback; }           /* SPI antiga: liga o GC; sem GC, nada */
void *objc_collectableZone(void) { return 0; }                              /* "it always returns nil" */
BOOL objc_collecting_enabled(void) { return NO; }                           /* nome de 10.4 do objc_collectingEnabled */
void objc_setCollectionThreshold(size_t threshold) { (void)threshold; }
void objc_setCollectionRatio(size_t ratio) { (void)ratio; }
void objc_set_collection_threshold(size_t threshold) { (void)threshold; }
void objc_set_collection_ratio(size_t ratio) { (void)ratio; }
void objc_startCollectorThread(void) {}
void objc_start_collector_thread(void) {}
void objc_unregisterThreadWithCollector(void) {}
void objc_assertRegisteredThreadWithCollector(void) {}
void objc_clear_stack(unsigned long options) { (void)options; }
void objc_finalizeOnMainThread(cx_class_t *cls) { (void)cls; }
BOOL objc_is_finalized(void *ptr) { (void)ptr; return NO; }                 /* "it always returns NO" */
/* objeto alocado pelo coletor? sem GC, nenhum */
BOOL objc_isAuto(id object) { (void)object; return NO; }
/* o app exige GC (bit no __objc_imageinfo)? O mOS não carrega apps só-GC: o carregador e o objc.c tratam toda
 * imagem como retain/release, então a resposta é sempre não */
BOOL objc_appRequiresGC(int fd) { (void)fd; return NO; }
/* despejo do heap do coletor num arquivo: sem coletor não há heap a despejar; NO = nada foi escrito */
BOOL objc_dumpHeap(char *filename, unsigned long length) {
    if (filename && length) filename[0] = 0;
    return NO;
}

/* ---------------------------------------------------------------- barreiras de escrita: atribuição simples */
id objc_assign_strongCast(id val, id *dest) { return (*dest = val); }
id objc_assign_global(id val, id *dest) { return (*dest = val); }
id objc_assign_threadlocal(id val, id *dest) { return (*dest = val); }
id objc_assign_ivar(id val, id dest, i64 offset) { return (*(id *)((u8 *)dest + offset) = val); }
id objc_read_weak(id *location) { return *location; }
id objc_assign_weak(id value, id *location) { return (*location = value); }
void *objc_memmove_collectable(void *dst, const void *src, size_t size) { return memmove(dst, src, size); }

/* ---------------------------------------------------------------- comparação-e-troca (OSAtomicCompareAndSwapPtr) */
BOOL objc_atomicCompareAndSwapPtr(id predicate, id replacement, volatile id *loc) {
    return __sync_bool_compare_and_swap(loc, predicate, replacement) ? YES : NO;
}
BOOL objc_atomicCompareAndSwapPtrBarrier(id predicate, id replacement, volatile id *loc) {
    /* o __sync_* já é barreira completa nas duas arquiteturas */
    return __sync_bool_compare_and_swap(loc, predicate, replacement) ? YES : NO;
}
BOOL objc_atomicCompareAndSwapGlobal(id p, id r, volatile id *loc) { return objc_atomicCompareAndSwapPtr(p, r, loc); }
BOOL objc_atomicCompareAndSwapGlobalBarrier(id p, id r, volatile id *loc) { return objc_atomicCompareAndSwapPtrBarrier(p, r, loc); }
BOOL objc_atomicCompareAndSwapInstanceVariable(id p, id r, volatile id *loc) { return objc_atomicCompareAndSwapPtr(p, r, loc); }
BOOL objc_atomicCompareAndSwapInstanceVariableBarrier(id p, id r, volatile id *loc) { return objc_atomicCompareAndSwapPtrBarrier(p, r, loc); }

/* ---------------------------------------------------------------- alocação com zona / nomes antigos */
id objc_allocate_object(cx_class_t *cls, int extra) { return cls ? class_createInstance(cls, extra > 0 ? (u64)extra : 0) : 0; }
/* as zonas foram ignoradas desde o 10.5 (malloc único); idxIvars = bytes extras indexados */
id class_createInstanceFromZone(cx_class_t *cls, size_t extra, void *zone) { (void)zone; return cls ? class_createInstance(cls, extra) : 0; }
IMP class_lookupMethod(cx_class_t *cls, SEL sel) { return cls && sel ? class_getMethodImplementation(cls, sel) : 0; }
BOOL class_respondsToMethod(cx_class_t *cls, SEL sel) { return cls && sel ? class_respondsToSelector(cls, sel) : NO; }

/* ---------------------------------------------------------------- conversões de ponteiro (<objc/objc.h>) */
id objc_retainedObject(void *obj) { return (id)obj; }
id objc_unretainedObject(void *obj) { return (id)obj; }
void *objc_unretainedPointer(id obj) { return (void *)obj; }

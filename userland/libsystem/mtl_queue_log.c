/*
 * mOS libSystem — Metal: MTLCommandQueueDescriptor, MTLLogStateDescriptor e o MTLLogState do device.
 *
 * Os dois descritores são descritores genéricos do metal.c (mtl_def_desc: propriedades guardadas, copy, init com os
 * padrões). MTLCommandQueueDescriptor: maxCommandBufferCount (padrão 64, o mesmo do -newCommandQueue) e logState.
 * -newCommandQueueWithDescriptor: já existe no device (metal.c) e cria a fila; a fila do mOS não limita o número de
 * command buffers pendentes, então o valor só é guardado.
 *
 * MTLLogStateDescriptor: level (MTLLogLevel, padrão MTLLogLevelUndefined) e bufferSize. -newLogStateWithDescriptor:error:
 * recusa bufferSize negativo ou abaixo de 1 KiB (o mínimo da API) com MTLLogStateErrorInvalidSize no
 * MTLLogStateErrorDomain; bufferSize 0 (não definido) fica com 1 MiB. O MTLLogState aceita até 16 blocos de
 * -addLogHandler:. O interpretador de shaders do mOS não implementa os_log dentro do shader, então nenhuma mensagem
 * chega aos blocos: o objeto existe para a fila e o command buffer que pedem logState.
 */
#include "metalint.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void _Block_release(const void *b);
void *class_replaceMethod(cx_class_t *c, SEL s, void *imp, const char *types);

cx_class_t MTLCommandQueueDescriptor_c __asm__("OBJC_CLASS_$_MTLCommandQueueDescriptor");
cx_class_t MTLCommandQueueDescriptor_m __asm__("OBJC_METACLASS_$_MTLCommandQueueDescriptor");
cx_class_t MTLLogStateDescriptor_c __asm__("OBJC_CLASS_$_MTLLogStateDescriptor");
cx_class_t MTLLogStateDescriptor_m __asm__("OBJC_METACLASS_$_MTLLogStateDescriptor");
/* a classe concreta do MTLLogState (protocolo): nome interno, como o MTLSoftError do metal.c */
static cx_class_t MTLSoftLogState_c, MTLSoftLogState_m;

extern const void *MTLLogStateErrorDomain;   /* metal.c */

#define P_END {0, 0, 0, 0, 0}
static const pspec_t ps_cqdesc[] = {{"maxCommandBufferCount", 'u', 64}, {"logState", 'o'}, P_END};
static const pspec_t ps_lsdesc[] = {{"level", 'u'}, {"bufferSize", 'u'}, P_END};

#define MTL_LOG_MAX_HANDLERS 16
typedef struct {
    cx_class_t *isa;
    i64 level, size;
    int n;
    void *handlers[MTL_LOG_MAX_HANDLERS];
} mlogstate_t;

static void ls_add_handler(id self, SEL c, void *blk) {
    (void)c;
    mlogstate_t *s = (mlogstate_t *)self;
    if (!blk || s->n >= MTL_LOG_MAX_HANDLERS) return;
    s->handlers[s->n++] = _Block_copy(blk);
}
static void ls_dealloc(id self, SEL c) {
    mlogstate_t *s = (mlogstate_t *)self;
    for (int i = 0; i < s->n; i++) if (s->handlers[i]) _Block_release(s->handlers[i]);
    s->n = 0;
    void (*sup)(id, SEL) = (void (*)(id, SEL))cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));
    if (sup) sup(self, c);
}

static id ls_error(i64 code, const char *msg) {
    id info = cx_alloc_instance(cx_class_named("NSMutableDictionary"));
    id desc = cx_str(msg);
    id key = cx_str("NSLocalizedDescription");
    if (info && desc && key) MSG(void, info, "setObject:forKey:", desc, key);
    id err = MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", (id)MTLLogStateErrorDomain, code, info);
    if (desc) objc_release(desc);
    if (key) objc_release(key);
    if (info) objc_release(info);
    return err;
}

/* -[MTLDevice newLogStateWithDescriptor:error:] (+1) */
static id dv_new_log_state(id dev, SEL c, id desc, id *err) {
    (void)dev; (void)c;
    if (err) *err = 0;
    if (!desc) {
        if (err) *err = ls_error(2 /* MTLLogStateErrorInvalid */, "descritor de MTLLogState ausente");
        return 0;
    }
    i64 size = (i64)mtl_dget(desc, "bufferSize");
    i64 level = (i64)mtl_dget(desc, "level");
    if (size < 0 || (size > 0 && size < 1024)) {
        if (err) *err = ls_error(1 /* MTLLogStateErrorInvalidSize */, "bufferSize abaixo do mínimo de 1 KiB");
        return 0;
    }
    if (level < 0 || level > 5) {
        if (err) *err = ls_error(2 /* MTLLogStateErrorInvalid */, "MTLLogLevel desconhecido");
        return 0;
    }
    mlogstate_t *s = (mlogstate_t *)cx_alloc_instance(&MTLSoftLogState_c);
    if (!s) return 0;
    s->level = level;
    s->size = size ? size : 1024 * 1024;
    return (id)s;
}

void mtl_queue_log_register(cx_class_t *dev) {
    cx_class_t *ob = cx_class_named("NSObject");
    mtl_def_desc(&MTLCommandQueueDescriptor_c, &MTLCommandQueueDescriptor_m, "MTLCommandQueueDescriptor", ps_cqdesc, ob, 0);
    mtl_def_desc(&MTLLogStateDescriptor_c, &MTLLogStateDescriptor_m, "MTLLogStateDescriptor", ps_lsdesc, ob, 0);
    cx_define_class(&MTLSoftLogState_c, &MTLSoftLogState_m, "MTLSoftLogState", ob, (u32)(sizeof(mlogstate_t) - 8));
    cx_add_method(&MTLSoftLogState_c, "addLogHandler:", (void *)ls_add_handler);
    cx_add_method(&MTLSoftLogState_c, "dealloc", (void *)ls_dealloc);
    if (dev) class_replaceMethod(dev, sel_registerName("newLogStateWithDescriptor:error:"), (void *)dv_new_log_state, "@@:@^@");
}

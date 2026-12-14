/* só para o teste de host: as dependências de fora do runtime ObjC. As classes vão com rótulo de asm: o nome
 * OBJC_CLASS_$_... é o mesmo no ELF e no Mach-O (que poria um _ na frente do nome C). */
void *cx_appkit_init(void){return 0;}
void *cx_chrome_init(void){return 0;}
void *cx_corpus_classes_init(void){return 0;}
void *cx_corpus2_init(void){return 0;}
void *cx_darwin_init(void){return 0;}
void *cx_darwin_literals(void){return 0;}
void *cx_cfcoll_init(void){return 0;}
void *cx_compat_objc_extra_init(void){return 0;}
void *cx_dispatch_release(void){return 0;}
void *cx_dispatch_retain(void){return 0;}
void *cx_fdn_astr_init(void){return 0;}
void *cx_fdn_bundle_init(void){return 0;}
void *cx_fdn_cfextra_init(void){return 0;}
void *cx_fdn_cfsocket_init(void){return 0;}
void *cx_fdn_charset_init(void){return 0;}
void *cx_fdn_classes2_init(void){return 0;}
void *cx_fdn_coll_init(void){return 0;}
void *cx_fdn_decimal_init(void){return 0;}
void *cx_fdn_filemanager_init(void){return 0;}
void *cx_fdn_formatters_init(void){return 0;}
void *cx_fdn_i18n_init(void){return 0;}
void *cx_fdn_indexset_init(void){return 0;}
void *cx_fdn_misc_init(void){return 0;}
void *cx_fdn_operation_init(void){return 0;}
void *cx_fdn_orderedset_init(void){return 0;}
void *cx_fdn_scanner_init(void){return 0;}
void *cx_fdn_string_enc_init(void){return 0;}
void *cx_fdn_string_init(void){return 0;}
void *cx_fdn_undo_init(void){return 0;}
void *cx_fdn_units_init(void){return 0;}
void *cx_foundation_init(void){return 0;}
void *cx_swiftobjc_init(void){return 0;}
void *_dyld_register_func_for_add_image(void){return 0;}
void *objc_msgSend(void){return 0;}
void *_objc_msgForward(void){return 0;}
long cx_dispatch_retain_count(void*p){return 1;} int cx_fdprintf(int fd,const char*f,...){return 0;} unsigned _dyld_image_count(void){return 0;} void *_dyld_get_image_header(unsigned i){return 0;} char cx_imp_blocks[64], cx_imp_tramps[64], cx_imp_tramps_end[1]; void *cx_tsd(void){static void*t[256];return t;}
char shim_OBJC_CLASS___OS_dispatch_data[64] __asm__("OBJC_CLASS_$_OS_dispatch_data");
char shim_OBJC_CLASS___OS_dispatch_group[64] __asm__("OBJC_CLASS_$_OS_dispatch_group");
char shim_OBJC_CLASS___OS_dispatch_io[64] __asm__("OBJC_CLASS_$_OS_dispatch_io");
char shim_OBJC_CLASS___OS_dispatch_object[64] __asm__("OBJC_CLASS_$_OS_dispatch_object");
char shim_OBJC_CLASS___OS_dispatch_queue[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue");
char shim_OBJC_CLASS___OS_os_workgroup[64] __asm__("OBJC_CLASS_$_OS_os_workgroup");
char shim_OBJC_CLASS___OS_os_workgroup_interval[64] __asm__("OBJC_CLASS_$_OS_os_workgroup_interval");
char shim_OBJC_CLASS___OS_os_workgroup_parallel[64] __asm__("OBJC_CLASS_$_OS_os_workgroup_parallel");
char shim_OBJC_CLASS___OS_os_eventlink[64] __asm__("OBJC_CLASS_$_OS_os_eventlink");
char shim_OBJC_CLASS___OS_dispatch_queue_attr[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue_attr");
char shim_OBJC_CLASS___OS_dispatch_queue_concurrent[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue_concurrent");
char shim_OBJC_CLASS___OS_dispatch_queue_global[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue_global");
char shim_OBJC_CLASS___OS_dispatch_queue_main[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue_main");
char shim_OBJC_CLASS___OS_dispatch_queue_serial[64] __asm__("OBJC_CLASS_$_OS_dispatch_queue_serial");
char shim_OBJC_CLASS___OS_dispatch_semaphore[64] __asm__("OBJC_CLASS_$_OS_dispatch_semaphore");
char shim_OBJC_CLASS___OS_dispatch_source[64] __asm__("OBJC_CLASS_$_OS_dispatch_source");
char shim_OBJC_CLASS___OS_dispatch_workloop[64] __asm__("OBJC_CLASS_$_OS_dispatch_workloop");

/* futex do libSystem (extra.c), que a trava dos weaks do objc.c usa: no host o teste espera cedendo a vez, e o wake não
 * tem quem acordar (quem espera relê a palavra) */
#include <sched.h>
int cx_futex_wait(volatile int *w, int expected, long ms) { (void)ms; if (*w == expected) sched_yield(); return 0; }
int cx_futex_wake(volatile int *w, int n) { (void)w; (void)n; return 0; }
/* objc.c: pilha do chamador no stderr ao avisar seletor faltando (libc.c no libSystem); no host basta nada */
void cx_pilha_stderr(const char *rotulo) { (void)rotulo; }

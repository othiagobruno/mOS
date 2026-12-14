/* Ligação de host do CoreData.framework do mOS: as funções moscd_* que o libSystem exporta (coredata_fw.c), aqui
 * sobre a mesma loja (coredata_store.inc) compilada com a libc do host. Usado por tools/coredata_dylib_hosttest.sh. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#define CD_HOST 1
#include "../userland/libsystem/coredata_store.inc"

cd_store *moscd_open_file(const char *path) { return cd_open_file(path); }
cd_store *moscd_open_memory(void) { return cd_open_memory(); }
void moscd_close(cd_store *s) { cd_close(s); }
int moscd_save(cd_store *s) { return cd_save(s); }
int moscd_begin(cd_store *s) { return cd_begin(s); }
int moscd_commit(cd_store *s, int ok) { return cd_commit(s, ok); }
unsigned long moscd_insert(cd_store *s, const char *entity) { return cd_insert(s, entity); }
void moscd_delete(cd_store *s, unsigned long id) { cd_delete(s, id); }
int moscd_set_str(cd_store *s, unsigned long id, const char *key, const char *val) { return cd_set_str(s, id, key, val); }
int moscd_set_i64(cd_store *s, unsigned long id, const char *key, long long v) { return cd_set_i64(s, id, key, v); }
int moscd_set_f64(cd_store *s, unsigned long id, const char *key, double v) { return cd_set_f64(s, id, key, v); }
int moscd_get_kind(cd_store *s, unsigned long id, const char *key) { return cd_get_kind(s, id, key); }
const char *moscd_get_str(cd_store *s, unsigned long id, const char *key) { return cd_get_str(s, id, key); }
long long moscd_get_i64(cd_store *s, unsigned long id, const char *key) { return cd_get_i64(s, id, key); }
double moscd_get_f64(cd_store *s, unsigned long id, const char *key) { return cd_get_f64(s, id, key); }
const char *moscd_entity_of(cd_store *s, unsigned long id) { return cd_entity_of(s, id); }
unsigned long *moscd_fetch(cd_store *s, const char *entity, const char *pk, const char *pv,
                           unsigned limit, unsigned offset, unsigned *n) {
    return cd_fetch(s, entity, pk, pv, limit, offset, n);
}

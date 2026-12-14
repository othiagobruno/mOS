/*
 * mOS libSystem — libMobileGestalt.dylib: as consultas de capacidade do aparelho que apps do macOS ligam por nome.
 * O mOS não tem o banco de respostas do MobileGestalt. Toda chave é desconhecida, como o macOS responde a uma chave
 * que não existe: MGCopyAnswer devolve NULL e MGGetBoolAnswer devolve false. MobileGestalt_get_current_device devolve
 * NULL (não há objeto de aparelho), e as consultas por aparelho dão false para ele.
 */
#include <stdbool.h>

typedef const void *CFTypeRef_mg;

CFTypeRef_mg MGCopyAnswer(const void *question, const void *options) { (void)question; (void)options; return 0; }
bool MGGetBoolAnswer(const void *question) { (void)question; return false; }
const void *MobileGestalt_get_current_device(void) { return 0; }
bool MobileGestalt_get_wapiCapability(const void *device) { (void)device; return false; }

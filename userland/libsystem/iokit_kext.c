/*
 * mOS libSystem — KextManager (IOKit/kext/KextManager.h).
 *
 * O mOS não carrega extensões de kernel: o kernel é um binário só e os drivers entram na compilação. Não há kext
 * instalado para achar nem como carregar um. As respostas seguem o que o macOS devolve nesses casos:
 *   - achar o bundle de um identificador: NULL (kext não encontrado);
 *   - carregar: kOSKextReturnNotPrivileged para quem não é root (o kextd exige root) e kOSKextReturnUnsupported
 *     para o root;
 *   - descarregar: kOSKextReturnNotFound, porque nenhum kext está carregado.
 * KextManagerCopyLoadedKextInfo (corpus2.c) devolve o dicionário vazio dos carregados.
 */
#include "iokit_priv.h"

int geteuid(void);

typedef int OSReturn;
/* libkern_kext_err(code) = sys_libkern (err_system 0x37) | sub_libkern_kext (err_sub 2) | code */
#define OSKEXT_ERR(code) ((OSReturn)((0x37u << 26) | (2u << 14) | (u32)(code)))
#define kOSKextReturnNotPrivileged   OSKEXT_ERR(0x4)
#define kOSKextReturnInvalidArgument OSKEXT_ERR(0x5)
#define kOSKextReturnNotFound        OSKEXT_ERR(0x6)
#define kOSKextReturnUnsupported     OSKEXT_ERR(0x9)

id KextManagerCreateURLForBundleIdentifier(void *alloc, id kext_id) {
    (void)alloc; (void)kext_id;
    return 0;
}
static OSReturn load_result(void) { return geteuid() ? kOSKextReturnNotPrivileged : kOSKextReturnUnsupported; }
OSReturn KextManagerLoadKextWithIdentifier(id kext_id, id dependency_urls) {
    (void)dependency_urls;
    if (!kext_id || !cx_is_str(kext_id)) return kOSKextReturnInvalidArgument;
    return load_result();
}
OSReturn KextManagerLoadKextWithURL(id kext_url, id dependency_urls) {
    (void)dependency_urls;
    if (!kext_url) return kOSKextReturnInvalidArgument;
    return load_result();
}
OSReturn KextManagerUnloadKextWithIdentifier(id kext_id) {
    if (!kext_id || !cx_is_str(kext_id)) return kOSKextReturnInvalidArgument;
    return kOSKextReturnNotFound;
}

/*
 * mOS libSystem — MobileDevice.framework (privado): o cliente do usbmuxd que os apps usam para falar com iPhone e
 * iPad pelo cabo (bateria, backup, instalação).
 *
 * O mOS não tem usbmuxd nem o par de chaves de pareamento, então nunca há aparelho conectado. A assinatura das
 * notificações funciona (devolve kAMDSuccess e um objeto que o app cancela depois) e o callback nunca é chamado,
 * que é o que o macOS faz sem aparelho. Um AMDeviceRef só nasceria nesse callback; as funções de aparelho recebem,
 * então, um ponteiro que não é deles e respondem kAMDInvalidArgumentError (ou NULL nas Copy), sem ler o ponteiro.
 * É stub honesto: registrado em docs/igor-frente.md.
 */
#include "foundation.h"

void *calloc(size_t n, size_t s);
void free(void *p);

#define kAMDSuccess 0
#define kAMDInvalidArgumentError 0xE8000007u

typedef struct { void *cb; void *ctx; u32 magic; } amd_note_t;
#define AMD_NOTE_MAGIC 0x414D444Eu   /* 'AMDN' */

u32 AMDeviceNotificationSubscribeWithOptions(void *cb, u32 minif, u32 unused, void *ctx, void **note, id options) {
    (void)minif; (void)unused; (void)options;
    if (!cb || !note) return kAMDInvalidArgumentError;
    amd_note_t *n = calloc(1, sizeof *n);
    if (!n) return kAMDInvalidArgumentError;
    n->cb = cb; n->ctx = ctx; n->magic = AMD_NOTE_MAGIC;
    *note = n;
    return kAMDSuccess;
}
u32 AMDeviceNotificationSubscribe(void *cb, u32 minif, u32 unused, void *ctx, void **note) {
    return AMDeviceNotificationSubscribeWithOptions(cb, minif, unused, ctx, note, 0);
}
u32 AMDeviceNotificationUnsubscribe(void *note) {
    amd_note_t *n = note;
    if (!n || n->magic != AMD_NOTE_MAGIC) return kAMDInvalidArgumentError;
    n->magic = 0;
    free(n);
    return kAMDSuccess;
}
/* lista de aparelhos conhecidos: vazia (CFArray com zero itens) */
id CFArrayCreate(void *alloc, const id *vals, long n, const void *cb);
extern const char kCFTypeArrayCallBacks[];
id AMDCreateDeviceList(void) { return CFArrayCreate(0, 0, 0, kCFTypeArrayCallBacks); }

u32 AMDeviceConnect(void *dev) { (void)dev; return kAMDInvalidArgumentError; }
u32 AMDeviceDisconnect(void *dev) { (void)dev; return kAMDInvalidArgumentError; }
u32 AMDeviceIsPaired(void *dev) { (void)dev; return 0; }
u32 AMDeviceValidatePairing(void *dev) { (void)dev; return kAMDInvalidArgumentError; }
u32 AMDeviceStartSession(void *dev) { (void)dev; return kAMDInvalidArgumentError; }
u32 AMDeviceStopSession(void *dev) { (void)dev; return kAMDInvalidArgumentError; }
u32 AMDeviceSecureStartService(void *dev, id name, id opts, void **conn) {
    (void)dev; (void)name; (void)opts;
    if (conn) *conn = 0;
    return kAMDInvalidArgumentError;
}
u32 AMDeviceWakeupUsingToken(id token, void *dev) { (void)token; (void)dev; return kAMDInvalidArgumentError; }
id AMDeviceCopyValue(void *dev, id domain, id key) { (void)dev; (void)domain; (void)key; return 0; }
id AMDeviceCopyDeviceIdentifier(void *dev) { (void)dev; return 0; }
/* 0: tipo de interface desconhecido (1 é USB, 2 é rede) */
int AMDeviceGetInterfaceType(void *dev) { (void)dev; return 0; }
u32 AMDeviceRetain(void *dev) { (void)dev; return 0; }
void AMDeviceRelease(void *dev) { (void)dev; }
u32 AMDServiceConnectionSendMessage(void *conn, id msg, u32 fmt) { (void)conn; (void)msg; (void)fmt; return kAMDInvalidArgumentError; }
u32 AMDServiceConnectionReceiveMessage(void *conn, id *msg, u32 *fmt) {
    (void)conn;
    if (msg) *msg = 0;
    if (fmt) *fmt = 0;
    return kAMDInvalidArgumentError;
}
void AMDServiceConnectionInvalidate(void *conn) { (void)conn; }

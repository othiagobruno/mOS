/*
 * mOS libSystem — PCSC.framework (pcsc-lite do macOS: winscard.h e pcsclite.h).
 *
 * O mOS não tem leitor de cartão inteligente nem o gerenciador de recursos (pcscd / ctkpcscd). A resposta é a de
 * um Mac em que o serviço não está rodando: SCardEstablishContext devolve SCARD_E_NO_SERVICE e não entrega
 * contexto; como nenhum contexto nem cartão existe, o resto devolve SCARD_E_INVALID_HANDLE e zera as saídas.
 * As três PCI (T=0, T=1, raw) e o pcsc_stringify_error são de verdade: valem sem serviço, como na Apple.
 */
#include "sys.h"

typedef i32 SCARDCONTEXT;
typedef i32 SCARDHANDLE;
typedef struct { u32 dwProtocol; u32 cbPciLength; } SCARD_IO_REQUEST;

#define SCARD_S_SUCCESS          ((i32)0x00000000)
#define SCARD_E_INVALID_HANDLE   ((i32)0x80100003)
#define SCARD_E_NO_SERVICE       ((i32)0x8010001D)
#define SCARD_PROTOCOL_T0  0x0001
#define SCARD_PROTOCOL_T1  0x0002
#define SCARD_PROTOCOL_RAW 0x0004

/* { protocolo, sizeof(SCARD_IO_REQUEST) }, como no pcsc-lite */
SCARD_IO_REQUEST g_rgSCardT0Pci = {SCARD_PROTOCOL_T0, sizeof(SCARD_IO_REQUEST)};
SCARD_IO_REQUEST g_rgSCardT1Pci = {SCARD_PROTOCOL_T1, sizeof(SCARD_IO_REQUEST)};
SCARD_IO_REQUEST g_rgSCardRawPci = {SCARD_PROTOCOL_RAW, sizeof(SCARD_IO_REQUEST)};

#define Z32(p) do { if (p) *(p) = 0; } while (0)

/* ---- contexto: o serviço não roda */
i32 SCardEstablishContext(u32 scope, const void *r1, const void *r2, SCARDCONTEXT *ctx) {
    (void)scope; (void)r1; (void)r2; Z32(ctx); return SCARD_E_NO_SERVICE;
}
i32 SCardReleaseContext(SCARDCONTEXT ctx) { (void)ctx; return SCARD_E_INVALID_HANDLE; }
i32 SCardIsValidContext(SCARDCONTEXT ctx) { (void)ctx; return SCARD_E_INVALID_HANDLE; }
i32 SCardSetTimeout(SCARDCONTEXT ctx, u32 timeout) { (void)ctx; (void)timeout; return SCARD_E_INVALID_HANDLE; }
i32 SCardCancel(SCARDCONTEXT ctx) { (void)ctx; return SCARD_E_INVALID_HANDLE; }
i32 SCardListReaders(SCARDCONTEXT ctx, const char *groups, char *readers, u32 *len) {
    (void)ctx; (void)groups; (void)readers; Z32(len); return SCARD_E_NO_SERVICE;
}
i32 SCardListReaderGroups(SCARDCONTEXT ctx, char *groups, u32 *len) { (void)ctx; (void)groups; Z32(len); return SCARD_E_NO_SERVICE; }
i32 SCardGetStatusChange(SCARDCONTEXT ctx, u32 timeout, void *readers, u32 n) {
    (void)ctx; (void)timeout; (void)readers; (void)n; return SCARD_E_NO_SERVICE;
}
void SCardUnload(void) {}

/* ---- cartão: nenhum handle existe */
i32 SCardConnect(SCARDCONTEXT ctx, const char *reader, u32 share, u32 proto, SCARDHANDLE *card, u32 *active) {
    (void)ctx; (void)reader; (void)share; (void)proto; Z32(card); Z32(active); return SCARD_E_NO_SERVICE;
}
i32 SCardReconnect(SCARDHANDLE card, u32 share, u32 proto, u32 init, u32 *active) {
    (void)card; (void)share; (void)proto; (void)init; Z32(active); return SCARD_E_INVALID_HANDLE;
}
i32 SCardDisconnect(SCARDHANDLE card, u32 disp) { (void)card; (void)disp; return SCARD_E_INVALID_HANDLE; }
i32 SCardBeginTransaction(SCARDHANDLE card) { (void)card; return SCARD_E_INVALID_HANDLE; }
i32 SCardEndTransaction(SCARDHANDLE card, u32 disp) { (void)card; (void)disp; return SCARD_E_INVALID_HANDLE; }
i32 SCardCancelTransaction(SCARDHANDLE card) { (void)card; return SCARD_E_INVALID_HANDLE; }
i32 SCardStatus(SCARDHANDLE card, char *names, u32 *nlen, u32 *state, u32 *proto, u8 *atr, u32 *atrlen) {
    (void)card; (void)names; (void)atr; Z32(nlen); Z32(state); Z32(proto); Z32(atrlen); return SCARD_E_INVALID_HANDLE;
}
i32 SCardTransmit(SCARDHANDLE card, const SCARD_IO_REQUEST *spci, const u8 *in, u32 inlen, SCARD_IO_REQUEST *rpci, u8 *out, u32 *outlen) {
    (void)card; (void)spci; (void)in; (void)inlen; (void)rpci; (void)out; Z32(outlen); return SCARD_E_INVALID_HANDLE;
}
i32 SCardControl(SCARDHANDLE card, const void *in, u32 inlen, void *out, u32 *outlen) {
    (void)card; (void)in; (void)inlen; (void)out; Z32(outlen); return SCARD_E_INVALID_HANDLE;
}
i32 SCardControl132(SCARDHANDLE card, u32 code, const void *in, u32 inlen, void *out, u32 outlen, u32 *ret) {
    (void)card; (void)code; (void)in; (void)inlen; (void)out; (void)outlen; Z32(ret); return SCARD_E_INVALID_HANDLE;
}
i32 SCardGetAttrib(SCARDHANDLE card, u32 id, u8 *attr, u32 *len) { (void)card; (void)id; (void)attr; Z32(len); return SCARD_E_INVALID_HANDLE; }
i32 SCardSetAttrib(SCARDHANDLE card, u32 id, const u8 *attr, u32 len) { (void)card; (void)id; (void)attr; (void)len; return SCARD_E_INVALID_HANDLE; }

/* ---- texto dos códigos de pcsclite.h (o sentido de cada um, em inglês como no pcsc-lite) */
static const struct { u32 code; const char *msg; } k_pcsc_msgs[] = {
    {0x00000000, "Command successful."},
    {0x80100001, "Internal error."},
    {0x80100002, "Command cancelled."},
    {0x80100003, "Invalid handle."},
    {0x80100004, "Invalid parameter given."},
    {0x80100005, "Invalid target given."},
    {0x80100006, "Not enough memory."},
    {0x80100007, "Waited too long."},
    {0x80100008, "Insufficient buffer."},
    {0x80100009, "Unknown reader specified."},
    {0x8010000A, "Command timeout."},
    {0x8010000B, "Sharing violation."},
    {0x8010000C, "No smart card inserted."},
    {0x8010000D, "Unknown card."},
    {0x8010000E, "Cannot dispose handle."},
    {0x8010000F, "Card protocol mismatch."},
    {0x80100010, "Subsystem not ready."},
    {0x80100011, "Invalid value given."},
    {0x80100012, "System cancelled."},
    {0x80100013, "RPC transport error."},
    {0x80100014, "Unknown error."},
    {0x80100015, "Invalid ATR."},
    {0x80100016, "Transaction failed."},
    {0x80100017, "Reader is unavailable."},
    {0x80100018, "PCSC shutdown."},
    {0x80100019, "PCI struct too small."},
    {0x8010001A, "Reader is unsupported."},
    {0x8010001B, "Reader already exists."},
    {0x8010001C, "Card is unsupported."},
    {0x8010001D, "Service not available."},
    {0x8010001E, "Service was stopped."},
    {0x8010001F, "Unsupported feature."},
    {0x80100020, "No primary provider for the card."},
    {0x80100021, "Unsupported order of object creation."},
    {0x80100023, "Directory not found on the card."},
    {0x80100024, "File not found on the card."},
    {0x80100025, "Path is not a card directory."},
    {0x80100026, "Path is not a card file."},
    {0x80100027, "Access denied to the file."},
    {0x80100028, "Card out of memory."},
    {0x80100029, "Card seek error."},
    {0x8010002A, "Incorrect PIN."},
    {0x8010002B, "Unknown resource manager error."},
    {0x8010002C, "No such certificate."},
    {0x8010002D, "Certificate unavailable."},
    {0x8010002E, "Cannot find a smart card reader."},
    {0x8010002F, "Card communication data lost."},
    {0x80100030, "No such key container."},
    {0x80100031, "Server too busy."},
    {0x80100065, "Card is unsupported."},
    {0x80100066, "Card is unresponsive."},
    {0x80100067, "Card is unpowered."},
    {0x80100068, "Card was reset."},
    {0x80100069, "Card was removed."},
    {0x8010006A, "Security violation."},
    {0x8010006B, "Wrong PIN."},
    {0x8010006C, "PIN blocked."},
    {0x8010006D, "End of file."},
    {0x8010006E, "Cancelled by user."},
    {0x8010006F, "Card not authenticated."},
};

const char *pcsc_stringify_error(i32 err) {
    static char unk[40];
    for (unsigned i = 0; i < sizeof k_pcsc_msgs / sizeof k_pcsc_msgs[0]; i++)
        if (k_pcsc_msgs[i].code == (u32)err) return k_pcsc_msgs[i].msg;
    /* "Unknown error: 0x%08X" num buffer estático, como o pcsc-lite */
    static const char hex[] = "0123456789ABCDEF";
    const char *p = "Unknown error: 0x";
    int n = 0;
    while (*p) unk[n++] = *p++;
    for (int s = 28; s >= 0; s -= 4) unk[n++] = hex[((u32)err >> s) & 0xF];
    unk[n] = 0;
    return unk;
}

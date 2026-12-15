/*
 * mOS libSystem — IOUSBHost.framework: a leitura de descritores USB do AppleUSBDescriptorParsing.h.
 *
 * Funções puras sobre os bytes dos descritores (layout de AppleUSBDefinitions.h, campos de 16/32 bits em
 * little-endian), com o comportamento descrito no header:
 *   - IOUSBGetNext*Descriptor*: anda bLength a partir do atual (NULL = o primeiro depois do de configuração ou do
 *     BOS) e só devolve um descritor que cabe inteiro dentro de wTotalLength; o "associado" para quando aparece outro
 *     descritor do mesmo bDescriptorType do pai (e um IAD também encerra uma interface);
 *   - IOUSBGetEndpoint*: direção (controle = kIOUSBEndpointDirectionUnknown), número, tipo, sincronização e uso;
 *     tamanho de pacote sem mult; mult e rajada com os companheiros SuperSpeed/SuperSpeedPlus; intervalo como n em
 *     2^(n-1) microframes; streams de bulk SuperSpeed; corrente máxima (2 mA por unidade até USB 2, 8 mA no USB 3).
 * O mOS não deixa processo nenhum tomar um dispositivo USB (as classes estão em classes_corpus.c), mas quem lê
 * descritores guardados ou recebidos de outro lugar usa estas funções do mesmo jeito.
 */
#include "sys.h"

typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType; } usb_hdr_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType; u16 wTotalLength; u8 bNumInterfaces, bConfigurationValue, iConfiguration, bmAttributes, MaxPower; } usb_cfg_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType, bEndpointAddress, bmAttributes; u16 wMaxPacketSize; u8 bInterval; } usb_ep_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType, bMaxBurst, bmAttributes; u16 wBytesPerInterval; } usb_sscomp_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType; u16 wReserved; u32 dwBytesPerInterval; } usb_sspcomp_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType; u16 wTotalLength; u8 bNumDeviceCaps; } usb_bos_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType, bDevCapabilityType; } usb_cap_t;
typedef struct __attribute__((packed)) { u8 bLength, bDescriptorType, bDevCapabilityType, bReserved; u8 uuid[16]; } usb_plat_t;

enum { T_INTERFACE = 4, T_ENDPOINT = 5, T_IAD = 11 };
enum { C_USB20EXT = 2, C_SUPERSPEED = 3, C_CONTAINERID = 4, C_PLATFORM = 5, C_SUPERSPEEDPLUS = 10, C_BILLBOARD = 13 };
enum { V_NONE = 0, V_FULL = 1, V_LOW = 2, V_HIGH = 3, V_SUPER = 4, V_SUPERPLUS = 5, V_SUPERPLUSBY2 = 6 };
enum { EP_CONTROL = 0, EP_ISOC = 1, EP_BULK = 2, EP_INTERRUPT = 3 };

static u16 le16(u16 v) { return v; }                 /* x86_64 e arm64: little-endian como o barramento */
static u32 le32(u32 v) { return v; }

/* o descritor seguinte a cur dentro de [base, base + total), ou NULL se ele não cabe inteiro */
static const usb_hdr_t *seguinte(const void *base, u32 total, const usb_hdr_t *cur) {
    const u8 *ini = base, *fim = ini + total;
    const u8 *p = (const u8 *)cur;
    if (!base || !cur || cur->bLength < 2) return 0;
    if (p < ini || p >= fim) return 0;
    const u8 *n = p + cur->bLength;
    if (n + sizeof(usb_hdr_t) > fim) return 0;
    const usb_hdr_t *h = (const usb_hdr_t *)n;
    if (h->bLength < 2 || n + h->bLength > fim) return 0;
    return h;
}

const usb_hdr_t *IOUSBGetNextDescriptor(const usb_cfg_t *cfg, const usb_hdr_t *cur) {
    if (!cfg) return 0;
    return seguinte(cfg, le16(cfg->wTotalLength), cur ? cur : (const usb_hdr_t *)cfg);
}
const usb_hdr_t *IOUSBGetNextDescriptorWithType(const usb_cfg_t *cfg, const usb_hdr_t *cur, u8 type) {
    for (const usb_hdr_t *d = IOUSBGetNextDescriptor(cfg, cur); d; d = IOUSBGetNextDescriptor(cfg, d))
        if (d->bDescriptorType == type) return d;
    return 0;
}
const usb_hdr_t *IOUSBGetNextAssociatedDescriptor(const usb_cfg_t *cfg, const usb_hdr_t *pai, const usb_hdr_t *cur) {
    if (!cfg || !pai) return 0;
    const usb_hdr_t *d = IOUSBGetNextDescriptor(cfg, cur ? cur : pai);
    if (!d || d->bDescriptorType == pai->bDescriptorType) return 0;
    if (pai->bDescriptorType == T_INTERFACE && d->bDescriptorType == T_IAD) return 0;
    return d;
}
const usb_hdr_t *IOUSBGetNextAssociatedDescriptorWithType(const usb_cfg_t *cfg, const usb_hdr_t *pai, const usb_hdr_t *cur, u8 type) {
    for (const usb_hdr_t *d = IOUSBGetNextAssociatedDescriptor(cfg, pai, cur); d; d = IOUSBGetNextAssociatedDescriptor(cfg, pai, d))
        if (d->bDescriptorType == type) return d;
    return 0;
}
const void *IOUSBGetNextInterfaceAssociationDescriptor(const usb_cfg_t *cfg, const usb_hdr_t *cur) { return IOUSBGetNextDescriptorWithType(cfg, cur, T_IAD); }
const void *IOUSBGetNextInterfaceDescriptor(const usb_cfg_t *cfg, const usb_hdr_t *cur) { return IOUSBGetNextDescriptorWithType(cfg, cur, T_INTERFACE); }
const usb_ep_t *IOUSBGetNextEndpointDescriptor(const usb_cfg_t *cfg, const void *iface, const usb_hdr_t *cur) {
    return (const usb_ep_t *)IOUSBGetNextAssociatedDescriptorWithType(cfg, (const usb_hdr_t *)iface, cur, T_ENDPOINT);
}

/* ---------------------------------------------------------------- BOS */
const usb_cap_t *IOUSBGetNextCapabilityDescriptor(const usb_bos_t *bos, const usb_cap_t *cur) {
    if (!bos) return 0;
    return (const usb_cap_t *)seguinte(bos, le16(bos->wTotalLength), cur ? (const usb_hdr_t *)cur : (const usb_hdr_t *)bos);
}
const usb_cap_t *IOUSBGetNextCapabilityDescriptorWithType(const usb_bos_t *bos, const usb_cap_t *cur, u8 type) {
    for (const usb_cap_t *c = IOUSBGetNextCapabilityDescriptor(bos, cur); c; c = IOUSBGetNextCapabilityDescriptor(bos, c))
        if (c->bLength >= 3 && c->bDevCapabilityType == type) return c;
    return 0;
}
const void *IOUSBGetUSB20ExtensionDeviceCapabilityDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_USB20EXT); }
const void *IOUSBGetSuperSpeedDeviceCapabilityDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_SUPERSPEED); }
const void *IOUSBGetSuperSpeedPlusDeviceCapabilityDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_SUPERSPEEDPLUS); }
const void *IOUSBGetContainerIDDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_CONTAINERID); }
const void *IOUSBGetPlatformCapabilityDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_PLATFORM); }
const void *IOUSBGetBillboardDescriptor(const usb_bos_t *b) { return IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_BILLBOARD); }
const void *IOUSBGetPlatformCapabilityDescriptorWithUUID(const usb_bos_t *b, const u8 *uuid) {
    for (const usb_cap_t *c = IOUSBGetNextCapabilityDescriptorWithType(b, 0, C_PLATFORM); c;
         c = IOUSBGetNextCapabilityDescriptorWithType(b, c, C_PLATFORM)) {
        const usb_plat_t *p = (const usb_plat_t *)c;
        if (p->bLength < sizeof *p || !uuid) continue;
        int igual = 1;
        for (int i = 0; i < 16; i++) if (p->uuid[i] != uuid[i]) { igual = 0; break; }
        if (igual) return p;
    }
    return 0;
}

/* ---------------------------------------------------------------- endpoint */
u8 IOUSBGetEndpointAddress(const usb_ep_t *e) { return e ? e->bEndpointAddress : 0; }
u8 IOUSBGetEndpointNumber(const usb_ep_t *e) { return e ? (u8)(e->bEndpointAddress & 0x0f) : 0; }
u8 IOUSBGetEndpointType(const usb_ep_t *e) { return e ? (u8)(e->bmAttributes & 3) : 0; }
u8 IOUSBGetEndpointDirection(const usb_ep_t *e) {
    if (!e || (e->bmAttributes & 3) == EP_CONTROL) return 2;   /* kIOUSBEndpointDirectionUnknown */
    return (u8)(e->bEndpointAddress >> 7);
}
u8 IOUSBGetEndpointSynchronizationType(const usb_ep_t *e) {
    return e && (e->bmAttributes & 3) == EP_ISOC ? (u8)((e->bmAttributes >> 2) & 3) : 0;
}
u8 IOUSBGetEndpointUsageType(const usb_ep_t *e) {
    if (!e) return 0;
    u8 t = e->bmAttributes & 3;
    return t == EP_ISOC || t == EP_INTERRUPT ? (u8)((e->bmAttributes >> 4) & 3) : 0;
}
static int periodico(const usb_ep_t *e) { u8 t = e->bmAttributes & 3; return t == EP_ISOC || t == EP_INTERRUPT; }
u16 IOUSBGetEndpointMaxPacketSize(u32 speed, const usb_ep_t *e) {
    (void)speed;
    return e ? (u16)(le16(e->wMaxPacketSize) & 0x07ff) : 0;
}
u8 IOUSBGetEndpointMult(u32 speed, const usb_ep_t *e, const usb_sscomp_t *c, const usb_sspcomp_t *ssp) {
    (void)ssp;
    if (!e) return 0;
    if (speed == V_HIGH && periodico(e)) return (u8)(((le16(e->wMaxPacketSize) >> 11) & 3) + 1);
    if (speed >= V_SUPER && (e->bmAttributes & 3) == EP_ISOC && c && !(c->bmAttributes & 0x80)) return (u8)((c->bmAttributes & 3) + 1);
    return 1;
}
u32 IOUSBGetEndpointBurstSize(u32 speed, const usb_ep_t *e, const usb_sscomp_t *c, const usb_sspcomp_t *ssp) {
    if (!e) return 0;
    u32 mps = IOUSBGetEndpointMaxPacketSize(speed, e);
    if (speed >= V_SUPER) {
        if ((e->bmAttributes & 3) == EP_ISOC && c && (c->bmAttributes & 0x80) && ssp) return le32(ssp->dwBytesPerInterval);
        u32 burst = c ? (u32)(c->bMaxBurst & 0x1f) + 1 : 1;
        return mps * burst * IOUSBGetEndpointMult(speed, e, c, ssp);
    }
    return mps * IOUSBGetEndpointMult(speed, e, c, ssp);
}
static u32 log2_baixo(u32 v) { u32 n = 0; while (v >>= 1) n++; return n; }
u32 IOUSBGetEndpointIntervalEncodedMicroframes(u32 speed, const usb_ep_t *e) {
    if (!e || !periodico(e)) return 0;
    u32 b = e->bInterval;
    if (speed == V_FULL || speed == V_LOW) {
        if ((e->bmAttributes & 3) == EP_ISOC) {      /* 2^(bInterval-1) quadros = 2^(bInterval+2) microframes */
            if (b < 1) b = 1;
            if (b > 16) b = 16;
            return b + 3;
        }
        if (b < 1) b = 1;                            /* interrupção: bInterval quadros, arredondado para potência de 2 */
        return log2_baixo(b) + 3 + 1;
    }
    if (b < 1) b = 1;                                /* HS e SuperSpeed: 2^(bInterval-1) microframes */
    if (b > 16) b = 16;
    return b;
}
u32 IOUSBGetEndpointIntervalMicroframes(u32 speed, const usb_ep_t *e) {
    u32 n = IOUSBGetEndpointIntervalEncodedMicroframes(speed, e);
    return n ? 1u << (n - 1) : 0;
}
u32 IOUSBGetEndpointIntervalFrames(u32 speed, const usb_ep_t *e) {
    u32 us = IOUSBGetEndpointIntervalMicroframes(speed, e);
    return us ? (us >= 8 ? us / 8 : 1) : 0;
}
u32 IOUSBGetEndpointMaxStreamsEncoded(u32 speed, const usb_ep_t *e, const usb_sscomp_t *c) {
    if (!e || !c || speed < V_SUPER || (e->bmAttributes & 3) != EP_BULK) return 0;
    return c->bmAttributes & 0x1f;
}
u32 IOUSBGetEndpointMaxStreams(u32 speed, const usb_ep_t *e, const usb_sscomp_t *c) {
    u32 n = IOUSBGetEndpointMaxStreamsEncoded(speed, e, c);
    return n ? 1u << n : 0;
}
u32 IOUSBGetConfigurationMaxPowerMilliAmps(u32 speed, const usb_cfg_t *cfg) {
    if (!cfg) return 0;
    return (u32)cfg->MaxPower * (speed >= V_SUPER ? 8u : 2u);
}

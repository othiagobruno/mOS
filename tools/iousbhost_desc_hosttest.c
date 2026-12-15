/* Teste de host de userland/libsystem/iousbhost_descritores.c (tools/iousbhost_desc_hosttest.sh): descritores USB montados
 * à mão (configuração com IAD, duas interfaces, descritor de classe, endpoints e companheiro SuperSpeed; um BOS com
 * USB 2.0 Extension, SuperSpeed, Container ID e Platform), com os valores esperados tirados da especificação USB. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef const uint8_t *P;
P mos_IOUSBGetNextDescriptor(P, P);
P mos_IOUSBGetNextDescriptorWithType(P, P, uint8_t);
P mos_IOUSBGetNextAssociatedDescriptor(P, P, P);
P mos_IOUSBGetNextAssociatedDescriptorWithType(P, P, P, uint8_t);
P mos_IOUSBGetNextInterfaceAssociationDescriptor(P, P);
P mos_IOUSBGetNextInterfaceDescriptor(P, P);
P mos_IOUSBGetNextEndpointDescriptor(P, P, P);
P mos_IOUSBGetNextCapabilityDescriptor(P, P);
P mos_IOUSBGetNextCapabilityDescriptorWithType(P, P, uint8_t);
P mos_IOUSBGetUSB20ExtensionDeviceCapabilityDescriptor(P);
P mos_IOUSBGetSuperSpeedDeviceCapabilityDescriptor(P);
P mos_IOUSBGetSuperSpeedPlusDeviceCapabilityDescriptor(P);
P mos_IOUSBGetContainerIDDescriptor(P);
P mos_IOUSBGetPlatformCapabilityDescriptor(P);
P mos_IOUSBGetPlatformCapabilityDescriptorWithUUID(P, const uint8_t *);
P mos_IOUSBGetBillboardDescriptor(P);
uint8_t mos_IOUSBGetEndpointDirection(P), mos_IOUSBGetEndpointAddress(P), mos_IOUSBGetEndpointNumber(P), mos_IOUSBGetEndpointType(P);
uint8_t mos_IOUSBGetEndpointUsageType(P), mos_IOUSBGetEndpointSynchronizationType(P);
uint16_t mos_IOUSBGetEndpointMaxPacketSize(uint32_t, P);
uint32_t mos_IOUSBGetEndpointBurstSize(uint32_t, P, P, P);
uint8_t mos_IOUSBGetEndpointMult(uint32_t, P, P, P);
uint32_t mos_IOUSBGetEndpointIntervalEncodedMicroframes(uint32_t, P), mos_IOUSBGetEndpointIntervalMicroframes(uint32_t, P), mos_IOUSBGetEndpointIntervalFrames(uint32_t, P);
uint32_t mos_IOUSBGetEndpointMaxStreamsEncoded(uint32_t, P, P), mos_IOUSBGetEndpointMaxStreams(uint32_t, P, P);
uint32_t mos_IOUSBGetConfigurationMaxPowerMilliAmps(uint32_t, P);

static int ok, falhas;
#define CHECK(c, ...) do { if (c) ok++; else { falhas++; printf("FALHA linha %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static const uint8_t cfg[] = {
    9, 2, 0, 0, 2, 1, 0, 0x80, 250,                 /* configuração (wTotalLength abaixo), MaxPower 250 */
    8, 11, 0, 2, 2, 2, 1, 0,                        /* IAD: interfaces 0-1 */
    9, 4, 0, 0, 1, 2, 2, 1, 0,                      /* interface 0 */
    5, 0x24, 0, 0x10, 1,                            /* descritor de classe (CDC header) */
    7, 5, 0x81, 0x03, 0x10, 0x00, 4,                /* EP 1 IN, interrupção, 16 bytes, bInterval 4 */
    9, 4, 1, 0, 3, 10, 0, 0, 0,                     /* interface 1 */
    7, 5, 0x02, 0x02, 0x00, 0x04, 0,                /* EP 2 OUT, bulk, 1024 */
    6, 48, 15, 4, 0, 0,                             /* companheiro SS: bMaxBurst 15, streams 2^4 */
    7, 5, 0x83, 0x05, 0x00, 0x14, 1,                /* EP 3 IN, isócrono assíncrono, 1024 com mult 3 (HS), bInterval 1 */
    6, 48, 2, 2, 0x00, 0x30,                        /* companheiro SS: burst 3, mult 3, 12288 bytes */
    9, 4, 2, 0, 0, 0xff, 0, 0, 0,                   /* interface 2 (já fora do IAD) */
    7, 5, 0x84,                                     /* endpoint truncado: não cabe no wTotalLength */
};
static const uint8_t bos[] = {
    5, 15, 0, 0, 4,
    7, 16, 2, 0x06, 0, 0, 0,                        /* USB 2.0 Extension */
    10, 16, 3, 0, 0x0e, 0, 1, 10, 0xff, 0x07,       /* SuperSpeed */
    20, 16, 4, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16,   /* Container ID */
    24, 16, 5, 0, 0xd8, 0xdd, 0x60, 0xdf, 0x45, 0x89, 0x4c, 0xc7, 0x9c, 0xd2, 0x65, 0x9d, 0x9e, 0x64, 0x8a, 0x9f, 0, 0, 0, 0,   /* Platform */
};

int main(void) {
    static uint8_t c[sizeof cfg];
    memcpy(c, cfg, sizeof c);
    uint16_t tot = (uint16_t)(sizeof c);
    memcpy(c + 2, &tot, 2);
    static uint8_t b[sizeof bos];
    memcpy(b, bos, sizeof b);
    uint16_t btot = (uint16_t)sizeof b;
    memcpy(b + 2, &btot, 2);

    /* percorre tudo: 10 descritores inteiros depois da configuração; o truncado fica de fora */
    int n = 0; P d = 0, ult = 0;
    while ((d = mos_IOUSBGetNextDescriptor(c, d))) { n++; ult = d; }
    CHECK(n == 10, "descritores: %d", n);
    CHECK(ult && ult[1] == 4 && ult[2] == 2, "o último inteiro é a interface 2");
    P iad = mos_IOUSBGetNextInterfaceAssociationDescriptor(c, 0);
    CHECK(iad == c + 9, "IAD");
    P i0 = mos_IOUSBGetNextInterfaceDescriptor(c, 0), i1 = mos_IOUSBGetNextInterfaceDescriptor(c, i0), i2 = mos_IOUSBGetNextInterfaceDescriptor(c, i1);
    CHECK(i0 == c + 17 && i1 && i1[2] == 1 && i2 && i2[2] == 2 && !mos_IOUSBGetNextInterfaceDescriptor(c, i2), "interfaces");
    P cs = mos_IOUSBGetNextAssociatedDescriptor(c, i0, 0);
    CHECK(cs && cs[1] == 0x24, "associado da interface 0: classe");
    P e1 = mos_IOUSBGetNextEndpointDescriptor(c, i0, 0);
    CHECK(e1 && e1[2] == 0x81 && !mos_IOUSBGetNextEndpointDescriptor(c, i0, e1), "um endpoint na interface 0");
    P e2 = mos_IOUSBGetNextEndpointDescriptor(c, i1, 0), e3 = mos_IOUSBGetNextEndpointDescriptor(c, i1, e2);
    CHECK(e2 && e2[2] == 0x02 && e3 && e3[2] == 0x83 && !mos_IOUSBGetNextEndpointDescriptor(c, i1, e3), "dois endpoints na interface 1");
    P comp2 = mos_IOUSBGetNextAssociatedDescriptorWithType(c, i1, e2, 48), comp3 = mos_IOUSBGetNextAssociatedDescriptorWithType(c, i1, e3, 48);
    CHECK(comp2 == e2 + 7 && comp3 == e3 + 7, "companheiros");
    CHECK(!mos_IOUSBGetNextEndpointDescriptor(c, i2, 0), "o endpoint truncado não aparece");
    CHECK(mos_IOUSBGetNextAssociatedDescriptorWithType(c, iad, 0, 4) == i0, "IAD -> interface");

    CHECK(mos_IOUSBGetEndpointDirection(e1) == 1 && mos_IOUSBGetEndpointDirection(e2) == 0, "direção");
    uint8_t ctl[7] = {7, 5, 0x80, 0, 64, 0, 0};
    CHECK(mos_IOUSBGetEndpointDirection(ctl) == 2, "controle: direção desconhecida");
    CHECK(mos_IOUSBGetEndpointAddress(e3) == 0x83 && mos_IOUSBGetEndpointNumber(e3) == 3 && mos_IOUSBGetEndpointType(e3) == 1, "endereço/número/tipo");
    CHECK(mos_IOUSBGetEndpointSynchronizationType(e3) == 1 && mos_IOUSBGetEndpointSynchronizationType(e2) == 0, "sincronização");
    CHECK(mos_IOUSBGetEndpointUsageType(e1) == 0 && mos_IOUSBGetEndpointUsageType(e2) == 0, "uso");
    CHECK(mos_IOUSBGetEndpointMaxPacketSize(3, e3) == 1024 && mos_IOUSBGetEndpointMaxPacketSize(3, e1) == 16, "tamanho de pacote sem mult");
    CHECK(mos_IOUSBGetEndpointMult(3, e3, 0, 0) == 3 && mos_IOUSBGetEndpointMult(3, e2, 0, 0) == 1, "mult HS");
    CHECK(mos_IOUSBGetEndpointBurstSize(3, e3, 0, 0) == 3072, "rajada HS isócrona: %u", mos_IOUSBGetEndpointBurstSize(3, e3, 0, 0));
    CHECK(mos_IOUSBGetEndpointMult(4, e3, comp3, 0) == 3 && mos_IOUSBGetEndpointBurstSize(4, e3, comp3, 0) == 1024 * 3 * 3, "rajada SS isócrona");
    CHECK(mos_IOUSBGetEndpointBurstSize(4, e2, comp2, 0) == 1024 * 16, "rajada SS bulk");
    uint8_t sspc[6] = {6, 48, 0, 0x80, 0, 0}, ssp[8] = {8, 49, 0, 0, 0x00, 0xa0, 0x00, 0x00};
    CHECK(mos_IOUSBGetEndpointBurstSize(5, e3, sspc, ssp) == 0xa000, "SSP isócrono: dwBytesPerInterval");
    CHECK(mos_IOUSBGetEndpointIntervalEncodedMicroframes(3, e1) == 4 && mos_IOUSBGetEndpointIntervalMicroframes(3, e1) == 8 && mos_IOUSBGetEndpointIntervalFrames(3, e1) == 1, "intervalo HS");
    CHECK(mos_IOUSBGetEndpointIntervalEncodedMicroframes(1, e1) == 6 && mos_IOUSBGetEndpointIntervalMicroframes(1, e1) == 32 && mos_IOUSBGetEndpointIntervalFrames(1, e1) == 4, "intervalo FS interrupção (4 quadros)");
    CHECK(mos_IOUSBGetEndpointIntervalMicroframes(1, e3) == 8 && mos_IOUSBGetEndpointIntervalFrames(1, e3) == 1, "intervalo FS isócrono (1 quadro)");
    CHECK(mos_IOUSBGetEndpointIntervalEncodedMicroframes(3, e2) == 0, "bulk não tem intervalo");
    CHECK(mos_IOUSBGetEndpointMaxStreamsEncoded(4, e2, comp2) == 4 && mos_IOUSBGetEndpointMaxStreams(4, e2, comp2) == 16 && mos_IOUSBGetEndpointMaxStreams(3, e2, comp2) == 0, "streams");
    CHECK(mos_IOUSBGetConfigurationMaxPowerMilliAmps(3, c) == 500 && mos_IOUSBGetConfigurationMaxPowerMilliAmps(4, c) == 2000, "corrente");

    int nc = 0; P cap = 0;
    while ((cap = mos_IOUSBGetNextCapabilityDescriptor(b, cap))) nc++;
    CHECK(nc == 4, "capacidades: %d", nc);
    CHECK(mos_IOUSBGetUSB20ExtensionDeviceCapabilityDescriptor(b) == b + 5, "USB 2.0 Extension");
    CHECK(mos_IOUSBGetSuperSpeedDeviceCapabilityDescriptor(b) == b + 12, "SuperSpeed");
    CHECK(mos_IOUSBGetContainerIDDescriptor(b) == b + 22, "Container ID");
    CHECK(mos_IOUSBGetPlatformCapabilityDescriptor(b) == b + 42, "Platform");
    CHECK(!mos_IOUSBGetSuperSpeedPlusDeviceCapabilityDescriptor(b) && !mos_IOUSBGetBillboardDescriptor(b), "ausentes");
    uint8_t u[16] = {0xd8, 0xdd, 0x60, 0xdf, 0x45, 0x89, 0x4c, 0xc7, 0x9c, 0xd2, 0x65, 0x9d, 0x9e, 0x64, 0x8a, 0x9f}, v[16] = {0};
    CHECK(mos_IOUSBGetPlatformCapabilityDescriptorWithUUID(b, u) == b + 42 && !mos_IOUSBGetPlatformCapabilityDescriptorWithUUID(b, v), "Platform por UUID");
    CHECK(!mos_IOUSBGetNextDescriptor(0, 0) && !mos_IOUSBGetNextCapabilityDescriptor(0, 0) && mos_IOUSBGetEndpointType(0) == 0, "NULL");
    printf("iousbhost_desc_hosttest: %d ok, %d falha(s)\n", ok, falhas);
    return falhas != 0;
}

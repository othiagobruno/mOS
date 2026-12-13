/* mOS — kernel.h de mentira para tools/rtc_host.c: só o que kernel/dev/rtc.c usa, com o CMOS emulado. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
typedef uint8_t u8;
typedef uint64_t u64;
typedef struct { int year, month, day, hour, minute, second, weekday; } datetime_t;

/* MC146818: 0x70 escolhe o registro (bit 7 = NMI), 0x71 lê/escreve. Registro A bit 7 = atualização em curso. */
extern u8 g_cmos[128];
extern u8 g_cmos_idx;
extern u8 g_century_idx;   /* o que a FADT diria (0 = sem campo de século) */
extern int g_uip_reads;    /* quantas leituras do reg. A ainda voltam com UIP ligado */
static inline void outb(uint16_t port, u8 v) {
    if (port == 0x70) g_cmos_idx = v & 0x7F;
    else if (port == 0x71) g_cmos[g_cmos_idx] = v;
}
static inline u8 inb(uint16_t port) {
    if (port != 0x71) return 0xFF;
    if (g_cmos_idx == 0x0A && g_uip_reads > 0) { g_uip_reads--; return (u8)(g_cmos[0x0A] | 0x80); }
    return g_cmos[g_cmos_idx];
}
static inline u64 irq_save(void) { return 0; }
static inline void irq_restore(u64 f) { (void)f; }
static inline u8 acpi_rtc_century(void) { return g_century_idx; }

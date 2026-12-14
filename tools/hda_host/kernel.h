/* mOS — kernel.h de mentira para tools/hda_host.c: só o que kernel/dev/hda.c usa. O MMIO vai para o controlador
 * HD Audio emulado do teste (emu_read/emu_write), a memória de DMA é do heap (físico = virtual). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t i8; typedef int16_t i16; typedef int32_t i32; typedef int64_t i64;
typedef size_t usize; typedef uintptr_t uptr;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct {
    u8  bus, dev, fn;
    u16 vendor, device;
    u8  class_, subclass, progif, irq;
    u32 bar[6];
} pci_dev_t;

u32  emu_read(u32 off, int width);
void emu_write(u32 off, u32 v, int width);
static inline void mmio_w8(volatile void *b, u32 o, u8 v)   { (void)b; emu_write(o, v, 8); }
static inline void mmio_w16(volatile void *b, u32 o, u16 v) { (void)b; emu_write(o, v, 16); }
static inline void mmio_w32(volatile void *b, u32 o, u32 v) { (void)b; emu_write(o, v, 32); }
static inline u8  mmio_r8(volatile void *b, u32 o)  { (void)b; return (u8)emu_read(o, 8); }
static inline u16 mmio_r16(volatile void *b, u32 o) { (void)b; return (u16)emu_read(o, 16); }
static inline u32 mmio_r32(volatile void *b, u32 o) { (void)b; return emu_read(o, 32); }

u64   timer_ticks(void);
void  kprintf(const char *fmt, ...);
void *dma_alloc(usize n, u64 *phys);
void  vmm_map_mmio(u64 phys, u64 n);
u64   pci_bar_addr(pci_dev_t *d, int i);
void  pci_enable_bus_master(pci_dev_t *d);
u32   pci_read(pci_dev_t *d, u32 off);
void  pci_write(pci_dev_t *d, u32 off, u32 v);
pci_dev_t *pci_find_class(u8 cls, u8 sub, int idx);

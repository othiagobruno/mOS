/* mOS — kernel.h de mentira para tools/ac97_host.c: só o que kernel/dev/ac97.c usa. As portas de E/S vão para o
 * controlador AC'97 emulado do teste (io_in/io_out), a memória de DMA é do heap (físico = virtual, abaixo de 4 GiB
 * só se o heap estiver lá: o teste aloca por mmap baixo). */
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

u32  io_in(u16 port, int width);
void io_out(u16 port, u32 v, int width);
static inline u8  inb(u16 p) { return (u8)io_in(p, 8); }
static inline u16 inw(u16 p) { return (u16)io_in(p, 16); }
static inline u32 inl(u16 p) { return io_in(p, 32); }
static inline void outb(u16 p, u8 v)  { io_out(p, v, 8); }
static inline void outw(u16 p, u16 v) { io_out(p, v, 16); }
static inline void outl(u16 p, u32 v) { io_out(p, v, 32); }

u64   timer_ticks(void);
void  kprintf(const char *fmt, ...);
void *dma_alloc(usize n, u64 *phys);
u64   pci_bar_addr(pci_dev_t *d, int i);
void  pci_enable_bus_master(pci_dev_t *d);
pci_dev_t *pci_find_class(u8 cls, u8 sub, int idx);

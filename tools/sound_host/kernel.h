/* mOS — kernel.h de mentira para tools/sound_host.c: só o que kernel/dev/sound.c usa (mixer, streams, captura). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t i8; typedef int16_t i16; typedef int32_t i32; typedef int64_t i64;
typedef size_t usize; typedef uintptr_t uptr;
/* sem <stdlib.h>: ele declara devname(), que o sound.c usa como nome de variável */
void *malloc(size_t n);
void *calloc(size_t a, size_t b);
void free(void *p);
int abs(int x);
#define PI_F 3.14159265f
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
typedef struct { int v; } spinlock_t;
static inline u64 spin_lock_irqsave(spinlock_t *l) { l->v = 1; return 0; }
static inline void spin_unlock_irqrestore(spinlock_t *l, u64 f) { (void)f; l->v = 0; }
static inline u64 irq_save(void) { return 0; }
static inline void irq_restore(u64 f) { (void)f; }
static inline void *kmalloc(usize n) { return malloc(n); }
static inline void *kcalloc(usize a, usize b) { return calloc(a, b); }
static inline void kfree(void *p) { free(p); }
static inline float fsin(float x) { return sinf(x); }
static inline float fexp(float x) { return expf(x); }
static inline float fpow(float b, float e) { return powf(b, e); }
/* glibc 2.42+ (C23, padrão do gcc 15) declara fsqrt(double) em <math.h>: o nome do kernel vira outro símbolo aqui */
#define fsqrt mos_fsqrt
static inline float fsqrt(float x) { return sqrtf(x); }
u32  rand32(void);
u64  timer_ticks(void);
void kprintf(const char *fmt, ...);

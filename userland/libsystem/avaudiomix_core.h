/*
 * mOS libSystem — núcleo do AVAudioMixInputParameters (AVFoundation): a lista de rampas de volume de uma faixa e a curva
 * de volume que a leitura (AVAssetReaderAudioMixOutput) aplica. Sem Objective-C: o teste de host compara com o
 * AVFoundation do macOS (tools/avaudiomix_test.m). Ver avaudiomix_core.c para o comportamento medido.
 */
#pragma once
#include <stdint.h>

typedef struct { int64_t value; int32_t timescale; uint32_t flags; int64_t epoch; } amx_time_t;   /* = CMTime */
typedef struct { amx_time_t s, d; float v0, v1; int open; } amx_ramp_t;   /* open: setVolume:atTime: (sem fim) */
typedef struct { amx_ramp_t *r; int n, cap; } amx_list_t;

enum { AMX_OK = 0, AMX_NOT_NUMERIC = 1, AMX_OVERLAP = 2, AMX_NOMEM = 3 };

int amx_set_volume(amx_list_t *l, float v, amx_time_t t);
int amx_set_ramp(amx_list_t *l, float v0, float v1, amx_time_t start, amx_time_t dur);
/* getVolumeRampForTime:startVolume:endVolume:timeRange: (1 achou, 0 não) */
int amx_get(const amx_list_t *l, amx_time_t t, float *v0, float *v1, amx_time_t *rs, amx_time_t *rd);
int amx_copy(amx_list_t *dst, const amx_list_t *src);
int amx_equal(const amx_list_t *a, const amx_list_t *b);
void amx_free(amx_list_t *l);

/* curva de volume no tempo t (segundos), sem a suavização dos saltos */
double amx_volume_at(const amx_list_t *l, double t);
/* ganho de n quadros a partir de t0 (segundos), com a suavização dos saltos (estado em st, zerado no começo) */
typedef struct { double off, prev; int seg, started; } amx_render_t;
void amx_gains(const amx_list_t *l, amx_render_t *st, double t0, double rate, unsigned n, float *out);

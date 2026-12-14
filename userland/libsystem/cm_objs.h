/* Layout dos objetos do CoreMedia do libSystem (CMBlockBuffer, CMFormatDescription, CMSampleBuffer), compartilhado
 * entre openbot_cm.c (as classes e o núcleo) e os arquivos cm_*.c que completam as famílias. */
#pragma once
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);

typedef struct { i64 value; i32 timescale; u32 flags; i64 epoch; } cm_time_t;
typedef struct { cm_time_t duration, presentationTimeStamp, decodeTimeStamp; } cm_timing_t;
typedef struct { i32 w, h; } cm_dim_t;

enum { KIND_BB = 1, KIND_FD = 2, KIND_SB = 3 };

typedef struct {
    cx_class_t *isa;
    u32 kind;
    u8 *data;
    size_t len, cap;
} bb_t;

typedef struct {
    cx_class_t *isa;
    u32 kind, media, subtype;
    i32 w, h;
    u8 asbd[40];
    int has_asbd;
    id ext;
    id specs;
    u8 *pset;
    size_t *poff, *psz;
    size_t np, nal;
    u8 *cookie;                 /* magic cookie do áudio (esds/ASC, OpusHead, alac...) */
    size_t cookie_n;
    void *layout;               /* AudioChannelLayout do áudio */
    size_t layout_n;
    /* timecode ('tmcd'...): duração do quadro, quadros por segundo arredondados e flags */
    cm_time_t tc_dur;
    u32 tc_quanta, tc_flags;
    id tags;                    /* CMTaggedBufferGroupFormatDescription: as CMTagCollection do grupo, em ordem */
    void *fmtlist;              /* AudioFormatListItem[] (ASBD + layout tag) do áudio */
    size_t fmtlist_n;
} fd_t;

typedef struct {
    cx_class_t *isa;
    u32 kind;
    int valid, ready;
    bb_t *data;
    id image;
    fd_t *fmt;
    cm_timing_t *times;
    size_t *sizes;
    long ns;
    id attach;
    cm_time_t opt;
    int has_opt;
    void *pkts;
    long npkts;
    /* prontidão: callback ou bloco de "make data ready", falha registrada e buffer rastreado */
    void *ready_cb, *ready_ref, *ready_blk;
    int failed;
    i32 fail_status;
    void *track;
    /* invalidação: callback (refcon de 64 bits) ou bloco, chamado uma vez */
    void *inval_cb, *inval_blk;
    u64 inval_ref;
    id tbg;                     /* CMTaggedBufferGroup */
    id noprop;                  /* chaves anexadas com kCMAttachmentMode_ShouldNotPropagate */
} sb_t;

/* openbot_cm.c */
bb_t *cx_cm_as_bb(void *p);
fd_t *cx_cm_as_fd(void *p);
sb_t *cx_cm_as_sb(void *p);
bb_t *cx_cm_bb_new(void);
fd_t *cx_cm_fd_new(u32 media, u32 sub);
sb_t *cx_cm_sb_new(void);
int cx_cm_bb_grow(bb_t *b, size_t need);
int cx_cm_fd_store_sets(fd_t *f, size_t n, const u8 *const *p, const size_t *sz, int nal);
int cx_cm_sb_copy_timing(sb_t *s, long ns, long nt, const cm_timing_t *t, long nsz, const size_t *sz);
/* cm_notificacao.c / cm_amostra.c */
void cx_cm_sb_post(sb_t *s, const void *name, const void *payload);

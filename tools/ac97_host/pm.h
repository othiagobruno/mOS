/* mOS — pm.h de mentira para tools/ac97_host.c */
#pragma once
#include "kernel.h"
typedef struct {
    const char *name;
    u32 flags;
    int  (*suspend)(int state);
    void (*resume)(int state);
    const char *(*can_s3)(void);
} pm_ops_t;
void pm_register(const pm_ops_t *ops);

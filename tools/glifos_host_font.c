/* font.c do kernel para tools/glifos_host: sem cli/sti (o host roda em modo usuário) */
#include "kernel.h"
#define spin_lock_irqsave(l) ((void)(l), (u64)0)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#include "../kernel/gfx/font.c"

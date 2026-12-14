/* mOS — net.h mínimo para compilar kernel/wifi/ieee80211.c no host (tools/ieee80211_host.c) */
#pragma once
typedef struct {
    const char *name;
    bool (*send)(const void *frame, u16 len);
    int  (*recv)(void *frame, u16 max);
    bool (*link_up)(void);
    u8   mac[6];
} netdev_t;
void net_register_device(netdev_t *d);
u64 timer_ticks(void);
u64 rdtsc(void);

/* mOS — fluxo de bytes TCP ou TLS sem bloqueio para o motor web (WebSocket): DNS → TCP → TLS como o cliente HTTP,
 * depois bytes crus nos dois sentidos. kernel/net/nstream.c; no teste de host, um servidor falso
 * (tools/web_host_ws.c). */
#pragma once
#include "types.h"

int  nstream_open(const char *host, u16 port, bool tls);   /* id >= 0, ou -1 (sem vaga) */
int  nstream_state(int id);                 /* 0 conectando, 1 aberto, -1 erro ou fechado (ver nstream_error) */
int  nstream_send(int id, const void *d, int n);   /* bytes aceitos (0 = tente depois), -1 erro */
int  nstream_recv(int id, void *buf, int max);     /* bytes lidos, 0 nada agora, -1 fechado e vazio */
void nstream_close(int id);
const char *nstream_error(int id);

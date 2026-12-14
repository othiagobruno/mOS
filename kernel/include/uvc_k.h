/* mOS — câmeras USB (kernel/dev/uvc.c) para os apps do sistema, que rodam no ring 0 e não passam pelo syscall
 * DEV_CAMERA_*. Os quadros são copiados direto para memória do kernel.
 *
 *   uvc_k_count()                       câmeras ligadas agora
 *   uvc_k_info(idx, out)                nome, porta, modos e estado (out->open_pid = UVC_K_OWNER se um app do kernel abriu)
 *   uvc_k_open(idx, w, h, fourcc)       0 nos campos = o padrão da câmera; fourcc 'YUY2' 'NV12' 'MJPG' (bytes em ordem).
 *                                       Devolve um identificador >= 0 (estável até o close) ou -errno (-MOS_EBUSY: em uso)
 *   uvc_k_read(hd, buf, cap, &fourcc, &w, &h)
 *                                       bytes do quadro mais novo (YUY2/NV12 cru ou JPEG), 0 = nada novo,
 *                                       -MOS_ENOSPC (cap < uvc_k_frame_cap), -MOS_ENXIO (a câmera foi desligada:
 *                                       feche), -MOS_EBADF (identificador inválido)
 *   uvc_k_frame_cap(hd)                 tamanho do maior quadro que o read pode devolver
 *   uvc_k_alive(hd)                     aberta e ainda ligada
 *   uvc_k_close(hd)                     solta a câmera (também depois de desligada, para liberar os buffers)
 *
 * Câmeras bulk: o read puxa payloads por no máximo ~25 ms (o quadro pela metade continua na leitura seguinte).
 * Código original do mOS (MIT). */
#pragma once
#include "kernel.h"
#include "compat_gui.h"

#define UVC_K_OWNER (-2)   /* dono das câmeras abertas por apps do kernel (nenhum pid de processo) */
#define UVC_FOURCC_YUY2 0x32595559u
#define UVC_FOURCC_NV12 0x3231564eu
#define UVC_FOURCC_MJPG 0x47504a4du

int  uvc_k_count(void);
bool uvc_k_info(int idx, gui_camera_info_t *out);
int  uvc_k_open(int idx, u32 w, u32 h, u32 fourcc);
int  uvc_k_read(int hd, u8 *buf, u32 cap, u32 *fourcc_out, u32 *w_out, u32 *h_out);
u32  uvc_k_frame_cap(int hd);
bool uvc_k_alive(int hd);
void uvc_k_close(int hd);

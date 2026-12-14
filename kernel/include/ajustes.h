/* mOS — preferências dos painéis novos dos Ajustes do Sistema (kernel/ui/ajustes.c).
 *
 * Ficam em /Sistema/Biblioteca/Preferencias/com.mos.ajustes.cfg, uma linha "chave=valor" por campo.
 * Cada campo aqui tem efeito de verdade em algum lugar do sistema; o comentário diz onde:
 *   - ponteiro e rolagem: aplicados na saída da fila de entrada (dev/input.c, input_pop);
 *   - bloqueio e repouso por inatividade: ajustes_tick (chamado pelo desktop_tick);
 *   - acessibilidade: wm.c (animações), theme.c (contraste) e o vidro (g_glass_level);
 *   - barra de menus e Busca: desktop.c;
 *   - Tempo de Uso: contado aqui, pelo app da janela em foco. */
#pragma once
#include "kernel.h"

typedef struct {
    /* Mouse e Trackpad (qualquer dispositivo apontador relativo: PS/2, USB HID, Bluetooth) */
    int  vel_ponteiro;          /* 1..10, 5 = velocidade original do dispositivo */
    int  vel_rolagem;           /* 1..5, 3 = original */
    bool rolagem_natural;       /* true = sentido original do dispositivo; false inverte */
    bool botao_trocado;         /* troca os botões esquerdo e direito */
    bool toque_para_clicar;     /* trackpad: só é guardado (não há driver de trackpad com toque) */

    /* Tela Bloqueada / Bateria */
    int  bloquear_min;          /* 0 = nunca; minutos sem entrada até mostrar a tela de login */
    int  repouso_min;           /* 0 = nunca; minutos sem entrada até o repouso (desktop_request_sleep) */
    bool repouso_so_bateria;    /* o repouso automático só vale fora da tomada */
    bool msg_bloqueio_on;
    char msg_bloqueio[96];      /* mostrada na tela de login (ui/login.c) */
    bool relogio_grande;        /* relógio grande na tela de login */

    /* Acessibilidade */
    bool reduzir_movimento;     /* animações de janela terminam na hora (wm.c) */
    bool reduzir_transparencia; /* vidro opaco (g_glass_level = 100) */
    bool aumentar_contraste;    /* textos secundários e bordas mais fortes (theme.c) */
    int  vidro_antes;           /* nível do vidro antes de "reduzir transparência" */

    /* Central de Controle: o que aparece na barra de menus (desktop.c) */
    bool barra_busca, barra_rede, barra_bt, barra_foco, barra_bateria;
    bool bateria_pct;           /* porcentagem ao lado do ícone da bateria */
    bool relogio_data;          /* "Qua 1 de abr" antes da hora */
    bool relogio_segundos;
    bool relogio_24h;

    /* Busca (Spotlight) */
    bool busca_apps, busca_docs, busca_calc;

    /* Tempo de Uso */
    bool tempo_uso;

    /* Compartilhamento / AirDrop */
    char nome_pc[64];
    int  airdrop;               /* 0 ninguém, 1 só contatos, 2 todos por 10 min — guardado, sem transporte */
    bool handoff;

    /* Foco: horário do "Dormir" (aplicado no ajustes_tick) */
    bool dormir_agendado;
    int  dormir_ini, dormir_fim;   /* horas 0..23 */
} ajustes_t;

extern ajustes_t g_aj;

void ajustes_load(void);
void ajustes_save(void);
void ajustes_tick(void);                    /* ~várias vezes por segundo, do desktop_tick */
void ajustes_input(input_event_t *e);       /* transforma um evento recém-tirado da fila */
u32  ajustes_idle_s(void);                  /* segundos desde a última entrada */
void ajustes_aplicar_acess(void);           /* reaplica vidro/contraste depois de mudar a acessibilidade */
void ajustes_redefinir(void);               /* volta todos os campos ao padrão e grava */

/* Tempo de Uso de hoje: apps ordenados do mais usado ao menos usado */
int  ajustes_uso_n(void);
bool ajustes_uso(int i, const char **nome, u32 *seg);
u32  ajustes_uso_total(void);
void ajustes_uso_zerar(void);

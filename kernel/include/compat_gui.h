/*
 * mOS — protocolo gráfico entre apps de usuário (AppKit do mOS) e o window server.
 * Compartilhado entre o kernel (kernel/compat/guisys.c) e o userland (userland/libsystem/).
 *
 * Syscalls (int 0x80, números 64..79, roteados por proc_syscall para compat_gui_syscall):
 *   GUI_WIN_CREATE (title, w, h, flags)       -> id da janela (conteúdo w x h, coordenadas
 *                                              com origem no canto superior esquerdo)
 *   GUI_WIN_DESTROY(id)
 *   GUI_WIN_TITLE  (id, title)
 *   GUI_DRAW       (id, cmds, bytes)          executa um lote de comandos na superfície da janela
 *   GUI_PRESENT    (id)                       mostra o que foi desenhado
 *   GUI_POLL       (gui_event_t *ev)          1 = evento copiado, 0 = nenhum (não bloqueia)
 *   GUI_MEASURE    (text, bytes, gui_metrics_t *m, size_x100 | weight << 16)
 *   GUI_WIN_INFO   (id, gui_wininfo_t *out)   tamanho atual, foco
 *   GUI_SCREEN     (gui_wininfo_t *out)       tamanho da tela
 *   GUI_WIN_FOCUS  (id)
 *   GUI_SET_MENU   (buf, bytes)              menus do app na barra do mOS (ver formato abaixo)
 *   GUI_DECODE_IMAGE(data, bytes, out, cap)   PNG/JPEG/BMP/GIF -> {u32 w, h; u32 argb[w*h]} (0 ou bytes necessários)
 */
#pragma once

enum {
    GUI_WIN_CREATE = 64, GUI_WIN_DESTROY, GUI_WIN_TITLE, GUI_DRAW, GUI_PRESENT, GUI_POLL,
    GUI_MEASURE, GUI_WIN_INFO, GUI_SCREEN, GUI_WIN_FOCUS, GUI_SET_MENU, GUI_DECODE_IMAGE,
    GUI_FONT,           /* CoreText: tabelas da fonte do sistema e raster de glifos (ver abaixo) */
    GUI_DRAG,           /* arrastar e soltar entre janelas (de qualquer app): rdi = DG_* (ver abaixo) */
    GUI_IME,            /* janela de candidatos do método de entrada: rdi = IME_* (ver abaixo) */
    GUI_DEVICE,         /* 79: controles de jogo, vibração e Bluetooth LE para os frameworks: rdi = DEV_* (ver abaixo) */
    GUI_LAST = 79
};

/* GUI_DEVICE
 *   DEV_PAD_GET    (índice, gui_gamepad_t *)     1 = há esse slot (conectado ou não), 0 = acabou a lista
 *   DEV_PAD_RUMBLE (índice, forte | fraco << 8, ms)  vibração (0..255 cada motor); 0, 0 para
 *   DEV_AUDIO_PLAY (amostras, quadros)            toca PCM 48 kHz estéreo i16 no mixer do sistema
 *   DEV_BT_STATE   ()                             0 sem adaptador, 1 desligado, 2 ligado
 *   DEV_BT_SCAN    (ligar)                        varredura LE
 *   DEV_BT_DEVICE  (índice, gui_bt_device_t *)    1 = preenchido, 0 = acabou
 *   DEV_BT_CONNECT (índice)                       conexão LE com canal ATT cru (o GATT fica no CoreBluetooth);
 *                                                 devolve o id do link (0..3: até 4 enlaces LE ao mesmo tempo) ou -errno
 *   DEV_BT_DISCONNECT (link)                      derruba o enlace e libera o link
 *   DEV_BT_ATT_SEND (pdu, bytes, link)            PDU ATT para o outro lado do link
 *   DEV_BT_ATT_RECV (buf, cap, link)              próxima PDU ATT recebida (bytes) ou 0; < 0 = o link acabou (e foi liberado)
 *   DEV_BT_LINK    (gui_bt_link_t *, link)        estado do link; link = BT_LINK_ACCEPT pega a próxima conexão de
 *                                                 entrada (papel periférico) sem dono e devolve o id dela, ou -1 */
#define DEV_PAD_GET 0
#define DEV_PAD_RUMBLE 1
#define DEV_AUDIO_PLAY 2      /* (amostras i16 estéreo 48 kHz, quadros) -> quadros aceitos; mixer do sistema */
#define DEV_INPUT_POST 3      /* (tipo EV_* | botões << 8 | mods << 16 | roda << 32, tecla, x | y << 32) evento sintético
                               * na fila de entrada global (CGEventPost); tipos EV_KEY_DOWN/UP e EV_MOUSE_ABS */
#define DEV_SCREEN_CAPTURE 4  /* (x | y << 32, w | h << 32, buf) retângulo da tela em ARGB; w = 0: a tela toda; buf = 0: só
                               * o tamanho. Devolve w | h << 32 (já recortado), < 0 erro */
/* streams de áudio por processo (CoreAudio/AudioUnit/AudioQueue/AVFoundation, userland/libsystem/coreaudio.c), somados
 * no mixer do sistema: 48 kHz, estéreo, i16 intercalado. O app escreve à frente (até 0,5 s) e se ritma por queued. */
#define DEV_AUDIO_OPEN 5      /* () -> stream | -errno */
#define DEV_AUDIO_WRITE 6     /* (stream, amostras, quadros) -> quadros aceitos (0 = anel cheio) */
#define DEV_AUDIO_CLOSE 7     /* (stream) -> 0 */
#define DEV_AUDIO_STATE 17    /* (stream, gui_audio_state_t *) -> 0 */
#define DEV_AUDIO_CTL 18      /* (stream, ganho 0..65536 (-1 = mantém) | pausa (-1/0/1) << 32, descartar) -> 0 */
#define DEV_AUDIO_INFO 19     /* (gui_audio_state_t *) -> 1 se há saída de som de verdade (senão os streams andam no relógio) */
/* Barra de menus (NSStatusItem). O selo do Dock já entra por SYS_DESKTOP / MOS_DESK_BADGE (I19).
 * 21 é DEV_AUDIO_READ. Estes ficam em 22 e 23.
 * DEV_STATUS: b = SB_SET, c = pacote, d = bytes (formato em kernel/ui/statusdock.h);
 *             b = SB_REMOVE, c = id.
 * DEV_DOCK:   b = DK_VISIBLE, c = 1 mostra o ícone, 0 esconde (LSUIElement / prohibited);
 *             b = DK_AUTOHIDE / DK_MAGNIFY, c = 0 ou 1 grava a preferência do Dock, c < 0 devolve o valor atual;
 *             b = DK_ATTENTION, c = 0 cancela, 1 pula uma vez (NSInformationalRequest), 2 pula até o app ficar ativo
 *                 (NSCriticalRequest);
 *             b = DK_ICON, c = gui_dock_icon_t * (ARGB não pré-multiplicado, até 256x256) troca o ícone do app no Dock
 *                 (-[NSApplication setApplicationIconImage:]); c = 0 volta ao ícone do bundle. */
#define DEV_STATUS 22
#define SB_SET 1
#define SB_REMOVE 2
#define DEV_DOCK 23
#define DK_VISIBLE 1
#define DK_AUTOHIDE 2
#define DK_MAGNIFY 3
#define DK_ATTENTION 4
#define DK_ICON 5
#define GUI_DOCK_ICON_MAX 256
typedef struct { unsigned int w, h; unsigned int px[GUI_DOCK_ICON_MAX * GUI_DOCK_ICON_MAX]; } gui_dock_icon_t;
/* teclas de GEV_FLAGS (os mesmos números de KEY_LSHIFT … em kernel.h) */
#define GUI_KEY_LSHIFT 0x116
#define GUI_KEY_RSHIFT 0x117
#define GUI_KEY_LCTRL  0x118
#define GUI_KEY_LALT   0x119
#define GUI_KEY_LCMD   0x11A
#define GUI_KEY_CAPS   0x11B
#define GUI_KEY_RCTRL  0x11C
#define GUI_KEY_RALT   0x11D
#define GUI_KEY_RCMD   0x11E
#define DEV_WINDOW_LIST 20    /* (índice, gui_cgwindow_t *) 1 = preencheu, 0 = acabou. Da frente para o fundo.
                               * CGWindowListCopyWindowInfo / SCShareableContent. A permissão de gravar a tela fica no userland (TCC). */
#define DEV_INPUT_TO_PID 24   /* CGEventPostToPid: (tipo CG | botões << 8 | mods << 16 | roda << 32, tecla | pid << 32, x | y << 32).
                               * Entrega na fila do processo. Não muda o foco nem o cursor global. 21 é DEV_AUDIO_READ. */
#define DEV_FOCUS_PID 25      /* (pid) foca a janela da frente desse processo. 0 ou -MOS_ESRCH */
#define DEV_FRONT_PID 26
#define DEV_WIFI_INFO 27     /* (gui_wifi_info_t *) -> 1 se há placa Wi-Fi (CoreWLAN: CWInterface/CWChannel) */      /* () pid da janela em foco, ou 0 */
/* CoreWLAN, varredura e controle (kernel/wifi/wifi.c):
 *   DEV_WIFI_NET (índice, gui_wifi_net_t *) 1 = preencheu, 0 = acabou: o cache da última varredura, mais fortes primeiro
 *   DEV_WIFI_CTL (WIFI_CTL_*, arg)          0 ou -errno (-MOS_ENXIO sem placa, -50 ENETDOWN com o rádio desligado)
 *     WIFI_CTL_SCAN    ()                   começa uma varredura (~2 s); -MOS_EBUSY se já varre ou conecta
 *     WIFI_CTL_POWER   (ligar)              liga/desliga o rádio (setPower:)
 *     WIFI_CTL_JOIN    (gui_wifi_join_t *)  associa (associateToNetwork:password:); a conexão segue em segundo plano
 *     WIFI_CTL_LEAVE   ()                   disassociate
 *     WIFI_CTL_SCANSEQ ()                   número da varredura concluída (muda a cada scan terminado) */
#define DEV_WIFI_NET 48
#define DEV_WIFI_CTL 49
#define WIFI_CTL_SCAN 0
#define WIFI_CTL_POWER 1
#define WIFI_CTL_JOIN 2
#define WIFI_CTL_LEAVE 3
#define WIFI_CTL_SCANSEQ 4
typedef struct {
    unsigned int number;           /* kCGWindowNumber */
    int pid;                       /* kCGWindowOwnerPID; 0 se a janela não é de um processo convidado */
    int layer;                     /* kCGWindowLayer (0 = janela normal) */
    int onscreen;                  /* kCGWindowIsOnscreen */
    int x, y, w, h;                /* kCGWindowBounds, origem no canto superior esquerdo do compositor */
    char owner[64];                /* kCGWindowOwnerName */
    char name[96];                 /* kCGWindowName */
    char bundle[128];              /* caminho do .app, quando o processo veio de um bundle */
} gui_cgwindow_t;
int compat_gui_cgwindow(int index, gui_cgwindow_t *out);
/* câmeras USB (UVC, kernel/dev/uvc.c), para o AVFoundation (AVCaptureDevice) e o CoreMediaIO:
 *   DEV_CAMERA_INFO  (índice, gui_camera_info_t *)                      1 = preencheu, 0 = acabou a lista
 *   DEV_CAMERA_OPEN  (índice, largura | altura << 32, fourcc | intervalo << 32)  0 ou -errno; 0 nos campos = o padrão
 *                    da câmera; fourcc 'YUY2' 'NV12' 'MJPG' (bytes em ordem, como no GUID do UVC); intervalo em 100 ns
 *   DEV_CAMERA_READ  (índice, buf, capacidade) -> bytes do quadro mais novo (YUY2/NV12 cru ou JPEG), 0 = nada novo
 *   DEV_CAMERA_CLOSE (índice)                                            só quem abriu; também ao sair do processo */
#define DEV_CAMERA_INFO 28
#define DEV_CAMERA_OPEN 29
#define DEV_CAMERA_READ 30
#define DEV_CAMERA_CLOSE 31
#define DEV_THEME 37           /* () -> bit 0 tema escuro, bits 8..31 cor de destaque RGB (NSAppearance, controlAccentColor) */
#define DEV_CAMERA_CTRL 36    /* (índice, gui_camera_ctrl_t *) lê (set 0) ou grava (set 1) um controle UVC; 0 ou -errno */
typedef struct {
    unsigned int id;               /* UVC_CTL_* (kernel/dev/uvc_core.h): brilho, contraste, ..., modo AE, exposição, foco, zoom */
    unsigned int set;              /* 1: grava value */
    int value;
    int supported, min, max, res, def, cur;   /* saída */
} gui_camera_ctrl_t;
#define GUI_CAMERA_MODES 32
typedef struct {
    unsigned int fourcc;
    unsigned short width, height;
    unsigned int min_interval, max_interval, def_interval;   /* 100 ns */
    unsigned int max_size;                                     /* bytes do maior quadro */
} gui_camera_mode_t;
typedef struct {
    char name[64];
    char path[16];                 /* porta USB ("2" ou "2.3"): identificador estável enquanto ligada */
    unsigned short vid, pid;
    int nmode;
    gui_camera_mode_t mode[GUI_CAMERA_MODES];
    int open_pid;                  /* 0 = livre */
    gui_camera_mode_t cur;         /* o que foi negociado no OPEN */
    unsigned int cur_interval;
    unsigned long long frames, dropped;
} gui_camera_info_t;
/* ScreenCaptureKit (kernel/compat/sccapture.c):
 *   DEV_SCREEN_COMPOSE (gui_sc_compose_t *, buf) -> w | h << 32: a tela composta de novo só com as janelas pedidas
 *                      (lista de inclusão ou de exclusão), com ou sem fundo/barra/Dock e cursor; buf 0 só mede
 *   DEV_WINDOW_CAPTURE (número da janela, buf) -> w | h << 32: a superfície da janela, mesmo coberta; buf 0 só mede */
#define DEV_SCREEN_COMPOSE 32
#define DEV_WINDOW_CAPTURE 33
#define DEV_AUDIO_SYSTEM 34   /* (amostras i16 estéreo 48 kHz, quadros, u64 *posição) -> quadros da mistura do sistema
                               * a partir da posição do leitor (0 = do agora); a posição avança */
#define DEV_AUDIO_DUCK 35     /* (nível 0..65536, rampa em ms) AudioDeviceDuck: abaixa os streams dos outros processos;
                               * 65536 devolve (só o processo que abaixou) */
#define GUI_SC_MAXWIN 64
enum { GUI_SC_INCLUDE = 1, GUI_SC_DESKTOP = 2, GUI_SC_CURSOR = 4 };
typedef struct {
    int x, y, w, h;                /* área da tela (w = 0: a tela toda) */
    unsigned int flags;            /* GUI_SC_*: INCLUDE = só as janelas da lista; senão todas menos as da lista */
    unsigned int nwin;
    unsigned int win[GUI_SC_MAXWIN];
} gui_sc_compose_t;
#define DEV_AUDIO_READ 21     /* (amostras i16 estéreo 48 kHz, quadros) -> quadros copiados da captura; 0 = anel vazio ou sem entrada */
typedef struct {
    unsigned int queued, capacity, rate, channels;
    unsigned long long played, underruns;
    int available, volume;      /* volume mestre do sistema 0..100 */
    char name[64];
} gui_audio_state_t;
#define DEV_BT_STATE 8
#define DEV_BT_SCAN 9
#define DEV_BT_DEVICE 10
#define DEV_BT_CONNECT 11
#define DEV_BT_DISCONNECT 12
#define DEV_BT_ATT_SEND 13
#define DEV_BT_ATT_RECV 14
#define DEV_BT_LINK 15
#define DEV_BT_ADVERTISE 16   /* (dados AD, bytes <= 31, ligar) papel periférico: anuncia; a conexão de entrada vira o canal ATT cru */
#define BT_LINK_ACCEPT 0xFF   /* DEV_BT_LINK: link da próxima conexão de entrada */

/* botões no layout do GCExtendedGamepad */
#define PAD_A        (1u << 0)
#define PAD_B        (1u << 1)
#define PAD_X        (1u << 2)
#define PAD_Y        (1u << 3)
#define PAD_LB       (1u << 4)
#define PAD_RB       (1u << 5)
#define PAD_LS       (1u << 6)   /* clique do analógico esquerdo */
#define PAD_RS       (1u << 7)
#define PAD_MENU     (1u << 8)   /* Start / Options */
#define PAD_OPTIONS  (1u << 9)   /* Back / Share / View */
#define PAD_HOME     (1u << 10)
#define PAD_UP       (1u << 11)
#define PAD_DOWN     (1u << 12)
#define PAD_LEFT     (1u << 13)
#define PAD_RIGHT    (1u << 14)
#define PAD_TOUCHPAD (1u << 15)
#define PAD_CAP_RUMBLE 1u
#define PAD_KIND_HID 1
#define PAD_KIND_XBOX360 2
#define PAD_KIND_XBOXONE 3
#define PAD_KIND_SONY 4
typedef struct {
    int connected;
    unsigned int seq;              /* muda a cada relatório */
    unsigned int buttons;          /* PAD_* */
    float lx, ly, rx, ry;          /* -1..1, y para cima positivo */
    float lt, rt;                  /* 0..1 */
    char name[48];
    unsigned short vid, pid;
    unsigned int kind, caps;
} gui_gamepad_t;
typedef struct {
    char name[32];
    char addr[18];                 /* "AA:BB:CC:DD:EE:FF" */
    int rssi;
    int hid;                       /* anuncia HID (teclado/mouse/controle) */
    int connectable;
} gui_bt_device_t;
typedef struct {
    int present, power;            /* há placa / rádio ligado */
    int state;                     /* WIFI_* de kernel/include/wifi.h; 6 = conectado */
    char ssid[33], bssid[18], mac[18], ifname[8], country[3];
    int rssi, noise;               /* dBm; noise 0 = o rádio não mede */
    int channel, band, width;      /* canal primário; banda 1 = 2,4 GHz, 2 = 5 GHz; largura 1/2/3 = 20/40/80 MHz */
    int tx_kbps;                   /* taxa de TX atual (relatório do firmware), kb/s; 0 = desconhecida */
    int security;                  /* WIFI_SEC_* */
    int phy;                       /* 1 11a, 2 11b, 3 11g, 4 11n, 5 11ac (os números do CWPHYMode) */
} gui_wifi_info_t;
typedef struct {
    char ssid[33], bssid[18];
    int rssi, channel, band;       /* banda 1 = 2,4 GHz, 2 = 5 GHz */
    int security;                  /* WIFI_SEC_* */
    int supported;                 /* o mOS sabe se conectar (aberta ou WPA2-PSK) */
} gui_wifi_net_t;
typedef struct {
    char ssid[33];
    char pass[64];                 /* "" = rede aberta */
} gui_wifi_join_t;
typedef struct {
    int state;                     /* 0 livre, 1 conectando, 2 pronto (ATT cru), 3 falhou */
    int mtu;
    char addr[18];
    char err[64];
    int role;                      /* 0 central (nós conectamos), 1 periférico (conectaram no nosso anúncio) */
    int advertising;
} gui_bt_link_t;

/* GUI_DRAG
 *   DG_BEGIN  (win, payload, bytes, mask)  começa uma sessão; devolve o número de sequência (> 0)
 *   DG_DATA   (out, cap)                   cópia do conteúdo do arrasto; devolve o tamanho total
 *   DG_STATUS (seq, op)                    o destino diz qual operação aceita onde o cursor está (0 = nenhuma)
 *   DG_FINISH (seq, op)                    o destino terminou de soltar (op 0 = falhou); a fonte recebe GEV_DRAG_END
 *   DG_CANCEL (seq)                        a fonte desiste do arrasto
 * Conteúdo: u32 ntipos; por tipo: u32 tlen, tipo UTF-8, u32 kind ('S' texto, 'D' dados, 'P' plist XML), u32 dlen, dados.
 * Eventos: GEV_DRAG_ENTER/MOVE/EXIT/DROP para a janela sob o cursor (x, y no conteúdo; w, h na tela; key = máscara
 * de operações da fonte; clicks = sequência); GEV_DRAG_SRC_MOVE e GEV_DRAG_END para a janela da fonte
 * (GEV_DRAG_END: key = operação feita). */
#define DG_BEGIN  0
#define DG_DATA   1
#define DG_STATUS 2
#define DG_FINISH 3
#define DG_CANCEL 4
#define GUI_DRAG_MAX (16u << 20)

/* GUI_IME
 *   IME_SHOW (win, buf, bytes, x | y << 32)  mostra a composição e os candidatos perto de (x, y) no conteúdo.
 *            buf: u32 selecionado, u32 n, u32 flags (1 = desenhar a composição: o cliente não mostra marked text),
 *            depois n+1 strings terminadas em 0 (a primeira é a composição).
 *   IME_HIDE (win)
 *   IME_SOURCE_GET () / IME_SOURCE_SET (índice)  fonte de entrada global (0 = teclado, 1 japonês, 2 chinês, 3 coreano) */
#define IME_SHOW 0
#define IME_HIDE 1
#define IME_SOURCE_GET 2
#define IME_SOURCE_SET 3
#define GUI_IME_MAX 8192

/* flags de janela */
#define GUI_WF_RESIZABLE 1
#define GUI_WF_NO_TITLE  2
/* NSWindowStyleMaskFullSizeContentView: o conteúdo ocupa a janela inteira (w x h é a janela toda) e o
 * window server só desenha os semáforos por cima; quem arrasta a janela é o app (GUI_WIN_FOCUS com
 * GUI_FOCUS_MOVE, de -[NSWindow performWindowDragWithEvent:]). */
#define GUI_WF_FULLSIZE  4
/* sem semáforos (FULLSIZE de janela sem moldura que esconde os botões padrão: o frame: false do Electron) */
#define GUI_WF_NO_TRAFFIC 8
/* NSWindow não opaca com fundo transparente: sem fundo, borda nem sombra; o alfa dos pixels do app vale */
#define GUI_WF_TRANSPARENT 16
/* a moldura pode ficar sobre a barra de menus (o app sobrescreve constrainFrameRect:toScreen: e não limita) */
#define GUI_WF_FREE_POS 32
/* GUI_WIN_FOCUS (id, GUI_FOCUS_MOVE): passa o arrasto do botão esquerdo, que está apertado sobre o
 * conteúdo dessa janela, para mover a janela. -EAGAIN se não há botão apertado nela. */
#define GUI_FOCUS_MOVE 0x4D4F5645
/* GUI_WIN_FOCUS (id, GUI_FOCUS_HIDE / GUI_FOCUS_SHOW): -[NSWindow orderOut:] esconde a janela sem destruí-la (conteúdo,
 * posição e o ícone do app no Dock ficam) e orderFront: a mostra de novo, na frente. */
#define GUI_FOCUS_HIDE 0x48494445
#define GUI_FOCUS_SHOW 0x53484F57
/* GUI_WIN_FOCUS (id, GUI_FOCUS_OWNER, dona): a janela passa a ficar sempre acima da dona (outra janela do mesmo processo;
 * 0 desfaz), como as filhas do Cocoa (-[NSWindow addChildWindow:ordered:]). Não muda o foco agora. */
#define GUI_FOCUS_OWNER 0x4F574E52
/* Janela que já está na tela (-[NSWindow setFrame:display:], setContentSize:, setMinSize:, setLevel:...). O retângulo é
 * sempre do conteúdo, em pontos (= pixels do GUI_WIN_CREATE): x, y do canto superior esquerdo, relativos ao canto superior
 * esquerdo do monitor principal (y conta do topo da tela, com a barra de menus).
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_FRAME, gui_frame_t *in)     move e redimensiona. w ou h <= 0 só move. Se o tamanho mudar,
 *                                                           volta um GEV_RESIZE com o novo tamanho, como no arrasto do usuário.
 *                                                           A barra de título não passa para baixo da barra de menus.
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_GETFRAME, gui_frame_t *out) lê o retângulo atual (depois de o usuário mover ou redimensionar).
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_LIMITS, gui_limits_t *in)   mínimo e máximo do conteúdo para o redimensionamento pelo
 *                                                           usuário e para o zoom/encaixe (0 = sem limite; mínimo real 160x90).
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_LEVEL, nível)               NSWindowLevel (0 normal, 3 flutuante, 8 modal, 25 status, 101
 *                                                           popup...). Nível maior fica sempre acima; a filha herda o nível
 *                                                           da dona se ele for maior. O foco não muda: dar o foco a uma janela
 *                                                           normal não a põe acima das flutuantes.
 * Todas devolvem 0, -MOS_EBADF (id) ou -MOS_EFAULT (ponteiro). */
#define GUI_FOCUS_FRAME    0x4652414D
#define GUI_FOCUS_GETFRAME 0x47465241
#define GUI_FOCUS_LIMITS   0x4C494D53
#define GUI_FOCUS_LEVEL    0x4C45564C
/* Cursor sobre o conteúdo da janela (-[NSCursor set], push/pop, hide/unhide, cursorRect):
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_CURSOR, forma)  forma GUI_CURSOR_* (mesma numeração do window server); GUI_CURSOR_HIDDEN
 *                                                esconde o cursor enquanto ele está sobre a janela. Vale na hora se o
 *                                                cursor já está sobre ela.
 *   GUI_WIN_FOCUS (id, GUI_FOCUS_CURSOR_IMAGE, gui_cursor_image_t *in)  cursor com imagem do app (NSCursor
 *                                                initWithImage:hotSpot:): ARGB não pré-multiplicado, até 32x32, ponto
 *                                                quente em pixels a partir do canto superior esquerdo (limitado a 16).
 * Devolvem 0, -MOS_EBADF, -MOS_EFAULT ou -MOS_EINVAL (forma ou tamanho fora do intervalo). */
#define GUI_FOCUS_CURSOR       0x43555253
#define GUI_FOCUS_CURSOR_IMAGE 0x43494D47
enum {
    GUI_CURSOR_ARROW, GUI_CURSOR_IBEAM, GUI_CURSOR_HAND, GUI_CURSOR_RESIZE_H, GUI_CURSOR_RESIZE_V, GUI_CURSOR_RESIZE_D,
    GUI_CURSOR_WAIT, GUI_CURSOR_RESIZE_D2, GUI_CURSOR_CROSS, GUI_CURSOR_MOVE, GUI_CURSOR_ZOOM_IN, GUI_CURSOR_ZOOM_OUT,
    GUI_CURSOR_GRAB, GUI_CURSOR_GRABBING, GUI_CURSOR_COPY, GUI_CURSOR_RESIZE_LEFT, GUI_CURSOR_RESIZE_RIGHT,
    GUI_CURSOR_RESIZE_UP, GUI_CURSOR_RESIZE_DOWN, GUI_CURSOR_RESIZE_COL, GUI_CURSOR_RESIZE_ROW,
    GUI_CURSOR_FORMS,       /* as outras formas do NSCursor (proibido, atalho, menu, sumir) vão como imagem */
    GUI_CURSOR_HIDDEN = -1
};
#define GUI_CURSOR_MAX 32
typedef struct { unsigned int w, h, hx, hy; unsigned int px[GUI_CURSOR_MAX * GUI_CURSOR_MAX]; } gui_cursor_image_t;
typedef struct { int x, y, w, h; } gui_frame_t;
typedef struct { int min_w, min_h, max_w, max_h; } gui_limits_t;

/* eventos */
enum { GEV_NONE, GEV_MOUSE_DOWN, GEV_MOUSE_UP, GEV_MOUSE_MOVE, GEV_RIGHT_DOWN, GEV_SCROLL,
       GEV_KEY_DOWN, GEV_CLOSE, GEV_RESIZE, GEV_FOCUS, GEV_QUIT, GEV_MENU,     /* GEV_MENU: key = ação */
       GEV_DRAG_ENTER, GEV_DRAG_MOVE, GEV_DRAG_EXIT, GEV_DRAG_DROP, GEV_DRAG_SRC_MOVE, GEV_DRAG_END,
       GEV_INPUT_SOURCE,    /* key = nova fonte de entrada (⌃Espaço troca) */
       GEV_KEY_UP,          /* tecla solta (mesmos campos de GEV_KEY_DOWN) */
       GEV_FLAGS,           /* só o modificador (Shift/Ctrl/Option/Command/Caps). key = GUI_KEY_*; mods já é o estado novo.
                             * O AppKit entrega flagsChanged: ao first responder, sem keyDown:/keyUp:. */
       GEV_STATUS };        /* clique num status item da barra. key = id do item. O menu, se houver, abre no window server
                             * e a escolha volta como GEV_MENU com a ação que o app registrou. */

typedef struct {
    unsigned int type, win;
    int x, y;               /* posição no conteúdo da janela */
    int buttons, clicks;    /* botões pressionados; 2 = duplo clique */
    int key;                /* tecla (ASCII ou KEY_* do mOS) */
    unsigned int mods;      /* MOD_SHIFT 1, CTRL 2, ALT 4, CMD 8 */
    int w, h;               /* GEV_RESIZE: novo tamanho; GEV_SCROLL: delta vertical em w, horizontal em h (positivo = direita) */
    char text[8];           /* caractere digitado (UTF-8) */
} gui_event_t;

typedef struct { int width, ascent, descent; } gui_metrics_t;
/* GUI_WIN_INFO: tamanho do conteúdo, foco e visibilidade da janela. GUI_SCREEN: w x h é a tela abaixo da barra de
 * menus, focused = 1 e visible = altura que o Dock reserva embaixo (2 com o Dock oculto; kernels antigos: 1). */
typedef struct { int w, h, focused, visible; } gui_wininfo_t;

/* comandos de desenho: cabeçalho {u32 op, u32 bytes} + carga; coordenadas em pixels do conteúdo */
enum {
    GC_CLEAR = 1,       /* u32 color */
    GC_FILL,            /* i32 x, y, w, h; u32 color */
    GC_RRECT,           /* f32 x, y, w, h, r; u32 color */
    GC_RRECT_STROKE,    /* f32 x, y, w, h, r, t; u32 color */
    GC_LINE,            /* f32 x0, y0, x1, y1, t; u32 color */
    GC_POLY,            /* u32 n; u32 color; f32 xy[2n]          preenchimento */
    GC_POLYLINE,        /* u32 n; u32 color; f32 t; f32 xy[2n]   contorno */
    GC_TEXT,            /* f32 x, baseline, size; u32 weight, color, bytes; char text[] */
    GC_CLIP,            /* i32 x, y, w, h */
    GC_UNCLIP,
    GC_GRAD,            /* i32 x, y, w, h; u32 top, bottom */
    GC_IMAGE,           /* i32 x, y, w, h; u32 pixels[w*h] (ARGB) */
    GC_COMP_FILL,       /* f32 x, y, w, h; u32 color (ARGB reto); u32 op (NSCompositingOperation) */
    GC_COMP_IMAGE,      /* i32 x, y, w, h; u32 op; u32 pixels[w*h] ARGB reto */
};

#define GUI_MAX_BATCH (512u << 10)

/* GUI_SET_MENU: u32 nmenus; por menu: u32 nlen, título; u32 nitems; por item:
 *   u32 action (0 = separador), u32 flags (1 desabilitado, 2 marcado), u32 nlen, rótulo, u32 klen, atalho.
 * Ações especiais vindas da barra: GUI_MENU_ABOUT, GUI_MENU_PREFS, GUI_MENU_HIDE. */
/* GUI_FONT: rdi = operação, rsi = peso (0 regular .. 3 bold).
 *   0 tabela: rdx = tag fourcc, r10 = buffer, r8 = capacidade. Devolve o tamanho (0 = não existe).
 *   1 cmap:   rdx = codepoint. Devolve o índice do glifo.
 *   2 avanço: rdx = glifo. Devolve unidades | (upem << 16).
 *   3 métricas: r10 = gui_font_metrics_t. Devolve 0.
 *   4 raster: r10 = gui_glyph_req_t (preenchida). Devolve w*h, ou 0 se o glifo é vazio.
 *   5 registrar: rdx = tamanho, r10 = bytes de uma fonte TrueType (glyf, até 8 MiB). Devolve o id da
 *     fonte (32 a 79), que serve de peso nas outras operações; o mesmo arquivo devolve o mesmo id.
 *     -EINVAL se a fonte não é TrueType válida ou não há mais vaga. */
#define GF_TABLE 0
#define GF_CMAP 1
#define GF_ADVANCE 2
#define GF_METRICS 3
#define GF_RASTER 4
#define GF_REGISTER 5
typedef struct { i32 upem, ascender, descender, nglyphs; } gui_font_metrics_t;
typedef struct {
    u32 weight, glyph;
    float size;
    u32 cap;
    u64 buf;                 /* alfa 8 bits, do chamador */
    i32 w, h, left, top;
} gui_glyph_req_t;

#define GUI_MENU_ABOUT 60001
#define GUI_MENU_PREFS 60002
#define GUI_MENU_HIDE  60003
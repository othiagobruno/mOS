/*
 * mOS — caso mínimo do MachPortRendezvous + handshake do canal Mojo (ChannelMac), fora do Electron.
 * Monta com monta.sh (Mach-O arm64 e x86_64). Roda igual no macOS do host e no mOS.
 *
 * Segue o que o Chromium faz entre o processo principal e um helper:
 *   pai:   bootstrap_check_in("local.mos.rzv.<pid>"); par Mojo como o base::apple::CreateMachPort (recepção e envio
 *          no mesmo nome, qlimit LARGE); entrada de memória (COPY_SEND) e uma porta extra (MOVE_SEND);
 *          posix_spawn do filho; atende o pedido 'mrzv' conferindo audit_token_to_pid == pid do filho e responde
 *          'MRZV' com 3 descritores (MOVE_RECEIVE do canal, COPY_SEND, MOVE_SEND), as chaves e 8 bytes de dados extras;
 *          depois faz o papel do ChannelMac com o envio: porta de recepção nova, pedido de nome morto no envio
 *          e handshake 'mjhs' (COPY_SEND remoto, MAKE_SEND local, só o header).
 *   filho: bootstrap_look_up do nome com getppid(); pedido 'mrzv' com MAKE_SEND_ONCE da mig_get_reply_port, SEND|RCV;
 *          confere a resposta; com a recepção do canal pede "sem remetentes" numa porta de notificação, vigia as
 *          duas por kevent64(EVFILT_MACHPORT) como o MessagePumpKqueue e recebe o handshake com o trailer de
 *          auditoria (msgh_size == 24, sem COMPLEX, remoto PORT_SEND); manda 'ping' ao pai pelo envio recebido.
 *   pai:   recebe 'ping' (audit pid == filho), responde 'pong' pelo canal; filho confere e sai com 0.
 * RZV_ORDEM=antes manda o handshake antes de atender o rendezvous (a porta viaja com a mensagem na fila);
 * o padrão (depois) manda depois da resposta, com o direito de receber ainda em trânsito ou já no filho.
 * Saída: linhas "rzv: ..." e, no fim, "rzv: PASS" ou "rzv: FALHA <passo>".
 */
#include <mach/mach.h>
#include <servers/bootstrap.h>
#include <bsm/libbsm.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/event.h>
#include <sys/wait.h>

extern char **environ;
#define ID_REQ  0x6d727a76   /* 'mrzv' */
#define ID_RESP 0x4d525a56   /* 'MRZV' */
#define ID_HS   0x6d6a6873   /* 'mjhs' */
#define ID_PING 0x70696e67
#define ID_PONG 0x706f6e67
#define RCV_AUDIT (MACH_RCV_TRAILER_TYPE(MACH_MSG_TRAILER_FORMAT_0) | MACH_RCV_TRAILER_ELEMENTS(MACH_RCV_TRAILER_AUDIT))

static const char *quem = "pai";
static int falha(const char *passo, kern_return_t kr) {
    printf("rzv: %s: FALHA %s (kr 0x%x)\n", quem, passo, kr);
    fflush(stdout);
    return 1;
}
static void diz(const char *s) { printf("rzv: %s: %s\n", quem, s); fflush(stdout); }

typedef struct {
    mach_msg_header_t h;
    mach_msg_body_t b;
    mach_msg_port_descriptor_t d[3];
    uint32_t chaves[3];
    uint64_t extra;          /* tamanho dos dados extras (0), como o servidor do Mac */
} resposta_t;
typedef struct { mach_msg_header_t h; uint32_t dado; } dado_t;
typedef union { mach_msg_header_t h; uint8_t b[512]; } buf_t;

static mach_msg_audit_trailer_t *trailer_de(buf_t *m) {
    return (mach_msg_audit_trailer_t *)(m->b + ((m->h.msgh_size + 3) & ~3u));
}

/* espera por kevent64 numa das portas (nível, sem MACH_RCV_MSG, como o MessagePumpKqueue) e devolve a pronta */
static mach_port_t espera(int kq, int segundos) {
    struct kevent64_s ev;
    struct timespec ts = {segundos, 0};
    int n = kevent64(kq, NULL, 0, &ev, 1, 0, &ts);
    if (n != 1 || ev.filter != EVFILT_MACHPORT) return MACH_PORT_NULL;
    return (mach_port_t)ev.ident;
}
static int vigia(int kq, mach_port_t p) {
    struct kevent64_s ev;
    EV_SET64(&ev, p, EVFILT_MACHPORT, EV_ADD, 0, 0, 0, 0, 0);
    return kevent64(kq, &ev, 1, NULL, 0, 0, NULL);
}

static int filho(void) {
    quem = "filho";
    char nome[128];
    snprintf(nome, sizeof nome, "local.mos.rzv.%d", (int)getppid());
    mach_port_t srv = MACH_PORT_NULL;
    kern_return_t kr = bootstrap_look_up(bootstrap_port, nome, &srv);
    if (kr) return falha("look_up", kr);
    diz("look_up ok");

    union { mach_msg_header_t h; resposta_t r; uint8_t b[512]; } m;
    memset(&m, 0, sizeof m);
    m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
    m.h.msgh_size = sizeof(mach_msg_header_t);
    m.h.msgh_remote_port = srv;
    m.h.msgh_local_port = mig_get_reply_port();
    m.h.msgh_id = ID_REQ;
    kr = mach_msg(&m.h, MACH_SEND_MSG | MACH_RCV_MSG | RCV_AUDIT, m.h.msgh_size, sizeof m, m.h.msgh_local_port,
                  MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
    if (kr) return falha("mach_msg do pedido", kr);
    if (m.h.msgh_id != ID_RESP) return falha("id da resposta", m.h.msgh_id);
    if (!(m.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || m.r.b.msgh_descriptor_count != 3) return falha("resposta sem 3 descritores", m.r.b.msgh_descriptor_count);
    if (m.h.msgh_size != sizeof(resposta_t)) return falha("msgh_size da resposta", m.h.msgh_size);
    static const int esperado[3] = {MACH_MSG_TYPE_PORT_RECEIVE, MACH_MSG_TYPE_PORT_SEND, MACH_MSG_TYPE_PORT_SEND};
    for (int i = 0; i < 3; i++) {
        if (m.r.d[i].type != MACH_MSG_PORT_DESCRIPTOR) return falha("tipo do descritor", i);
        if (m.r.d[i].disposition != esperado[i]) return falha("disposição do descritor", (i << 8) | m.r.d[i].disposition);
        if (!MACH_PORT_VALID(m.r.d[i].name)) return falha("nome do descritor", i);
    }
    if (m.r.chaves[0] != 'mojo' || m.r.chaves[2] != 'xtra') return falha("chaves", m.r.chaves[0]);
    mach_msg_audit_trailer_t *tr = (mach_msg_audit_trailer_t *)(m.b + m.h.msgh_size);
    if (tr->msgh_trailer_size < sizeof(mach_msg_audit_trailer_t)) return falha("trailer da resposta", tr->msgh_trailer_size);
    if (audit_token_to_pid(tr->msgh_audit) != getppid()) return falha("audit pid da resposta", audit_token_to_pid(tr->msgh_audit));
    mach_port_t canal = m.r.d[0].name, mem = m.r.d[1].name, xtra = m.r.d[2].name;
    diz("rendezvous ok: recepção do canal, memória e porta extra");
    mach_port_type_t t = 0;
    if ((kr = mach_port_type(mach_task_self(), canal, &t)) || !(t & MACH_PORT_TYPE_RECEIVE)) return falha("tipo do canal", kr ? kr : t);
    if ((kr = mach_port_type(mach_task_self(), mem, &t)) || !(t & MACH_PORT_TYPE_SEND)) return falha("tipo da memória", kr ? kr : t);
    if ((kr = mach_port_type(mach_task_self(), xtra, &t)) || !(t & MACH_PORT_TYPE_SEND)) return falha("tipo da extra", kr ? kr : t);

    /* ChannelMac, lado da recepção: notificação de sem-remetentes e vigia pelo kqueue */
    mach_port_t nport = MACH_PORT_NULL, prev = MACH_PORT_NULL;
    if ((kr = mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &nport))) return falha("porta de notificação", kr);
    if ((kr = mach_port_request_notification(mach_task_self(), canal, MACH_NOTIFY_NO_SENDERS, 0, nport,
                                             MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev))) return falha("pedido de sem-remetentes", kr);
    int kq = kqueue();
    if (kq < 0 || vigia(kq, canal) < 0 || vigia(kq, nport) < 0) return falha("kqueue", 0);
    mach_port_t pronta = espera(kq, 20);
    if (pronta == nport) return falha("sem-remetentes antes do handshake", 0);
    if (pronta != canal) return falha("kevent64 sem o handshake em 20 s", pronta);
    buf_t r;
    memset(&r, 0, sizeof r);
    kr = mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | RCV_AUDIT, 0, sizeof r, canal, 0, MACH_PORT_NULL);
    if (kr) return falha("recepção do handshake", kr);
    if (r.h.msgh_id != ID_HS) return falha("id do handshake", r.h.msgh_id);
    if (r.h.msgh_size != sizeof(mach_msg_header_t)) return falha("msgh_size do handshake", r.h.msgh_size);
    if (r.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) return falha("handshake COMPLEX", r.h.msgh_bits);
    if (MACH_MSGH_BITS_REMOTE(r.h.msgh_bits) != MACH_MSG_TYPE_PORT_SEND) return falha("bits remotos do handshake", r.h.msgh_bits);
    if (!MACH_PORT_VALID(r.h.msgh_remote_port)) return falha("porta remota do handshake", r.h.msgh_remote_port);
    if (audit_token_to_pid(trailer_de(&r)->msgh_audit) != getppid()) return falha("audit pid do handshake", audit_token_to_pid(trailer_de(&r)->msgh_audit));
    mach_port_t envio = r.h.msgh_remote_port;
    diz("handshake ok");

    dado_t d;
    memset(&d, 0, sizeof d);
    d.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
    d.h.msgh_size = sizeof d;
    d.h.msgh_remote_port = envio;
    d.h.msgh_id = ID_PING;
    d.dado = 0x1234;
    if ((kr = mach_msg(&d.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof d, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL))) return falha("envio do ping", kr);
    pronta = espera(kq, 20);
    if (pronta == nport) return falha("sem-remetentes antes do pong", 0);
    if (pronta != canal) return falha("kevent64 sem o pong em 20 s", pronta);
    memset(&r, 0, sizeof r);
    if ((kr = mach_msg(&r.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | RCV_AUDIT, 0, sizeof r, canal, 0, MACH_PORT_NULL))) return falha("recepção do pong", kr);
    if (r.h.msgh_id != ID_PONG || ((dado_t *)&r)->dado != 0x4321) return falha("pong", r.h.msgh_id);
    diz("pong ok");
    return 0;
}

static int pai(const char *argv0) {
    const char *ordem = getenv("RZV_ORDEM");
    int antes = ordem && !strcmp(ordem, "antes");
    task_t me = mach_task_self();
    char nome[128];
    snprintf(nome, sizeof nome, "local.mos.rzv.%d", (int)getpid());
    mach_port_t srv = MACH_PORT_NULL;
    kern_return_t kr = bootstrap_check_in(bootstrap_port, nome, &srv);
    if (kr) return falha("check_in", kr);
    diz(antes ? "check_in ok (handshake antes do rendezvous)" : "check_in ok (handshake depois do rendezvous)");

    /* par do canal: recepção + envio no mesmo nome (base::apple::CreateMachPort) */
    mach_port_t canal = MACH_PORT_NULL;
    if ((kr = mach_port_allocate(me, MACH_PORT_RIGHT_RECEIVE, &canal))) return falha("allocate do canal", kr);
    mach_port_limits_t lim = {MACH_PORT_QLIMIT_LARGE};
    if ((kr = mach_port_set_attributes(me, canal, MACH_PORT_LIMITS_INFO, (mach_port_info_t)&lim, MACH_PORT_LIMITS_INFO_COUNT))) return falha("qlimit", kr);
    if ((kr = mach_port_insert_right(me, canal, canal, MACH_MSG_TYPE_MAKE_SEND))) return falha("insert_right do canal", kr);
    /* memória compartilhada (COPY_SEND: o pai continua com ela) e porta extra (MOVE_SEND) */
    vm_address_t a = 0;
    if ((kr = vm_allocate(me, &a, 16384, VM_FLAGS_ANYWHERE))) return falha("vm_allocate", kr);
    memory_object_size_t tam = 16384;
    mach_port_t mem = MACH_PORT_NULL;
    if ((kr = mach_make_memory_entry_64(me, &tam, a, VM_PROT_READ | VM_PROT_WRITE, &mem, MACH_PORT_NULL))) return falha("memory_entry", kr);
    mach_port_t xtra = MACH_PORT_NULL;
    if ((kr = mach_port_allocate(me, MACH_PORT_RIGHT_RECEIVE, &xtra))) return falha("allocate da extra", kr);
    if ((kr = mach_port_insert_right(me, xtra, xtra, MACH_MSG_TYPE_MAKE_SEND))) return falha("insert_right da extra", kr);

    /* ChannelMac, lado do envio: recepção nova, nome morto no envio, handshake */
    mach_port_t meu = MACH_PORT_NULL, nport = MACH_PORT_NULL, prev = MACH_PORT_NULL;
    if ((kr = mach_port_allocate(me, MACH_PORT_RIGHT_RECEIVE, &meu))) return falha("allocate da recepção", kr);
    if ((kr = mach_port_allocate(me, MACH_PORT_RIGHT_RECEIVE, &nport))) return falha("allocate da notificação", kr);
    mach_msg_header_t hs;
    memset(&hs, 0, sizeof hs);
    hs.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND);
    hs.msgh_size = sizeof hs;
    hs.msgh_remote_port = canal;
    hs.msgh_local_port = meu;
    hs.msgh_id = ID_HS;
    if (antes) {
        if ((kr = mach_port_request_notification(me, canal, MACH_NOTIFY_DEAD_NAME, 0, nport, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev))) return falha("pedido de nome morto", kr);
        if ((kr = mach_msg(&hs, MACH_SEND_MSG, sizeof hs, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL))) return falha("envio do handshake", kr);
        diz("handshake enviado");
    }

    char *args[] = {(char *)argv0, "--filho", NULL};
    pid_t pid = 0;
    int e = posix_spawn(&pid, argv0, NULL, NULL, args, environ);
    if (e) return falha("posix_spawn", e);

    buf_t q;
    memset(&q, 0, sizeof q);
    kr = mach_msg(&q.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | RCV_AUDIT, 0, sizeof q, srv, 30000, MACH_PORT_NULL);
    if (kr) return falha("recepção do pedido", kr);
    if (q.h.msgh_id != ID_REQ) return falha("id do pedido", q.h.msgh_id);
    if (MACH_MSGH_BITS_REMOTE(q.h.msgh_bits) != MACH_MSG_TYPE_PORT_SEND_ONCE) return falha("resposta do pedido não é send-once", q.h.msgh_bits);
    int rp = audit_token_to_pid(trailer_de(&q)->msgh_audit);
    if (rp != pid) return falha("audit pid do pedido", rp);
    diz("pedido ok (audit pid do filho)");

    resposta_t r;
    memset(&r, 0, sizeof r);
    r.h.msgh_bits = MACH_MSGH_BITS_REMOTE(MACH_MSG_TYPE_MOVE_SEND_ONCE) | MACH_MSGH_BITS_COMPLEX;
    r.h.msgh_size = sizeof r;
    r.h.msgh_remote_port = q.h.msgh_remote_port;
    r.h.msgh_id = ID_RESP;
    r.b.msgh_descriptor_count = 3;
    mach_port_t nomes[3] = {canal, mem, xtra};
    int disp[3] = {MACH_MSG_TYPE_MOVE_RECEIVE, MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MOVE_SEND};
    for (int i = 0; i < 3; i++) {
        r.d[i].name = nomes[i];
        r.d[i].disposition = disp[i];
        r.d[i].type = MACH_MSG_PORT_DESCRIPTOR;
    }
    r.chaves[0] = 'mojo'; r.chaves[1] = 'shm0'; r.chaves[2] = 'xtra';
    if ((kr = mach_msg(&r.h, MACH_SEND_MSG, sizeof r, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL))) return falha("envio da resposta", kr);
    diz("resposta enviada");

    /* o pai continua com o envio do canal (o nome perdeu só a recepção) e com a memória */
    mach_port_type_t t = 0;
    if ((kr = mach_port_type(me, canal, &t)) || (t & MACH_PORT_TYPE_ALL_RIGHTS) != MACH_PORT_TYPE_SEND) return falha("tipo do canal depois do MOVE_RECEIVE", kr ? kr : t);
    if ((kr = mach_port_type(me, mem, &t)) || !(t & MACH_PORT_TYPE_SEND)) return falha("memória depois do COPY_SEND", kr ? kr : t);
    if (!antes) {
        if ((kr = mach_port_request_notification(me, canal, MACH_NOTIFY_DEAD_NAME, 0, nport, MACH_MSG_TYPE_MAKE_SEND_ONCE, &prev))) return falha("pedido de nome morto", kr);
        if ((kr = mach_msg(&hs, MACH_SEND_MSG, sizeof hs, 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL))) return falha("envio do handshake", kr);
        diz("handshake enviado");
    }

    int kq = kqueue();
    if (kq < 0 || vigia(kq, meu) < 0 || vigia(kq, nport) < 0) return falha("kqueue", 0);
    mach_port_t pronta = espera(kq, 25);
    if (pronta == nport) return falha("nome morto no envio do canal", 0);
    if (pronta != meu) return falha("kevent64 sem o ping em 25 s", pronta);
    buf_t p;
    memset(&p, 0, sizeof p);
    if ((kr = mach_msg(&p.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT | RCV_AUDIT, 0, sizeof p, meu, 0, MACH_PORT_NULL))) return falha("recepção do ping", kr);
    if (p.h.msgh_id != ID_PING || ((dado_t *)&p)->dado != 0x1234) return falha("ping", p.h.msgh_id);
    if (audit_token_to_pid(trailer_de(&p)->msgh_audit) != pid) return falha("audit pid do ping", audit_token_to_pid(trailer_de(&p)->msgh_audit));
    diz("ping ok");
    dado_t d;
    memset(&d, 0, sizeof d);
    d.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
    d.h.msgh_size = sizeof d;
    d.h.msgh_remote_port = canal;
    d.h.msgh_id = ID_PONG;
    d.dado = 0x4321;
    if ((kr = mach_msg(&d.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof d, 0, MACH_PORT_NULL, 0, MACH_PORT_NULL))) return falha("envio do pong", kr);

    int st = 0;
    if (waitpid(pid, &st, 0) != pid) return falha("waitpid", 0);
    if (!WIFEXITED(st) || WEXITSTATUS(st)) return falha("filho", st);
    /* o filho saiu: a recepção do canal morreu com ele, e o pai tem de ver o nome morto */
    pronta = espera(kq, 10);
    if (pronta != nport) return falha("sem aviso de nome morto depois do fim do filho", pronta);
    /* o aviso de nome morto leva uma referência do nome (XNU): o nome fica com 2 (a do envio que havia e a do aviso).
     * O ChannelMac solta a do aviso ao tratá-lo e o ScopedMachSendRight solta a outra; uma terceira dá KERN_INVALID_NAME. */
    buf_t nm;
    memset(&nm, 0, sizeof nm);
    if ((kr = mach_msg(&nm.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof nm, nport, 0, MACH_PORT_NULL))) return falha("recepção do aviso de nome morto", kr);
    mach_dead_name_notification_t *dn = (mach_dead_name_notification_t *)&nm;
    if (nm.h.msgh_id != MACH_NOTIFY_DEAD_NAME || dn->not_port != canal) return falha("aviso de nome morto", nm.h.msgh_id);
    if ((kr = mach_port_type(me, canal, &t)) || (t & MACH_PORT_TYPE_ALL_RIGHTS) != MACH_PORT_TYPE_DEAD_NAME) return falha("tipo do nome morto", kr ? kr : t);
    mach_port_urefs_t refs = 0;
    if ((kr = mach_port_get_refs(me, canal, MACH_PORT_RIGHT_DEAD_NAME, &refs)) || refs != 2) return falha("referências do nome morto (esperado 2)", kr ? kr : refs);
    diz("nome morto depois do fim do filho (2 referências)");
    if ((kr = mach_port_deallocate(me, canal))) return falha("deallocate do aviso de nome morto", kr);
    if ((kr = mach_port_deallocate(me, canal))) return falha("deallocate do nome morto", kr);
    if ((kr = mach_port_deallocate(me, canal)) != KERN_INVALID_NAME) return falha("terceiro deallocate do nome morto", kr);
    if ((kr = mach_port_deallocate(me, mem))) return falha("deallocate da memória", kr);
    printf("rzv: PASS\n");
    fflush(stdout);
    return 0;
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--filho")) return filho();
    char caminho[1024];
    uint32_t n = sizeof caminho;
    extern int _NSGetExecutablePath(char *, uint32_t *);
    const char *eu = _NSGetExecutablePath(caminho, &n) == 0 ? caminho : argv[0];
    return pai(eu);
}

/* mOS — Utilitário de Disco. Mostra os discos físicos e os volumes (partições) de cada um numa árvore e faz as operações
 * de disco do sistema:
 *   Apagar       disco inteiro: tabela GPT nova com um volume; volume: só o interior dele é formatado
 *   Partição     o disco inteiro em 1 a 4 volumes (GPT nova)
 *   Volume +/−   acrescenta uma partição num espaço livre da GPT / tira a entrada de uma partição (as outras não mudam)
 *   Primeiros Socorros  confere a tabela de partições (cabeçalhos, CRC, backup) e o sistema de arquivos do volume
 * Nada é gravado antes do botão da folha. A escrita é liberada só para o disco escolhido e revogada no fim
 * (storage_grant_write), e o disco de onde o mOS iniciou e o do volume do sistema nunca são alterados.
 * Formatos: "mOS (FAT32, inicializável)" cria a partição do tipo EFI que o instalador aceita como destino; "MS-DOS (FAT32)"
 * cria uma partição de dados comum. Também é aberto pelo instalador (disco_open_installer) por cima da tela dele. */
#include "kit.h"
#include "storage.h"
#include "partscan.h"
#include "origin.h"
#include "fs.h"

#define MIB (1ull << 20)
#define SB_W 250
#define TB_H 66

enum { NK_DISK, NK_VOL, NK_IMG };
typedef struct { int kind, disk, pi; vnode_t *vol; char name[64]; } dnode_ui_t;
enum { SH_NONE, SH_ERASE, SH_PART, SH_ADD, SH_DEL, SH_AID, SH_BUSY, SH_RESULT };
enum { OP_ERASE_DISK = 1, OP_ERASE_VOL, OP_PART, OP_ADD, OP_DEL, OP_AID };

static struct {
    window_t *w;
    bool installer;                  /* aberto pelo instalador */
    ptable_t *tab[16];
    bool open[16];
    dnode_ui_t n[96];
    int nn, sel;
    u64 scan_at;
    int sheet, op;
    char f_name[40];
    int f_fmt, f_nvol;
    float f_split, f_size;
    char res_title[96], res_log[900];
    bool res_ok;
} D;

/* ------------------------------------------------------------------ utilidades */
static void fmt_size(u64 b, char *o, usize n) {
    if (b >= 1000ull * 1000 * 1000) snprintf(o, n, "%llu,%02llu GB", b / 1000000000ull, (b % 1000000000ull) / 10000000ull);
    else if (b >= 1000ull * 1000) snprintf(o, n, "%llu,%llu MB", b / 1000000ull, (b % 1000000ull) / 100000ull);
    else snprintf(o, n, "%llu KB", b / 1000);
}
static void disk_short(int d, char *o, usize n) {
    snprintf(o, n, "%s", storage_disk_desc(d));
    char *pa = strstr(o, " (");
    if (pa && pa > o) *pa = 0;
}
static const char *conn_name(int d) {
    const char *nm = storage_disk_name(d);
    return !strncmp(nm, "nvme", 4) ? "PCI Express (NVMe)" : !strncmp(nm, "usb", 3) ? "USB" : "SATA";
}
static bool is_external(int d) { return !strncmp(storage_disk_name(d), "usb", 3); }
static u64 part_bytes(const part_t *p) { return (p->last - p->first + 1) * 512; }

/* por que o disco não pode ser alterado (NULL = pode) */
static const char *why_locked(int d) {
    blkdev_t *b = storage_disk(d);
    const origin_t *o = origin_get();
    if (!b) return "O disco não está mais conectado.";
    if (o->status == ORIGIN_TRUSTED && o->disk == d) return "É o disco de onde o mOS foi iniciado.";
    if (persist_disk_index() == d) return "Contém o volume do sistema em uso.";
    if (!blk_hw_writable(b)) return "O disco é somente leitura.";
    if (b->lbs && b->lbs != 512) return "Discos com setor de 4 KB ainda não são suportados.";
    if (b->size > (2048ull * 1024 * MIB) - 64 * MIB) return "Discos maiores que 2 TB ainda não são suportados.";
    return NULL;
}

/* volume de /Volumes montado a partir da partição [off, off+len) do disco d, ou NULL */
static vnode_t *mounted_at(int d, u64 off) {
    vnode_t *vols = vfs_lookup("/Volumes");
    for (vnode_t *c = vols && vols->dir ? vols->child : NULL; c; c = c->next) {
        if (!vfs_is_volume(c) || !c->ext) continue;
        dmount_t *m = ((dnode_t *)c->ext)->mnt;
        if (!m || !m->dev) continue;
        u64 base = 0;
        blkdev_t *r = m->dev;
        while (r->parent) { base += r->base; r = r->parent; }
        if (r == storage_disk(d) && base == off) return c;
    }
    return NULL;
}
static bool is_image(vnode_t *c) {
    if (!c->ext) return false;
    dmount_t *m = ((dnode_t *)c->ext)->mnt;
    if (!m || !m->dev) return true;
    blkdev_t *r = m->dev;
    while (r->parent) r = r->parent;
    return storage_disk_index(r) < 0;
}

static void rescan(void) {
    for (int i = 0; i < 16; i++) { kfree(D.tab[i]); D.tab[i] = NULL; }
    int keep_kind = D.nn ? D.n[D.sel].kind : -1, keep_disk = D.nn ? D.n[D.sel].disk : -1, keep_pi = D.nn ? D.n[D.sel].pi : -1;
    D.nn = 0;
    for (int pass = 0; pass < 2; pass++)          /* internos primeiro, depois externos */
        for (int d = 0; d < storage_disk_count() && d < 16; d++) {
            if (is_external(d) != (pass == 1)) continue;
            if (!D.tab[d]) {
                ptable_t *t = kmalloc(sizeof *t);
                if (t && partscan(storage_disk(d), t)) D.tab[d] = t;
                else kfree(t);
            }
            if (D.nn >= 94) break;
            dnode_ui_t *x = &D.n[D.nn++];
            memset(x, 0, sizeof *x);
            x->kind = NK_DISK; x->disk = d; x->pi = -1;
            disk_short(d, x->name, sizeof x->name);
            ptable_t *t = D.tab[d];
            if (!t || !D.open[d]) continue;
            for (int i = 0; i < t->n && D.nn < 94; i++) {
                x = &D.n[D.nn++];
                memset(x, 0, sizeof *x);
                x->kind = NK_VOL; x->disk = d; x->pi = i;
                x->vol = mounted_at(d, t->p[i].first * 512);
                /* o nome da GPT é o que o usuário digitou; o rótulo FAT (pasta em /Volumes) é maiúsculo e curto */
                if (t->p[i].name[0]) snprintf(x->name, sizeof x->name, "%s", t->p[i].name);
                else if (x->vol) snprintf(x->name, sizeof x->name, "%s", x->vol->name);
                else snprintf(x->name, sizeof x->name, "Volume %d", t->p[i].number);
            }
        }
    vnode_t *vols = vfs_lookup("/Volumes");
    for (vnode_t *c = vols && vols->dir ? vols->child : NULL; c && D.nn < 96; c = c->next) {
        if (!vfs_is_volume(c) || !is_image(c)) continue;
        dnode_ui_t *x = &D.n[D.nn++];
        memset(x, 0, sizeof *x);
        x->kind = NK_IMG; x->disk = -1; x->pi = -1; x->vol = c;
        snprintf(x->name, sizeof x->name, "%s", c->name);
    }
    D.sel = 0;
    for (int i = 0; i < D.nn; i++)
        if (D.n[i].kind == keep_kind && D.n[i].disk == keep_disk && D.n[i].pi == keep_pi) { D.sel = i; break; }
    D.scan_at = timer_ticks();
}

/* ------------------------------------------------------------------ glifos (traço, desenho próprio) */
static void g_drive(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 16.0f;
    gfx_round_rect_stroke(s, x + 1 * u, y + 5 * u, 14 * u, 7 * u, 2 * u, MAX(1.0f, 1.3f * u), c);
    gfx_line(s, x + 3 * u, y + 5 * u, x + 4.5f * u, y + 2.5f * u, MAX(1.0f, 1.3f * u), c);
    gfx_line(s, x + 13 * u, y + 5 * u, x + 11.5f * u, y + 2.5f * u, MAX(1.0f, 1.3f * u), c);
    gfx_line(s, x + 4.5f * u, y + 2.5f * u, x + 11.5f * u, y + 2.5f * u, MAX(1.0f, 1.3f * u), c);
    for (int i = 0; i < 4; i++) gfx_fill(s, (int)(x + (4 + i * 2) * u), (int)(y + 9.5f * u), MAX(1, (int)u), MAX(1, (int)(1.2f * u)), c);
}
static void g_volume(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 16.0f;
    gfx_round_rect_stroke(s, x + 1.5f * u, y + 6 * u, 13 * u, 6 * u, 2 * u, MAX(1.0f, 1.2f * u), c);
    gfx_line(s, x + 3 * u, y + 6 * u, x + 4.5f * u, y + 3.5f * u, MAX(1.0f, 1.2f * u), c);
    gfx_line(s, x + 13 * u, y + 6 * u, x + 11.5f * u, y + 3.5f * u, MAX(1.0f, 1.2f * u), c);
    gfx_line(s, x + 4.5f * u, y + 3.5f * u, x + 11.5f * u, y + 3.5f * u, MAX(1.0f, 1.2f * u), c);
    gfx_circle(s, x + 12 * u, y + 9 * u, 0.9f * u, c);
}
static void g_image(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 16.0f;
    gfx_round_rect_stroke(s, x + 2 * u, y + 2 * u, 12 * u, 12 * u, 2.5f * u, MAX(1.0f, 1.2f * u), c);
    gfx_circle_stroke(s, x + 8 * u, y + 8 * u, 3 * u, MAX(1.0f, 1.2f * u), c);
}
static void g_stetho(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 20.0f, t = MAX(1.2f, 1.6f * u);
    gfx_ring_arc(s, x + 7 * u, y + 7 * u, 4.5f * u, t, 0.5f * PI_F, 1.5f * PI_F, c);
    gfx_line(s, x + 2.5f * u, y + 7 * u, x + 2.5f * u, y + 2 * u, t, c);
    gfx_line(s, x + 11.5f * u, y + 7 * u, x + 11.5f * u, y + 2 * u, t, c);
    gfx_line(s, x + 7 * u, y + 11.5f * u, x + 7 * u, y + 14 * u, t, c);
    gfx_ring_arc(s, x + 11 * u, y + 14 * u, 4 * u, t, 1.0f * PI_F, 1.5f * PI_F, c);
    gfx_circle_stroke(s, x + 15 * u, y + 13 * u, 2.4f * u, t, c);
}
static void g_pie(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 20.0f, t = MAX(1.2f, 1.6f * u);
    gfx_circle_stroke(s, x + 10 * u, y + 10 * u, 8 * u, t, c);
    gfx_line(s, x + 10 * u, y + 10 * u, x + 10 * u, y + 2 * u, t, c);
    gfx_line(s, x + 10 * u, y + 10 * u, x + 16 * u, y + 15 * u, t, c);
}
static void g_erase(surface_t *s, int x, int y, int sz, u32 c) {
    float u = sz / 20.0f, t = MAX(1.2f, 1.6f * u);
    gfx_round_rect_stroke(s, x + 1 * u, y + 7 * u, 18 * u, 8 * u, 2.5f * u, t, c);
    gfx_line(s, x + 3 * u, y + 7 * u, x + 5 * u, y + 3.5f * u, t, c);
    gfx_line(s, x + 17 * u, y + 7 * u, x + 15 * u, y + 3.5f * u, t, c);
    gfx_line(s, x + 5 * u, y + 3.5f * u, x + 15 * u, y + 3.5f * u, t, c);
    gfx_circle(s, x + 5 * u, y + 15 * u, 4 * u, c);
    gfx_line(s, x + 3.4f * u, y + 13.4f * u, x + 6.6f * u, y + 16.6f * u, t, RGB(255, 255, 255));
    gfx_line(s, x + 6.6f * u, y + 13.4f * u, x + 3.4f * u, y + 16.6f * u, t, RGB(255, 255, 255));
}

/* botão da barra de ferramentas: cápsula com o glifo e o rótulo embaixo (como no macOS) */
static bool tb_button(ui_t *u, int id, int cx, int w, glyph_fn g, int gsz, const char *label, bool en) {
    rect_t r = rect_make(cx - w / 2, 8, w, 36);
    bool hov = en && ui_hit(u, r), down = hov && u->down;
    gfx_shadow(u->s, r.x, r.y, r.w, r.h, 18, 4, T.dark ? 60 : 22, 1);
    gfx_round_rect(u->s, r.x, r.y, r.w, r.h, 18, down ? (T.dark ? RGB(80, 80, 86) : RGB(224, 224, 228)) : hov ? (T.dark ? RGB(70, 70, 76) : RGB(244, 244, 246)) : (T.dark ? RGB(58, 58, 64) : RGB(255, 255, 255)));
    gfx_round_rect_stroke(u->s, r.x, r.y, r.w, r.h, 18, 1, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 22));
    u32 c = en ? T.text : T.text3;
    if (g) g(u->s, cx - gsz / 2, r.y + (r.h - gsz) / 2, gsz, c);
    text_draw_center(u->s, font_get(FONT_REGULAR), 11.5f, rect_make(cx - 50, 47, 100, 16), en ? T.text2 : T.text3, label);
    return en && ui_clicked(u, id, r);
}

/* folha como a do macOS: desce da barra de ferramentas sem escurecer a janela (escurecer só o conteúdo deixava a
 * faixa do cabeçalho, que é do WM, mais clara que o resto); bloqueia o que está embaixo como a ui_sheet */
static rect_t dk_sheet(ui_t *u, int w, int h, int top) {
    rect_t r = rect_make((u->cw - w) / 2, top, w, h);
    gfx_shadow(u->s, r.x, r.y, r.w, r.h, 18, 30, T.dark ? 160 : 70, 10);
    gfx_round_rect(u->s, r.x - 0.5f, r.y - 0.5f, r.w + 1, r.h + 1, 18.5f, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 30));
    gfx_round_rect(u->s, r.x, r.y, r.w, r.h, 18, T.dark ? RGB(40, 40, 44) : RGB(255, 255, 255));
    u->modal_next = rect_make(0, 0, u->cw, u->ch);
    u->in_overlay = true;
    return r;
}

/* ------------------------------------------------------------------ operações */
static blkdev_t *op_disk;
static void grant(int d) { op_disk = storage_disk(d); storage_grant_write(op_disk, 0, op_disk->size); }
static void ungrant(void) { if (op_disk) { blk_flush(op_disk); storage_revoke_write(op_disk, 0, op_disk->size); } op_disk = NULL; }

/* tira de /Volumes os volumes deste disco (antes de mexer na tabela); false se algum não saiu */
static bool unmount_disk(int d, u64 off_only) {
    bool ok = true;
    for (int tries = 0; tries < 64; tries++) {
        vnode_t *found = NULL;
        vnode_t *vols = vfs_lookup("/Volumes");
        for (vnode_t *c = vols && vols->dir ? vols->child : NULL; c && !found; c = c->next) {
            if (!vfs_is_volume(c) || !c->ext) continue;
            dmount_t *m = ((dnode_t *)c->ext)->mnt;
            if (!m || !m->dev) continue;
            u64 base = 0;
            blkdev_t *r = m->dev;
            while (r->parent) { base += r->base; r = r->parent; }
            if (r == storage_disk(d) && (off_only == ~0ull || base == off_only)) found = c;
        }
        if (!found) break;
        if (!vfs_eject(found)) { ok = false; break; }
    }
    return ok;
}
static void remount_disk(int d) {
    unmount_disk(d, ~0ull);
    dmount_t *before = dfs_mounts();
    if (dfs_mount_disk(storage_disk(d), storage_disk_name(d))) dfs_publish_new(before);
}

/* rótulo FAT: até 11 caracteres ASCII maiúsculos */
static void fat_label_of(const char *name, char *o) {
    int k = 0;
    for (const char *p = name; *p && k < 11; p++) {
        char c = *p;
        if ((u8)c >= 0x80) { c = '_'; while ((u8)p[1] >= 0x80 && ((u8)p[1] & 0xC0) == 0x80) p++; }
        if (c >= 'a' && c <= 'z') c -= 32;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_')) c = '_';
        o[k++] = c;
    }
    while (k && o[k - 1] == ' ') k--;
    if (!k) { memcpy(o, "SEM TITULO", 10); k = 10; }
    o[k] = 0;
}
/* nome na GPT: ASCII (a entrada guarda UTF-16; acentos viram o caractere sem acento mais próximo... ou '_') */
static void gpt_name_of(const char *name, char *o) {
    int k = 0;
    for (const char *p = name; *p && k < 35; p++) {
        if ((u8)*p >= 0x80) { o[k++] = '_'; while (((u8)p[1] & 0xC0) == 0x80) p++; }
        else o[k++] = *p;
    }
    o[k] = 0;
}

static bool format_range(int d, u64 first, u64 last, const char *name) {
    char lab[12];
    fat_label_of(name, lab);
    blkdev_t *sl = blk_slice(storage_disk(d), first * 512, (last - first + 1) * 512);
    if (!sl) return false;
    bool ok = fat_format(sl, lab);
    blk_release(sl);
    return ok;
}
/* primeiro e último setor usáveis, alinhados a 1 MiB */
static void usable(int d, u64 *first, u64 *last) {
    u64 nsec = storage_disk(d)->size / 512;
    *first = 2048;
    *last = (nsec - 33) / 2048 * 2048 - 1;
}

static int logf_(char *o, int at, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(o + at, sizeof D.res_log - at, fmt, ap);
    va_end(ap);
    return at + MAX(0, n);
}

static void run_op(void) {
    dnode_ui_t *x = &D.n[D.sel];
    int d = x->disk, o = 0;
    char *L = D.res_log;
    L[0] = 0;
    D.res_ok = false;
    ptable_t *t = d >= 0 ? D.tab[d] : NULL;
    const char *lk = d >= 0 ? why_locked(d) : NULL;
    char dn[64];
    if (d >= 0) disk_short(d, dn, sizeof dn);
    if (D.op != OP_AID && lk) { snprintf(D.res_title, sizeof D.res_title, "Não foi possível concluir"); o = logf_(L, o, "%s\n", lk); goto done; }
    switch (D.op) {
    case OP_ERASE_DISK: case OP_PART: {
        int n = D.op == OP_PART ? D.f_nvol : 1;
        snprintf(D.res_title, sizeof D.res_title, "%s \xE2\x80\x9C%s\xE2\x80\x9D", D.op == OP_PART ? "Particionando" : "Apagando", dn);
        o = logf_(L, o, "Desmontando os volumes de \xE2\x80\x9C%s\xE2\x80\x9D…\n", dn);
        if (!unmount_disk(d, ~0ull)) { o = logf_(L, o, "Um volume do disco não pôde ser desmontado.\n"); goto done; }
        u64 f, l;
        usable(d, &f, &l);
        u64 tot = l - f + 1, a = 2048, sizes[4];
        if (n == 1) sizes[0] = tot;
        else if (n == 2) {
            u64 s0 = (u64)(tot * D.f_split) / a * a, minv = 64 * MIB / 512;
            s0 = CLAMP(s0, minv, tot - minv);
            sizes[0] = s0; sizes[1] = tot - s0;
        } else { for (int i = 0; i < n; i++) sizes[i] = tot / n / a * a; sizes[n - 1] = tot - sizes[0] * (n - 1); }
        gpt_new_t p[4];
        char names[4][40], gn[4][40];
        u64 at = f;
        for (int i = 0; i < n; i++) {
            if (i == 0) snprintf(names[i], 40, "%s", D.f_name[0] ? D.f_name : "Sem Título");
            else if (i == 1) snprintf(names[i], 40, "Dados");
            else snprintf(names[i], 40, "Dados %d", i);
            gpt_name_of(names[i], gn[i]);
            p[i].first = at; p[i].last = at + sizes[i] - 1;
            p[i].type = (i == 0 && D.f_fmt == 0) ? GPT_TYPE_ESP : GPT_TYPE_DATA;
            p[i].name = gn[i];
            at += sizes[i];
        }
        grant(d);
        o = logf_(L, o, "Criando a tabela de partições (Mapa de Partição GUID)…\n");
        if (!gpt_create(storage_disk(d), p, n)) { o = logf_(L, o, "Não foi possível gravar a tabela de partições.\n"); ungrant(); goto done; }
        for (int i = 0; i < n; i++) {
            char sz[32];
            fmt_size(sizes[i] * 512, sz, sizeof sz);
            o = logf_(L, o, "Formatando \xE2\x80\x9C%s\xE2\x80\x9D (%s, %s)…\n", names[i], i == 0 && D.f_fmt == 0 ? "mOS, FAT32" : "MS-DOS FAT32", sz);
            if (!format_range(d, p[i].first, p[i].last, names[i])) { o = logf_(L, o, "Falha ao formatar o volume.\n"); ungrant(); goto done; }
        }
        ungrant();
        D.open[d] = true;
        remount_disk(d);
        o = logf_(L, o, "\nOperação concluída com êxito.\n");
        D.res_ok = true;
        break;
    }
    case OP_ERASE_VOL: {
        const part_t *pp = &t->p[x->pi];
        snprintf(D.res_title, sizeof D.res_title, "Apagando \xE2\x80\x9C%s\xE2\x80\x9D", x->name);
        if (pp->fs == FSK_NTFS || pp->fs == FSK_BITLOCKER || pp->fs == FSK_APFS || pp->fs == FSK_HFS)
            o = logf_(L, o, "O conteúdo anterior (%s) será substituído.\n", part_fs_name(pp->fs));
        o = logf_(L, o, "Desmontando \xE2\x80\x9C%s\xE2\x80\x9D…\n", x->name);
        if (!unmount_disk(d, pp->first * 512)) { o = logf_(L, o, "O volume não pôde ser desmontado.\n"); goto done; }
        grant(d);
        o = logf_(L, o, "Formatando como %s…\n", pp->esp ? "mOS (FAT32, inicializável)" : "MS-DOS (FAT32)");
        bool ok = format_range(d, pp->first, pp->last, D.f_name[0] ? D.f_name : "Sem Título");
        ungrant();
        remount_disk(d);
        if (!ok) { o = logf_(L, o, "Falha ao formatar o volume.\n"); goto done; }
        o = logf_(L, o, "\nOperação concluída com êxito.\n");
        D.res_ok = true;
        break;
    }
    case OP_ADD: {
        snprintf(D.res_title, sizeof D.res_title, "Adicionando um volume a \xE2\x80\x9C%s\xE2\x80\x9D", dn);
        gap_t gs[8];
        int ng = t && t->kind == PT_GPT ? part_free_gaps(t, gs, 8, 64 * MIB / 512) : 0;
        if (!ng) { o = logf_(L, o, "Não há espaço livre (64 MB ou mais) numa tabela GPT neste disco.\n"); goto done; }
        int bi = 0;
        for (int i = 1; i < ng; i++) if (gs[i].last - gs[i].first > gs[bi].last - gs[bi].first) bi = i;
        u64 cap = gs[bi].last - gs[bi].first + 1, want = (u64)(cap * D.f_size) / 2048 * 2048;
        want = CLAMP(want, 64 * MIB / 512, cap);
        char gn[40];
        gpt_name_of(D.f_name[0] ? D.f_name : "Sem Título", gn);
        gpt_new_t np = {gs[bi].first, gs[bi].first + want - 1, D.f_fmt == 0 ? GPT_TYPE_ESP : GPT_TYPE_DATA, gn};
        int num = 0;
        grant(d);
        o = logf_(L, o, "Acrescentando a partição na tabela (as outras não mudam)…\n");
        if (!gpt_add_partition(storage_disk(d), &np, &num)) { o = logf_(L, o, "Não foi possível acrescentar a partição.\n"); ungrant(); goto done; }
        o = logf_(L, o, "Formatando \xE2\x80\x9C%s\xE2\x80\x9D…\n", D.f_name[0] ? D.f_name : "Sem Título");
        bool ok = format_range(d, np.first, np.last, D.f_name[0] ? D.f_name : "Sem Título");
        ungrant();
        remount_disk(d);
        if (!ok) { o = logf_(L, o, "Falha ao formatar o volume.\n"); goto done; }
        o = logf_(L, o, "\nOperação concluída com êxito.\n");
        D.res_ok = true;
        break;
    }
    case OP_DEL: {
        const part_t *pp = &t->p[x->pi];
        snprintf(D.res_title, sizeof D.res_title, "Apagando o volume \xE2\x80\x9C%s\xE2\x80\x9D", x->name);
        if (!unmount_disk(d, pp->first * 512)) { o = logf_(L, o, "O volume não pôde ser desmontado.\n"); goto done; }
        grant(d);
        bool ok = gpt_delete_partition(storage_disk(d), pp->number);
        ungrant();
        remount_disk(d);
        if (!ok) { o = logf_(L, o, "Não foi possível alterar a tabela de partições (ela precisa ser GPT válida).\n"); goto done; }
        o = logf_(L, o, "A partição %d saiu da tabela. O espaço dela ficou livre.\n\nOperação concluída com êxito.\n", pp->number);
        D.res_ok = true;
        break;
    }
    case OP_AID: {
        snprintf(D.res_title, sizeof D.res_title, "Primeiros Socorros em \xE2\x80\x9C%s\xE2\x80\x9D", x->name);
        bool bad = false;
        if (x->kind == NK_IMG) {
            o = logf_(L, o, "Verificando a imagem de disco montada…\n%s.\n", vfs_is_volume(x->vol) ? "O volume responde" : "O volume não responde");
            bad = !vfs_is_volume(x->vol);
        } else {
            ptable_t *nt = kmalloc(sizeof *nt);
            if (!nt || !partscan(storage_disk(d), nt)) { o = logf_(L, o, "Erro de leitura no disco.\n"); kfree(nt); bad = true; goto aid_end; }
            o = logf_(L, o, "Verificando a tabela de partições…\n");
            if (nt->kind == PT_BAD) { o = logf_(L, o, "Tabela inconsistente: %s\n", nt->err); bad = true; }
            else if (nt->kind == PT_GPT) o = logf_(L, o, "Mapa de Partição GUID: cabeçalho primário e entradas conferem (CRC32).\nCabeçalho de backup: %s.\n", nt->backup_ok ? "válido e no fim do disco" : "AUSENTE ou inconsistente"), bad |= !nt->backup_ok;
            else if (nt->kind == PT_MBR) o = logf_(L, o, "Mapa de partição MBR (sem verificação de integridade no formato).\n");
            else o = logf_(L, o, "O disco não tem tabela de partições.\n");
            o = logf_(L, o, "%d partição(ões) encontrada(s).\n", nt->n);
            if (x->kind == NK_VOL && x->pi < nt->n) {
                const part_t *pp = &nt->p[x->pi];
                o = logf_(L, o, "\nVerificando o sistema de arquivos (%s)…\n", part_fs_name(pp->fs));
                if (pp->fs == FSK_FAT) {
                    blkdev_t *sl = blk_slice(storage_disk(d), pp->first * 512, part_bytes(pp));
                    fatfs_t *fs = sl ? fat_mount(sl) : NULL;
                    if (fs) {
                        u64 tb = 0, fb = 0;
                        char a[32], b[32];
                        bool sp = fat_space(fs, &tb, &fb);
                        fmt_size(tb, a, sizeof a);
                        fmt_size(fb, b, sizeof b);
                        o = logf_(L, o, "FAT%d \xE2\x80\x9C%s\xE2\x80\x9D: setor de inicialização válido.\n", fat_type(fs), fat_label(fs));
                        if (sp) o = logf_(L, o, "Tamanho %s, livre %s (tabela de alocação lida inteira).\n", a, b);
                        fat_unmount(fs);
                    } else { o = logf_(L, o, "O setor de inicialização FAT não é válido.\n"); bad = true; }
                    if (sl) blk_release(sl);
                } else if (pp->fs == FSK_EMPTY) o = logf_(L, o, "O volume está vazio (não formatado).\n");
                else o = logf_(L, o, "Formato %s: só a leitura é suportada; a estrutura não foi verificada.\n", part_fs_name(pp->fs));
            }
            kfree(nt);
        }
    aid_end:
        o = logf_(L, o, bad ? "\nForam encontrados problemas. Apague o volume para recriá-lo.\n" : "\nA operação foi concluída com êxito.\n");
        D.res_ok = !bad;
        break;
    }
    }
done:
    if (D.op != OP_AID && D.res_ok) kprintf("disco: %s — ok\n", D.res_title);
    else if (D.op != OP_AID) kprintf("disco: %s — falhou\n", D.res_title);
    D.op = 0;
    D.sheet = SH_RESULT;
    rescan();
}

/* ------------------------------------------------------------------ folhas */
static const char *fmt_items[] = {"mOS (FAT32, inicializável)", "MS-DOS (FAT32)"};
static const u32 vol_cols[4] = {RGB(30, 150, 250), RGB(90, 190, 110), RGB(245, 160, 50), RGB(170, 110, 220)};

static void sheet_buttons(ui_t *u, rect_t p, const char *ok_label, bool ok_en, bool destructive) {
    int y = p.y + p.h - 46;
    if (ui_button_style(u, UI_ID, rect_make(p.x + p.w - 20 - 110, y, 110, 30), ok_label, (destructive ? BTN_FILLED : BTN_FILLED) | BTN_DEFAULT, ok_en, NULL)) {
        D.sheet = SH_BUSY; u->repaint = true;
    }
    if (ui_button_style(u, UI_ID, rect_make(p.x + p.w - 20 - 110 - 10 - 100, y, 100, 30), "Cancelar", BTN_GRAY, true, NULL) || u->key == KEY_ESC) {
        D.sheet = SH_NONE; D.op = 0;
    }
}
static void sheet_head(ui_t *u, rect_t p, const char *title, const char *text) {
    icon_disk(u->s, p.x + 20, p.y + 20, 56);
    text_draw_ellipsis(u->s, font_get(FONT_BOLD), 14, p.x + 92, p.y + 38, p.w - 112, T.text, title);
    text_wrap(u->s, font_get(FONT_REGULAR), 12.5f, rect_make(p.x + 92, p.y + 48, p.w - 112, 60), 17, T.text2, text, true);
}
static void row_label(ui_t *u, rect_t p, int y, const char *l) {
    int w = text_width(font_get(FONT_REGULAR), 13, l);
    text_draw(u->s, font_get(FONT_REGULAR), 13, p.x + 150 - w, y + 19, T.text, l);
}

static void pie(surface_t *s, float cx, float cy, float r, const u64 *v, int n, u64 tot) {
    float a = 0;
    for (int i = 0; i < n; i++) {
        float da = 2 * PI_F * (float)v[i] / (float)tot;
        int steps = MAX(2, (int)(da * 24));
        float xy[2 * 80];
        int k = 0;
        xy[k++] = cx; xy[k++] = cy;
        for (int j = 0; j <= steps && k < 158; j++) {
            float t = a + da * j / steps;
            xy[k++] = cx + r * fsin(t); xy[k++] = cy - r * fcos(t);
        }
        gfx_polygon(s, xy, k / 2, vol_cols[i % 4]);
        a += da;
    }
    for (int i = 0; i < n && n > 1; i++) {   /* divisórias brancas */
        float t = 0;
        for (int j = 0; j < i; j++) t += 2 * PI_F * (float)v[j] / (float)tot;
        gfx_line(s, cx, cy, cx + r * fsin(t), cy - r * fcos(t), 2, RGB(255, 255, 255));
    }
    gfx_circle_stroke(s, cx, cy, r, 1, RGBA(0, 0, 0, 40));
}

static void paint_sheet(ui_t *u) {
    dnode_ui_t *x = &D.n[D.sel];
    int d = x->disk;
    char t[400], dn[64], sz[32];
    if (d >= 0) disk_short(d, dn, sizeof dn);
    const char *lk = d >= 0 ? why_locked(d) : NULL;
    switch (D.sheet) {
    case SH_ERASE: {
        bool disk = x->kind == NK_DISK;
        rect_t p = dk_sheet(u, 500, disk ? 268 : 232, TB_H);
        snprintf(t, sizeof t, "Apagar \xE2\x80\x9C%s\xE2\x80\x9D vai excluir permanentemente todos os dados armazenados nele. Não é possível desfazer esta ação.", disk ? dn : x->name);
        char ti[120];
        snprintf(ti, sizeof ti, "Apagar \xE2\x80\x9C%s\xE2\x80\x9D?", disk ? dn : x->name);
        sheet_head(u, p, ti, t);
        int y = p.y + 112;
        row_label(u, p, y, "Nome:");
        ui_textfield(u, UI_ID, rect_make(p.x + 160, y, p.w - 180, 28), D.f_name, sizeof D.f_name, "Sem Título");
        y += 38;
        row_label(u, p, y, "Formato:");
        if (disk) D.f_fmt = ui_popup(u, UI_ID, rect_make(p.x + 160, y, p.w - 180, 28), fmt_items, 2, D.f_fmt);
        else text_draw(u->s, font_get(FONT_REGULAR), 13, p.x + 160, y + 19, T.text2, fmt_items[D.tab[d]->p[x->pi].esp ? 0 : 1]);
        y += 38;
        if (disk) {
            row_label(u, p, y, "Esquema:");
            static const char *sch[] = {"Mapa de Partição GUID"};
            ui_popup(u, UI_ID, rect_make(p.x + 160, y, p.w - 180, 28), sch, 1, 0);
        }
        if (lk) text_draw_ellipsis(u->s, font_get(FONT_MEDIUM), 12, p.x + 20, p.y + p.h - 26, p.w - 270, RGB(220, 70, 60), lk);
        D.op = disk ? OP_ERASE_DISK : OP_ERASE_VOL;
        sheet_buttons(u, p, "Apagar", !lk, true);
        break;
    }
    case SH_PART: {
        rect_t p = dk_sheet(u, 640, 400, TB_H);
        snprintf(t, sizeof t, "Particionar \xE2\x80\x9C%s\xE2\x80\x9D?", dn);
        text_draw(u->s, font_get(FONT_BOLD), 14, p.x + 20, p.y + 30, T.text, t);
        text_wrap(u->s, font_get(FONT_REGULAR), 12.5f, rect_make(p.x + 20, p.y + 40, p.w - 40, 36), 17, T.text2,
                  "O disco é dividido em volumes. Uma tabela nova é criada e TODOS os dados do disco são apagados.", true);
        u64 f, l;
        usable(d, &f, &l);
        u64 tot = l - f + 1, v[4];
        int n = D.f_nvol;
        if (n == 2) { v[0] = (u64)(tot * D.f_split); v[1] = tot - v[0]; }
        else for (int i = 0; i < n; i++) v[i] = tot / n;
        pie(u->s, p.x + 150, p.y + 206, 110, v, n, tot);
        int rx = p.x + 300, y = p.y + 90;
        static const char *nv[] = {"1 volume", "2", "3", "4"};
        text_draw(u->s, font_get(FONT_MEDIUM), 12.5f, rx, y + 18, T.text2, "Volumes:");
        int nn = ui_segmented(u, UI_ID, rect_make(rx + 80, y, 220, 26), nv, 4, n - 1) + 1;
        if (nn != n) { D.f_nvol = nn; u->repaint = true; }
        y += 44;
        for (int i = 0; i < n; i++) {
            gfx_round_rect(u->s, rx, y + 5, 12, 12, 3, vol_cols[i]);
            fmt_size(v[i] * 512, sz, sizeof sz);
            if (i == 0) {
                ui_textfield(u, UI_ID, rect_make(rx + 20, y, 160, 24), D.f_name, sizeof D.f_name, "Sem Título");
                text_draw(u->s, font_get(FONT_REGULAR), 12.5f, rx + 190, y + 17, T.text2, sz);
            } else {
                char nm[24];
                snprintf(nm, sizeof nm, i == 1 ? "Dados" : "Dados %d", i);
                text_draw(u->s, font_get(FONT_REGULAR), 13, rx + 20, y + 17, T.text, nm);
                text_draw(u->s, font_get(FONT_REGULAR), 12.5f, rx + 190, y + 17, T.text2, sz);
            }
            y += 30;
        }
        y += 6;
        text_draw(u->s, font_get(FONT_MEDIUM), 12.5f, rx, y + 18, T.text2, "Formato:");
        D.f_fmt = ui_popup(u, UI_ID, rect_make(rx + 80, y, 240, 26), fmt_items, 2, D.f_fmt);
        y += 36;
        if (n == 2) {
            text_draw(u->s, font_get(FONT_MEDIUM), 12.5f, rx, y + 16, T.text2, "Tamanho:");
            float lo = (float)(64 * MIB / 512) / tot;
            ui_slider(u, UI_ID, rect_make(rx + 80, y, 240, 22), &D.f_split, lo, 1.0f - lo);
        }
        if (lk) text_draw_ellipsis(u->s, font_get(FONT_MEDIUM), 12, p.x + 20, p.y + p.h - 26, p.w - 270, RGB(220, 70, 60), lk);
        D.op = OP_PART;
        sheet_buttons(u, p, "Aplicar", !lk, true);
        break;
    }
    case SH_ADD: {
        rect_t p = dk_sheet(u, 500, 250, TB_H);
        ptable_t *tb = D.tab[d];
        gap_t gs[8];
        int ng = tb && tb->kind == PT_GPT ? part_free_gaps(tb, gs, 8, 64 * MIB / 512) : 0;
        u64 cap = 0;
        for (int i = 0; i < ng; i++) cap = MAX(cap, (gs[i].last - gs[i].first + 1) * 512);
        char ti[120];
        snprintf(ti, sizeof ti, "Adicionar um volume a \xE2\x80\x9C%s\xE2\x80\x9D?", dn);
        fmt_size(cap, sz, sizeof sz);
        if (ng) snprintf(t, sizeof t, "O volume novo ocupa o espaço livre do disco (%s). Os volumes que já existem não mudam.", sz);
        else snprintf(t, sizeof t, "%s", tb && tb->kind == PT_GPT ? "Não há espaço livre neste disco. Apague um volume ou particione o disco." : "O disco precisa de uma tabela GPT. Apague o disco primeiro.");
        sheet_head(u, p, ti, t);
        int y = p.y + 112;
        row_label(u, p, y, "Nome:");
        ui_textfield(u, UI_ID, rect_make(p.x + 160, y, p.w - 180, 28), D.f_name, sizeof D.f_name, "Sem Título");
        y += 38;
        row_label(u, p, y, "Formato:");
        D.f_fmt = ui_popup(u, UI_ID, rect_make(p.x + 160, y, p.w - 180, 28), fmt_items, 2, D.f_fmt);
        y += 38;
        row_label(u, p, y, "Tamanho:");
        if (ng) {
            float lo = MIN(1.0f, (float)(64 * MIB) / (float)cap);
            ui_slider(u, UI_ID, rect_make(p.x + 160, y + 4, p.w - 290, 22), &D.f_size, lo, 1.0f);
            fmt_size((u64)(cap * D.f_size), sz, sizeof sz);
            text_draw(u->s, font_get(FONT_REGULAR), 12.5f, p.x + p.w - 120, y + 19, T.text2, sz);
        }
        if (lk) text_draw_ellipsis(u->s, font_get(FONT_MEDIUM), 12, p.x + 20, p.y + p.h - 26, p.w - 270, RGB(220, 70, 60), lk);
        D.op = OP_ADD;
        sheet_buttons(u, p, "Adicionar", ng && !lk, false);
        break;
    }
    case SH_DEL: {
        rect_t p = dk_sheet(u, 500, 170, TB_H);
        char ti[120];
        snprintf(ti, sizeof ti, "Apagar o volume \xE2\x80\x9C%s\xE2\x80\x9D?", x->name);
        sheet_head(u, p, ti, "O volume sai da tabela de partições e os dados dele deixam de estar acessíveis. Os outros volumes do disco não mudam.");
        if (lk) text_draw_ellipsis(u->s, font_get(FONT_MEDIUM), 12, p.x + 20, p.y + p.h - 26, p.w - 270, RGB(220, 70, 60), lk);
        D.op = OP_DEL;
        sheet_buttons(u, p, "Apagar", !lk, true);
        break;
    }
    case SH_AID: {
        rect_t p = dk_sheet(u, 500, 160, TB_H);
        char ti[120];
        snprintf(ti, sizeof ti, "Executar Primeiros Socorros em \xE2\x80\x9C%s\xE2\x80\x9D?", x->name);
        sheet_head(u, p, ti, "A tabela de partições e o sistema de arquivos são lidos e conferidos. Nada é gravado.");
        D.op = OP_AID;
        sheet_buttons(u, p, "Executar", true, false);
        break;
    }
    case SH_BUSY: {
        rect_t p = dk_sheet(u, 440, 110, TB_H);
        ui_spinner(u, p.x + 36, p.y + 55, 12);
        text_draw(u->s, font_get(FONT_SEMIBOLD), 13.5f, p.x + 64, p.y + 60, T.text, D.op == OP_AID ? "Verificando…" : "Gravando no disco…");
        u->repaint = true;
        static int frames;
        if (++frames >= 2) { frames = 0; run_op(); }     /* a folha aparece antes do trabalho (síncrono) */
        break;
    }
    case SH_RESULT: {
        int h = 150 + text_wrap(u->s, font_get(FONT_REGULAR), 12.5f, rect_make(0, 0, 440, 1000), 18, 0, D.res_log, false);
        rect_t p = dk_sheet(u, 500, MIN(h, u->ch - TB_H - 20), TB_H);
        u32 c = D.res_ok ? RGB(52, 199, 89) : RGB(230, 80, 60);
        gfx_circle(u->s, p.x + 36, p.y + 36, 14, c);
        if (D.res_ok) glyph_checkmark(u->s, p.x + 28, p.y + 28, 16, RGB(255, 255, 255));
        else text_draw_center(u->s, font_get(FONT_BOLD), 16, rect_make(p.x + 22, p.y + 22, 28, 28), RGB(255, 255, 255), "!");
        text_draw_ellipsis(u->s, font_get(FONT_BOLD), 14, p.x + 64, p.y + 41, p.w - 84, T.text, D.res_title);
        gfx_round_rect(u->s, p.x + 20, p.y + 64, p.w - 40, p.h - 124, 8, T.dark ? RGB(28, 28, 30) : RGB(246, 246, 248));
        text_wrap(u->s, font_get(FONT_REGULAR), 12.5f, rect_make(p.x + 32, p.y + 72, p.w - 64, p.h - 136), 18, T.text, D.res_log, true);
        if (ui_button_style(u, UI_ID, rect_make(p.x + p.w - 20 - 110, p.y + p.h - 46, 110, 30), "Concluído", BTN_FILLED | BTN_DEFAULT, true, NULL) || u->key == KEY_ESC)
            D.sheet = SH_NONE;
        break;
    }
    }
    ui_sheet_end(u);
}

/* ------------------------------------------------------------------ janela */
static void info_cell(ui_t *u, rect_t g, int col, int row, int nrows, const char *l, const char *v) {
    int cw = g.w / 2, rh = g.h / nrows;
    int x = g.x + col * cw + 18, w = cw - 36, y = g.y + row * rh;
    font_t *f = font_get(FONT_REGULAR);
    text_draw(u->s, f, 13, x, y + rh / 2 + 5, T.text, l);
    int lw = text_width(f, 13, l) + 12, vw = text_width(f, 13, v);
    if (vw > w - lw) text_draw_ellipsis(u->s, f, 13, x + lw, y + rh / 2 + 5, w - lw, T.text, v);
    else text_draw(u->s, f, 13, x + w - vw, y + rh / 2 + 5, T.text, v);
    if (row < nrows - 1) gfx_fill(u->s, x, y + rh - 1, w, 1, T.separator);
}

static void dk_paint(window_t *w, ui_t *u) {
    surface_t *s = u->s;
    if (timer_ticks() - D.scan_at > 3000 || !D.nn) rescan();
    if (D.nn <= 0) return;
    D.sel = CLAMP(D.sel, 0, D.nn - 1);
    dnode_ui_t *x = &D.n[D.sel];
    int d = x->disk;
    ptable_t *t = d >= 0 ? D.tab[d] : NULL;
    const part_t *pp = x->kind == NK_VOL && t && x->pi < t->n ? &t->p[x->pi] : NULL;
    int sb = w->sidebar_w;

    /* ---- barra lateral: Interno / Externo / Imagens de disco, discos com os volumes embaixo */
    if (sb) {
        int y = TB_H - 4, sec = -1;
        for (int i = 0; i < D.nn; i++) {
            dnode_ui_t *n = &D.n[i];
            int sct = n->kind == NK_IMG ? 2 : n->disk >= 0 && is_external(n->disk) ? 1 : 0;
            if (sct != sec) {
                sec = sct;
                y += 8;
                ui_label(u, 20, y + 2, sct == 0 ? "Interno" : sct == 1 ? "Externo" : "Imagens de disco", FONT_BOLD, 11.5f, T.text2);
                y += 24;
            }
            bool open = n->kind == NK_DISK && D.open[n->disk];
            bool *op = n->kind == NK_DISK ? &open : NULL;
            bool exp = n->kind == NK_DISK && D.tab[n->disk] && D.tab[n->disk]->n > 0;
            if (ui_outline_row(u, 102000 + i, rect_make(4, y, sb - 8, 30), n->kind == NK_VOL ? 1 : 0, exp, op, n->name,
                               n->kind == NK_DISK ? g_drive : n->kind == NK_VOL ? g_volume : g_image, D.sel == i))
                D.sel = i;
            if (n->kind == NK_DISK && open != D.open[n->disk]) { D.open[n->disk] = open; rescan(); u->repaint = true; return; }
            y += 32;
        }
    }

    /* ---- barra de ferramentas */
    gfx_fill(s, sb, 0, u->cw - sb, TB_H, T.dark ? RGB(36, 36, 40) : RGB(255, 255, 255));
    /* Vista: mostra/oculta a barra lateral (o botão é do app; a janela pede ao WM para não desenhar o dele) */
    int vx = sb ? sb + 16 : 96;
    {
        rect_t r = rect_make(vx, 8, 58, 36);
        bool hov = ui_hit(u, r);
        gfx_shadow(s, r.x, r.y, r.w, r.h, 18, 4, T.dark ? 60 : 22, 1);
        gfx_round_rect(s, r.x, r.y, r.w, r.h, 18, hov ? (T.dark ? RGB(70, 70, 76) : RGB(244, 244, 246)) : (T.dark ? RGB(58, 58, 64) : RGB(255, 255, 255)));
        gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, 18, 1, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 22));
        glyph_sidebar_toggle(s, r.x + 12, r.y + 10, 16, T.text);
        glyph_chevron(s, r.x + 36, r.y + 14, 9, T.text2, 2);
        text_draw_center(s, font_get(FONT_REGULAR), 11.5f, rect_make(r.x - 20, 47, r.w + 40, 16), T.text2, "Vista");
        if (ui_clicked(u, UI_ID, r)) {
            if (w->sidebar_w) { w->sidebar_saved = w->sidebar_w; w->sidebar_w = 0; }
            else { w->sidebar_w = w->sidebar_saved ? w->sidebar_saved : SB_W; w->sidebar_saved = 0; }
            wm_damage(rect_make(w->x - 60, w->y - 60, w->w + 120, w->h + 120));
            u->repaint = true;
            return;
        }
    }
    text_draw(s, font_get(FONT_BOLD), 17, vx + 74, 33, T.text, "Utilitário de Disco");
    bool phys = d >= 0, lockd = phys && why_locked(d);
    bool gpt = t && t->kind == PT_GPT;
    int cx = u->cw - 50;
    tb_button(u, UI_ID, cx, 40, glyph_reload, 18, "Restaurar", false);
    cx -= 96;
    if (tb_button(u, UI_ID, cx, 40, g_erase, 20, "Apagar", phys && !lockd)) {
        D.sheet = SH_ERASE; D.f_fmt = x->kind == NK_VOL ? 1 : 0;
        snprintf(D.f_name, sizeof D.f_name, "%s", x->kind == NK_DISK ? "mOS HD" : x->name);
    }
    cx -= 92;
    if (tb_button(u, UI_ID, cx, 40, g_pie, 20, "Partição", x->kind == NK_DISK && !lockd)) {
        D.sheet = SH_PART; D.f_nvol = 2; D.f_split = 0.5f; D.f_fmt = 0;
        snprintf(D.f_name, sizeof D.f_name, "mOS HD");
    }
    cx -= 106;
    if (tb_button(u, UI_ID, cx, 40, g_stetho, 20, "Primeiros Socorros", true)) D.sheet = SH_AID;
    cx -= 112;
    {   /* Volume: + | − numa cápsula só */
        rect_t r = rect_make(cx - 40, 8, 80, 36);
        gfx_shadow(s, r.x, r.y, r.w, r.h, 18, 4, T.dark ? 60 : 22, 1);
        gfx_round_rect(s, r.x, r.y, r.w, r.h, 18, T.dark ? RGB(58, 58, 64) : RGB(255, 255, 255));
        gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, 18, 1, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 22));
        gfx_fill(s, cx, r.y + 9, 1, 18, T.separator);
        bool can_add = phys && !lockd && gpt, can_del = x->kind == NK_VOL && !lockd && gpt;
        rect_t ra = rect_make(r.x, r.y, 40, 36), rd = rect_make(cx, r.y, 40, 36);
        if (can_add && ui_hit(u, ra)) gfx_round_rect(s, ra.x + 2, ra.y + 2, ra.w - 2, ra.h - 4, 16, T.dark ? RGBA(255, 255, 255, 20) : RGBA(0, 0, 0, 10));
        if (can_del && ui_hit(u, rd)) gfx_round_rect(s, rd.x, rd.y + 2, rd.w - 2, rd.h - 4, 16, T.dark ? RGBA(255, 255, 255, 20) : RGBA(0, 0, 0, 10));
        glyph_plus(s, ra.x + 12, ra.y + 9, 18, can_add ? T.text : T.text3);
        glyph_minus(s, rd.x + 10, rd.y + 9, 18, can_del ? T.text : T.text3);
        text_draw_center(s, font_get(FONT_REGULAR), 11.5f, rect_make(cx - 50, 47, 100, 16), can_add || can_del ? T.text2 : T.text3, "Volume");
        if (can_add && ui_clicked(u, UI_ID, ra)) { D.sheet = SH_ADD; D.f_fmt = 1; D.f_size = 1.0f; snprintf(D.f_name, sizeof D.f_name, "Sem Título"); }
        if (can_del && ui_clicked(u, UI_ID, rd)) D.sheet = SH_DEL;
    }

    /* ---- detalhe */
    rect_t a = rect_make(sb, TB_H, u->cw - sb, u->ch - TB_H);
    gfx_fill(s, a.x, a.y, a.w, a.h, T.dark ? RGB(30, 30, 32) : RGB(255, 255, 255));
    int px = a.x + 40, pw = a.w - 80, y = a.y + 28;
    char cap[32], l1[128], l2[128];
    u64 size = 0;
    if (x->kind == NK_DISK) size = storage_disk(d)->size;
    else if (pp) size = part_bytes(pp);
    else if (x->vol) {
        dmount_t *m = x->vol->ext ? ((dnode_t *)x->vol->ext)->mnt : NULL;
        size = m && m->dev ? m->dev->size : 0;
    }
    fmt_size(size, cap, sizeof cap);
    icon_disk(s, px, y, 92);
    if (x->kind == NK_DISK) {
        snprintf(l1, sizeof l1, "%s \xE2\x80\xA2 %s", is_external(d) ? "Disco externo" : "Disco físico",
                 !t ? "ilegível" : t->kind == PT_GPT ? "Mapa de Partição GUID" : t->kind == PT_MBR ? "Mapa de Partição MBR" : t->kind == PT_BAD ? "tabela inconsistente" : "sem tabela de partições");
        snprintf(l2, sizeof l2, "%s", lockd ? why_locked(d) : storage_disk_name(d));
    } else if (pp) {
        snprintf(l1, sizeof l1, "Volume \xE2\x80\xA2 %s", pp->esp && pp->fs == FSK_FAT ? "mOS (FAT32, inicializável)" : pp->fs == FSK_FAT ? "MS-DOS (FAT32)" : part_fs_name(pp->fs));
        if (x->vol) snprintf(l2, sizeof l2, "Montado em /Volumes/%s", x->vol->name);
        else snprintf(l2, sizeof l2, "%s", pp->fs == FSK_EMPTY ? "Vazio (não formatado)" : persist_disk_index() == d ? "Volume do sistema" : "Não montado");
    } else {
        dmount_t *m = x->vol && x->vol->ext ? ((dnode_t *)x->vol->ext)->mnt : NULL;
        snprintf(l1, sizeof l1, "Imagem de disco \xE2\x80\xA2 %s", m && m->format[0] ? m->format : "somente leitura");
        snprintf(l2, sizeof l2, "Montado em /Volumes/%s", x->vol ? x->vol->name : "?");
    }
    int capw = MAX(180, text_width(font_get(FONT_REGULAR), 26, cap) + 40);
    text_draw_ellipsis(s, font_get(FONT_BOLD), 30, px + 112, y + 32, pw - 112 - capw - 20, T.text, x->name);
    text_draw_ellipsis(s, font_get(FONT_REGULAR), 15, px + 112, y + 58, pw - 112 - capw - 20, T.text2, l1);
    text_draw_ellipsis(s, font_get(FONT_REGULAR), 13.5f, px + 112, y + 80, pw - 112 - capw - 20, lockd && x->kind == NK_DISK ? RGB(220, 120, 0) : T.text2, l2);
    rect_t cb = rect_make(px + pw - capw, y + 6, capw, 50);
    gfx_round_rect_stroke(s, cb.x, cb.y, cb.w, cb.h, 6, 1.5f, T.dark ? RGBA(255, 255, 255, 60) : RGBA(0, 0, 0, 60));
    text_draw_center(s, font_get(FONT_REGULAR), 24, cb, T.text2, cap);
    if (x->kind == NK_DISK && t) {
        char cs[48];
        snprintf(cs, sizeof cs, t->n == 1 ? "1 VOLUME" : "%d VOLUMES", t->n);
        text_draw_center(s, font_get(FONT_MEDIUM), 10.5f, rect_make(cb.x - 20, cb.y + cb.h + 6, cb.w + 40, 14), T.text3, cs);
    }
    y += 124;
    gfx_fill(s, px, y, pw, 1, T.separator);
    y += 36;

    /* barra de uso: no disco, um segmento por volume; no volume, este / outros volumes / livre */
    rect_t bar = rect_make(px, y, pw, 26);
    gfx_round_rect(s, bar.x, bar.y, bar.w, bar.h, 6, T.dark ? RGB(44, 44, 48) : RGB(255, 255, 255));
    const char *leg[4]; u32 lc[4]; u64 lv[4]; int nl = 0;
    if (d >= 0 && t) {
        u64 tot = storage_disk(d)->size, used = 0;
        int xx = bar.x;
        rect_t pc = surface_push_clip(s, rect_make(bar.x, bar.y, bar.w, bar.h));
        if (x->kind == NK_DISK) {
            for (int i = 0; i < t->n; i++) {
                u64 b = part_bytes(&t->p[i]);
                int ww = MAX(3, (int)((float)b / tot * bar.w));
                gfx_fill(s, xx, bar.y, ww, bar.h, vol_cols[i % 4]);
                gfx_fill(s, xx + ww - 1, bar.y, 1, bar.h, RGB(255, 255, 255));
                xx += ww; used += b;
                if (nl < 3) {
                    static char ln[3][64];
                    vnode_t *mv = mounted_at(d, t->p[i].first * 512);
                    if (t->p[i].name[0]) snprintf(ln[nl], 64, "%s", t->p[i].name);
                    else if (mv) snprintf(ln[nl], 64, "%s", mv->name);
                    else snprintf(ln[nl], 64, "Volume %d", t->p[i].number);
                    leg[nl] = ln[nl]; lc[nl] = vol_cols[i % 4]; lv[nl++] = b;
                }
            }
        } else if (pp) {
            u64 me = part_bytes(pp);
            for (int i = 0; i < t->n; i++) if (&t->p[i] != pp) used += part_bytes(&t->p[i]);
            int w1 = MAX(3, (int)((float)me / tot * bar.w)), w2 = (int)((float)used / tot * bar.w);
            gfx_fill(s, xx, bar.y, w1, bar.h, RGB(30, 160, 250));
            gfx_fill(s, xx + w1, bar.y, w2, bar.h, RGB(130, 130, 136));
            leg[nl] = "Este volume"; lc[nl] = RGB(30, 160, 250); lv[nl++] = me;
            leg[nl] = "Outros volumes"; lc[nl] = RGB(130, 130, 136); lv[nl++] = used;
            used += me;
        }
        surface_pop_clip(s, pc);
        leg[nl] = "Livre"; lc[nl] = 0; lv[nl++] = tot > used ? tot - used : 0;
    }
    gfx_round_rect_stroke(s, bar.x, bar.y, bar.w, bar.h, 6, 1, T.dark ? RGBA(255, 255, 255, 50) : RGBA(0, 0, 0, 50));
    y += 48;
    for (int i = 0; i < nl; i++) {
        int lx = px + i * (pw / MAX(3, nl));
        if (lc[i]) gfx_round_rect(s, lx, y - 11, 13, 13, 3, lc[i]);
        else gfx_round_rect_stroke(s, lx, y - 11, 13, 13, 3, 1, T.text3);
        text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 14, lx + 22, y, pw / MAX(3, nl) - 30, T.text, leg[i]);
        fmt_size(lv[i], l1, sizeof l1);
        text_draw(s, font_get(FONT_REGULAR), 14, lx + 22, y + 26, T.text2, l1);
    }
    y += 52;

    /* tabela de informações em duas colunas */
    rect_t g = rect_make(px, y, pw, MIN(4 * 44, a.y + a.h - y - 20));
    if (g.h > 80) {
        gfx_round_rect_stroke(s, g.x, g.y, g.w, g.h, 6, 1, T.dark ? RGBA(255, 255, 255, 50) : RGBA(0, 0, 0, 40));
        gfx_fill(s, g.x + g.w / 2, g.y + 14, 1, g.h - 28, T.separator);
        char v[8][96];
        const char *k[8];
        if (x->kind == NK_DISK) {
            k[0] = "Localização:"; snprintf(v[0], 96, "%s", is_external(d) ? "Externo" : "Interno");
            k[1] = "Capacidade:"; snprintf(v[1], 96, "%s", cap);
            k[2] = "Volumes:"; snprintf(v[2], 96, "%d", t ? t->n : 0);
            k[3] = "Esquema:"; snprintf(v[3], 96, "%s", !t ? "?" : t->kind == PT_GPT ? "GPT" : t->kind == PT_MBR ? "MBR" : t->kind == PT_BAD ? "Inconsistente" : "Nenhum");
            k[4] = "Conexão:"; snprintf(v[4], 96, "%s", conn_name(d));
            k[5] = "Dispositivo:"; snprintf(v[5], 96, "%s", storage_disk_name(d));
            k[6] = "Estado:"; snprintf(v[6], 96, "%s", why_locked(d) ? "Protegido" : "Gravável");
            k[7] = "GUID do disco:";
            if (t && t->kind == PT_GPT) guid_to_str(t->disk_guid, v[7]); else snprintf(v[7], 96, "—");
        } else if (pp) {
            k[0] = "Ponto de montagem:"; snprintf(v[0], 96, x->vol ? "/Volumes/%s" : "Não montado", x->vol ? x->vol->name : "");
            k[1] = "Capacidade:"; snprintf(v[1], 96, "%s", cap);
            k[2] = "Sistema de arquivos:"; snprintf(v[2], 96, "%s", part_fs_name(pp->fs));
            k[3] = "Tipo de partição:"; snprintf(v[3], 96, "%s", part_type_name(pp));
            k[4] = "Conexão:"; snprintf(v[4], 96, "%s", conn_name(d));
            k[5] = "Dispositivo:"; snprintf(v[5], 96, "%ss%d", storage_disk_name(d), pp->number);
            k[6] = "Início:"; fmt_size(pp->first * 512, v[6], 96);
            k[7] = "UUID:"; guid_to_str(pp->uniq, v[7]);
        } else {
            dmount_t *m = x->vol && x->vol->ext ? ((dnode_t *)x->vol->ext)->mnt : NULL;
            k[0] = "Ponto de montagem:"; snprintf(v[0], 96, "/Volumes/%s", x->vol ? x->vol->name : "?");
            k[1] = "Capacidade:"; snprintf(v[1], 96, "%s", cap);
            k[2] = "Formato:"; snprintf(v[2], 96, "%s", m && m->format[0] ? m->format : "—");
            k[3] = "Gravável:"; snprintf(v[3], 96, "%s", m && m->writable ? "Sim" : "Não");
            k[4] = "Tipo:"; snprintf(v[4], 96, "Imagem de disco");
            k[5] = "Origem:"; snprintf(v[5], 96, "%s", m && m->source[0] ? m->source : "—");
            k[6] = "Conexão:"; snprintf(v[6], 96, "Imagem");
            k[7] = "Dispositivo:"; snprintf(v[7], 96, "—");
        }
        for (int i = 0; i < 4; i++) { info_cell(u, g, 0, i, 4, k[i], v[i]); info_cell(u, g, 1, i, 4, k[4 + i], v[4 + i]); }
    }

    if (D.sheet) paint_sheet(u);
}

static void dk_close(window_t *w) {
    D.w = NULL;
    D.sheet = SH_NONE;
    for (int i = 0; i < 16; i++) { kfree(D.tab[i]); D.tab[i] = NULL; }
    D.nn = 0;
}
static void dk_open(void) {
    if (D.w) { wm_focus(D.w); return; }
    D.w = wm_create(&app_disco, "Utilitário de Disco", -1, -1, 1000, 640, WIN_RESIZABLE | WIN_OWN_SIDEBAR_BTN);
    if (!D.w) return;
    D.w->paint = dk_paint;
    D.w->on_close = dk_close;
    D.w->toolbar_h = TB_H;   /* o separador do WM cai na base da barra desenhada aqui, sem cortar os rótulos */
    D.w->sidebar_w = SB_W;
    D.w->title_x = -1;
    D.w->min_w = 760; D.w->min_h = 520;
    for (int i = 0; i < 16; i++) D.open[i] = true;
    D.nn = 0;
    D.sheet = SH_NONE;
}
static void dk_launch(app_t *a) { D.installer = false; dk_open(); }

/* instalador: abre o Utilitário de Disco por cima da tela dele (ela desenha a janela sobre o próprio fundo) */
void disco_open_installer(void) { D.installer = true; dk_open(); }
window_t *disco_window(void) { return D.w; }

static void dk_icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    kit_tile(s, x, y, sz, RGB(232, 232, 238), RGB(184, 186, 194));
    gfx_round_rect_grad(s, x + 12 * u, y + 30 * u, 40 * u, 18 * u, 4 * u, RGB(214, 216, 222), RGB(150, 152, 160));
    gfx_fill(s, (int)(x + 16 * u), (int)(y + 42 * u), (int)(32 * u), MAX(1, (int)u), RGB(120, 120, 128));
    gfx_circle(s, x + 45 * u, y + 36 * u, 2 * u, RGB(80, 200, 120));
    /* estetoscópio */
    gfx_ring_arc(s, x + 26 * u, y + 17 * u, 8 * u, 2.2f * u, 0.5f * PI_F, 1.5f * PI_F, RGB(60, 60, 66));
    gfx_line(s, x + 18 * u, y + 17 * u, x + 18 * u, y + 10 * u, 2.2f * u, RGB(60, 60, 66));
    gfx_line(s, x + 34 * u, y + 17 * u, x + 34 * u, y + 10 * u, 2.2f * u, RGB(60, 60, 66));
    gfx_line(s, x + 26 * u, y + 25 * u, x + 26 * u, y + 29 * u, 2.2f * u, RGB(60, 60, 66));
    gfx_circle(s, x + 44 * u, y + 18 * u, 4 * u, RGB(150, 150, 160));
    gfx_line(s, x + 26 * u, y + 27 * u, x + 41 * u, y + 21 * u, 2 * u, RGB(60, 60, 66));
}
app_t app_disco = {.name = "Utilitário de Disco", .exec = "disco", .draw_icon = dk_icon, .launch = dk_launch};

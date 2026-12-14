/* mOS — Máquina do Tempo: backup incremental da pasta pessoal num disco de /Volumes, com linha do tempo para restaurar.
 *
 * ---------------------------------------------------------------- formato do backup
 * No volume de destino (/Volumes/<disco>):
 *
 *   Backups.mosbackup/
 *     objetos/<sha256>                           conteúdo de cada arquivo, guardado uma vez só. O nome é o SHA-256 do
 *                                                conteúdo em hexadecimal minúsculo. Dois arquivos iguais (no mesmo
 *                                                backup ou em backups diferentes) usam o mesmo objeto: é isso que faz
 *                                                o backup ser incremental.
 *     objetos/.tmp-<n>                           cópia em andamento; vira objetos/<sha256> quando termina. Uma que
 *                                                sobrar de um backup interrompido sai na coleta de lixo.
 *     instantaneos/AAAA-MM-DD-HHMMSS/manifesto.tsv
 *                                                um instantâneo. A pasta tem a hora local do início do backup.
 *
 * O manifesto.tsv (UTF-8, uma linha por item, campos separados por tab; formato em maquinatempo_motor.h):
 *   #mosbackup \t 1 \t <quando, segundos desde 1970> \t <pasta de origem>
 *   <caminho relativo> \t <d|f> \t <tamanho> \t <mtime ns ou 0> \t <sha256 ou ->
 * O caminho é relativo à pasta pessoal e escapa \\, \t, \n e \r.
 *
 * Regras:
 *   - O manifesto é gravado por último, depois de os objetos irem para o disco (vol_flush). Uma pasta de instantâneo
 *     sem manifesto.tsv é um backup incompleto: não aparece na linha do tempo e sai na próxima limpeza.
 *   - Um arquivo com o mesmo tamanho e o mesmo mtime (diferente de 0) do backup anterior reaproveita o hash sem ser
 *     relido, se o objeto ainda está no disco. Os outros são lidos e, se o hash é novo, copiados.
 *   - Retenção: todos os instantâneos das últimas 24 horas, o mais novo de cada dia do último mês e o mais novo de
 *     cada semana antes disso. Depois de apagar instantâneos, os objetos que nenhum manifesto usa saem.
 *   - Disco cheio (a gravação no volume falha): os instantâneos mais antigos saem, um de cada vez, até caber. O mais
 *     novo nunca sai.
 *
 * Ajustes em ~/Biblioteca/Máquina do Tempo/ajustes.tsv (chave \t valor). Exclusões padrão: .Lixeira e
 * Biblioteca/Caches; a pasta Backups.mosbackup também nunca entra.
 *
 * O trabalho roda em fatias no tick do app (always_tick, também com a janela fechada): a varredura da pasta pessoal é
 * feita de uma vez (só a árvore em memória), e a leitura, o hash e a cópia andam ~10 ms por tick. */
#include "kit.h"
#include "crypto.h"
#include "syscall.h"
#include "maquinatempo_motor.h"

extern app_t app_maquinatempo;

#define MT_APPDIR   "Máquina do Tempo"
#define MT_STORE    "Backups.mosbackup"
#define MT_HORA     3600
#define MT_CHUNK    (256u << 10)
#define MT_FATIA_MS 10
#define MAXEX       24
#define MAXVOL      16
#define MAXSNAP     1024
#define PATHN       1024

typedef struct { char name[18]; i64 t; } snap_t;

/* ================================================================== estado */
static struct {
    bool loaded, had_file;
    char dest[128];                 /* nome do volume em /Volumes */
    bool autob;
    char ex[MAXEX][160];
    int nex;
    i64 last_ok;                    /* início do último backup que terminou */
    u64 last_total, last_new, store_bytes;
    int last_files, nsnaps;
    char fail[200];                 /* último erro (vazio = o último deu certo) */
    i64 last_try;
    u64 check_at;
    /* janela de ajustes */
    window_t *w;
    char newex[160];
    char vols[MAXVOL][128];
    bool vwrite[MAXVOL];
    u64 vtotal[MAXVOL], vavail[MAXVOL];
    int nvols;
    u64 vscan;
    int exsel;
} M;

typedef struct { char *rel; char type; u64 size; i64 mtime; } mt_item_t;

enum { JB_IDLE, JB_SCAN, JB_COPY, JB_COMMIT, JB_GC_READ, JB_GC_DEL };
static struct {
    int phase;
    bool manual;
    char store[512], home[512], snap[18];
    i64 when;
    mt_item_t *it;
    int n, cap, cur;
    mt_man_t prev, out;
    bool have_prev;
    mt_hset_t objs;                 /* objetos que já estão no disco */
    int fst;                        /* arquivo atual: 0 começar, 1 calculando o hash, 2 copiando */
    u64 off;
    sha256_ctx sha;
    char hash[65], tmp[600];
    int tmpk;
    u8 *chunk;
    u64 bytes_total, bytes_done, bytes_new, since_flush;
    int files_total, files_done, skipped;
    char err[200];
} J;

/* coleta de lixo (fim do backup ou disco cheio) */
static struct {
    snap_t s[MAXSNAP];
    int ns, gi;
    mt_hset_t ref;
    bool ref_ok;
    int deleted_snaps, deleted_objs;
} GC;

/* ================================================================== utilidades */
static void jfmt(char *out, int n, const char *a, const char *b) { snprintf(out, n, "%s/%s", a, b); }

static char *read_whole(const char *path, usize *len) {
    vnode_t *v = vfs_lookup_meta(path);
    if (!v || v->dir) return NULL;
    char *b = kmalloc(v->size + 1);
    if (!b) return NULL;
    u64 off = 0;
    while (off < v->size) {
        i64 r = vfs_read_at(v, off, b + off, v->size - off);
        if (r <= 0) { kfree(b); return NULL; }
        off += (u64)r;
    }
    b[v->size] = 0;
    if (len) *len = v->size;
    return b;
}

static bool load_manifest(const char *store, const char *snap, mt_man_t *m) {
    char p[PATHN];
    snprintf(p, sizeof p, "%s/instantaneos/%s/manifesto.tsv", store, snap);
    usize len;
    char *b = read_whole(p, &len);
    if (!b) { mt_man_init(m); return false; }
    bool ok = mt_man_parse(m, b, len);
    kfree(b);
    return ok;
}

/* instantâneos de um backup, em ordem cronológica; complete_only = só os que têm manifesto */
static int list_snaps(const char *store, snap_t *out, int max, bool complete_only) {
    char p[PATHN];
    jfmt(p, sizeof p, store, "instantaneos");
    vnode_t *d = vfs_lookup(p);
    if (!d || !d->dir) return 0;
    vfs_ensure(d);
    int n = 0;
    for (vnode_t *c = d->child; c && n < max; c = c->next) {
        i64 t;
        if (!c->dir || !mt_snap_parse(c->name, &t)) continue;
        bool complete = vfs_child(c, "manifesto.tsv") != NULL;
        if (complete_only && !complete) continue;
        memcpy(out[n].name, c->name, 18);
        out[n].t = t;
        n++;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && out[j].t < out[j - 1].t; j--) { snap_t x = out[j]; out[j] = out[j - 1]; out[j - 1] = x; }
    return n;
}

static vnode_t *dest_volume(void) {
    if (!M.dest[0]) return NULL;
    char p[300];
    snprintf(p, sizeof p, "/Volumes/%s", M.dest);
    vnode_t *v = vfs_lookup(p);
    return v && vfs_is_volume(v) ? v : NULL;
}

static void fmt_when(i64 t, char *out, int n) {
    if (!t) { snprintf(out, n, "Nunca"); return; }
    i64 day = mt_floordiv(t, MT_DIA), sec = t - day * MT_DIA;
    int y, m, d;
    mt_from_days(day, &y, &m, &d);
    i64 today = mt_floordiv(kit_now_secs(), MT_DIA);
    if (day == today) snprintf(out, n, "Hoje, %02d:%02d", (int)(sec / 3600), (int)(sec / 60 % 60));
    else if (day == today - 1) snprintf(out, n, "Ontem, %02d:%02d", (int)(sec / 3600), (int)(sec / 60 % 60));
    else if (day == today + 1) snprintf(out, n, "Amanhã, %02d:%02d", (int)(sec / 3600), (int)(sec / 60 % 60));
    else snprintf(out, n, "%d de %s de %d, %02d:%02d", d, kit_month[m - 1], y, (int)(sec / 3600), (int)(sec / 60 % 60));
}

/* ================================================================== ajustes */
static void save_settings(void) {
    char p[300];
    kit_lib(MT_APPDIR, "ajustes.tsv", p, sizeof p);
    sbuf_t b = {0};
    sb_printf(&b, "destino\t%s\n", M.dest);
    sb_printf(&b, "automatico\t%d\n", M.autob ? 1 : 0);
    for (int i = 0; i < M.nex; i++) sb_printf(&b, "excluir\t%s\n", M.ex[i]);
    char t[24];
    mt_buf_t nb = {0};
    mt_buf_i64(&nb, M.last_ok);
    snprintf(t, sizeof t, "%s", nb.p ? nb.p : "0");
    mt_buf_free(&nb);
    sb_printf(&b, "ultimo\t%s\n", t);
    mt_buf_u64(&nb, M.last_total); sb_printf(&b, "ultimo_total\t%s\n", nb.p); mt_buf_free(&nb);
    mt_buf_u64(&nb, M.last_new); sb_printf(&b, "ultimo_novos\t%s\n", nb.p); mt_buf_free(&nb);
    mt_buf_u64(&nb, M.store_bytes); sb_printf(&b, "ocupado\t%s\n", nb.p); mt_buf_free(&nb);
    sb_printf(&b, "ultimo_arquivos\t%d\n", M.last_files);
    sb_printf(&b, "instantaneos\t%d\n", M.nsnaps);
    char f[200];
    kit_field(f, sizeof f, M.fail);
    sb_printf(&b, "falha\t%s\n", f);
    kit_save(p, &b);
}

static void add_exclusion(const char *e) {
    while (*e == '/') e++;
    if (!*e || M.nex >= MAXEX) return;
    for (int i = 0; i < M.nex; i++) if (!strcmp(M.ex[i], e)) return;
    kit_field(M.ex[M.nex], sizeof M.ex[0], e);
    usize l = strlen(M.ex[M.nex]);
    while (l && M.ex[M.nex][l - 1] == '/') M.ex[M.nex][--l] = 0;
    if (l) M.nex++;
}

static void load_settings(void) {
    if (M.loaded) return;
    M.loaded = true;
    char p[300];
    kit_lib(MT_APPDIR, "ajustes.tsv", p, sizeof p);
    char *b = kit_read(p, NULL);
    if (!b) {
        add_exclusion(".Lixeira");
        add_exclusion("Biblioteca/Caches");
        return;
    }
    M.had_file = true;
    char *cur = b, *line;
    while ((line = kit_line(&cur))) {
        char *f[2];
        if (kit_split(line, f, 2) < 2) continue;
        u64 u;
        i64 s;
        if (!strcmp(f[0], "destino")) kit_field(M.dest, sizeof M.dest, f[1]);
        else if (!strcmp(f[0], "automatico")) M.autob = f[1][0] == '1';
        else if (!strcmp(f[0], "excluir")) add_exclusion(f[1]);
        else if (!strcmp(f[0], "ultimo") && mt_parse_i64(f[1], &s)) M.last_ok = s;
        else if (!strcmp(f[0], "ultimo_total") && mt_parse_u64(f[1], &u)) M.last_total = u;
        else if (!strcmp(f[0], "ultimo_novos") && mt_parse_u64(f[1], &u)) M.last_new = u;
        else if (!strcmp(f[0], "ocupado") && mt_parse_u64(f[1], &u)) M.store_bytes = u;
        else if (!strcmp(f[0], "ultimo_arquivos")) M.last_files = atoi(f[1]);
        else if (!strcmp(f[0], "instantaneos")) M.nsnaps = atoi(f[1]);
        else if (!strcmp(f[0], "falha")) kit_field(M.fail, sizeof M.fail, f[1]);
    }
    kfree(b);
}

/* ================================================================== objetos e coleta de lixo */
/* conjunto dos objetos no disco (e o espaço que ocupam) */
static void scan_objects(const char *store, mt_hset_t *set, u64 *bytes) {
    char p[PATHN];
    jfmt(p, sizeof p, store, "objetos");
    vnode_t *d = vfs_lookup(p);
    if (bytes) *bytes = 0;
    if (!d || !d->dir) return;
    vfs_ensure(d);
    for (vnode_t *c = d->child; c; c = c->next) {
        if (c->dir || !mt_is_hex64(c->name)) continue;
        if (set) mt_hset_add_hex(set, c->name);
        if (bytes) *bytes += c->size;
    }
}

static bool delete_snapshot(const char *store, const char *name) {
    char p[PATHN];
    snprintf(p, sizeof p, "%s/instantaneos/%s", store, name);
    vnode_t *v = vfs_lookup(p);
    return v && vfs_delete(v);
}

/* começa uma limpeza: aplica a retenção (se pedida), tira as pastas incompletas (menos a do backup em andamento) e
 * prepara o conjunto de hashes em uso, que já leva os do manifesto que está sendo montado */
static void gc_begin(const char *store, bool retention, const char *keep_incomplete) {
    mt_hset_free(&GC.ref);
    mt_hset_init(&GC.ref);
    GC.ref_ok = true;
    GC.gi = 0;
    GC.deleted_snaps = GC.deleted_objs = 0;
    static snap_t all[MAXSNAP];
    int na = list_snaps(store, all, MAXSNAP, false);
    for (int i = 0; i < na; i++) {
        char p[PATHN];
        snprintf(p, sizeof p, "%s/instantaneos/%s/manifesto.tsv", store, all[i].name);
        if (!vfs_lookup_meta(p) && (!keep_incomplete || strcmp(all[i].name, keep_incomplete))) delete_snapshot(store, all[i].name);
    }
    GC.ns = list_snaps(store, GC.s, MAXSNAP, true);
    if (retention && GC.ns > 1) {
        static i64 t[MAXSNAP];
        static bool keep[MAXSNAP];
        for (int i = 0; i < GC.ns; i++) t[i] = GC.s[i].t;
        mt_retain(t, GC.ns, kit_now_secs(), keep);
        int k = 0;
        for (int i = 0; i < GC.ns; i++) {
            if (keep[i]) GC.s[k++] = GC.s[i];
            else if (delete_snapshot(store, GC.s[i].name)) GC.deleted_snaps++;
        }
        GC.ns = k;
    }
    if (J.phase && !mt_hset_add_man(&GC.ref, &J.out)) GC.ref_ok = false;
}
/* lê o próximo manifesto; true quando acabou */
static bool gc_read_one(const char *store) {
    if (GC.gi >= GC.ns) return true;
    mt_man_t m;
    if (load_manifest(store, GC.s[GC.gi].name, &m)) { if (!mt_hset_add_man(&GC.ref, &m)) GC.ref_ok = false; }
    else GC.ref_ok = false;          /* manifesto ilegível: nesta rodada nenhum objeto sai */
    mt_man_free(&m);
    GC.gi++;
    return GC.gi >= GC.ns;
}
/* apaga até max objetos sem uso; true quando não sobrou nenhum */
static bool gc_delete_some(const char *store, int max) {
    if (!GC.ref_ok) return true;
    char p[PATHN];
    jfmt(p, sizeof p, store, "objetos");
    vnode_t *d = vfs_lookup(p);
    if (!d || !d->dir) return true;
    vfs_ensure(d);
    int k = 0;
    for (vnode_t *c = d->child, *nx; c; c = nx) {
        nx = c->next;
        if (c->dir || !mt_gc_delete(&GC.ref, c->name)) continue;
        const char *cur_tmp = J.phase && J.tmp[0] ? strrchr(J.tmp, '/') : NULL;
        if (cur_tmp && !strcmp(c->name, cur_tmp + 1)) continue;   /* a cópia em andamento */
        if (k >= max) return false;
        if (vfs_delete(c)) { GC.deleted_objs++; k++; }
    }
    return true;
}
static void gc_end(void) { mt_hset_free(&GC.ref); }

/* disco cheio: apaga o instantâneo mais antigo (nunca o mais novo) e os objetos que ficaram sem uso */
static bool prune_oldest(const char *store) {
    snap_t *s = GC.s;
    int n = list_snaps(store, s, MAXSNAP, true);
    static i64 t[MAXSNAP];
    for (int i = 0; i < n; i++) t[i] = s[i].t;
    int o = mt_oldest(t, n);
    if (o < 0) return false;
    char nm[18];
    memcpy(nm, s[o].name, 18);
    if (!delete_snapshot(store, nm)) return false;
    kprintf("maquinatempo: disco cheio, apagado o instantâneo %s\n", nm);
    gc_begin(store, false, J.phase ? J.snap : NULL);
    while (!gc_read_one(store)) {}
    gc_delete_some(store, 1 << 30);
    gc_end();
    if (J.phase) {                  /* o conjunto de objetos do backup em andamento muda junto */
        mt_hset_free(&J.objs);
        mt_hset_init(&J.objs);
        scan_objects(store, &J.objs, NULL);
    }
    return true;
}

/* grava o pendente do volume; se falhar, libera espaço apagando os instantâneos mais antigos */
static bool flush_or_prune(const char *store) {
    vnode_t *vol = dest_volume();
    if (!vol) return false;
    for (int tries = 0; tries < 64; tries++) {
        if (vol_flush(vol)) return true;
        if (!prune_oldest(store)) return false;
        vol = dest_volume();
        if (!vol) return false;
    }
    return false;
}

/* ================================================================== backup */
static void job_free(void) {
    for (int i = 0; i < J.n; i++) kfree(J.it[i].rel);
    kfree(J.it);
    J.it = NULL;
    J.n = J.cap = J.cur = 0;
    mt_man_free(&J.prev);
    mt_man_free(&J.out);
    mt_hset_free(&J.objs);
    kfree(J.chunk);
    J.chunk = NULL;
    J.phase = JB_IDLE;
}

static void job_fail(const char *msg) {
    snprintf(J.err, sizeof J.err, "%s", msg);
    if (J.tmp[0]) { vnode_t *t = vfs_lookup_meta(J.tmp); if (t) vfs_delete(t); J.tmp[0] = 0; }
    char full[200];
    snprintf(full, sizeof full, "O último backup falhou: %s", msg);
    bool repeat = !J.manual && !strcmp(M.fail, full);   /* o automático falhando igual de novo: sem outra notificação */
    snprintf(M.fail, sizeof M.fail, "%s", full);
    kprintf("maquinatempo: backup falhou: %s\n", msg);
    char body[260];
    snprintf(body, sizeof body, "O backup não foi concluído: %s", msg);
    if (!repeat) notify("Máquina do Tempo", body);
    job_free();
    save_settings();
    if (M.w) wm_invalidate(M.w);
}

static bool add_item(const char *rel, char type, u64 size, i64 mtime) {
    if (J.n == J.cap) {
        int nc = J.cap ? J.cap * 2 : 512;
        mt_item_t *ni = krealloc(J.it, sizeof(mt_item_t) * (usize)nc);
        if (!ni) return false;
        J.it = ni;
        J.cap = nc;
    }
    char *r = strdup(rel);
    if (!r) return false;
    J.it[J.n++] = (mt_item_t){r, type, size, mtime};
    if (type == 'f') { J.files_total++; J.bytes_total += size; }
    return true;
}

static void start_backup(bool manual) {
    if (J.phase) return;
    load_settings();
    M.last_try = kit_now_secs();
    vnode_t *vol = dest_volume();
    if (!M.dest[0]) { if (manual) { snprintf(M.fail, sizeof M.fail, "Escolha um disco de backup."); notify("Máquina do Tempo", M.fail); } return; }
    if (!vol) {
        snprintf(M.fail, sizeof M.fail, "O disco “%s” não está conectado.", M.dest);
        if (manual) notify("Máquina do Tempo", M.fail);
        return;
    }
    if (!vfs_ext_writable(vol)) {
        snprintf(M.fail, sizeof M.fail, "O disco “%s” não está liberado para gravação.", M.dest);
        if (manual) notify("Máquina do Tempo", M.fail);
        return;
    }
    memset(&J, 0, sizeof J);
    J.manual = manual;
    snprintf(J.store, sizeof J.store, "/Volumes/%s/%s", M.dest, MT_STORE);
    snprintf(J.home, sizeof J.home, "%s", CUR_HOME);
    char p[PATHN];
    jfmt(p, sizeof p, J.store, "objetos");
    bool ok = vfs_mkdir(p) != NULL;
    jfmt(p, sizeof p, J.store, "instantaneos");
    ok = ok && vfs_mkdir(p) != NULL;
    J.chunk = kmalloc(MT_CHUNK);
    if (!ok || !J.chunk) { J.phase = JB_SCAN; job_fail(ok ? "memória insuficiente." : "não foi possível criar a pasta de backup no disco."); return; }
    J.when = kit_now_secs();
    mt_snap_name(J.when, J.snap);
    /* dois backups no mesmo segundo: o nome anda */
    for (int k = 0; k < 60; k++) {
        snprintf(p, sizeof p, "%s/instantaneos/%s", J.store, J.snap);
        if (!vfs_lookup_meta(p)) break;
        J.when++;
        mt_snap_name(J.when, J.snap);
    }
    mt_man_init(&J.prev);
    mt_man_init(&J.out);
    mt_hset_init(&J.objs);
    static snap_t s[MAXSNAP];
    int ns = list_snaps(J.store, s, MAXSNAP, true);
    if (ns) J.have_prev = load_manifest(J.store, s[ns - 1].name, &J.prev);
    scan_objects(J.store, &J.objs, &M.store_bytes);
    J.out.when = J.when;
    snprintf(J.out.origem, sizeof J.out.origem, "%s", J.home);
    J.phase = JB_SCAN;
    kprintf("maquinatempo: backup %s de %s para %s (%d instantâneo(s) antes)\n", J.snap, J.home, J.store, ns);
    if (M.w) wm_invalidate(M.w);
}

static void stop_backup(void) {
    if (!J.phase) return;
    job_fail("interrompido.");
}

/* varredura da pasta pessoal (árvore em memória; de uma vez, para não guardar ponteiros de vnode entre ticks) */
static bool scan_home(void) {
    vnode_t *root = vfs_lookup(J.home);
    if (!root || !root->dir) return false;
    vnode_t *store = vfs_lookup_meta(J.store);
    const char *ex[MAXEX];
    for (int i = 0; i < M.nex; i++) ex[i] = M.ex[i];
    typedef struct { vnode_t *v; int plen; } fr_t;
    int cap = 256, sp = 0;
    fr_t *st = kmalloc(sizeof(fr_t) * (usize)cap);
    char *rel = kmalloc(PATHN * 2);
    if (!st || !rel) { kfree(st); kfree(rel); return false; }
    rel[0] = 0;
    if (root->ext) vfs_ensure(root);
    bool ok = true;
    for (vnode_t *c = root->child; c && ok; c = c->next) {
        if (sp == cap) {
            fr_t *ns = krealloc(st, sizeof(fr_t) * (usize)cap * 2);
            if (!ns) { ok = false; break; }
            st = ns;
            cap *= 2;
        }
        st[sp++] = (fr_t){c, 0};
    }
    while (sp && ok) {
        fr_t f = st[--sp];
        vnode_t *v = f.v;
        int l = f.plen;
        int nl = (int)strlen(v->name);
        if (l + nl + 2 >= PATHN * 2) continue;
        if (l) rel[l++] = '/';
        memcpy(rel + l, v->name, (usize)nl + 1);
        if (v == store || mt_excluded(rel, ex, M.nex) || vfs_is_volume(v)) continue;
        if (!v->dir) { ok = add_item(rel, 'f', v->size, v->mtime_ns); continue; }
        ok = add_item(rel, 'd', 0, v->mtime_ns);
        if (v->ext) vfs_ensure(v);
        int base = l + nl;
        for (vnode_t *c = v->child; c && ok; c = c->next) {
            if (sp == cap) {
                fr_t *ns = krealloc(st, sizeof(fr_t) * (usize)cap * 2);
                if (!ns) { ok = false; break; }
                st = ns;
                cap *= 2;
            }
            st[sp++] = (fr_t){c, base};
        }
    }
    kfree(st);
    kfree(rel);
    return ok;
}

static void done_file(const char *hash) {
    mt_item_t *it = &J.it[J.cur];
    if (!mt_man_add(&J.out, it->rel, 'f', it->size, it->mtime, hash)) { job_fail("memória insuficiente."); return; }
    J.files_done++;
    J.fst = 0;
    J.cur++;
}

/* uma fatia de leitura/hash/cópia; false se o job acabou (falhou) */
static bool copy_step(void) {
    u64 t0 = timer_ticks();
    char abs[PATHN];
    while (J.cur < J.n && timer_ticks() - t0 < MT_FATIA_MS) {
        mt_item_t *it = &J.it[J.cur];
        if (it->type == 'd') {
            if (!mt_man_add(&J.out, it->rel, 'd', 0, it->mtime, NULL)) { job_fail("memória insuficiente."); return false; }
            J.cur++;
            continue;
        }
        if (J.fst == 0) {
            mt_entry_t *p = J.have_prev ? mt_man_find(&J.prev, it->rel) : NULL;
            if (mt_reuse(p, it->size, it->mtime) && mt_hset_has_hex(&J.objs, p->hash)) {
                J.bytes_done += it->size;
                done_file(p->hash);
                if (!J.phase) return false;
                continue;
            }
            J.off = 0;
            sha256_init(&J.sha);
            J.fst = 1;
        }
        snprintf(abs, sizeof abs, "%s/%s", J.home, it->rel);
        vnode_t *v = vfs_lookup_meta(abs);
        if (!v || v->dir) {                       /* sumiu durante o backup */
            if (J.tmp[0]) { vnode_t *t = vfs_lookup_meta(J.tmp); if (t) vfs_delete(t); J.tmp[0] = 0; }
            J.bytes_total -= MIN(J.bytes_total, it->size);
            J.files_total--;
            J.fst = 0;
            J.cur++;
            continue;
        }
        if (J.fst == 1) {
            if (v->size != it->size) {            /* mudou de tamanho: recomeça com o tamanho novo */
                J.bytes_total = J.bytes_total - MIN(J.bytes_total, it->size) + v->size;
                it->size = v->size;
                J.off = 0;
                sha256_init(&J.sha);
            }
            i64 r = J.off < it->size ? vfs_read_at(v, J.off, J.chunk, MIN((u64)MT_CHUNK, it->size - J.off)) : 0;
            if (r < 0 || (r == 0 && J.off < it->size)) {   /* ilegível: fica de fora deste instantâneo */
                kprintf("maquinatempo: não foi possível ler %s\n", abs);
                J.skipped++;
                J.files_total--;
                J.bytes_total -= MIN(J.bytes_total, it->size);
                J.fst = 0;
                J.cur++;
                continue;
            }
            if (r > 0) { sha256_update(&J.sha, J.chunk, (usize)r); J.off += (u64)r; J.bytes_done += (u64)r; }
            if (J.off < it->size) continue;
            u8 h[32];
            sha256_final(&J.sha, h);
            mt_hex(h, J.hash);
            if (mt_hset_has(&J.objs, h)) { done_file(J.hash); if (!J.phase) return false; continue; }
            /* objeto novo: copia para objetos/.tmp-<n> conferindo o hash de novo */
            snprintf(J.tmp, sizeof J.tmp, "%s/objetos/.tmp-%d", J.store, J.tmpk++);
            if (!vfs_create(J.tmp)) {
                J.tmp[0] = 0;
                if (!prune_oldest(J.store)) { job_fail("não foi possível gravar no disco de backup."); return false; }
                J.fst = 0;                        /* libera espaço e refaz o arquivo do começo */
                continue;
            }
            J.off = 0;
            sha256_init(&J.sha);
            J.fst = 2;
            continue;
        }
        /* J.fst == 2: cópia */
        vnode_t *tv = vfs_lookup_meta(J.tmp);
        if (!tv) { J.fst = 0; J.tmp[0] = 0; continue; }   /* a cópia sumiu: recomeça o arquivo */
        if (v->size != it->size) {                /* mudou durante a cópia: recomeça o arquivo */
            vfs_delete(tv);
            J.tmp[0] = 0;
            J.fst = 0;
            continue;
        }
        i64 r = J.off < it->size ? vfs_read_at(v, J.off, J.chunk, MIN((u64)MT_CHUNK, it->size - J.off)) : 0;
        if (r < 0 || (r == 0 && J.off < it->size)) { vfs_delete(tv); J.tmp[0] = 0; J.skipped++; J.files_total--; J.fst = 0; J.cur++; continue; }
        if (r > 0) {
            if (!vfs_append(tv, J.chunk, (usize)r)) { job_fail("memória insuficiente para a cópia."); return false; }
            sha256_update(&J.sha, J.chunk, (usize)r);
            J.off += (u64)r;
            J.bytes_new += (u64)r;
            J.since_flush += (u64)r;
        }
        if (J.off < it->size) continue;
        u8 h[32];
        char hx[65];
        sha256_final(&J.sha, h);
        mt_hex(h, hx);                            /* o conteúdo copiado (se o arquivo mudou entre as passadas, vale este) */
        char dir[PATHN];
        jfmt(dir, sizeof dir, J.store, "objetos");
        vnode_t *od = vfs_lookup(dir);
        if (mt_hset_has(&J.objs, h) || !od) vfs_delete(tv);
        else if (!vfs_move(tv, od, hx)) { vfs_delete(tv); J.tmp[0] = 0; job_fail("não foi possível gravar no disco de backup."); return false; }
        J.tmp[0] = 0;
        mt_hset_add(&J.objs, h);
        M.store_bytes += it->size;
        done_file(hx);
        if (!J.phase) return false;
        /* a cada 64 MB novos, grava no disco: um disco cheio aparece cedo e os mais antigos saem */
        if (J.since_flush >= (64ull << 20)) {
            J.since_flush = 0;
            if (!flush_or_prune(J.store)) { job_fail("o disco de backup está cheio."); return false; }
        }
    }
    return true;
}

/* objetos no disco, depois o manifesto, depois o disco de novo */
static void commit(void) {
    if (!flush_or_prune(J.store)) { job_fail("o disco de backup está cheio ou não aceitou a gravação."); return; }
    mt_buf_t b = {0};
    if (!mt_man_write(&J.out, &b)) { mt_buf_free(&b); job_fail("memória insuficiente."); return; }
    char p[PATHN];
    snprintf(p, sizeof p, "%s/instantaneos/%s", J.store, J.snap);
    vfs_mkdir(p);
    snprintf(p, sizeof p, "%s/instantaneos/%s/manifesto.tsv", J.store, J.snap);
    bool ok = false;
    for (int tries = 0; tries < 64 && !ok; tries++) {
        vnode_t *f = vfs_write_file(p, b.p, b.len);
        ok = f && f->size == b.len && flush_or_prune(J.store);
        if (!ok) {
            vnode_t *x = vfs_lookup_meta(p);
            if (x) vfs_delete(x);
            if (!prune_oldest(J.store)) break;
        }
    }
    mt_buf_free(&b);
    if (!ok) { job_fail("não foi possível gravar o manifesto (disco cheio?)."); return; }
    M.last_ok = J.when;
    M.last_total = J.out.bytes;
    M.last_new = J.bytes_new;
    M.last_files = J.files_done;
    gc_begin(J.store, true, NULL);
    J.phase = JB_GC_READ;
}

static void finish(void) {
    gc_end();
    vnode_t *vol = dest_volume();
    if (vol) vol_flush(vol);
    static snap_t s[MAXSNAP];
    M.nsnaps = list_snaps(J.store, s, MAXSNAP, true);
    scan_objects(J.store, NULL, &M.store_bytes);
    M.fail[0] = 0;
    char a[32], b[32], body[200];
    mt_fmt_bytes(J.bytes_new, a, sizeof a);
    mt_fmt_bytes(M.last_total, b, sizeof b);
    snprintf(body, sizeof body, "%d arquivo(s), %s; %s novos no disco%s.", J.files_done, b, a, J.skipped ? " (alguns não puderam ser lidos)" : "");
    kprintf("maquinatempo: backup %s concluído: %d arquivo(s), %llu bytes, %llu novos, %d instantâneo(s) apagado(s), %d objeto(s) apagado(s)\n",
            J.snap, J.files_done, M.last_total, J.bytes_new, GC.deleted_snaps, GC.deleted_objs);
    notify("Backup concluído", body);
    job_free();
    save_settings();
    if (M.w) wm_invalidate(M.w);
}

static void job_step(void) {
    switch (J.phase) {
    case JB_SCAN:
        if (!scan_home()) { job_fail("não foi possível ler a pasta pessoal (memória?)."); return; }
        J.phase = JB_COPY;
        break;
    case JB_COPY:
        if (copy_step() && J.cur >= J.n) J.phase = JB_COMMIT;
        break;
    case JB_COMMIT: commit(); break;
    case JB_GC_READ: {
        u64 t0 = timer_ticks();
        bool done = false;
        while (!done && timer_ticks() - t0 < MT_FATIA_MS) done = gc_read_one(J.store);
        if (done) J.phase = JB_GC_DEL;
        break;
    }
    case JB_GC_DEL:
        if (gc_delete_some(J.store, 64)) finish();
        break;
    }
}

/* ================================================================== restauração (job) */
typedef struct { char *hash; char *dst; char type; i64 mtime; u64 size; } rq_t;
static struct {
    bool on;
    rq_t *q;
    int n, cap, cur;
    u64 off;
    char store[512];
    u8 *chunk;
    int done, failed;
    u64 bytes, bytes_total;
} RJ;

static void rj_free(void) {
    for (int i = 0; i < RJ.n; i++) { kfree(RJ.q[i].hash); kfree(RJ.q[i].dst); }
    kfree(RJ.q);
    kfree(RJ.chunk);
    memset(&RJ, 0, sizeof RJ);
}
static bool rj_add(const char *hash, const char *dst, char type, i64 mtime, u64 size) {
    if (RJ.n == RJ.cap) {
        int nc = RJ.cap ? RJ.cap * 2 : 64;
        rq_t *nq = krealloc(RJ.q, sizeof(rq_t) * (usize)nc);
        if (!nq) return false;
        RJ.q = nq;
        RJ.cap = nc;
    }
    rq_t *r = &RJ.q[RJ.n];
    r->hash = strdup(hash ? hash : "");
    r->dst = strdup(dst);
    if (!r->hash || !r->dst) { kfree(r->hash); kfree(r->dst); return false; }
    r->type = type;
    r->mtime = mtime;
    r->size = size;
    RJ.n++;
    if (type == 'f') RJ.bytes_total += size;
    return true;
}
static void set_mtime(vnode_t *v, i64 mt) {
    if (!v || !mt) return;
    v->mtime_ns = mt;
    vfs_meta_changed(v);
}
static window_t *g_rw;
static void rj_step(void) {
    if (!RJ.on) return;
    u64 t0 = timer_ticks();
    while (RJ.cur < RJ.n && timer_ticks() - t0 < MT_FATIA_MS) {
        rq_t *r = &RJ.q[RJ.cur];
        if (r->type == 'd') {
            vnode_t *d = vfs_mkdir(r->dst);
            if (!d) RJ.failed++; else { RJ.done++; set_mtime(d, r->mtime); }
            RJ.cur++;
            continue;
        }
        char src[PATHN];
        snprintf(src, sizeof src, "%s/objetos/%s", RJ.store, r->hash);
        vnode_t *sv = vfs_lookup_meta(src);
        if (!sv || sv->dir) { kprintf("maquinatempo: objeto %s não encontrado\n", r->hash); RJ.failed++; RJ.cur++; RJ.off = 0; continue; }
        vnode_t *dv;
        if (RJ.off == 0) {
            char par[PATHN];
            snprintf(par, sizeof par, "%s", r->dst);
            char *sl = strrchr(par, '/');
            if (sl && sl != par) { *sl = 0; vfs_mkdir(par); }
            dv = vfs_create(r->dst);
        } else dv = vfs_lookup_meta(r->dst);
        if (!dv || dv->dir) { RJ.failed++; RJ.cur++; RJ.off = 0; continue; }
        i64 n = RJ.off < sv->size ? vfs_read_at(sv, RJ.off, RJ.chunk, MIN((u64)MT_CHUNK, sv->size - RJ.off)) : 0;
        if (n < 0 || (n == 0 && RJ.off < sv->size) || (n > 0 && !vfs_append(dv, RJ.chunk, (usize)n))) { RJ.failed++; RJ.cur++; RJ.off = 0; continue; }
        RJ.off += (u64)n;
        RJ.bytes += (u64)n;
        if (RJ.off >= sv->size) { set_mtime(dv, r->mtime); RJ.done++; RJ.cur++; RJ.off = 0; }
    }
    if (RJ.cur >= RJ.n) {
        char body[160];
        if (RJ.failed) snprintf(body, sizeof body, "%d item(ns) restaurado(s), %d com erro.", RJ.done, RJ.failed);
        else snprintf(body, sizeof body, "%d item(ns) restaurado(s).", RJ.done);
        notify(RJ.failed ? "Restauração com erros" : "Restauração concluída", body);
        rj_free();
    }
    if (g_rw) wm_invalidate(g_rw);
}

/* ================================================================== tick */
static void mt_tick(app_t *a) {
    (void)a;
    load_settings();
    if (J.phase) { job_step(); if (M.w) wm_invalidate(M.w); }
    if (RJ.on) rj_step();
    if (J.phase || !M.autob || !M.dest[0]) return;
    u64 now_ms = timer_ticks();
    if (now_ms < M.check_at) return;
    M.check_at = now_ms + 10000;                 /* confere a cada 10 s */
    i64 now = kit_now_secs();
    if (M.last_ok && now - M.last_ok < MT_HORA && now >= M.last_ok) return;
    if (M.last_try && now - M.last_try < 600 && now >= M.last_try) return;   /* falhou há pouco: espera 10 min */
    vnode_t *vol = dest_volume();
    if (!vol || !vfs_ext_writable(vol)) return;  /* disco ausente: tenta de novo quando ele aparecer */
    start_backup(false);
}

/* ================================================================== janela de restauração */
static struct {
    snap_t s[MAXSNAP];
    int ns, sel;                    /* sel = índice em s (cronológico); a linha do tempo mostra do mais novo ao mais velho */
    char store[512];
    mt_man_t man;
    bool man_ok;
    int man_for;
    char cwd[PATHN];
    int *rows, nrows;               /* índices de man.e na pasta atual */
    int rsel, scroll, tscroll;
    /* pré-visualização */
    int pv_for;
    surface_t *pv_img;
    char *pv_txt;
    /* conflito */
    char pend_rel[PATHN];
    int pend_entry, pend_snap;
} R = {.sel = -1, .man_for = -1, .pv_for = -1, .rsel = -1};

static void pv_clear(void) {
    if (R.pv_img) surface_free(R.pv_img);
    kfree(R.pv_txt);
    R.pv_img = NULL;
    R.pv_txt = NULL;
    R.pv_for = -1;
}

static int row_cmp(int a, int b) {
    mt_entry_t *x = &R.man.e[a], *y = &R.man.e[b];
    if (x->type != y->type) return x->type == 'd' ? -1 : 1;
    const char *bx = strrchr(x->path, '/'), *by = strrchr(y->path, '/');
    return strcasecmp(bx ? bx + 1 : x->path, by ? by + 1 : y->path);
}
static void rebuild_rows(void) {
    kfree(R.rows);
    R.rows = NULL;
    R.nrows = 0;
    R.rsel = -1;
    R.scroll = 0;
    pv_clear();
    if (!R.man_ok || !R.man.n) return;
    R.rows = kmalloc(sizeof(int) * (usize)R.man.n);
    if (!R.rows) return;
    for (int i = 0; i < R.man.n; i++) if (mt_is_child(R.man.e[i].path, R.cwd)) R.rows[R.nrows++] = i;
    for (int i = 1; i < R.nrows; i++)
        for (int j = i; j > 0 && row_cmp(R.rows[j], R.rows[j - 1]) < 0; j--) { int t = R.rows[j]; R.rows[j] = R.rows[j - 1]; R.rows[j - 1] = t; }
}
static void load_snap(int i) {
    if (i == R.man_for) return;
    mt_man_free(&R.man);
    R.man_ok = i >= 0 && i < R.ns && load_manifest(R.store, R.s[i].name, &R.man);
    R.man_for = i;
    /* a pasta atual pode não existir neste instantâneo: sobe até uma que exista */
    while (R.cwd[0] && R.man_ok) {
        mt_entry_t *e = mt_man_find(&R.man, R.cwd);
        if (e && e->type == 'd') break;
        char *sl = strrchr(R.cwd, '/');
        if (sl) *sl = 0; else R.cwd[0] = 0;
    }
    rebuild_rows();
}
static void refresh_snaps(void) {
    load_settings();
    snprintf(R.store, sizeof R.store, "/Volumes/%s/%s", M.dest, MT_STORE);
    R.ns = M.dest[0] ? list_snaps(R.store, R.s, MAXSNAP, true) : 0;
    R.man_for = -2;
    R.sel = R.ns - 1;
    load_snap(R.sel);
}

static void do_restore(int entry, const char *dst_rel) {
    if (RJ.on || entry < 0 || entry >= R.man.n) return;
    mt_entry_t *e = &R.man.e[entry];
    memset(&RJ, 0, sizeof RJ);
    snprintf(RJ.store, sizeof RJ.store, "%s", R.store);
    RJ.chunk = kmalloc(MT_CHUNK);
    if (!RJ.chunk) { notify("Máquina do Tempo", "Memória insuficiente para restaurar."); return; }
    char home[512], dst[PATHN];
    snprintf(home, sizeof home, "%s", CUR_HOME);
    usize pl = strlen(e->path);
    bool ok = true;
    if (e->type == 'f') {
        snprintf(dst, sizeof dst, "%s/%s", home, dst_rel);
        ok = rj_add(e->hash, dst, 'f', e->mtime, e->size);
    } else {
        /* a pasta e tudo dentro dela, na ordem do manifesto (pastas antes do conteúdo) */
        for (int i = 0; i < R.man.n && ok; i++) {
            mt_entry_t *x = &R.man.e[i];
            if (!mt_under(x->path, e->path)) continue;
            snprintf(dst, sizeof dst, "%s/%s%s", home, dst_rel, x->path + pl);
            ok = rj_add(x->hash, dst, x->type, x->mtime, x->size);
        }
    }
    if (!ok) { rj_free(); notify("Máquina do Tempo", "Memória insuficiente para restaurar."); return; }
    RJ.on = true;
}

/* item atual vai para a Lixeira (Substituir); nome livre "x", "x 2", "x 3"... */
static bool to_trash(vnode_t *v) {
    vnode_t *tr = vfs_mkdir(CUR_TRASH);
    if (!tr) return false;
    char nm[300];
    snprintf(nm, sizeof nm, "%s", v->name);
    for (int k = 2; vfs_child(tr, nm) && k < 1000; k++) snprintf(nm, sizeof nm, "%s %d", v->name, k);
    return vfs_move(v, tr, nm);
}

static void conflict_answer(int button, void *ctx) {
    (void)ctx;
    int e = R.pend_entry;
    if (e < 0 || e >= R.man.n || R.pend_snap != R.man_for) return;
    if (button == 1) {                            /* Manter Ambos: o restaurado leva " (original)" */
        char both[PATHN], abs[PATHN];
        both[0] = 0;
        for (int k = 1; k < 100; k++) {
            mt_both_name_k(R.pend_rel, k, both, sizeof both);
            snprintf(abs, sizeof abs, "%s/%s", CUR_HOME, both);
            if (!both[0] || !vfs_lookup_meta(abs)) break;
        }
        if (both[0]) do_restore(e, both);
    } else if (button == 2) {                     /* Substituir: o atual vai para a Lixeira */
        char abs[PATHN];
        snprintf(abs, sizeof abs, "%s/%s", CUR_HOME, R.pend_rel);
        vnode_t *v = vfs_lookup_meta(abs);
        if (v && !to_trash(v)) { notify("Máquina do Tempo", "Não foi possível mover o item atual para a Lixeira."); return; }
        do_restore(e, R.pend_rel);
    }
    if (g_rw) wm_invalidate(g_rw);
}

static void ask_restore(int entry) {
    if (entry < 0 || entry >= R.man.n || RJ.on) return;
    mt_entry_t *e = &R.man.e[entry];
    char abs[PATHN];
    snprintf(abs, sizeof abs, "%s/%s", CUR_HOME, e->path);
    if (!vfs_lookup_meta(abs)) { do_restore(entry, e->path); return; }
    R.pend_entry = entry;
    R.pend_snap = R.man_for;
    snprintf(R.pend_rel, sizeof R.pend_rel, "%s", e->path);
    static char title[400];
    const char *b = strrchr(e->path, '/');
    snprintf(title, sizeof title, "Já existe “%s” no lugar original.", b ? b + 1 : e->path);
    static const char *btn[] = {"Manter Original", "Manter Ambos", "Substituir"};
    alert_show(title, "Você pode manter o original, manter os dois (o restaurado leva “(original)” no nome) ou substituir o atual, que vai para a Lixeira.",
               btn, 3, conflict_answer, NULL);
}

static void build_preview(int entry) {
    if (entry == R.pv_for) return;
    pv_clear();
    R.pv_for = entry;
    if (entry < 0 || entry >= R.man.n) return;
    mt_entry_t *e = &R.man.e[entry];
    if (e->type != 'f' || !e->hash[0]) return;
    char src[PATHN];
    snprintf(src, sizeof src, "%s/objetos/%s", R.store, e->hash);
    if (kit_is_image(e->path) && e->size <= (8u << 20)) { R.pv_img = kit_load_image(src); if (R.pv_img) return; }
    vnode_t *v = vfs_lookup_meta(src);
    if (!v || v->dir) return;
    usize n = (usize)MIN((u64)4096, v->size);
    char *t = kmalloc(n + 1);
    if (!t) return;
    i64 r = vfs_read_at(v, 0, t, n);
    if (r < 0) r = 0;
    t[r] = 0;
    for (i64 i = 0; i < r; i++) if (!t[i] || ((u8)t[i] < 32 && t[i] != '\n' && t[i] != '\t' && t[i] != '\r')) { kfree(t); return; }
    for (i64 i = 0; i < r; i++) if (t[i] == '\t' || t[i] == '\r') t[i] = ' ';
    R.pv_txt = t;
}

static void fmt_ns(i64 ns, char *out, int n) {
    if (!ns) { snprintf(out, n, "—"); return; }
    i64 s = mt_floordiv(ns, 1000000000LL);
    i64 day = mt_floordiv(s, MT_DIA), sec = s - day * MT_DIA;
    int y, m, d;
    mt_from_days(day, &y, &m, &d);
    snprintf(out, n, "%02d/%02d/%04d %02d:%02d", d, m, y, (int)(sec / 3600), (int)(sec / 60 % 60));
}

static void glyph_back(surface_t *s, int x, int y, int sz, u32 c) { glyph_chevron(s, x, y, sz, c, 1); }

static void rw_paint(window_t *w, ui_t *u) {
    surface_t *s = u->s;
    int tw = 220, cw = u->cw, ch = u->ch;
    int lw = cw - tw;
    gfx_fill(s, 0, 0, cw, ch, T.content_bg);
    /* ---------------- linha do tempo à direita */
    gfx_fill(s, lw, 0, tw, ch, T.window_bg);
    gfx_vline(s, lw, 0, ch, T.separator);
    ui_label(u, lw + 16, 12, "Linha do tempo", FONT_BOLD, 12, T.text2);
    rect_t tv = rect_make(lw, 34, tw, ch - 34);
    rect_t pc = surface_push_clip(s, tv);
    int y = tv.y - R.tscroll;
    for (int k = R.ns - 1; k >= 0; k--) {
        rect_t r = rect_make(lw, y, tw, 40);
        if (y + 40 >= tv.y && y < tv.y + tv.h) {
            bool sel = k == R.sel;
            if (ui_list_row(u, 300000 + k, r, sel, false)) { R.sel = k; load_snap(k); }
            i64 day = mt_floordiv(R.s[k].t, MT_DIA), sec = R.s[k].t - day * MT_DIA;
            int yy, mm, dd;
            mt_from_days(day, &yy, &mm, &dd);
            char l1[64], l2[32];
            i64 today = mt_floordiv(kit_now_secs(), MT_DIA);
            if (day == today) snprintf(l1, sizeof l1, "Hoje");
            else if (day == today - 1) snprintf(l1, sizeof l1, "Ontem");
            else snprintf(l1, sizeof l1, "%d de %s de %d", dd, kit_month[mm - 1], yy);
            snprintf(l2, sizeof l2, "%02d:%02d:%02d", (int)(sec / 3600), (int)(sec / 60 % 60), (int)(sec % 60));
            u32 c1 = sel ? RGB(255, 255, 255) : T.text, c2 = sel ? RGBA(255, 255, 255, 210) : T.text2;
            /* marca da linha do tempo */
            gfx_circle(s, lw + 22, y + 20, sel ? 5 : 3.5f, sel ? RGB(255, 255, 255) : T.accent);
            ui_label(u, lw + 36, y + 4, l1, FONT_MEDIUM, 12.5f, c1);
            ui_label(u, lw + 36, y + 21, l2, FONT_REGULAR, 11, c2);
        }
        y += 42;
    }
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, tv, R.ns * 42 + 8, &R.tscroll);
    if (!R.ns) ui_label(u, lw + 16, 44, M.dest[0] ? "Nenhum backup ainda." : "Nenhum disco escolhido.", FONT_REGULAR, 12, T.text3);

    /* ---------------- barra superior: voltar e caminho */
    gfx_fill(s, 0, 0, lw, 44, T.window_bg);
    gfx_hline(s, 0, 44, lw, T.separator);
    if (ui_button_icon(u, UI_ID, rect_make(12, 9, 30, 26), glyph_back, R.cwd[0] != 0) && R.cwd[0]) {
        char *sl = strrchr(R.cwd, '/');
        if (sl) *sl = 0; else R.cwd[0] = 0;
        rebuild_rows();
    }
    char crumb[PATHN + 256];
    const char *hn = strrchr(R.man_ok && R.man.origem[0] ? R.man.origem : CUR_HOME, '/');
    snprintf(crumb, sizeof crumb, "%s", hn ? hn + 1 : "Início");
    usize cl = strlen(crumb);
    for (const char *p = R.cwd; R.cwd[0] && cl + 8 < sizeof crumb; p++) {
        if (p == R.cwd || *p == '/') { memcpy(crumb + cl, " › ", 5); cl += 5; if (*p == '/') continue; }
        if (!*p) break;
        crumb[cl++] = *p;
    }
    crumb[cl] = 0;
    text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 13, 52, 27, lw - 64, T.text, crumb);

    /* ---------------- lista */
    int pvh = 150, by = ch - 52;
    rect_t lv = rect_make(0, 72, lw, by - pvh - 72);
    int xs_size = lw - 260, xs_date = lw - 150;
    gfx_fill(s, 0, 45, lw, 26, T.window_bg);
    ui_label(u, 40, 51, "Nome", FONT_MEDIUM, 11.5f, T.text2);
    ui_label(u, xs_size, 51, "Tamanho", FONT_MEDIUM, 11.5f, T.text2);
    ui_label(u, xs_date, 51, "Modificado", FONT_MEDIUM, 11.5f, T.text2);
    gfx_hline(s, 0, 71, lw, T.separator);
    pc = surface_push_clip(s, lv);
    y = lv.y - R.scroll;
    for (int i = 0; i < R.nrows; i++, y += 24) {
        if (y + 24 < lv.y || y >= lv.y + lv.h) continue;
        mt_entry_t *e = &R.man.e[R.rows[i]];
        bool sel = R.rsel == i;
        if (ui_list_row(u, 400000 + i, rect_make(0, y, lw, 24), sel, i & 1)) {
            if (u->dblclick && sel && e->type == 'd') {
                snprintf(R.cwd, sizeof R.cwd, "%s", e->path);
                rebuild_rows();
                break;
            }
            R.rsel = i;
        }
        const char *nm = strrchr(e->path, '/');
        nm = nm ? nm + 1 : e->path;
        if (e->type == 'd') icon_folder(s, 16, y + 3, 18, RGB(104, 182, 240));
        else icon_document(s, 16, y + 3, 18, NULL);
        u32 c = sel ? RGB(255, 255, 255) : T.text;
        text_draw_ellipsis(s, font_get(FONT_REGULAR), 12.5f, 40, y + 17, xs_size - 52, c, nm);
        char sz[32], dt[32];
        if (e->type == 'd') snprintf(sz, sizeof sz, "—"); else mt_fmt_bytes(e->size, sz, sizeof sz);
        fmt_ns(e->mtime, dt, sizeof dt);
        text_draw(s, font_get(FONT_REGULAR), 12, xs_size, y + 17, sel ? c : T.text2, sz);
        text_draw(s, font_get(FONT_REGULAR), 12, xs_date, y + 17, sel ? c : T.text2, dt);
    }
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, lv, R.nrows * 24 + 8, &R.scroll);
    if (!R.nrows) ui_label_center(u, lv, R.man_ok ? "Pasta vazia neste instantâneo." : "Escolha um instantâneo na linha do tempo.", FONT_REGULAR, 13, T.text3);

    /* ---------------- pré-visualização */
    rect_t pv = rect_make(12, by - pvh + 6, lw - 24, pvh - 12);
    gfx_round_rect(s, pv.x, pv.y, pv.w, pv.h, 8, T.window_bg);
    gfx_round_rect_stroke(s, pv.x, pv.y, pv.w, pv.h, 8, 1, T.separator);
    int ent = R.rsel >= 0 && R.rsel < R.nrows ? R.rows[R.rsel] : -1;
    build_preview(ent);
    pc = surface_push_clip(s, rect_inset(pv, 6));
    if (ent < 0) ui_label_center(u, pv, "Selecione um item para ver a pré-visualização.", FONT_REGULAR, 12, T.text3);
    else if (R.pv_img) {
        int iw = R.pv_img->w, ih = R.pv_img->h, mw = pv.w - 16, mh = pv.h - 16;
        int dw = iw, dh = ih;
        if (dw > mw) { dh = dh * mw / dw; dw = mw; }
        if (dh > mh) { dw = dw * mh / dh; dh = mh; }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        gfx_blit_scaled(s, R.pv_img, pv.x + (pv.w - dw) / 2, pv.y + (pv.h - dh) / 2, dw, dh, 255);
    } else if (R.pv_txt) text_wrap(s, font_get(FONT_REGULAR), 11.5f, rect_make(pv.x + 10, pv.y + 8, pv.w - 20, pv.h - 16), 15, T.text, R.pv_txt, true);
    else {
        mt_entry_t *e = &R.man.e[ent];
        char l[96], sz[32];
        if (e->type == 'd') {
            int k = 0;
            for (int i = 0; i < R.man.n; i++) if (R.man.e[i].type == 'f' && mt_under(R.man.e[i].path, e->path)) k++;
            snprintf(l, sizeof l, "Pasta com %d arquivo(s)", k);
        } else { mt_fmt_bytes(e->size, sz, sizeof sz); snprintf(l, sizeof l, "Arquivo de %s (sem pré-visualização)", sz); }
        ui_label_center(u, pv, l, FONT_REGULAR, 12, T.text2);
    }
    surface_pop_clip(s, pc);

    /* ---------------- rodapé */
    gfx_hline(s, 0, by, lw, T.separator);
    if (RJ.on) {
        char t[96], a[32], b[32];
        mt_fmt_bytes(RJ.bytes, a, sizeof a);
        mt_fmt_bytes(RJ.bytes_total, b, sizeof b);
        snprintf(t, sizeof t, "Restaurando %d de %d — %s de %s", RJ.cur, RJ.n, a, b);
        ui_label(u, 16, by + 10, t, FONT_REGULAR, 12, T.text2);
        ui_progress_bar(u, rect_make(16, by + 30, lw - 260, 6), RJ.bytes_total ? (float)RJ.bytes / (float)RJ.bytes_total : -1, true);
    }
    if (ui_button_style(u, UI_ID, rect_make(lw - 228, by + 12, 100, 28), "Fechar", BTN_GRAY, true, NULL)) { wm_close(w); return; }
    if (ui_button_style(u, UI_ID, rect_make(lw - 118, by + 12, 104, 28), "Restaurar", BTN_FILLED | BTN_DEFAULT, ent >= 0 && !RJ.on, NULL)) ask_restore(ent);
    if (RJ.on) u->repaint = true;
}

static void rw_close(window_t *w) {
    (void)w;
    g_rw = NULL;
    pv_clear();
    kfree(R.rows);
    R.rows = NULL;
    R.nrows = 0;
    mt_man_free(&R.man);
    R.man_ok = false;
    R.man_for = -1;
}

static void open_restore(void) {
    if (g_rw) { wm_focus(g_rw); return; }
    R.cwd[0] = 0;
    R.tscroll = 0;
    refresh_snaps();
    g_rw = wm_create(&app_maquinatempo, "Máquina do Tempo — Restaurar", -1, -1, 940, 620, WIN_RESIZABLE);
    if (!g_rw) return;
    g_rw->paint = rw_paint;
    g_rw->on_close = rw_close;
    g_rw->min_w = 760;
    g_rw->min_h = 480;
}

/* ================================================================== janela de ajustes */
static void scan_vols(void) {
    M.nvols = 0;
    vnode_t *vols = vfs_lookup("/Volumes");
    for (vnode_t *c = vols && vols->dir ? vols->child : NULL; c && M.nvols < MAXVOL; c = c->next) {
        if (!vfs_is_volume(c)) continue;
        int i = M.nvols++;
        snprintf(M.vols[i], sizeof M.vols[i], "%s", c->name);
        M.vwrite[i] = vfs_ext_writable(c);
        mos_statfs_t sf;
        if (!vfs_statfs(c, &sf)) { M.vtotal[i] = sf.total; M.vavail[i] = sf.avail; }
        else M.vtotal[i] = M.vavail[i] = 0;
    }
}

static char consent_vol[160];
static void consent_answer(int button, void *ctx) {
    (void)ctx;
    if (button != 0) return;
    char p[200];
    snprintf(p, sizeof p, "/Volumes/%s", consent_vol);
    vnode_t *vol = vfs_lookup(p);
    char err[160] = "";
    if (vol && vfs_is_volume(vol) && vol_enable_write(vol, err, sizeof err)) notify("Gravação permitida", vol->name);
    else notify("Gravação não liberada", err[0] ? err : "Volume indisponível.");
    M.vscan = 0;
    if (M.w) wm_invalidate(M.w);
}
static void ask_write(const char *name) {
    static char title[300];
    static const char *btn[] = {"Permitir gravação", "Cancelar"};
    snprintf(consent_vol, sizeof consent_vol, "%s", name);
    snprintf(title, sizeof title, "Permitir que o mOS grave em “%s”?", name);
    alert_show(title, "A Máquina do Tempo guarda os backups neste volume. Só ele fica gravável, até você ejetá-lo; nenhum outro disco é liberado. Partições EFI, o disco do sistema e volumes cuja origem não foi confirmada são recusados.",
               btn, 2, consent_answer, NULL);
}

static void mt_icon(surface_t *s, int x, int y, int sz);

static void row(ui_t *u, int x, int y, int w, const char *k, const char *v) {
    ui_label(u, x, y, k, FONT_REGULAR, 12.5f, T.text2);
    text_draw_ellipsis(u->s, font_get(FONT_MEDIUM), 12.5f, x + 170, y + text_ascent(font_get(FONT_MEDIUM), 12.5f), w - 170, T.text, v);
}

static void mw_paint(window_t *w, ui_t *u) {
    surface_t *s = u->s;
    int cw = u->cw, ch = u->ch;
    gfx_fill(s, 0, 0, cw, ch, T.window_bg);
    if (!M.vscan || timer_ticks() - M.vscan > 2000) { scan_vols(); M.vscan = timer_ticks(); }

    /* ---------------- cabeçalho */
    mt_icon(s, 18, 12, 64);
    ui_label(u, 94, 20, "Máquina do Tempo", FONT_BOLD, 19, T.text);
    ui_label(u, 94, 46, "Faz backup da sua pasta pessoal num disco externo e guarda versões antigas.", FONT_REGULAR, 12, T.text2);
    ui_label(u, cw - 196, 30, "Backup automático", FONT_REGULAR, 12.5f, T.text);
    bool ab = M.autob;
    ui_switch(u, UI_ID, cw - 66, 28, &ab);
    if (ab != M.autob) { M.autob = ab; M.check_at = 0; save_settings(); }

    /* ---------------- disco */
    int y = 92;
    ui_label(u, 20, y, "Disco de backup", FONT_SEMIBOLD, 13, T.text);
    y += 22;
    rect_t g1 = rect_make(16, y, cw - 32, 62);
    ui_group_box(u, g1);
    static const char *items[MAXVOL + 2];
    static char labels[MAXVOL + 2][160];
    int vidx[MAXVOL + 2];                          /* item do menu -> índice em M.vols (-1 = nenhum) */
    int n = 0, sel = 0;
    if (!M.dest[0]) { items[n] = "Escolher disco…"; vidx[n++] = -1; }
    bool found = false;
    for (int i = 0; i < M.nvols; i++) {
        snprintf(labels[n], sizeof labels[n], "%s%s", M.vols[i], M.vwrite[i] ? "" : " (somente leitura)");
        items[n] = labels[n];
        if (!strcmp(M.vols[i], M.dest)) { sel = n; found = true; }
        vidx[n++] = i;
    }
    if (M.dest[0] && !found) {                    /* escolhido, mas desconectado */
        snprintf(labels[n], sizeof labels[n], "%s (desconectado)", M.dest);
        items[n] = labels[n];
        vidx[n] = -1;
        sel = n++;
    }
    if (!M.nvols && !M.dest[0]) ui_label(u, 30, y + 12, "Nenhum disco em /Volumes. Conecte um disco ou pendrive.", FONT_REGULAR, 12.5f, T.text2);
    else {
        int ns = ui_popup(u, UI_ID, rect_make(28, y + 10, 300, 26), items, n, sel);
        if (ns != sel && ns >= 0 && ns < n && vidx[ns] >= 0 && !J.phase) {
            snprintf(M.dest, sizeof M.dest, "%s", M.vols[vidx[ns]]);
            M.nsnaps = 0;
            M.store_bytes = 0;
            M.last_ok = M.last_total = M.last_new = 0;
            M.last_files = 0;
            M.fail[0] = 0;
            /* um disco que já tem backups: lê o estado dele */
            char st[300];
            snprintf(st, sizeof st, "/Volumes/%s/%s", M.dest, MT_STORE);
            static snap_t sn[MAXSNAP];
            M.nsnaps = list_snaps(st, sn, MAXSNAP, true);
            if (M.nsnaps) M.last_ok = sn[M.nsnaps - 1].t;
            scan_objects(st, NULL, &M.store_bytes);
            save_settings();
        }
    }
    int vi = -1;
    for (int i = 0; i < M.nvols; i++) if (!strcmp(M.vols[i], M.dest)) vi = i;
    char info[160] = "";
    if (vi >= 0) {
        char t[32], a[32];
        mt_fmt_bytes(M.vtotal[vi], t, sizeof t);
        if (M.vavail[vi]) { mt_fmt_bytes(M.vavail[vi], a, sizeof a); snprintf(info, sizeof info, "%s livres de %s", a, t); }
        else if (M.vtotal[vi]) snprintf(info, sizeof info, "%s no total (o espaço livre não é informado)", t);
        ui_label(u, 28, y + 42, info, FONT_REGULAR, 11.5f, T.text2);
        if (!M.vwrite[vi]) {
            if (ui_button_style(u, UI_ID, rect_make(cw - 196, y + 15, 164, 28), "Permitir gravação…", BTN_GRAY, true, NULL)) ask_write(M.vols[vi]);
        } else ui_label(u, cw - 150, y + 21, "Pronto para backup", FONT_MEDIUM, 12, RGB(52, 168, 83));
    }

    /* ---------------- estado */
    y += 78;
    ui_label(u, 20, y, "Estado", FONT_SEMIBOLD, 13, T.text);
    y += 22;
    rect_t g2 = rect_make(16, y, cw - 32, 132);
    ui_group_box(u, g2);
    char v[200];
    if (J.phase) {
        char a[32], b[32], t[200];
        mt_fmt_bytes(J.bytes_done, a, sizeof a);
        mt_fmt_bytes(J.bytes_total, b, sizeof b);
        const char *fase = J.phase == JB_SCAN ? "Preparando" : J.phase == JB_COPY ? "Fazendo backup" : J.phase == JB_COMMIT ? "Gravando no disco" : "Limpando backups antigos";
        snprintf(t, sizeof t, "%s: %d de %d arquivos — %s de %s", fase, J.files_done, J.files_total, a, b);
        ui_label(u, 30, y + 14, t, FONT_MEDIUM, 12.5f, T.text);
        float f = J.phase == JB_COPY && J.bytes_total ? (float)J.bytes_done / (float)J.bytes_total : J.phase >= JB_COMMIT ? 1.0f : -1;
        ui_progress_bar(u, rect_make(30, y + 40, cw - 92, 8), f, true);
        mt_fmt_bytes(J.bytes_new, a, sizeof a);
        snprintf(t, sizeof t, "Novos no disco: %s%s", a, J.skipped ? " · alguns arquivos não puderam ser lidos" : "");
        ui_label(u, 30, y + 58, t, FONT_REGULAR, 12, T.text2);
        fmt_when(M.last_ok, v, sizeof v);
        row(u, 30, y + 84, cw - 92, "Último backup:", v);
        u->repaint = true;
    } else {
        fmt_when(M.last_ok, v, sizeof v);
        row(u, 30, y + 12, cw - 92, "Último backup:", v);
        if (!M.autob) snprintf(v, sizeof v, "Backups automáticos desligados");
        else if (!M.dest[0]) snprintf(v, sizeof v, "Escolha um disco");
        else { i64 nx = M.last_ok ? M.last_ok + MT_HORA : kit_now_secs(); if (nx < kit_now_secs()) nx = kit_now_secs(); fmt_when(nx, v, sizeof v); }
        row(u, 30, y + 34, cw - 92, "Próximo backup:", v);
        char a[32], b[32];
        mt_fmt_bytes(M.last_total, a, sizeof a);
        mt_fmt_bytes(M.last_new, b, sizeof b);
        if (M.last_files) snprintf(v, sizeof v, "%s em %d arquivo(s) — %s novos", a, M.last_files, b); else snprintf(v, sizeof v, "—");
        row(u, 30, y + 56, cw - 92, "Tamanho do último:", v);
        mt_fmt_bytes(M.store_bytes, a, sizeof a);
        snprintf(v, sizeof v, "%d instantâneo(s), %s no disco", M.nsnaps, a);
        row(u, 30, y + 78, cw - 92, "Backups guardados:", v);
        if (M.fail[0]) row(u, 30, y + 100, cw - 92, "Atenção:", M.fail);
    }

    /* ---------------- exclusões */
    y += 148;
    ui_label(u, 20, y, "Excluir do backup", FONT_SEMIBOLD, 13, T.text);
    y += 22;
    int lh = ch - 60 - y - 36;
    rect_t g3 = rect_make(16, y, cw - 32, MAX(60, lh));
    ui_group_box(u, g3);
    rect_t pc = surface_push_clip(s, rect_inset(g3, 2));
    int ry = y + 6;
    ui_label(u, 30, ry + 4, "Backups.mosbackup (a própria pasta de backup)", FONT_REGULAR, 12, T.text3);
    ry += 24;
    for (int i = 0; i < M.nex; i++, ry += 24) {
        bool sl = M.exsel == i;
        if (ui_list_row(u, 500000 + i, rect_make(16, ry, cw - 32, 24), sl, false)) M.exsel = i;
        ui_label(u, 30, ry + 4, M.ex[i], FONT_REGULAR, 12.5f, sl ? RGB(255, 255, 255) : T.text);
    }
    surface_pop_clip(s, pc);
    int fy = y + MAX(60, lh) + 8;
    bool enter = ui_textfield(u, UI_ID, rect_make(16, fy, cw - 32 - 200, 26), M.newex, sizeof M.newex, "Caminho dentro da pasta pessoal (ex.: Filmes)");
    if ((ui_button_style(u, UI_ID, rect_make(cw - 208, fy, 92, 26), "Adicionar", BTN_GRAY, M.newex[0] != 0, NULL) || enter) && M.newex[0]) {
        add_exclusion(M.newex);
        M.newex[0] = 0;
        save_settings();
    }
    if (ui_button_style(u, UI_ID, rect_make(cw - 108, fy, 92, 26), "Remover", BTN_GRAY, M.exsel >= 0 && M.exsel < M.nex, NULL)) {
        for (int i = M.exsel; i < M.nex - 1; i++) memcpy(M.ex[i], M.ex[i + 1], sizeof M.ex[0]);
        M.nex--;
        M.exsel = -1;
        save_settings();
    }

    /* ---------------- rodapé */
    int by = ch - 44;
    gfx_hline(s, 0, by - 8, cw, T.separator);
    if (ui_button_style(u, UI_ID, rect_make(16, by, 220, 28), "Entrar na Máquina do Tempo…", BTN_GRAY, M.dest[0] != 0, NULL)) open_restore();
    if (J.phase) { if (ui_button_style(u, UI_ID, rect_make(cw - 186, by, 170, 28), "Parar Backup", BTN_GRAY, true, NULL)) stop_backup(); }
    else if (ui_button_style(u, UI_ID, rect_make(cw - 186, by, 170, 28), "Fazer Backup Agora", BTN_FILLED, M.dest[0] != 0, NULL)) start_backup(true);
}

static void mw_close(window_t *w) { (void)w; M.w = NULL; }

static void mt_launch(app_t *a) {
    (void)a;
    load_settings();
    if (M.w) { wm_focus(M.w); return; }
    M.exsel = -1;
    M.vscan = 0;
    M.w = wm_create(&app_maquinatempo, "Máquina do Tempo", -1, -1, 620, 640, WIN_NO_ZOOM);
    if (!M.w) return;
    M.w->paint = mw_paint;
    M.w->on_close = mw_close;
}

static void mt_quit(app_t *a) {
    (void)a;
    /* o app sai do Dock, mas o backup continua: o tick roda com o app fechado */
}

/* ================================================================== ícone (desenho original) */
static void mt_icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    kit_tile(s, x, y, sz, RGB(46, 120, 110), RGB(18, 62, 66));
    float cx = x + 32 * u, cy = y + 33 * u;
    /* seta circular no sentido anti-horário, em volta do relógio */
    gfx_ring_arc(s, cx, cy, 21 * u, 3.2f * u, 0.55f, 2 * PI_F - 0.05f, RGB(150, 235, 200));
    float a = 0.55f, r = 19.4f * u;
    float px = cx + fsin(a) * r, py = cy - fcos(a) * r;
    float tx = -fcos(a), ty = -fsin(a);           /* tangente no sentido anti-horário */
    float nx = fsin(a), ny = -fcos(a);            /* normal para fora */
    float h = 7.5f * u;
    float tri[6] = {px + tx * h, py + ty * h, px + nx * h * 0.75f - tx * h * 0.2f, py + ny * h * 0.75f - ty * h * 0.2f,
                    px - nx * h * 0.75f - tx * h * 0.2f, py - ny * h * 0.75f - ty * h * 0.2f};
    gfx_polygon(s, tri, 3, RGB(150, 235, 200));
    /* mostrador */
    gfx_circle(s, cx, cy, 15 * u, RGB(248, 250, 248));
    gfx_circle_stroke(s, cx, cy, 15 * u, 1.2f * u, RGBA(0, 0, 0, 60));
    for (int i = 0; i < 12; i++) {
        float t = i * 2 * PI_F / 12, r0 = (i % 3 ? 12.6f : 11.2f) * u;
        gfx_line(s, cx + fsin(t) * r0, cy - fcos(t) * r0, cx + fsin(t) * 13.6f * u, cy - fcos(t) * 13.6f * u, MAX(1.0f, 1.1f * u), RGB(60, 70, 70));
    }
    gfx_line(s, cx, cy, cx - 6.5f * u, cy - 5 * u, 2.2f * u, RGB(30, 40, 40));   /* ponteiro das horas (10h) */
    gfx_line(s, cx, cy, cx, cy - 11 * u, 1.6f * u, RGB(30, 40, 40));             /* minutos (12) */
    gfx_circle(s, cx, cy, 1.8f * u, RGB(220, 80, 60));
}

app_t app_maquinatempo = {.name = "Máquina do Tempo", .exec = "maquinatempo", .draw_icon = mt_icon, .launch = mt_launch,
                          .tick = mt_tick, .on_quit = mt_quit, .always_tick = true};

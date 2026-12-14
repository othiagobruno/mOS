/*
 * mOS — VFS: árvore de vnodes em memória. Os arquivos do pendrive (\mOS\) viram vnodes em RAM;
 * imagens .dmg/.img encontradas são montadas automaticamente em /Volumes/<nome do volume>.
 * Diretórios de volumes montados só são lidos do disco na primeira vez que alguém os abre.
 */
#include "fs.h"

static dnode_t *s_root, *s_volumes;
static dmount_t *s_mounts;

dnode_t *dfs_root(void) { return s_root; }
dmount_t *dfs_mounts(void) { return s_mounts; }

static dnode_t *new_node(const char *name, u8 type) {
    dnode_t *n = kcalloc(1, sizeof(*n));
    if (!n) return NULL;
    n->name = strdup(name);
    n->type = type;
    n->mode = type == DN_DIR ? 0755 : 0644;
    return n;
}

dnode_t *dfs_new_child(dnode_t *dir, const char *name, u8 type, u64 size) {
    dnode_t *n = new_node(name, type);
    if (!n) return NULL;
    n->size = size;
    n->parent = dir;
    n->mnt = dir->mnt;
    n->hidden = name[0] == '.';
    /* mantém os filhos em ordem alfabética (sem diferenciar maiúsculas), como o Finder */
    dnode_t **pp = &dir->child;
    while (*pp && strcasecmp((*pp)->name, name) < 0) pp = &(*pp)->next;
    n->next = *pp;
    *pp = n;
    return n;
}

static dnode_t *child_named(dnode_t *dir, const char *name, usize len, bool icase) {
    for (dnode_t *c = dfs_first_child(dir); c; c = c->next)
        if (strlen(c->name) == len && (icase ? !strncasecmp(c->name, name, len) : !strncmp(c->name, name, len))) return c;
    return NULL;
}

dnode_t *dfs_lookup(const char *path) {
    dnode_t *n = s_root;
    while (n && *path) {
        while (*path == '/') path++;
        if (!*path) break;
        const char *e = path;
        while (*e && *e != '/') e++;
        usize len = (usize)(e - path);
        if (len == 2 && path[0] == '.' && path[1] == '.') n = n->parent ? n->parent : n;
        else if (!(len == 1 && path[0] == '.')) {
            if (n->type != DN_DIR) return NULL;
            dnode_t *c = child_named(n, path, len, false);
            n = c ? c : child_named(n, path, len, true);
        }
        path = e;
    }
    return n;
}

dnode_t *dfs_first_child(dnode_t *dir) {
    if (!dir || dir->type != DN_DIR) return NULL;
    if (!dir->listed) {
        dir->listed = true;
        if (dir->mnt && dir->mnt->ops->readdir && !dir->mnt->ops->readdir(dir->mnt, dir))
            kprintf("dfs: erro ao ler o diretório %s\n", dir->name);
    }
    return dir->child;
}

i64 dfs_read(dnode_t *f, u64 off, void *buf, u64 len) {
    if (!f || f->type == DN_DIR) return -1;
    if (off >= f->size) return 0;
    len = MIN(len, f->size - off);
    if (f->mem) { memcpy(buf, f->mem + off, len); return (i64)len; }
    if (f->mnt && f->mnt->ops->read) return f->mnt->ops->read(f->mnt, f, off, buf, len);
    return -1;
}

u8 *dfs_read_all(dnode_t *f, u64 max, u64 *out_len) {
    if (!f || f->type == DN_DIR || f->size > max) return NULL;
    u8 *b = kmalloc(f->size + 1);
    if (!b) { kprintf("dfs[diag]: sem memória para %s (%llu bytes)\n", f->name, (u64)f->size); return NULL; }
    i64 r = dfs_read(f, 0, b, f->size);
    if (r < 0) { kprintf("dfs[diag]: erro de leitura em %s (%llu bytes)\n", f->name, (u64)f->size); kfree(b); return NULL; }
    b[r] = 0;
    if (out_len) *out_len = (u64)r;
    return b;
}

void dfs_path(dnode_t *n, char *buf, usize len) {
    if (!n->parent) { snprintf(buf, len, "/"); return; }
    char tmp[1024];
    tmp[0] = 0;
    for (dnode_t *p = n; p && p->parent; p = p->parent) {
        char t2[1024];
        snprintf(t2, sizeof(t2), "/%s%s", p->name, tmp);
        strncpy(tmp, t2, sizeof(tmp) - 1);
        tmp[sizeof(tmp) - 1] = 0;
    }
    snprintf(buf, len, "%s", tmp);
}

/* ------------------------------------------------------------ montagem */
static dimage_t *s_cur_img; /* imagem sendo sondada (dfs_attach associa os volumes a ela) */

dmount_t *dfs_attach(const dfs_ops_t *ops, blkdev_t *dev, const char *volname, const char *source,
                     const char *fmt, void *priv, u64 root_ino) {
    dmount_t *m = kcalloc(1, sizeof(*m));
    if (!m) return NULL;
    m->ops = ops;
    m->dev = dev;
    m->priv = priv;
    m->img = s_cur_img;
    if (m->img) m->img->mounts++;
    strncpy(m->volname, volname && *volname ? volname : "Sem Título", sizeof(m->volname) - 1);
    strncpy(m->source, source ? source : "", sizeof(m->source) - 1);
    strncpy(m->format, fmt ? fmt : "", sizeof(m->format) - 1);
    /* "/" não pode aparecer em nome de diretório */
    char name[sizeof(m->volname)];
    strcpy(name, m->volname);
    for (char *c = name; *c; c++) if (*c == '/') *c = ':';
    char uniq[sizeof(name) + 12];
    strcpy(uniq, name);
    for (int i = 1; child_named(s_volumes, uniq, strlen(uniq), false); i++) snprintf(uniq, sizeof(uniq), "%s %d", name, i);
    dnode_t *r = dfs_new_child(s_volumes, uniq, DN_DIR, 0);
    if (!r) { if (m->img) m->img->mounts--; kfree(m); return NULL; }
    r->mnt = m;
    r->ino = root_ino;
    m->root = r;
    m->next = s_mounts;
    s_mounts = m;
    kprintf("dfs: montado \"%s\" (%s, %s) em /Volumes/%s\n", m->volname, ops->name, m->format, uniq);
    return m;
}

static void free_tree(dmount_t *m, dnode_t *n) {
    dnode_t *c = n->child;
    while (c) { dnode_t *nx = c->next; free_tree(m, c); c = nx; }
    if (n->priv && m->ops->free_node) m->ops->free_node(n);
    kfree(n->name);
    kfree(n->priv);
    kfree(n);
}

static void image_release(dimage_t *img) {
    for (int i = 0; i < img->nparts; i++) blk_release(img->parts[i]);
    blk_release(img->disk);
    kfree(img->owned);
    kfree(img);
}

void dfs_unmount(dmount_t *m) {
    for (dnode_t **pp = &s_volumes->child; *pp; pp = &(*pp)->next)
        if (*pp == m->root) { *pp = m->root->next; break; }
    for (dmount_t **pp = &s_mounts; *pp; pp = &(*pp)->next)
        if (*pp == m) { *pp = m->next; break; }
    kprintf("dfs: ejetado \"%s\"\n", m->volname);
    free_tree(m, m->root);
    if (m->ops->unmount) m->ops->unmount(m);
    if (m->img && --m->img->mounts == 0) image_release(m->img);
    kfree(m);
}

void dfs_trim(void) {
    for (dmount_t *m = s_mounts; m; m = m->next)
        if (m->ops->trim) m->ops->trim(m);
}
/* procura sistemas de arquivos conhecidos em um disco: volume direto ou tabela de partições */
static int probe_volume(blkdev_t *d, const char *src, const char *fmt) {
    int n = apfs_probe(d, src, fmt);
    if (!n) n = hfsplus_probe(d, src, fmt);
    if (!n) n = fat_probe(d, src, fmt);
    return n;
}

/* sonda uma partição; se montou algo, a imagem passa a ser dona do slice */
static int probe_part(blkdev_t *p, const char *src, const char *fmt) {
    if (!p) return 0;
    int k = probe_volume(p, src, fmt);
    if (k && s_cur_img && s_cur_img->nparts < (int)ARRAY_LEN(s_cur_img->parts)) s_cur_img->parts[s_cur_img->nparts++] = p;
    else if (!k) blk_release(p);
    return k;
}

static int probe_disk(blkdev_t *disk, const char *src, const char *fmt) {
    int n = probe_volume(disk, src, fmt);
    if (n) return n;
    u8 *s = kmalloc(4096);
    if (!s) return 0;
    if (!blk_read(disk, 0, s, MIN(4096, disk->size))) { kfree(s); return 0; }
    if (!memcmp(s + 512, "EFI PART", 8)) {                       /* GPT */
        u64 lba = le64(s + 512 + 72);
        u32 cnt = le32(s + 512 + 80), esz = le32(s + 512 + 84);
        u8 *e = kmalloc(esz ? esz : 128);
        for (u32 i = 0; e && i < MIN(cnt, 128u) && esz >= 56 && esz <= 4096; i++) {
            if (!blk_read(disk, lba * 512 + (u64)i * esz, e, esz)) break;
            static const u8 zero[16];
            if (!memcmp(e, zero, 16)) continue;
            u64 first = le64(e + 32), last = le64(e + 40);
            if (last < first) continue;
            blkdev_t *p = blk_slice(disk, first * 512, (last - first + 1) * 512);
            n += probe_part(p, src, fmt);
        }
        kfree(e);
    } else if (be16(s + 512) == 0x504D) {                         /* Apple Partition Map */
        u32 bsz = be16(s) == 0x4552 && be16(s + 2) ? be16(s + 2) : 512;
        u32 cnt = be32(s + 512 + 4);
        u8 *e = kmalloc(512);
        for (u32 i = 1; e && i <= MIN(cnt, 64u); i++) {
            if (!blk_read(disk, (u64)i * bsz, e, 512) || be16(e) != 0x504D) break;
            const char *type = (const char *)e + 48;
            if (!strncmp(type, "Apple_partition_map", 19) || !strncmp(type, "Apple_Free", 10) ||
                !strncmp(type, "Apple_Driver", 12)) continue;
            u64 start = (u64)be32(e + 8) * bsz, len = (u64)be32(e + 12) * bsz;
            blkdev_t *p = blk_slice(disk, start, len);
            n += probe_part(p, src, fmt);
        }
        kfree(e);
    } else if (s[510] == 0x55 && s[511] == 0xAA) {               /* MBR */
        for (int i = 0; i < 4; i++) {
            const u8 *e = s + 446 + i * 16;
            if (!e[4]) continue;
            blkdev_t *p = blk_slice(disk, (u64)le32(e + 8) * 512, (u64)le32(e + 12) * 512);
            n += probe_part(p, src, fmt);
        }
    }
    kfree(s);
    return n;
}

static int mount_disk_image(blkdev_t *disk, const char *path, u8 *owned);

static int mount_image(const u8 *data, u64 size, const char *path, u8 *owned) {
    char err[96] = "";
    if (!s_root) dfs_init();
    blkdev_t *disk = dmg_open(data, size, err, sizeof(err));
    if (!disk) { kprintf("dfs: %s: %s\n", path, err); kfree(owned); return 0; }
    return mount_disk_image(disk, path, owned);
}

static int mount_disk_image(blkdev_t *disk, const char *path, u8 *owned) {
    dimage_t *img = kcalloc(1, sizeof(*img));
    if (!img) { blk_release(disk); kfree(owned); return 0; }
    img->disk = disk;
    img->owned = owned;
    s_cur_img = img;
    int n = probe_disk(disk, path, dmg_format_name(disk));
    s_cur_img = NULL;
    if (!n) { kprintf("dfs: %s: nenhum volume HFS+ ou APFS encontrado\n", path); image_release(img); }
    return n;
}

dmount_t *dfs_find_source(const char *path) {
    for (dmount_t *m = s_mounts; m; m = m->next)
        if (!strcmp(m->source, path)) return m;
    return NULL;
}

/* disco físico (AHCI...): sonda através de uma fatia do disco inteiro, para que image_release
 * libere só a fatia e nunca o blkdev do driver */
int dfs_mount_disk(blkdev_t *disk, const char *name) {
    if (!s_root) dfs_init();
    blkdev_t *whole = blk_slice(disk, 0, disk->size);
    dimage_t *img = whole ? kcalloc(1, sizeof(*img)) : NULL;
    if (!img) { blk_release(whole); return 0; }
    img->disk = whole;
    s_cur_img = img;
    int n = probe_disk(whole, name, "Disco");
    s_cur_img = NULL;
    if (!n) { kprintf("dfs: %s: nenhum volume HFS+ ou APFS encontrado\n", name); image_release(img); }
    return n;
}

int dfs_mount_memory(const u8 *data, u64 size, const char *path) { return mount_image(data, size, path, NULL); }
int dfs_mount_buffer(u8 *data, u64 size, const char *path) { return mount_image(data, size, path, data); }

/* imagem gravável (UDRW/crua): data e arg passam a ser da imagem; formatos só leitura montam como dfs_mount_buffer */
int dfs_mount_buffer_rw(u8 *data, u64 size, const char *path, dmg_sink_t sink, void *arg) {
    char err[96] = "";
    if (!s_root) dfs_init();
    blkdev_t *disk = dmg_open_rw(data, size, sink, arg, err, sizeof(err));
    if (!disk) {
        if (err[0]) kprintf("dfs: %s: %s; montada só para leitura\n", path, err);
        kfree(arg);
        return mount_image(data, size, path, data);
    }
    return mount_disk_image(disk, path, NULL);
}

int dfs_mount_image(dnode_t *file) {
    char path[1024];
    dfs_path(file, path, sizeof(path));
    if (file->mem) return mount_image(file->mem, file->size, path, NULL);
    /* imagem dentro de outro volume: carrega para a RAM; liberada quando o último volume sair */
    u64 size = 0;
    u8 *data = dfs_read_all(file, 512ull << 20, &size);
    if (!data) { kprintf("dfs: não foi possível ler %s\n", path); return 0; }
    return mount_image(data, size, path, data);
}
void dfs_dump(dnode_t *n, int max_depth) {
    static int depth;
    char ind[40];
    int k = MIN(depth * 2, 38);
    memset(ind, ' ', k);
    ind[k] = 0;
    if (n->type == DN_DIR) kprintf("%s%s/\n", ind, n->name);
    else kprintf("%s%s  (%llu bytes)%s\n", ind, n->name, n->size, n->type == DN_LINK ? " -> link" : "");
    if (n->type != DN_DIR || depth >= max_depth) return;
    depth++;
    int shown = 0;
    for (dnode_t *c = dfs_first_child(n); c; c = c->next) {
        if (c->hidden) continue;
        if (++shown > 24) { kprintf("%s  ...\n", ind); break; }
        dfs_dump(c, max_depth);
    }
    depth--;
}

/* ------------------------------------------------------------ texto */
void utf16be_to_utf8(const u8 *src, u32 n, char *dst, usize cap) {
    usize o = 0;
    for (u32 i = 0; i < n && o + 4 < cap; i++) {
        u32 c = be16(src + i * 2);
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < n) {
            u32 lo = be16(src + (i + 1) * 2);
            if (lo >= 0xDC00 && lo < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00); i++; }
        }
        if (c == 0) c = 0x2400; /* nomes internos do HFS+ começam com NULs */
        if (c < 0x80) dst[o++] = (char)c;
        else if (c < 0x800) { dst[o++] = (char)(0xC0 | c >> 6); dst[o++] = (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { dst[o++] = (char)(0xE0 | c >> 12); dst[o++] = (char)(0x80 | ((c >> 6) & 0x3F)); dst[o++] = (char)(0x80 | (c & 0x3F)); }
        else { dst[o++] = (char)(0xF0 | c >> 18); dst[o++] = (char)(0x80 | ((c >> 12) & 0x3F)); dst[o++] = (char)(0x80 | ((c >> 6) & 0x3F)); dst[o++] = (char)(0x80 | (c & 0x3F)); }
    }
    dst[o] = 0;
    utf8_compose(dst);
}

/* o macOS guarda nomes decompostos (NFD) no HFS+: "a" + U+0301, "カ" + U+3099, jamos do hangul. O VFS do mOS usa
 * NFC; aqui vai a composição canônica do Unicode (UAX #15) com as tabelas geradas de tools/gen-nfc-tab.py. */
#include "nfc_tab.inc"

u8 nfc_ccc(u32 c) {   /* classe de combinação canônica (0 = caractere-base); usada também por hfsplus_wr.c */
    if (c < 0x300) return 0;
    int lo = 0, hi = (int)ARRAY_LEN(NFC_CCC) - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (c < NFC_CCC[m].lo) hi = m - 1;
        else if (c > NFC_CCC[m].hi) lo = m + 1;
        else return NFC_CCC[m].ccc;
    }
    return 0;
}

static u32 nfc_pair(u32 a, u32 b) {
    if (a >= 0x1100 && a <= 0x1112 && b >= 0x1161 && b <= 0x1175)              /* hangul: L + V */
        return 0xAC00 + ((a - 0x1100) * 21 + (b - 0x1161)) * 28;
    if (a >= 0xAC00 && a <= 0xD7A3 && (a - 0xAC00) % 28 == 0 && b > 0x11A7 && b <= 0x11C2)   /* LV + T */
        return a + (b - 0x11A7);
    int lo = 0, hi = (int)ARRAY_LEN(NFC_PAIRS) - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (a < NFC_PAIRS[m].a || (a == NFC_PAIRS[m].a && b < NFC_PAIRS[m].b)) hi = m - 1;
        else if (a > NFC_PAIRS[m].a || b > NFC_PAIRS[m].b) lo = m + 1;
        else return NFC_PAIRS[m].c;
    }
    return 0;
}

static int utf8_dec(const u8 *s, u32 *out) {
    if (s[0] < 0x80) { *out = s[0]; return 1; }
    if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) { *out = (u32)(s[0] & 0x1F) << 6 | (s[1] & 0x3F); return 2; }
    if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *out = (u32)(s[0] & 0x0F) << 12 | (u32)(s[1] & 0x3F) << 6 | (s[2] & 0x3F); return 3;
    }
    if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *out = (u32)(s[0] & 0x07) << 18 | (u32)(s[1] & 0x3F) << 12 | (u32)(s[2] & 0x3F) << 6 | (s[3] & 0x3F); return 4;
    }
    return 0;
}

void utf8_compose(char *s) {
    u32 cp[256];
    int n = 0;
    bool any = false;
    for (const u8 *r = (const u8 *)s; *r;) {
        u32 c;
        int k = utf8_dec(r, &c);
        if (!k || n == (int)ARRAY_LEN(cp)) return;      /* UTF-8 inválido ou nome longo demais: fica como veio */
        if (c >= 0x300) any = true;
        cp[n++] = c;
        r += k;
    }
    if (!any || !n) return;                            /* só ASCII e latinos já compostos: nada a fazer */
    /* ordem canônica: marcas seguidas ordenadas pela classe de combinação (ordenação estável) */
    for (int i = 1; i < n; i++) {
        int cc = nfc_ccc(cp[i]);
        if (!cc) continue;
        u32 c = cp[i];
        int j = i;
        while (j > 0 && nfc_ccc(cp[j - 1]) > cc) { cp[j] = cp[j - 1]; j--; }
        cp[j] = c;
    }
    /* composição canônica: cada marca se junta ao último caractere-base se não estiver bloqueada */
    int out = 1, starter = 0;
    int last = nfc_ccc(cp[0]) ? 256 : 0;
    for (int i = 1; i < n; i++) {
        u32 c = cp[i];
        int cc = nfc_ccc(c);
        u32 comp = starter >= 0 ? nfc_pair(cp[starter], c) : 0;
        if (comp && (last < cc || last == 0)) { cp[starter] = comp; continue; }
        if (cc == 0) starter = out;
        last = cc;
        cp[out++] = c;
    }
    u8 *w = (u8 *)s;
    for (int i = 0; i < out; i++) {                    /* o composto nunca ocupa mais bytes que as partes */
        u32 c = cp[i];
        if (c < 0x80) *w++ = (u8)c;
        else if (c < 0x800) { *w++ = (u8)(0xC0 | c >> 6); *w++ = (u8)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { *w++ = (u8)(0xE0 | c >> 12); *w++ = (u8)(0x80 | ((c >> 6) & 0x3F)); *w++ = (u8)(0x80 | (c & 0x3F)); }
        else { *w++ = (u8)(0xF0 | c >> 18); *w++ = (u8)(0x80 | ((c >> 12) & 0x3F)); *w++ = (u8)(0x80 | ((c >> 6) & 0x3F)); *w++ = (u8)(0x80 | (c & 0x3F)); }
    }
    *w = 0;
}

/* ------------------------------------------------------------ inicialização */
static bool has_ext(const char *name, const char *ext) {
    usize n = strlen(name), e = strlen(ext);
    return n > e && !strcasecmp(name + n - e, ext);
}

void dfs_init(void) {
    if (s_root) return;
    s_root = new_node("", DN_DIR);
    s_root->listed = true;
    s_volumes = dfs_new_child(s_root, "Volumes", DN_DIR, 0);
    s_volumes->listed = true;
}
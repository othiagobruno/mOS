/*
 * mOS libSystem — ATS (Apple Type Services, ApplicationServices.framework): a API de fontes antiga que apps de
 * desenho e editoração ainda ligam para achar uma fonte pelo nome e ler as tabelas sfnt dela.
 *
 * O ATSFontRef do mOS é 0x41000000 | face, onde face é o número da face no kernel (o mesmo do NSFont/CTFont do
 * coretext.c: 0..3 para a fonte do sistema e o id de uma fonte registrada). O zero fica para kATSFontRefUnspecified.
 * CGFontCreateWithPlatformFont (coretext.c) aceita esse valor. As tabelas vêm do kernel (GUI_FONT/GF_TABLE), as
 * mesmas que o CTFontCopyTable devolve. As fontes do mOS não moram em arquivos do Carbon nem têm recurso 'FOND':
 * ATSFontGetFileReference e ATSFontGetFontFamilyResource respondem que não há.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"
#include "../../kernel/include/compat_gui.h"

typedef int OSStatus;
typedef u32 ATSFontRef;
int cx_ct_face_of_font(id f);
void *malloc(size_t n);
void free(void *p);

enum {
    kATSInvalidFontAccess = -982,
    kATSInvalidFontTableAccess = -984,
    paramErr = -50,
    fnfErr = -43,
    resNotFound = -192,
};
#define ATS_TAG 0x41000000u
#define GF_TABLE_OP 0

static int face_of(ATSFontRef ref) { return (ref & 0xFF000000u) == ATS_TAG ? (int)(ref & 0xFFFFu) : -1; }

static ATSFontRef find_by_name(id name) {
    if (!name || !cx_is_str(name) || !MSG0(u64, name, "length")) return 0;
    id f = MSG(id, (id)cx_class_named("NSFont"), "fontWithName:size:", name, 12.0);
    int face = f ? cx_ct_face_of_font(f) : -1;
    return face >= 0 ? ATS_TAG | (u32)face : 0;
}
/* o nome completo, o de família e o PostScript resolvem pela mesma regra do NSFont do mOS */
ATSFontRef ATSFontFindFromName(id name, u32 options) { (void)options; return find_by_name(name); }
ATSFontRef ATSFontFindFromPostScriptName(id name, u32 options) { (void)options; return find_by_name(name); }

static long table_len(int face, u32 tag) { long n = SYS5(GUI_FONT, GF_TABLE_OP, face, tag, 0, 0); return n > 0 && n < (16l << 20) ? n : 0; }

/* buffer nulo ou tamanho 0: só o tamanho da tabela em *oSize; senão copia a partir de iOffset */
OSStatus ATSFontGetTable(ATSFontRef font, u32 tag, u64 offset, u64 size, void *buffer, u64 *out_size) {
    int face = face_of(font);
    if (face < 0) return kATSInvalidFontAccess;
    long n = table_len(face, tag);
    if (!n) return kATSInvalidFontTableAccess;
    if (!buffer || !size) {
        if (out_size) *out_size = (u64)n;
        return 0;
    }
    if (offset >= (u64)n) { if (out_size) *out_size = 0; return 0; }
    u8 *all = malloc((size_t)n);
    if (!all) return paramErr;
    long got = SYS5(GUI_FONT, GF_TABLE_OP, face, tag, all, n);
    if (got <= 0) { free(all); return kATSInvalidFontTableAccess; }
    if (got > n) got = n;
    u64 avail = (u64)got > offset ? (u64)got - offset : 0, k = avail < size ? avail : size;
    memcpy(buffer, all + offset, (size_t)k);
    free(all);
    if (out_size) *out_size = k;
    return 0;
}

/* diretório sfnt (cabeçalho de 12 bytes + 16 por tabela, ordenado pela etiqueta) das tabelas que a face tem; os
 * deslocamentos são os de um arquivo montado com as tabelas nessa ordem, alinhadas a 4 bytes */
static const u32 known_tags[] = {
    0x42415345u /* BASE */, 0x43424454u /* CBDT */, 0x43424C43u /* CBLC */, 0x43464620u /* CFF  */,
    0x43464632u /* CFF2 */, 0x434F4C52u /* COLR */, 0x4350414Cu /* CPAL */, 0x47444546u /* GDEF */,
    0x47504F53u /* GPOS */, 0x47535542u /* GSUB */, 0x4D415448u /* MATH */, 0x4F532F32u /* OS/2 */,
    0x53564720u /* SVG  */, 0x61766172u /* avar */, 0x636D6170u /* cmap */, 0x63767420u /* cvt  */,
    0x6670676Du /* fpgm */, 0x66766172u /* fvar */, 0x67617370u /* gasp */, 0x676C7966u /* glyf */,
    0x67766172u /* gvar */, 0x68646D78u /* hdmx */, 0x68656164u /* head */, 0x68686561u /* hhea */,
    0x686D7478u /* hmtx */, 0x6B65726Eu /* kern */, 0x6C6F6361u /* loca */, 0x6D617870u /* maxp */,
    0x6D6F7274u /* mort */, 0x6D6F7278u /* morx */, 0x6E616D65u /* name */, 0x706F7374u /* post */,
    0x70726570u /* prep */, 0x7472616Bu /* trak */, 0x76686561u /* vhea */, 0x766D7478u /* vmtx */,
};
static void be16(u8 *p, u32 v) { p[0] = (u8)(v >> 8); p[1] = (u8)v; }
static void be32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static u32 checksum(int face, u32 tag, long n) {
    u8 *b = malloc((size_t)((n + 3) & ~3l));
    if (!b) return 0;
    memset(b, 0, (size_t)((n + 3) & ~3l));
    long got = SYS5(GUI_FONT, GF_TABLE_OP, face, tag, b, n);
    u32 sum = 0;
    for (long i = 0; got > 0 && i < ((n + 3) & ~3l); i += 4) sum += (u32)b[i] << 24 | (u32)b[i + 1] << 16 | (u32)b[i + 2] << 8 | b[i + 3];
    free(b);
    return sum;
}
OSStatus ATSFontGetTableDirectory(ATSFontRef font, u64 size, void *buffer, u64 *out_size) {
    int face = face_of(font);
    if (face < 0) return kATSInvalidFontAccess;
    u32 tags[sizeof known_tags / sizeof known_tags[0]];
    long lens[sizeof known_tags / sizeof known_tags[0]];
    u32 nt = 0;
    int cff = 0;
    for (u32 i = 0; i < sizeof known_tags / sizeof known_tags[0]; i++) {
        long n = table_len(face, known_tags[i]);
        if (!n) continue;
        if (known_tags[i] == 0x43464620u) cff = 1;
        tags[nt] = known_tags[i];
        lens[nt++] = n;
    }
    if (!nt) return kATSInvalidFontTableAccess;
    u64 need = 12 + 16ull * nt;
    if (out_size) *out_size = need;
    if (!buffer || !size) return 0;
    u8 dir[12 + 16 * (sizeof known_tags / sizeof known_tags[0])];
    u32 sr = 1, es = 0;
    while (sr * 2 <= nt) { sr *= 2; es++; }
    be32(dir, cff ? 0x4F54544Fu /* OTTO */ : 0x00010000u);
    be16(dir + 4, nt);
    be16(dir + 6, sr * 16);
    be16(dir + 8, es);
    be16(dir + 10, nt * 16 - sr * 16);
    u32 off = (u32)need;
    for (u32 i = 0; i < nt; i++) {   /* known_tags já está em ordem crescente */
        u8 *e = dir + 12 + 16 * i;
        be32(e, tags[i]);
        be32(e + 4, checksum(face, tags[i], lens[i]));
        be32(e + 8, off);
        be32(e + 12, (u32)lens[i]);
        off += (u32)((lens[i] + 3) & ~3l);
    }
    u64 k = need < size ? need : size;
    memcpy(buffer, dir, (size_t)k);
    if (out_size) *out_size = k;
    return 0;
}

/* as faces do mOS vêm do kernel, não de um arquivo com FSRef */
OSStatus ATSFontGetFileReference(ATSFontRef font, void *fsref) {
    (void)fsref;
    return face_of(font) < 0 ? kATSInvalidFontAccess : fnfErr;
}
/* recurso 'FOND' (família do Font Manager clássico): não existe para as fontes do mOS */
OSStatus ATSFontGetFontFamilyResource(ATSFontRef font, u64 size, void *buffer, u64 *out_size) {
    (void)size; (void)buffer;
    if (out_size) *out_size = 0;
    return face_of(font) < 0 ? kATSInvalidFontAccess : resNotFound;
}

/*
 * mOS libSystem — continuação de cs_legacy.c (incluída no fim dele, usa os estáticos de lá e de cs_legacy_core.inc):
 *  - Memory Manager: registro de Handles e Ptrs vivos (RecoverHandle, IsHandleValid, IsPointerValid, IsHeapValid),
 *    EmptyHandle/ReallocateHandle, HandToHand/HandAndHand/PtrAndHand/PtrToXHand, bits de estado, SetPtrSize;
 *  - Gestalt: valores e funções instalados pelo processo (NewGestaltValue, ReplaceGestaltValue...);
 *  - Text Encoding Converter: opções, conversor por caminho e um-para-muitos com runs, listas de codificações
 *    (destino, sub, diretas, e-mail e web por região), TECGetInfo;
 *  - Unicode Converter: Change/Reset, strings Pascal, mapeamentos, UnicodeToTextRunInfo (texto em runs de
 *    codificações), fallback do aplicativo, truncamento sem partir caractere;
 *  - TextCommon: nome de codificação, Mac mais próxima, script de uma codificação;
 *  - MacLocales: LocaleRef por LangCode/RegionCode, partes do identificador, nomes pela ICU.
 */

/* ================================================================ registro de blocos vivos (Handle = mestre, Ptr) */
typedef struct { void *p; int kind; } cs_reg_slot;
static cs_reg_slot *cs_rg;
static unsigned long cs_rg_cap, cs_rg_n, cs_rg_used;
static volatile int cs_rg_lk;
static void reg_lock(void) { while (__atomic_exchange_n(&cs_rg_lk, 1, __ATOMIC_ACQUIRE)) { } }
static void reg_unlock(void) { __atomic_store_n(&cs_rg_lk, 0, __ATOMIC_RELEASE); }
#define REG_TOMB ((void *)1)
static unsigned long reg_hash(void *p) { unsigned long x = (unsigned long)p >> 4; x ^= x >> 17; x *= 0x9e3779b97f4a7c15UL; return x; }
static void reg_put(void *p, int kind) {
    unsigned long i = reg_hash(p) & (cs_rg_cap - 1);
    while (cs_rg[i].p && cs_rg[i].p != REG_TOMB) i = (i + 1) & (cs_rg_cap - 1);
    if (!cs_rg[i].p) cs_rg_used++;
    cs_rg[i].p = p; cs_rg[i].kind = kind;
    cs_rg_n++;
}
static int reg_grow(void) {
    unsigned long oc = cs_rg_cap, nc = oc ? oc * 2 : 1024;
    cs_reg_slot *old = cs_rg, *n = calloc(nc, sizeof *n);
    if (!n) return -1;
    cs_rg = n; cs_rg_cap = nc; cs_rg_n = cs_rg_used = 0;
    for (unsigned long i = 0; i < oc; i++) if (old[i].p && old[i].p != REG_TOMB) reg_put(old[i].p, old[i].kind);
    free(old);
    return 0;
}
static void cs_reg_add(void *p, int kind) {
    reg_lock();
    if ((cs_rg_used + 1) * 4 >= cs_rg_cap * 3 && reg_grow()) { reg_unlock(); return; }
    reg_put(p, kind);
    reg_unlock();
}
static long reg_find(void *p) {
    if (!cs_rg_cap) return -1;
    unsigned long i = reg_hash(p) & (cs_rg_cap - 1);
    for (unsigned long k = 0; k < cs_rg_cap && cs_rg[i].p; k++, i = (i + 1) & (cs_rg_cap - 1)) if (cs_rg[i].p == p) return (long)i;
    return -1;
}
static void cs_reg_del(void *p) {
    reg_lock();
    long i = reg_find(p);
    if (i >= 0) { cs_rg[i].p = REG_TOMB; cs_rg_n--; }
    reg_unlock();
}
static int reg_kind(void *p) {
    reg_lock();
    long i = reg_find(p);
    int k = i >= 0 ? cs_rg[i].kind : 0;
    reg_unlock();
    return k;
}

/* ================================================================ Memory Manager */
size_t malloc_size(const void *p);
#define cs_memLockedErr (-117)
#define cs_memWZErr (-111)
void EmptyHandle(Handle h) {
    if (!h) { cs_memerr = cs_nilHandleErr; return; }
    cs_master *m = cs_master_of(h);
    if (m->state & 0x80) { cs_memerr = cs_memLockedErr; return; }      /* travado não esvazia */
    free(m->p);
    m->p = 0; m->size = 0;
    cs_memerr = 0;
}
Handle NewEmptyHandle(void) {
    Handle h = cs_new_handle(0, 0);
    if (h) cs_reg_add(h, 1);
    return h;
}
/* bloco novo para o Handle (o conteúdo antigo se perde, como no Mac) */
void ReallocateHandle(Handle h, long byteCount) {
    if (!h) { cs_memerr = cs_nilHandleErr; return; }
    if (byteCount < 0) { cs_memerr = cs_paramErr; return; }
    cs_master *m = cs_master_of(h);
    if (m->state & 0x80) { cs_memerr = cs_memLockedErr; return; }
    char *n = byteCount ? malloc((size_t)byteCount) : 0;
    if (byteCount && !n) { cs_memerr = cs_memFullErr; return; }
    free(m->p);
    m->p = n; m->size = (unsigned long)byteCount;
    cs_memerr = 0;
}
/* o Handle cujo mestre aponta para p (procura entre os Handles vivos) */
Handle RecoverHandle(Ptr p) {
    if (!p) { cs_memerr = cs_nilHandleErr; return 0; }
    Handle r = 0;
    reg_lock();
    for (unsigned long i = 0; i < cs_rg_cap && !r; i++)
        if (cs_rg[i].p && cs_rg[i].p != REG_TOMB && cs_rg[i].kind == 1 && cs_master_of(cs_rg[i].p)->p == p) r = cs_rg[i].p;
    reg_unlock();
    cs_memerr = r ? 0 : cs_memWZErr;
    return r;
}
OSErr HandToHand(Handle *theHndl) {
    if (!theHndl || !*theHndl) return cs_memerr = cs_nilHandleErr;
    Handle src = *theHndl;
    long n = cs_handle_size(src);
    Handle h = NewHandle(n);
    if (!h) return cs_memerr;
    if (n) memcpy(*h, *src, (size_t)n);
    *theHndl = h;
    return cs_memerr = 0;
}
OSErr PtrAndHand(const void *ptr1, Handle hand2, long size) {
    if (!hand2) return cs_memerr = cs_nilHandleErr;
    if (size < 0 || (!ptr1 && size)) return cs_memerr = cs_paramErr;
    long old = cs_handle_size(hand2);
    cs_set_handle_size(hand2, old + size);
    if (cs_memerr) return cs_memerr;
    if (size) memmove(*hand2 + old, ptr1, (size_t)size);
    return 0;
}
OSErr HandAndHand(Handle hand1, Handle hand2) {
    if (!hand1 || !hand2) return cs_memerr = cs_nilHandleErr;
    long n = cs_handle_size(hand1);
    if (hand1 == hand2) {                                               /* concatena consigo mesmo */
        cs_set_handle_size(hand2, n * 2);
        if (!cs_memerr && n) memcpy(*hand2 + n, *hand2, (size_t)n);
        return cs_memerr;
    }
    return PtrAndHand(*hand1, hand2, n);
}
OSErr PtrToXHand(const void *srcPtr, Handle dstHndl, long size) {
    if (!dstHndl) return cs_memerr = cs_nilHandleErr;
    if (size < 0 || (!srcPtr && size)) return cs_memerr = cs_paramErr;
    cs_set_handle_size(dstHndl, size);
    if (cs_memerr) return cs_memerr;
    if (size) memmove(*dstHndl, srcPtr, (size_t)size);
    return 0;
}
/* não há heap que se mova: travar "no alto" é só travar */
void HLockHi(Handle h) { if (h) cs_master_of(h)->state |= (signed char)0x80; cs_memerr = h ? 0 : cs_nilHandleErr; }
void HSetRBit(Handle h) { if (h) cs_master_of(h)->state |= 0x20; cs_memerr = h ? 0 : cs_nilHandleErr; }
void HClrRBit(Handle h) { if (h) cs_master_of(h)->state &= ~0x20; cs_memerr = h ? 0 : cs_nilHandleErr; }
u8 IsHandleValid(Handle h) {
    if (!h || reg_kind(h) != 1) return 0;
    cs_master *m = cs_master_of(h);
    return m->p ? malloc_size(m->p) >= m->size : m->size == 0;
}
u8 IsPointerValid(Ptr p) { return p && reg_kind(p) == 2; }
/* confere cada bloco vivo: o tamanho registrado cabe no bloco do malloc */
u8 IsHeapValid(void) {
    u8 ok = 1;
    reg_lock();
    for (unsigned long i = 0; i < cs_rg_cap && ok; i++) {
        void *p = cs_rg[i].p;
        if (!p || p == REG_TOMB) continue;
        if (cs_rg[i].kind == 1) { cs_master *m = cs_master_of(p); if (m->p && malloc_size(m->p) < m->size) ok = 0; }
        else { unsigned long *b = (unsigned long *)p - 2; if (malloc_size(b) < b[0] + 16) ok = 0; }
    }
    reg_unlock();
    return ok;
}
/* um Ptr não se move: cresce só dentro do bloco que o malloc já deu */
void SetPtrSize(Ptr p, long newSize) {
    if (!p) { cs_memerr = cs_nilHandleErr; return; }
    if (newSize < 0) { cs_memerr = cs_paramErr; return; }
    unsigned long *b = (unsigned long *)p - 2;
    size_t cap = malloc_size(b);
    if (cap < 16 || (unsigned long)newSize > cap - 16) { cs_memerr = cs_memFullErr; return; }
    if ((unsigned long)newSize > b[0]) memset(p + b[0], 0, (size_t)newSize - b[0]);
    b[0] = (unsigned long)newSize;
    cs_memerr = 0;
}
short LMGetMemErr(void) { return cs_memerr; }
void LMSetMemErr(short value) { cs_memerr = value; }

/* ================================================================ Gestalt do processo */
#define gestaltDupSelectorErr (-5552)
#define gestaltLocationErr (-5553)
typedef OSErr (*SelectorFunctionProcPtr)(OSType selector, int *response);
typedef struct { OSType sel; int value; SelectorFunctionProcPtr fn; } gestalt_ent;
static gestalt_ent cs_ug_tab[128];
static int cs_ug_n;
static int gestalt_idx(OSType sel) { for (int i = 0; i < cs_ug_n; i++) if (cs_ug_tab[i].sel == sel) return i; return -1; }
static int cs_gestalt_user(OSType sel, int *resp) {
    int i = gestalt_idx(sel);
    if (i < 0) return gestaltUndefSelectorErr;
    if (cs_ug_tab[i].fn) return cs_ug_tab[i].fn(sel, resp);
    *resp = cs_ug_tab[i].value;
    return 0;
}
static int gestalt_known(OSType sel) { int r; return Gestalt(sel, &r) != gestaltUndefSelectorErr; }
static OSErr gestalt_put(OSType sel, int value, SelectorFunctionProcPtr fn) {
    int i = gestalt_idx(sel);
    if (i < 0) {
        if (cs_ug_n >= (int)(sizeof cs_ug_tab / sizeof cs_ug_tab[0])) return cs_memFullErr;
        i = cs_ug_n++;
    }
    cs_ug_tab[i].sel = sel; cs_ug_tab[i].value = value; cs_ug_tab[i].fn = fn;
    return 0;
}
OSErr NewGestaltValue(OSType selector, int newValue) {
    if (gestalt_known(selector)) return gestaltDupSelectorErr;
    return gestalt_put(selector, newValue, 0);
}
OSErr ReplaceGestaltValue(OSType selector, int replacementValue) {
    if (!gestalt_known(selector)) return gestaltUndefSelectorErr;
    return gestalt_put(selector, replacementValue, 0);
}
OSErr SetGestaltValue(OSType selector, int newValue) { return gestalt_put(selector, newValue, 0); }
/* só os instalados pelo processo saem; os do sistema não podem ser apagados */
OSErr DeleteGestaltValue(OSType selector) {
    int i = gestalt_idx(selector);
    if (i < 0) return gestalt_known(selector) ? gestaltLocationErr : gestaltUndefSelectorErr;
    cs_ug_tab[i] = cs_ug_tab[--cs_ug_n];
    return 0;
}
SelectorFunctionProcPtr NewSelectorFunctionUPP(SelectorFunctionProcPtr r) { return r; }
void DisposeSelectorFunctionUPP(SelectorFunctionProcPtr u) { (void)u; }
OSErr InvokeSelectorFunctionUPP(OSType selector, int *response, SelectorFunctionProcPtr u) { return u ? u(selector, response) : cs_paramErr; }

/* ================================================================ Text Encoding Converter */
#define kTECNoConversionPathErr (-8749)
#define kTECArrayFullErr (-8751)
#define kTECBufferBelowMinimumSizeErr (-8750)
typedef struct { ByteCount offset; unsigned textEncoding; } TextEncodingRun;
typedef struct { ByteCount offset; short script; } ScriptCodeRun;
typedef struct { unsigned sourceEncoding, destinationEncoding; u16 reserved1, reserved2; } TECConversionInfo;
typedef struct { unsigned n; unsigned outs[16]; unsigned cur; } cs_multi;
static cs_tec *tec_of(void *c) { cs_tec *t = c; return t && t->magic == CS_TEC_MAGIC ? t : 0; }
OSStatus TECClearConverterContextInfo(void *encodingConverter) {
    cs_tec *t = tec_of(encodingConverter);
    if (!t) return cs_paramErr;
    t->npend = 0;
    if (t->multi) ((cs_multi *)t->multi)->cur = 0xffffffffu;
    return 0;
}
/* o farejador não guarda estado entre chamadas */
OSStatus TECClearSnifferContextInfo(void *encodingSniffer) {
    sniff_t *k = encodingSniffer;
    return k && k->magic == 0x534e4946u ? 0 : cs_paramErr;
}
OSStatus TECSetBasicOptions(void *encodingConverter, unsigned controlFlags) {
    cs_tec *t = tec_of(encodingConverter);
    if (!t) return cs_paramErr;
    t->opts = (controlFlags & ~CS_TEC_OPTS_SET) | CS_TEC_OPTS_SET;
    return 0;
}
/* por Unicode todo caminho vira de-primeiro-para-último */
OSStatus TECCreateConverterFromPath(void **newEncodingConverter, const unsigned inPath[], ItemCount inEncodings) {
    if (!newEncodingConverter || !inPath || inEncodings < 2) return cs_paramErr;
    for (ItemCount i = 0; i < inEncodings; i++) if (!enc_available(cs_cf_enc(inPath[i]))) return kTECNoConversionPathErr;
    return TECCreateConverter(newEncodingConverter, inPath[0], inPath[inEncodings - 1]);
}
OSStatus TECCreateOneToManyConverter(void **newEncodingConverter, unsigned inputEncoding, ItemCount numOutputEncodings,
                                     const unsigned outputEncodings[]) {
    if (!newEncodingConverter || !outputEncodings || !numOutputEncodings || numOutputEncodings > 16) return cs_paramErr;
    *newEncodingConverter = 0;
    for (ItemCount i = 0; i < numOutputEncodings; i++) if (!enc_available(cs_cf_enc(outputEncodings[i]))) return kTECNoConversionPathErr;
    OSStatus st = TECCreateConverter(newEncodingConverter, inputEncoding, outputEncodings[0]);
    if (st) return st;
    cs_tec *t = *newEncodingConverter;
    cs_multi *m = calloc(1, sizeof *m);
    if (!m) { TECDisposeConverter(t); *newEncodingConverter = 0; return cs_memFullErr; }
    m->n = (unsigned)numOutputEncodings;
    for (ItemCount i = 0; i < numOutputEncodings; i++) m->outs[i] = outputEncodings[i];
    m->cur = 0xffffffffu;
    t->multi = m;
    return 0;
}
/* uma unidade de texto (1 ou 2 UTF-16) a partir de i */
static int u_len(const cs_unichar *u, unsigned long n, unsigned long i) {
    return i + 1 < n && (u[i] & 0xfc00) == 0xd800 && (u[i + 1] & 0xfc00) == 0xdc00 ? 2 : 1;
}
/* codifica u[0..len) na primeira codificação da lista que o aceita sem perda (preferindo prefer); -1 = nenhuma */
static int pick_enc(const cs_unichar *u, int len, const unsigned *encs, unsigned n, unsigned prefer) {
    if (prefer != 0xffffffffu && enc_lossless(u, len, cs_cf_enc(prefer))) for (unsigned k = 0; k < n; k++) if (encs[k] == prefer) return (int)k;
    for (unsigned k = 0; k < n; k++) if (enc_lossless(u, len, cs_cf_enc(encs[k]))) return (int)k;
    return -1;
}
/* UTF-16 -> runs de codificações. keep = prefere continuar na codificação do run atual; lossy = sem nenhuma que
 * sirva, usa a primeira com '?'. Devolve o status; *used = unidades UTF-16 consumidas. */
static OSStatus runs_encode(const cs_unichar *u, unsigned long n, const unsigned *encs, unsigned ne, int keep, int lossy, unsigned *cur,
                            u8 *out, unsigned long cap, unsigned long *w, TextEncodingRun *runs, ItemCount maxRuns, ItemCount *nruns,
                            unsigned long *used) {
    unsigned long i = 0;
    OSStatus st = 0;
    *w = 0; *used = 0;
    ItemCount nr = 0;
    while (i < n) {
        int len = u_len(u, n, i);
        int k = pick_enc(u + i, len, encs, ne, keep ? *cur : 0xffffffffu);
        int lossy_now = 0;
        if (k < 0) {
            if (!lossy) { st = kTECUnmappableElementErr; break; }
            k = 0; lossy_now = 1;
        }
        unsigned enc = encs[k];
        if (enc != *cur || nr == 0) {
            if (runs) {
                if (nr >= maxRuns) { st = kTECArrayFullErr; break; }
                runs[nr].offset = *w; runs[nr].textEncoding = enc;
            }
            nr++;
            *cur = enc;
        }
        int32_t bytes = 0;
        int32_t units = enc_encode(u + i, len, cs_cf_enc(enc), lossy_now ? '?' : 0, 0, out ? out + *w : 0, (int32_t)(cap - *w), &bytes);
        if (units < len) { st = kTECOutputBufferFullStatus; if (runs && nr && runs[nr - 1].offset == *w) nr--; break; }
        *w += (unsigned long)bytes;
        i += (unsigned long)len;
        if (lossy_now) st = kTECUsedFallbacksStatus;
    }
    if (nruns) *nruns = nr;
    *used = i;
    return st;
}
OSStatus TECConvertTextToMultipleEncodings(void *encodingConverter, const u8 *inputBuffer, ByteCount inputBufferLength,
                                           ByteCount *actualInputLength, u8 *outputBuffer, ByteCount outputBufferLength,
                                           ByteCount *actualOutputLength, TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns,
                                           ItemCount *actualOutEncodingRuns) {
    if (actualInputLength) *actualInputLength = 0;
    if (actualOutputLength) *actualOutputLength = 0;
    if (actualOutEncodingRuns) *actualOutEncodingRuns = 0;
    cs_tec *t = tec_of(encodingConverter);
    if (!t || !t->multi || (!inputBuffer && inputBufferLength)) return cs_paramErr;
    cs_multi *m = t->multi;
    unsigned long tot = (unsigned long)t->npend + inputBufferLength;
    u8 *buf = malloc(tot ? tot : 1);
    cs_unichar *u = malloc((tot + 2) * 4);
    if (!buf || !u) { free(buf); free(u); return cs_memFullErr; }
    memcpy(buf, t->pend, (size_t)t->npend);
    if (inputBufferLength) memcpy(buf + t->npend, inputBuffer, inputBufferLength);
    unsigned long rd = 0, ul = 0, w = 0, used = 0;
    OSStatus st = cs_to_unicode(t->from, buf, tot, &rd, u, (tot + 2) * 4, &ul);
    if (st == kTECPartialCharErr) st = 0;
    if (st) { free(buf); free(u); return st; }
    int lossy = (t->opts & CS_TEC_OPTS_SET) && !(t->opts & CS_TEC_NO_FALLBACKS);   /* mesma regra de cs_tec_convert */
    ItemCount nr = 0;
    st = runs_encode(u, ul / 2, m->outs, m->n, 1, lossy, &m->cur, outputBuffer, outputBufferLength, &w, outEncodingsBuffer,
                     maxOutEncodingRuns, &nr, &used);
    unsigned long consumed = used * 2 == ul ? rd : cs_src_bytes(u, (int32_t)used, cs_cf_enc(t->from));
    unsigned long left = tot - consumed;
    if (used * 2 == ul && left <= sizeof t->pend) { memcpy(t->pend, buf + consumed, left); t->npend = (int)left; consumed = tot; }
    else t->npend = 0;
    unsigned long before = tot - inputBufferLength;
    if (actualInputLength) *actualInputLength = consumed >= before ? consumed - before : 0;
    if (actualOutputLength) *actualOutputLength = w;
    if (actualOutEncodingRuns) *actualOutEncodingRuns = nr;
    free(buf); free(u);
    return st == kTECUsedFallbacksStatus ? 0 : st;
}
OSStatus TECFlushMultipleEncodings(void *encodingConverter, u8 *outputBuffer, ByteCount outputBufferLength, ByteCount *actualOutputLength,
                                   TextEncodingRun outEncodingsBuffer[], ItemCount maxOutEncodingRuns, ItemCount *actualOutEncodingRuns) {
    (void)outputBuffer; (void)outputBufferLength; (void)outEncodingsBuffer; (void)maxOutEncodingRuns;
    if (actualOutputLength) *actualOutputLength = 0;
    if (actualOutEncodingRuns) *actualOutEncodingRuns = 0;
    cs_tec *t = tec_of(encodingConverter);
    if (!t || !t->multi) return cs_paramErr;
    int had = t->npend;
    t->npend = 0;
    ((cs_multi *)t->multi)->cur = 0xffffffffu;
    return had ? kTextMalformedInputErr : 0;                          /* sobrou meio caractere */
}
/* Handle com as codificações do conversor (origem e destinos) */
OSStatus TECGetEncodingList(void *encodingConverter, ItemCount *numEncodings, Handle *encodingList) {
    cs_tec *t = tec_of(encodingConverter);
    if (!t || !numEncodings || !encodingList) return cs_paramErr;
    cs_multi *m = t->multi;
    unsigned n = 1 + (m ? m->n : 1);
    Handle h = NewHandle((long)(n * sizeof(unsigned)));
    if (!h) return cs_memFullErr;
    unsigned *e = (unsigned *)*h;
    e[0] = t->from;
    if (m) for (unsigned i = 0; i < m->n; i++) e[1 + i] = m->outs[i];
    else e[1] = t->to;
    *numEncodings = n;
    *encodingList = h;
    return 0;
}
/* tudo passa por Unicode: de qualquer codificação disponível se vai para qualquer outra */
static int is_unicode_enc(unsigned e) { unsigned b = e & 0xffff; return b == 0x0100 || b == 0x0103 || b == 0x0104; }
OSStatus TECGetDestinationTextEncodings(unsigned inputEncoding, unsigned destinationEncodings[], ItemCount maxDestinationEncodings,
                                        ItemCount *actualDestinationEncodings) {
    if (!actualDestinationEncodings) return cs_paramErr;
    *actualDestinationEncodings = 0;
    if (!enc_available(cs_cf_enc(inputEncoding))) return kTECNoConversionPathErr;
    const u32 *l = enc_list();
    ItemCount k = 0;
    for (; *l != ENC_INVALID; l++) {
        if (*l == inputEncoding) continue;
        if (destinationEncodings && k >= maxDestinationEncodings) return kTECArrayFullErr;
        if (destinationEncodings) destinationEncodings[k] = *l;
        k++;
    }
    *actualDestinationEncodings = k;
    return 0;
}
OSStatus TECCountDestinationTextEncodings(unsigned inputEncoding, ItemCount *numberOfEncodings) {
    return TECGetDestinationTextEncodings(inputEncoding, 0, 0, numberOfEncodings);
}
/* sub-codificações: as variantes da mesma base que o mOS tem */
OSStatus TECGetSubTextEncodings(unsigned inputEncoding, unsigned subEncodings[], ItemCount maxSubEncodings, ItemCount *actualSubEncodings) {
    if (!actualSubEncodings) return cs_paramErr;
    *actualSubEncodings = 0;
    const u32 *l = enc_list();
    ItemCount k = 0;
    for (; *l != ENC_INVALID; l++) {
        if ((*l & 0xffff) != (inputEncoding & 0xffff) || *l == inputEncoding) continue;
        if (subEncodings && k >= maxSubEncodings) return kTECArrayFullErr;
        if (subEncodings) subEncodings[k] = *l;
        k++;
    }
    *actualSubEncodings = k;
    return 0;
}
OSStatus TECCountSubTextEncodings(unsigned inputEncoding, ItemCount *numberOfEncodings) {
    return TECGetSubTextEncodings(inputEncoding, 0, 0, numberOfEncodings);
}
/* conversões diretas: cada codificação de e para Unicode */
OSStatus TECGetDirectTextEncodingConversions(TECConversionInfo availableConversions[], ItemCount maxAvailableConversions,
                                             ItemCount *actualAvailableConversions) {
    if (!actualAvailableConversions) return cs_paramErr;
    *actualAvailableConversions = 0;
    const u32 *l = enc_list();
    ItemCount k = 0;
    for (; *l != ENC_INVALID; l++) {
        if (is_unicode_enc(*l)) continue;
        for (int dir = 0; dir < 2; dir++) {
            if (availableConversions && k >= maxAvailableConversions) return kTECArrayFullErr;
            if (availableConversions) {
                TECConversionInfo *c = &availableConversions[k];
                c->sourceEncoding = dir ? kTextEncodingUnicodeDefault : *l;
                c->destinationEncoding = dir ? *l : kTextEncodingUnicodeDefault;
                c->reserved1 = c->reserved2 = 0;
            }
            k++;
        }
    }
    *actualAvailableConversions = k;
    return 0;
}
OSStatus TECCountDirectTextEncodingConversions(ItemCount *numberOfEncodings) { return TECGetDirectTextEncodingConversions(0, 0, numberOfEncodings); }
/* codificações de e-mail e web por região (RegionCode do Script Manager); o resto do mundo cai no ocidental */
static int region_list(short region, int web, unsigned *out) {
    static const unsigned west_mail[] = {0x0201, 0x08000100}, west_web[] = {0x08000100, 0x0201, 0x0500, 0x0000};
    static const unsigned jp_mail[] = {0x0820}, jp_web[] = {0x0A01, 0x0920, 0x0820, 0x08000100};
    static const unsigned kr_mail[] = {0x0940}, kr_web[] = {0x0940, 0x0422, 0x08000100};
    static const unsigned cn_mail[] = {0x0930, 0x0A05}, cn_web[] = {0x0930, 0x0632, 0x0421, 0x08000100};
    static const unsigned tw_mail[] = {0x0A03}, tw_web[] = {0x0A03, 0x0423, 0x08000100};
    static const unsigned ru_mail[] = {0x0A02, 0x0502}, ru_web[] = {0x0502, 0x0A02, 0x0205, 0x08000100};
    static const unsigned ua_mail[] = {0x0A08, 0x0502}, ua_web[] = {0x0502, 0x0A08, 0x08000100};
    static const unsigned ce_mail[] = {0x0202}, ce_web[] = {0x0202, 0x0501, 0x08000100};
    static const unsigned gr_mail[] = {0x0207}, gr_web[] = {0x0207, 0x0503, 0x08000100};
    static const unsigned tr_mail[] = {0x0209}, tr_web[] = {0x0209, 0x0504, 0x08000100};
    static const unsigned he_mail[] = {0x0208}, he_web[] = {0x0505, 0x0208, 0x08000100};
    static const unsigned ar_mail[] = {0x0206}, ar_web[] = {0x0506, 0x0206, 0x08000100};
    static const unsigned th_mail[] = {0x041D}, th_web[] = {0x041D, 0x08000100};
    const unsigned *m = west_mail, *wb = west_web;
    int nm = 2, nw = 4;
#define RL(a, b) do { m = a; nm = (int)(sizeof a / sizeof a[0]); wb = b; nw = (int)(sizeof b / sizeof b[0]); } while (0)
    switch (region) {
    case 14: RL(jp_mail, jp_web); break;                                   /* verJapan */
    case 51: RL(kr_mail, kr_web); break;                                   /* verKorea */
    case 52: RL(cn_mail, cn_web); break;                                   /* verChina */
    case 53: RL(tw_mail, tw_web); break;                                   /* verTaiwan */
    case 49: case 61: case 72: case 65: case 67: RL(ru_mail, ru_web); break;   /* Rússia, Belarus, Bulgária, Sérvia, Macedônia */
    case 62: RL(ua_mail, ua_web); break;                                   /* verUkraine */
    case 41: case 42: case 43: case 44: case 45: case 56: case 57: case 59: case 66: case 68: case 25: case 39:
        RL(ce_mail, ce_web); break;                                        /* Europa central e bálticos */
    case 20: case 23: RL(gr_mail, gr_web); break;                          /* Grécia, Chipre */
    case 24: RL(tr_mail, tr_web); break;                                   /* verTurkey */
    case 13: RL(he_mail, he_web); break;                                   /* verIsrael */
    case 16: case 48: RL(ar_mail, ar_web); break;                          /* árabe, Irã */
    case 54: RL(th_mail, th_web); break;                                   /* verThailand */
    }
#undef RL
    const unsigned *src = web ? wb : m;
    int n = web ? nw : nm, k = 0;
    for (int i = 0; i < n; i++) if (enc_available(cs_cf_enc(src[i]))) out[k++] = src[i];
    return k;
}
static OSStatus region_get(short region, int web, unsigned *encs, ItemCount max, ItemCount *got) {
    if (!got) return cs_paramErr;
    unsigned l[8];
    int n = region_list(region, web, l);
    *got = 0;
    if (encs && (ItemCount)n > max) return kTECArrayFullErr;
    if (encs) for (int i = 0; i < n; i++) encs[i] = l[i];
    *got = (ItemCount)n;
    return 0;
}
OSStatus TECCountMailTextEncodings(short locale, ItemCount *numberEncodings) { return region_get(locale, 0, 0, 0, numberEncodings); }
OSStatus TECGetMailTextEncodings(short locale, unsigned availableEncodings[], ItemCount maxAvailableEncodings, ItemCount *actualAvailableEncodings) {
    return region_get(locale, 0, availableEncodings, maxAvailableEncodings, actualAvailableEncodings);
}
OSStatus TECCountWebTextEncodings(short locale, ItemCount *numberEncodings) { return region_get(locale, 1, 0, 0, numberEncodings); }
OSStatus TECGetWebTextEncodings(short locale, unsigned availableEncodings[], ItemCount maxAvailableEncodings, ItemCount *actualAvailableEncodings) {
    return region_get(locale, 1, availableEncodings, maxAvailableEncodings, actualAvailableEncodings);
}
/* TECInfo (formato 2): versão 1.5 e todas as correções/recursos anunciados pelos bits de TextCommon.h */
typedef struct {
    u16 format, tecVersion;
    u32 tecTextConverterFeatures, tecUnicodeConverterFeatures, tecTextCommonFeatures;
    u8 tecTextEncodingsFolderName[32], tecExtensionFileName[32];
    u16 tecLowestTEFileVersion, tecHighestTEFileVersion;
} TECInfo;
OSStatus TECGetInfo(Handle *tecInfo) {
    if (!tecInfo) return cs_paramErr;
    Handle h = NewHandleClear((long)sizeof(TECInfo));
    if (!h) return cs_memFullErr;
    TECInfo *i = (TECInfo *)*h;
    i->format = 2;                                                     /* kTECInfoCurrentFormat */
    i->tecVersion = 0x0150;
    i->tecTextConverterFeatures = 0;
    i->tecUnicodeConverterFeatures = 0xff;                              /* kTECKeepInfoFixMask ... kTECAddFallbackInterruptMask */
    i->tecTextCommonFeatures = 0;
    static const char folder[] = "Text Encodings";
    i->tecTextEncodingsFolderName[0] = (u8)(sizeof folder - 1);
    memcpy(i->tecTextEncodingsFolderName + 1, folder, sizeof folder - 1);
    i->tecLowestTEFileVersion = i->tecHighestTEFileVersion = 0x0150;
    *tecInfo = h;
    return 0;
}

/* ================================================================ Unicode Converter */
static t2u_t *t2u_of(void *p) { t2u_t *t = p; return t && t->magic == T2U_MAGIC ? t : 0; }
OSStatus ChangeTextToUnicodeInfo(void *ioTextToUnicodeInfo, const umap_t *iUnicodeMapping) {
    t2u_t *t = t2u_of(ioTextToUnicodeInfo);
    if (!t || !iUnicodeMapping) return cs_paramErr;
    if (!enc_available(cs_cf_enc(iUnicodeMapping->other))) return kTextUnsupportedEncodingErr;
    t->other = iUnicodeMapping->other;
    t->version = iUnicodeMapping->version;
    return 0;
}
OSStatus ChangeUnicodeToTextInfo(void *ioUnicodeToTextInfo, const umap_t *iUnicodeMapping) { return ChangeTextToUnicodeInfo(ioUnicodeToTextInfo, iUnicodeMapping); }
/* o conversor não guarda estado entre chamadas (o meio de caractere volta como kTECPartialCharErr ao chamador) */
OSStatus ResetTextToUnicodeInfo(void *ioTextToUnicodeInfo) { return t2u_of(ioTextToUnicodeInfo) ? 0 : cs_paramErr; }
OSStatus ResetUnicodeToTextInfo(void *ioUnicodeToTextInfo) { return t2u_of(ioUnicodeToTextInfo) ? 0 : cs_paramErr; }
OSStatus ConvertFromPStringToUnicode(void *iTextToUnicodeInfo, const u8 *iPascalStr, ByteCount iOutputBufLen, ByteCount *oUnicodeLen,
                                     u16 oUnicodeStr[]) {
    t2u_t *t = t2u_of(iTextToUnicodeInfo);
    if (oUnicodeLen) *oUnicodeLen = 0;
    if (!t || !iPascalStr || !oUnicodeStr) return cs_paramErr;
    unsigned long rd = 0;
    return cs_to_unicode(t->other, iPascalStr + 1, iPascalStr[0], &rd, oUnicodeStr, iOutputBufLen, oUnicodeLen);
}
OSStatus ConvertFromUnicodeToPString(void *iUnicodeToTextInfo, ByteCount iUnicodeLen, const u16 iUnicodeStr[], u8 oPascalStr[256]) {
    t2u_t *t = t2u_of(iUnicodeToTextInfo);
    if (!t || !oPascalStr || (!iUnicodeStr && iUnicodeLen)) return cs_paramErr;
    oPascalStr[0] = 0;
    unsigned long rd = 0, w = 0;
    OSStatus st = cs_from_unicode(t->other, iUnicodeStr, iUnicodeLen, 0, &rd, oPascalStr + 1, 255, &w);
    oPascalStr[0] = (u8)w;
    return st;
}
/* mapeamentos instalados: um por codificação disponível, contra o Unicode padrão */
typedef struct { unsigned unicodeEncoding, otherEncoding; int mappingVersion; } UnicodeMapping;
static int map_match(unsigned filter, const UnicodeMapping *find, unsigned other) {
    if (!find) return 1;
    unsigned uni = kTextEncodingUnicodeDefault;
    if ((filter & 1) && (find->unicodeEncoding & 0xffff) != (uni & 0xffff)) return 0;
    if ((filter & 2) && ((find->unicodeEncoding >> 16) & 0x3ff) != ((uni >> 16) & 0x3ff)) return 0;
    if ((filter & 4) && (find->unicodeEncoding >> 26) != (uni >> 26)) return 0;
    if ((filter & 8) && (find->otherEncoding & 0xffff) != (other & 0xffff)) return 0;
    if ((filter & 16) && ((find->otherEncoding >> 16) & 0x3ff) != ((other >> 16) & 0x3ff)) return 0;
    if ((filter & 32) && (find->otherEncoding >> 26) != (other >> 26)) return 0;
    return 1;
}
OSStatus QueryUnicodeMappings(unsigned iFilter, const UnicodeMapping *iFindMapping, ItemCount iMaxCount, ItemCount *oActualCount,
                              UnicodeMapping oReturnedMappings[]) {
    if (!oActualCount) return cs_paramErr;
    const u32 *l = enc_list();
    ItemCount k = 0;
    for (; *l != ENC_INVALID; l++) {
        if (is_unicode_enc(*l) || !map_match(iFilter, iFindMapping, *l)) continue;
        if (oReturnedMappings) {
            if (k >= iMaxCount) { *oActualCount = k; return kTECArrayFullErr; }
            oReturnedMappings[k].unicodeEncoding = kTextEncodingUnicodeDefault;
            oReturnedMappings[k].otherEncoding = *l;
            oReturnedMappings[k].mappingVersion = -1;                  /* kUnicodeUseLatestMapping */
        }
        k++;
    }
    *oActualCount = k;
    return 0;
}
OSStatus CountUnicodeMappings(unsigned iFilter, const UnicodeMapping *iFindMapping, ItemCount *oActualCount) {
    return QueryUnicodeMappings(iFilter, iFindMapping, 0, oActualCount, 0);
}

/* ---- fallback do aplicativo */
typedef OSStatus (*UnicodeToTextFallbackProcPtr)(u16 *iSrcUniStr, ByteCount iSrcUniStrLen, ByteCount *oSrcConvLen, u8 *oDestStr,
                                                 ByteCount iDestStrLen, ByteCount *oDestConvLen, void *iInfoPtr, const UnicodeMapping *m);
UnicodeToTextFallbackProcPtr NewUnicodeToTextFallbackUPP(UnicodeToTextFallbackProcPtr r) { return r; }
void DisposeUnicodeToTextFallbackUPP(UnicodeToTextFallbackProcPtr u) { (void)u; }
OSStatus InvokeUnicodeToTextFallbackUPP(u16 *s, ByteCount sl, ByteCount *sc, u8 *d, ByteCount dl, ByteCount *dc, void *info,
                                        const UnicodeMapping *m, UnicodeToTextFallbackProcPtr u) {
    return u ? u(s, sl, sc, d, dl, dc, info, m) : cs_paramErr;
}
OSStatus SetFallbackUnicodeToText(void *iUnicodeToTextInfo, UnicodeToTextFallbackProcPtr iFallback, unsigned iControlFlags, void *iInfoPtr) {
    t2u_t *t = t2u_of(iUnicodeToTextInfo);
    if (!t) return cs_paramErr;
    if ((iControlFlags & 3) && !iFallback) return cs_paramErr;
    t->fb = (void *)iFallback; t->fbflags = iControlFlags; t->fbinfo = iInfoPtr;
    return 0;
}
/* um caractere sem equivalente: rotina do aplicativo e/ou o '?' padrão, na ordem pedida pelas flags */
static OSStatus fb_one(unsigned enc, void *fb, unsigned fbflags, void *fbinfo, const cs_unichar *u, int len, u8 *out, unsigned long cap,
                       unsigned long *wrote) {
    UnicodeMapping m = {kTextEncodingUnicodeDefault, enc, -1};
    unsigned seq = fbflags & 3;
    for (int pass = 0; pass < 2; pass++) {
        int custom = seq == 1 ? 1 : seq == 3 ? pass == 0 : seq == 2 ? pass == 1 : 0;
        if (seq == 1 && pass == 1) break;
        if (custom && fb) {
            u16 tmp[2] = {u[0], len > 1 ? u[1] : 0};
            ByteCount sc = 0, dc = 0;
            OSStatus r = ((UnicodeToTextFallbackProcPtr)fb)(tmp, (ByteCount)len * 2, &sc, out, cap, &dc, fbinfo, &m);
            if (!r && dc <= cap) { *wrote = dc; return 0; }
            if (r == kTECOutputBufferFullStatus) return r;
        } else if (!custom) {
            if (!cap) return kTECOutputBufferFullStatus;
            out[0] = '?';
            *wrote = 1;
            return 0;
        }
    }
    return kTECUnmappableElementErr;
}
static OSStatus cs_u2t_with_fallback(void *info, ByteCount n, const u16 *src, unsigned flags, ByteCount outCap, ByteCount *read,
                                     ByteCount *outLen, u8 *out) {
    (void)flags;
    t2u_t *t = info;
    unsigned long cnt = n / 2, i = 0, w = 0;
    unsigned cf = cs_cf_enc(t->other);
    OSStatus st = 0;
    int used_fb = 0;
    while (i < cnt) {
        int len = u_len(src, cnt, i);
        if (len == 1 && (src[i] & 0xfc00) == 0xd800 && i + 1 == cnt) { st = kTECPartialCharErr; break; }
        if (enc_lossless(src + i, len, cf)) {
            int32_t bytes = 0, units = enc_encode(src + i, len, cf, 0, 0, out + w, (int32_t)(outCap - w), &bytes);
            if (units < len) { st = kTECOutputBufferFullStatus; break; }
            w += (unsigned long)bytes;
        } else {
            unsigned long k = 0;
            OSStatus r = fb_one(t->other, t->fb, t->fbflags, t->fbinfo, src + i, len, out + w, outCap - w, &k);
            if (r) { st = r; break; }
            w += k;
            used_fb = 1;
        }
        i += (unsigned long)len;
    }
    if (read) *read = i * 2;
    if (outLen) *outLen = w;
    return st ? st : used_fb ? kTECUsedFallbacksStatus : 0;
}

/* ---- UnicodeToTextRunInfo: texto em runs de várias codificações */
#define U2R_MAGIC 0x55325221u
typedef struct { unsigned magic; unsigned n; unsigned encs[64]; unsigned cur; void *fb; unsigned fbflags; void *fbinfo; } u2r_t;
static u2r_t *u2r_of(void *p) { u2r_t *r = p; return r && r->magic == U2R_MAGIC ? r : 0; }
static OSStatus u2r_new(ItemCount n, const unsigned *encs, void **out) {
    if (!out) return cs_paramErr;
    *out = 0;
    u2r_t *r = calloc(1, sizeof *r);
    if (!r) return cs_memFullErr;
    r->magic = U2R_MAGIC;
    r->cur = 0xffffffffu;
    if (n == 0) {                                                       /* todas as codificações Mac disponíveis */
        for (unsigned e = 0; e <= 38 && r->n < 64; e++) if (enc_available(cs_cf_enc(e))) r->encs[r->n++] = e;
    } else {
        if (n > 64) { free(r); return cs_paramErr; }
        for (ItemCount i = 0; i < n; i++) {
            if (!enc_available(cs_cf_enc(encs[i]))) { free(r); return kTextUnsupportedEncodingErr; }
            r->encs[r->n++] = encs[i];
        }
    }
    if (!r->n) { free(r); return kTextUnsupportedEncodingErr; }
    *out = r;
    return 0;
}
OSStatus CreateUnicodeToTextRunInfo(ItemCount iNumberOfMappings, const UnicodeMapping iUnicodeMappings[], void **oUnicodeToTextInfo) {
    unsigned e[64];
    if (iNumberOfMappings > 64 || (iNumberOfMappings && !iUnicodeMappings)) return cs_paramErr;
    for (ItemCount i = 0; i < iNumberOfMappings; i++) e[i] = iUnicodeMappings[i].otherEncoding;
    return u2r_new(iNumberOfMappings, e, oUnicodeToTextInfo);
}
OSStatus CreateUnicodeToTextRunInfoByEncoding(ItemCount iNumberOfEncodings, const unsigned iEncodings[], void **oUnicodeToTextInfo) {
    if (iNumberOfEncodings && !iEncodings) return cs_paramErr;
    return u2r_new(iNumberOfEncodings, iEncodings, oUnicodeToTextInfo);
}
/* ScriptCode do Mac = base da codificação Mac do mesmo número */
OSStatus CreateUnicodeToTextRunInfoByScriptCode(ItemCount iNumberOfScriptCodes, const short iScripts[], void **oUnicodeToTextInfo) {
    unsigned e[64];
    if (iNumberOfScriptCodes > 64 || (iNumberOfScriptCodes && !iScripts)) return cs_paramErr;
    for (ItemCount i = 0; i < iNumberOfScriptCodes; i++) {
        if (iScripts[i] < 0 || iScripts[i] > 32) return cs_paramErr;
        e[i] = (unsigned)iScripts[i];
    }
    return u2r_new(iNumberOfScriptCodes, e, oUnicodeToTextInfo);
}
OSStatus DisposeUnicodeToTextRunInfo(void **ioUnicodeToTextRunInfo) {
    if (!ioUnicodeToTextRunInfo) return cs_paramErr;
    u2r_t *r = u2r_of(*ioUnicodeToTextRunInfo);
    if (!r) return cs_paramErr;
    r->magic = 0;
    free(r);
    *ioUnicodeToTextRunInfo = 0;
    return 0;
}
OSStatus ResetUnicodeToTextRunInfo(void *ioUnicodeToTextRunInfo) {
    u2r_t *r = u2r_of(ioUnicodeToTextRunInfo);
    if (!r) return cs_paramErr;
    r->cur = 0xffffffffu;
    return 0;
}
OSStatus SetFallbackUnicodeToTextRun(void *iUnicodeToTextRunInfo, UnicodeToTextFallbackProcPtr iFallback, unsigned iControlFlags, void *iInfoPtr) {
    u2r_t *r = u2r_of(iUnicodeToTextRunInfo);
    if (!r) return cs_paramErr;
    if ((iControlFlags & 3) && !iFallback) return cs_paramErr;
    r->fb = (void *)iFallback; r->fbflags = iControlFlags; r->fbinfo = iInfoPtr;
    return 0;
}
/* kUnicodeTextRunMask: pode trocar de codificação no meio; sem ele, a primeira que aceita o texto todo.
 * kUnicodeKeepSameEncodingMask: fica na codificação do run atual enquanto ela servir.
 * As tabelas de deslocamento (offsets) não são mantidas: oOffsetCount volta 0. */
static OSStatus u2r_convert(void *info, ByteCount iUnicodeLen, const u16 iUnicodeStr[], unsigned flags, ItemCount *oOffsetCount,
                            ByteCount iOutputBufLen, ByteCount *oInputRead, ByteCount *oOutputLen, u8 *out, ItemCount maxRuns,
                            ItemCount *oRuns, TextEncodingRun *runs) {
    if (oOffsetCount) *oOffsetCount = 0;
    if (oInputRead) *oInputRead = 0;
    if (oOutputLen) *oOutputLen = 0;
    if (oRuns) *oRuns = 0;
    u2r_t *r = u2r_of(info);
    if (!r || (!iUnicodeStr && iUnicodeLen) || (!out && iOutputBufLen)) return cs_paramErr;
    unsigned long n = iUnicodeLen / 2, w = 0, used = 0;
    int lossy = (flags & 1) != 0;
    unsigned encs[64], ne = r->n;
    memcpy(encs, r->encs, ne * sizeof encs[0]);
    if (!(flags & (1u << 7))) {                                         /* kUnicodeTextRunMask desligado */
        int k = -1;
        for (unsigned i = 0; i < ne && k < 0; i++) if (enc_lossless(iUnicodeStr, (int32_t)n, cs_cf_enc(encs[i]))) k = (int)i;
        if (k >= 0) { encs[0] = encs[k]; }
        ne = 1;
    }
    ItemCount nr = 0;
    OSStatus st;
    if (lossy && r->fb && (r->fbflags & 3)) {
        /* rotina do aplicativo: caractere a caractere, na codificação do run */
        st = 0;
        unsigned long i = 0;
        while (i < n) {
            int len = u_len(iUnicodeStr, n, i);
            int k = pick_enc(iUnicodeStr + i, len, encs, ne, (flags & (1u << 8)) ? r->cur : 0xffffffffu);
            unsigned enc = k >= 0 ? encs[k] : (r->cur != 0xffffffffu ? r->cur : encs[0]);
            if (enc != r->cur || nr == 0) {
                if (runs && nr >= maxRuns) { st = kTECArrayFullErr; break; }
                if (runs) { runs[nr].offset = w; runs[nr].textEncoding = enc; }
                nr++;
                r->cur = enc;
            }
            unsigned long k2 = 0;
            if (k >= 0) {
                int32_t bytes = 0, units = enc_encode(iUnicodeStr + i, len, cs_cf_enc(enc), 0, 0, out + w, (int32_t)(iOutputBufLen - w), &bytes);
                if (units < len) { st = kTECOutputBufferFullStatus; break; }
                k2 = (unsigned long)bytes;
            } else {
                OSStatus e = fb_one(enc, r->fb, r->fbflags, r->fbinfo, iUnicodeStr + i, len, out + w, iOutputBufLen - w, &k2);
                if (e) { st = e; break; }
            }
            w += k2;
            i += (unsigned long)len;
        }
        used = i;
    } else {
        unsigned cur = r->cur;
        st = runs_encode(iUnicodeStr, n, encs, ne, (flags & (1u << 8)) != 0, lossy, &cur, out, iOutputBufLen, &w, runs, maxRuns, &nr, &used);
        r->cur = cur;
    }
    if (oInputRead) *oInputRead = used * 2;
    if (oOutputLen) *oOutputLen = w;
    if (oRuns) *oRuns = nr;
    return st == kTECUsedFallbacksStatus ? 0 : st;
}
OSStatus ConvertFromUnicodeToTextRun(void *iUnicodeToTextInfo, ByteCount iUnicodeLen, const u16 iUnicodeStr[], unsigned iControlFlags,
                                     ItemCount iOffsetCount, const ByteCount iOffsetArray[], ItemCount *oOffsetCount, ByteCount oOffsetArray[],
                                     ByteCount iOutputBufLen, ByteCount *oInputRead, ByteCount *oOutputLen, void *oOutputStr,
                                     ItemCount iEncodingRunBufLen, ItemCount *oEncodingRunOutLen, TextEncodingRun oEncodingRuns[]) {
    (void)iOffsetCount; (void)iOffsetArray; (void)oOffsetArray;
    return u2r_convert(iUnicodeToTextInfo, iUnicodeLen, iUnicodeStr, iControlFlags, oOffsetCount, iOutputBufLen, oInputRead, oOutputLen,
                       oOutputStr, iEncodingRunBufLen, oEncodingRunOutLen, oEncodingRuns);
}
OSStatus GetScriptInfoFromTextEncoding(unsigned iEncoding, short *oTextScriptID, short *oTextLanguageID);
OSStatus ConvertFromUnicodeToScriptCodeRun(void *iUnicodeToTextInfo, ByteCount iUnicodeLen, const u16 iUnicodeStr[], unsigned iControlFlags,
                                           ItemCount iOffsetCount, const ByteCount iOffsetArray[], ItemCount *oOffsetCount,
                                           ByteCount oOffsetArray[], ByteCount iOutputBufLen, ByteCount *oInputRead, ByteCount *oOutputLen,
                                           void *oOutputStr, ItemCount iScriptRunBufLen, ItemCount *oScriptRunOutLen,
                                           ScriptCodeRun oScriptCodeRuns[]) {
    (void)iOffsetCount; (void)iOffsetArray; (void)oOffsetArray;
    TextEncodingRun *tr = 0;
    if (oScriptCodeRuns && iScriptRunBufLen) {
        tr = malloc(iScriptRunBufLen * sizeof *tr);
        if (!tr) return cs_memFullErr;
    }
    ItemCount nr = 0;
    OSStatus st = u2r_convert(iUnicodeToTextInfo, iUnicodeLen, iUnicodeStr, iControlFlags, oOffsetCount, iOutputBufLen, oInputRead,
                              oOutputLen, oOutputStr, iScriptRunBufLen, &nr, tr);
    ItemCount k = 0;
    for (ItemCount i = 0; tr && i < nr; i++) {
        short sc = 0;
        GetScriptInfoFromTextEncoding(tr[i].textEncoding, &sc, 0);
        if (k && oScriptCodeRuns[k - 1].script == sc) continue;          /* duas codificações do mesmo script: um run só */
        oScriptCodeRuns[k].offset = tr[i].offset;
        oScriptCodeRuns[k].script = sc;
        k++;
    }
    if (oScriptRunOutLen) *oScriptRunOutLen = tr ? k : nr;
    free(tr);
    return st;
}

/* ---- truncamento sem partir caractere */
OSStatus TruncateForTextToUnicode(const void *iTextToUnicodeInfo, ByteCount iSourceLen, const void *iSourceStr, ByteCount iMaxLen,
                                  ByteCount *oTruncatedLen) {
    const t2u_t *t = iTextToUnicodeInfo;
    if (!t || t->magic != T2U_MAGIC || !oTruncatedLen || (!iSourceStr && iSourceLen)) return cs_paramErr;
    ByteCount n = iSourceLen < iMaxLen ? iSourceLen : iMaxLen;
    unsigned cf = cs_cf_enc(t->other);
    const uint8_t *s = iSourceStr;
    if (n < iSourceLen) {
        /* volta até um prefixo que decodifica inteiro (no máximo 3 bytes de um caractere multibyte) */
        n -= (ByteCount)cs_tail_partial(s, (int32_t)n, cf);
        for (int k = 0; k <= 3 && n > 0; k++) {
            int32_t un = 0;
            UChar *u = enc_decode(s, (int32_t)n, cf, &un);
            if (u) { free(u); break; }
            n--;
        }
    }
    *oTruncatedLen = n;
    return 0;
}
/* não corta par substituto nem separa a marca combinante do caractere base */
static int is_combining(cs_unichar c) {
    return (c >= 0x0300 && c <= 0x036F) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x1DC0 && c <= 0x1DFF) || (c >= 0x20D0 && c <= 0x20FF) ||
           (c >= 0xFE20 && c <= 0xFE2F) || (c >= 0x3099 && c <= 0x309A) || c == 0x200D || (c >= 0xFE00 && c <= 0xFE0F);
}
OSStatus TruncateForUnicodeToText(const void *iUnicodeToTextInfo, ByteCount iSourceLen, const u16 iSourceStr[], unsigned iControlFlags,
                                  ByteCount iMaxLen, ByteCount *oTruncatedLen) {
    (void)iControlFlags;
    const t2u_t *t = iUnicodeToTextInfo;
    if (!t || t->magic != T2U_MAGIC || !oTruncatedLen || (!iSourceStr && iSourceLen)) return cs_paramErr;
    unsigned long n = (iSourceLen < iMaxLen ? iSourceLen : iMaxLen) / 2, total = iSourceLen / 2;
    if (n < total) {
        if (n && (iSourceStr[n - 1] & 0xfc00) == 0xd800) n--;
        while (n && is_combining(iSourceStr[n])) n--;
        if (n && (iSourceStr[n - 1] & 0xfc00) == 0xd800) n--;
    }
    *oTruncatedLen = n * 2;
    return 0;
}

/* ================================================================ TextCommon */
/* codificação Mac mais próxima de uma codificação qualquer */
static unsigned mac_of(unsigned e) {
    unsigned b = e & 0xffff;
    if (b <= 0x26 || b == 0x98 || (b >= 0x8C && b <= 0x9F)) return b == 0x98 ? 7 : b;   /* já é Mac (e metavalores) */
    switch (b) {
    case 0x0A01: case 0x0920: case 0x0820: case 0x0821: case 0x0822: case 0x0420: return 1;    /* japonês */
    case 0x0A03: case 0x0423: case 0x0A06: case 0x0631: return 2;                             /* chinês tradicional */
    case 0x0940: case 0x0422: case 0x0510: case 0x0840: return 3;                             /* coreano */
    case 0x0206: case 0x0506: case 0x0419: return 4;                                          /* árabe */
    case 0x0208: case 0x0505: case 0x0417: return 5;                                          /* hebraico */
    case 0x0207: case 0x0503: case 0x0405: return 6;                                          /* grego */
    case 0x0205: case 0x0502: case 0x0A02: case 0x0A08: case 0x0413: case 0x0418: return 7;   /* cirílico */
    case 0x041D: case 0x020B: return 21;                                                      /* tailandês */
    case 0x0930: case 0x0632: case 0x0421: case 0x0A05: case 0x0630: return 25;               /* chinês simplificado */
    case 0x0202: case 0x0501: case 0x0412: case 0x0204: case 0x020D: case 0x0507: return 29;  /* Europa central e bálticos */
    case 0x0508: return 30;                                                                   /* vietnamita */
    case 0x0209: case 0x0504: case 0x0414: return 35;                                         /* turco */
    }
    return 0;                                                                                 /* latinos, Unicode e o resto */
}
OSStatus NearestMacTextEncodings(unsigned generalEncoding, unsigned *bestMacEncoding, unsigned *alternateMacEncoding) {
    if (!bestMacEncoding || !alternateMacEncoding) return cs_paramErr;
    unsigned m = mac_of(generalEncoding);
    *bestMacEncoding = m;
    *alternateMacEncoding = 0;  /* kTextEncodingMacRoman: a alternativa de qualquer script é o romano */
    return 0;
}
/* LangCode típico de cada script Mac */
static short lang_of_script(unsigned s) {
    switch (s) {
    case 1: return 11; case 2: return 19; case 3: return 23; case 4: return 12; case 5: return 10; case 6: return 14;
    case 7: return 32; case 21: return 22; case 25: return 33; case 29: return 38; case 30: return 80; case 35: return 17;
    default: return 0;
    }
}
OSStatus GetScriptInfoFromTextEncoding(unsigned iEncoding, short *oTextScriptID, short *oTextLanguageID) {
    unsigned m = mac_of(iEncoding);
    if (m > 32) {                                                       /* Mac Turco, Croata, Islandês, Romeno: script romano */
        if (oTextScriptID) *oTextScriptID = 0;
        if (oTextLanguageID) *oTextLanguageID = m == 35 ? 17 : m == 36 ? 18 : m == 37 ? 15 : m == 38 ? 37 : 0;
        return 0;
    }
    if (oTextScriptID) *oTextScriptID = (short)m;
    if (oTextLanguageID) *oTextLanguageID = lang_of_script(m);
    return 0;
}
id CFStringGetNameOfEncoding(u32 enc);
/* nome da codificação; sai na codificação preferida se ela o representa, senão em UTF-16 */
OSStatus GetTextEncodingName(unsigned iEncoding, unsigned iNamePartSelector, short iPreferredRegion, unsigned iPreferredEncoding,
                             ByteCount iOutputBufLen, ByteCount *oNameLength, short *oActualRegion, unsigned *oActualEncoding, u8 *oEncodingName) {
    if (!oNameLength) return cs_paramErr;
    *oNameLength = 0;
    char name[128];
    name[0] = 0;
    unsigned fmt = (iEncoding >> 26) & 0x3f;
    if (iNamePartSelector == 3) {                                        /* kTextEncodingFormatName */
        if (!is_unicode_enc(iEncoding)) return kTextUnsupportedEncodingErr;
        const char *f = fmt == 2 ? "UTF-8" : fmt == 3 ? "UTF-32" : fmt == 1 ? "UTF-7" : "UTF-16";
        memcpy(name, f, strlen(f) + 1);
    } else if (iNamePartSelector == 2) {                                 /* kTextEncodingVariantName */
        if (!((iEncoding >> 16) & 0x3ff)) return kTextUnsupportedEncodingErr;
        id s = CFStringGetNameOfEncoding(cs_cf_enc(iEncoding));
        const char *c = s ? cx_cstr(s) : 0;
        if (!c) return kTextUnsupportedEncodingErr;
        size_t n = strlen(c); if (n > 127) n = 127; memcpy(name, c, n); name[n] = 0;
    } else if (iNamePartSelector <= 1) {
        unsigned e = iNamePartSelector == 1 ? (iEncoding & 0xffff) : iEncoding;
        id s = CFStringGetNameOfEncoding(cs_cf_enc(e));
        const char *c = s ? cx_cstr(s) : 0;
        if (!c) return kTextUnsupportedEncodingErr;
        size_t n = strlen(c); if (n > 127) n = 127; memcpy(name, c, n); name[n] = 0;
    } else return cs_paramErr;
    int32_t un = 0;
    UChar *u = enc_decode((const uint8_t *)name, (int32_t)strlen(name), ENC_UTF8, &un);
    if (!u) return kTextUnsupportedEncodingErr;
    unsigned outEnc = iPreferredEncoding;
    if (!enc_available(cs_cf_enc(outEnc)) || !enc_lossless(u, un, cs_cf_enc(outEnc))) outEnc = kTextEncodingUnicodeDefault;
    int32_t bytes = 0;
    enc_encode(u, un, cs_cf_enc(outEnc), 0, 0, oEncodingName, oEncodingName ? (int32_t)iOutputBufLen : 0, &bytes);
    int32_t need = 0;
    enc_encode(u, un, cs_cf_enc(outEnc), 0, 0, 0, 0, &need);
    free(u);
    *oNameLength = (ByteCount)need;
    if (oActualRegion) *oActualRegion = iPreferredRegion < 0 ? 0 : iPreferredRegion;
    if (oActualEncoding) *oActualEncoding = outEnc;
    return (ByteCount)need > iOutputBufLen ? kTECBufferBelowMinimumSizeErr : 0;
}

/* ================================================================ MacLocales */
typedef unsigned long UniCharCount;
static const char *const cs_lang_iso[] = {
    "en", "fr", "de", "it", "nl", "sv", "es", "da", "pt", "nb", "he", "ja", "ar", "fi", "el", "is", "mt", "tr", "hr", "zh_TW",
    "ur", "hi", "th", "ko", "lt", "pl", "hu", "et", "lv", "se", "fo", "fa", "ru", "zh_CN", "nl_BE", "ga", "sq", "ro", "cs", "sk",
    "sl", "yi", "sr", "mk", "bg", "uk", "be", "uz", "kk", "az", "az_Arab", "hy", "ka", "mo", "ky", "tg", "tk", "mn_Mong", "mn",
    "ps", "ku", "ks", "sd", "bo", "ne", "sa", "mr", "bn", "as", "gu", "pa", "or", "ml", "kn", "ta", "te", "si", "my", "km", "lo",
    "vi", "id", "tl", "ms", "ms_Arab", "am", "ti", "om", "so", "sw", "rw", "rn", "ny", "mg", "eo",
};
static const char *const cs_lang_iso_128[] = {
    "cy", "eu", "ca", "la", "qu", "gn", "ay", "tt", "ug", "dz", "jv", "su", "gl", "af", "br", "iu", "gd", "gv", "ga", "to",
    "grc", "kl", "az_Latn", "nn",
};
static const struct { short region; const char *loc; } cs_region_loc[] = {
    {0, "en_US"}, {1, "fr_FR"}, {2, "en_GB"}, {3, "de_DE"}, {4, "it_IT"}, {5, "nl_NL"}, {6, "nl_BE"}, {7, "sv_SE"}, {8, "es_ES"},
    {9, "da_DK"}, {10, "pt_PT"}, {11, "fr_CA"}, {12, "nb_NO"}, {13, "he_IL"}, {14, "ja_JP"}, {15, "en_AU"}, {16, "ar"},
    {17, "fi_FI"}, {18, "fr_CH"}, {19, "de_CH"}, {20, "el_GR"}, {21, "is_IS"}, {22, "mt_MT"}, {23, "el_CY"}, {24, "tr_TR"},
    {25, "hr_HR"}, {33, "hi_IN"}, {34, "ur_PK"}, {36, "it_CH"}, {39, "ro_RO"}, {41, "lt_LT"}, {42, "pl_PL"}, {43, "hu_HU"},
    {44, "et_EE"}, {45, "lv_LV"}, {46, "se"}, {47, "fo_FO"}, {48, "fa_IR"}, {49, "ru_RU"}, {50, "ga_IE"}, {51, "ko_KR"},
    {52, "zh_CN"}, {53, "zh_TW"}, {54, "th_TH"}, {56, "cs_CZ"}, {57, "sk_SK"}, {60, "bn"}, {61, "be_BY"}, {62, "uk_UA"},
    {65, "sr"}, {66, "sl_SI"}, {67, "mk_MK"}, {68, "hr_HR"}, {70, "de_DE"}, {71, "pt_BR"}, {72, "bg_BG"}, {73, "ca_ES"},
    {75, "gd"}, {76, "gv"}, {77, "br"}, {78, "iu_CA"}, {79, "cy"}, {82, "en_CA"}, {83, "dz_BT"}, {84, "hy_AM"}, {85, "ka_GE"},
    {88, "to_TO"}, {91, "fr"}, {92, "de_AT"}, {94, "gu_IN"}, {95, "pa"}, {96, "ur_IN"}, {97, "vi_VN"}, {98, "fr_BE"},
    {99, "uz_UZ"}, {100, "en_SG"}, {101, "nn_NO"}, {102, "af_ZA"}, {103, "eo"}, {104, "mr_IN"}, {105, "bo"}, {106, "ne_NP"},
    {107, "kl"}, {108, "en_IE"},
};
static const char *lang_iso(short lang) {
    if (lang >= 0 && lang < (short)(sizeof cs_lang_iso / sizeof cs_lang_iso[0])) return cs_lang_iso[lang];
    if (lang >= 128 && lang < 128 + (short)(sizeof cs_lang_iso_128 / sizeof cs_lang_iso_128[0])) return cs_lang_iso_128[lang - 128];
    return 0;
}
/* kTextLanguageDontCare / kTextRegionDontCare = -128 */
OSStatus LocaleRefFromLangOrRegionCode(short lang, short region, void **locale) {
    if (!locale) return cs_paramErr;
    *locale = 0;
    const char *rl = 0;
    if (region != -128) {
        for (unsigned i = 0; i < sizeof cs_region_loc / sizeof cs_region_loc[0]; i++) if (cs_region_loc[i].region == region) { rl = cs_region_loc[i].loc; break; }
        if (!rl && lang == -128) return cs_paramErr;
    }
    const char *ll = lang != -128 ? lang_iso(lang) : 0;
    if (lang != -128 && !ll) return cs_paramErr;
    char b[32];
    if (ll && rl) {
        /* língua pedida + país da região (se a região tiver país) */
        const char *us = strchr(rl, '_');
        size_t n = strlen(ll);
        if (n > 20) n = 20;
        memcpy(b, ll, n);
        b[n] = 0;
        if (us && !strchr(ll, '_') && strlen(us) < 8) { memcpy(b + n, us, strlen(us) + 1); }
    } else {
        const char *s = ll ? ll : rl;
        size_t n = strlen(s); if (n > 31) n = 31;
        memcpy(b, s, n); b[n] = 0;
    }
    return LocaleRefFromLocaleString(b, locale);
}
/* identificador "ll_Ssss_RR_VARIANTE": cada parte vem da ICU */
OSStatus LocaleRefGetPartString(void *locale, unsigned partMask, ByteCount maxStringLen, char partString[]) {
    if (!locale || !partString || !maxStringLen) return cs_paramErr;
    const char *id = locale;
    const fdn_icu_t *I = fdn_icu();
    char lang[16] = "", script[16] = "", region[16] = "", var[32] = "";
    if (I && I->ok && I->uloc_getLanguage) {
        UErrorCode e = U_ZERO_ERROR;
        I->uloc_getLanguage(id, lang, sizeof lang, &e); e = U_ZERO_ERROR;
        I->uloc_getScript(id, script, sizeof script, &e); e = U_ZERO_ERROR;
        I->uloc_getCountry(id, region, sizeof region, &e); e = U_ZERO_ERROR;
        I->uloc_getVariant(id, var, sizeof var, &e);
    } else {                                                           /* sem ICU: separa pelo '_' */
        const char *p = id, *u = strchr(p, '_');
        size_t n = u ? (size_t)(u - p) : strlen(p);
        if (n < sizeof lang) { memcpy(lang, p, n); lang[n] = 0; }
        if (u) {
            p = u + 1; u = strchr(p, '_'); n = u ? (size_t)(u - p) : strlen(p);
            char *dst = n == 4 ? script : region;
            if (n < 16) { memcpy(dst, p, n); dst[n] = 0; }
            if (n == 4 && u) { p = u + 1; u = strchr(p, '_'); n = u ? (size_t)(u - p) : strlen(p); if (n < 16) { memcpy(region, p, n); region[n] = 0; } }
            if (u) { p = u + 1; n = strlen(p); if (n < 32) { memcpy(var, p, n + 1); } }
        }
    }
    char out[96];
    size_t o = 0;
    const char *parts[3] = {(partMask & 1) ? lang : "", (partMask & 4) ? script : "", (partMask & 16) ? region : ""};
    for (int i = 0; i < 3; i++) {
        if (!parts[i][0]) continue;
        if (o) out[o++] = '_';
        size_t n = strlen(parts[i]);
        memcpy(out + o, parts[i], n); o += n;
    }
    if ((partMask & 0x2a) && var[0]) {                                  /* variantes (de língua, script ou região) */
        if (o) out[o++] = '_';
        size_t n = strlen(var);
        memcpy(out + o, var, n); o += n;
    }
    out[o] = 0;
    if (o + 1 > maxStringLen) { memcpy(partString, out, maxStringLen - 1); partString[maxStringLen - 1] = 0; return kTECArrayFullErr; }
    memcpy(partString, out, o + 1);
    return 0;
}
/* classes de operação: ordenação ('ucol') e quebra de texto ('ubrk'), ambas sobre a ICU, para todo locale dela */
typedef struct { void *locale; u32 opVariant; } LocaleAndVariant;
static int op_class_ok(u32 c) { return c == 0x75636f6cu || c == 0x7562726bu; }
OSStatus LocaleOperationCountLocales(u32 opClass, ItemCount *localeCount) {
    if (!localeCount) return cs_paramErr;
    *localeCount = 0;
    if (!op_class_ok(opClass)) return cs_paramErr;
    const fdn_icu_t *I = fdn_icu();
    int32_t n = I && I->ok && I->uloc_countAvailable ? I->uloc_countAvailable() : 0;
    *localeCount = n > 0 ? (ItemCount)n : 1;                            /* sem ICU: só o locale raiz */
    return 0;
}
OSStatus LocaleOperationGetLocales(u32 opClass, ItemCount maxLocaleCount, ItemCount *actualLocaleCount, LocaleAndVariant localeVariantList[]) {
    if (!actualLocaleCount || !localeVariantList) return cs_paramErr;
    *actualLocaleCount = 0;
    if (!op_class_ok(opClass)) return cs_paramErr;
    const fdn_icu_t *I = fdn_icu();
    int32_t n = I && I->ok && I->uloc_countAvailable ? I->uloc_countAvailable() : 0;
    ItemCount k = 0;
    if (n <= 0) {
        if (maxLocaleCount && !LocaleRefFromLocaleString("root", &localeVariantList[0].locale)) { localeVariantList[0].opVariant = 0; k = 1; }
    } else for (int32_t i = 0; i < n && k < maxLocaleCount; i++) {
        const char *id = I->uloc_getAvailable(i);
        if (!id || LocaleRefFromLocaleString(id, &localeVariantList[k].locale)) continue;
        localeVariantList[k].opVariant = 0;
        k++;
    }
    *actualLocaleCount = k;
    return k < (ItemCount)(n > 0 ? n : 1) ? kTECArrayFullErr : 0;
}
/* nomes das classes de operação: o mOS os tem em inglês e em português */
static const char *op_name(u32 c, int pt) {
    if (c == 0x75636f6cu) return pt ? "Ordenação" : "Collation";
    return pt ? "Quebra de texto" : "Text Break";
}
static OSStatus put_uname(const char *utf8, UniCharCount max, UniCharCount *len, u16 *out) {
    int32_t un = 0;
    UChar *u = enc_decode((const uint8_t *)utf8, (int32_t)strlen(utf8), ENC_UTF8, &un);
    if (!u) return cs_memFullErr;
    UniCharCount n = (UniCharCount)un < max ? (UniCharCount)un : max;
    if (out && n) memcpy(out, u, n * 2);
    if (len) *len = n;
    free(u);
    return (UniCharCount)un > max ? kTECArrayFullErr : 0;
}
OSStatus LocaleOperationCountNames(u32 opClass, ItemCount *nameCount) {
    if (!nameCount) return cs_paramErr;
    if (!op_class_ok(opClass)) { *nameCount = 0; return cs_paramErr; }
    *nameCount = 2;
    return 0;
}
OSStatus LocaleOperationGetIndName(u32 opClass, ItemCount nameIndex, UniCharCount maxNameLen, UniCharCount *actualNameLen, u16 displayName[],
                                   void **displayLocale) {
    if (!op_class_ok(opClass) || nameIndex > 1) return cs_paramErr;
    if (displayLocale && LocaleRefFromLocaleString(nameIndex ? "pt" : "en", displayLocale)) return cs_paramErr;
    return put_uname(op_name(opClass, (int)nameIndex), maxNameLen, actualNameLen, displayName);
}
OSStatus LocaleOperationGetName(u32 opClass, void *displayLocale, UniCharCount maxNameLen, UniCharCount *actualNameLen, u16 displayName[]) {
    if (!op_class_ok(opClass)) return cs_paramErr;
    const char *d = displayLocale ? (const char *)displayLocale : cx_locale_id();
    return put_uname(op_name(opClass, d && !strncmp(d, "pt", 2)), maxNameLen, actualNameLen, displayName);
}
/* nome do locale em cada um dos locales da ICU */
OSStatus LocaleCountNames(void *locale, u32 opVariant, unsigned nameMask, ItemCount *nameCount) {
    (void)opVariant;
    if (!locale || !nameCount || !(nameMask & 3)) return cs_paramErr;
    const fdn_icu_t *I = fdn_icu();
    int32_t n = I && I->ok && I->uloc_countAvailable ? I->uloc_countAvailable() : 0;
    *nameCount = n > 0 ? (ItemCount)n : 0;
    return 0;
}
static OSStatus loc_name(const char *loc, const char *disp, UniCharCount max, UniCharCount *len, u16 *out) {
    const fdn_icu_t *I = fdn_icu();
    if (len) *len = 0;
    if (!I || !I->ok || !I->uloc_getDisplayName) return put_uname(loc, max, len, out);   /* sem ICU: o próprio identificador */
    UChar buf[256];
    UErrorCode e = U_ZERO_ERROR;
    int32_t n = I->uloc_getDisplayName(loc, disp, buf, 256, &e);
    if (U_FAILURE(e) || n <= 0) return put_uname(loc, max, len, out);
    if (n > 256) n = 256;
    UniCharCount k = (UniCharCount)n < max ? (UniCharCount)n : max;
    if (out && k) memcpy(out, buf, k * 2);
    if (len) *len = k;
    return (UniCharCount)n > max ? kTECArrayFullErr : 0;
}
OSStatus LocaleGetName(void *locale, u32 opVariant, unsigned nameMask, void *displayLocale, UniCharCount maxNameLen, UniCharCount *actualNameLen,
                       u16 displayName[]) {
    (void)opVariant;
    if (!locale || !(nameMask & 3)) return cs_paramErr;
    if (!(nameMask & 1)) { if (actualNameLen) *actualNameLen = 0; return 0; }   /* só a variante: a padrão não tem nome */
    return loc_name(locale, displayLocale ? displayLocale : cx_locale_id(), maxNameLen, actualNameLen, displayName);
}
OSStatus LocaleGetIndName(void *locale, u32 opVariant, unsigned nameMask, ItemCount nameIndex, UniCharCount maxNameLen,
                          UniCharCount *actualNameLen, u16 displayName[], void **displayLocale) {
    (void)opVariant;
    if (!locale || !(nameMask & 3)) return cs_paramErr;
    const fdn_icu_t *I = fdn_icu();
    int32_t n = I && I->ok && I->uloc_countAvailable ? I->uloc_countAvailable() : 0;
    if ((long)nameIndex >= n) return cs_paramErr;
    const char *disp = I->uloc_getAvailable((int32_t)nameIndex);
    if (displayLocale && LocaleRefFromLocaleString(disp, displayLocale)) return cs_paramErr;
    return loc_name(locale, disp, maxNameLen, actualNameLen, displayName);
}

/* ================================================================ UnicodeUtilities: comparação sem locale, quebra de texto, type-select */
/* "sem locale" = ordem da raiz da ICU (a tabela padrão do Unicode, sem as regras de uma língua) */
OSStatus UCCompareTextNoLocale(unsigned options, const u16 *text1Ptr, UniCharCount text1Length, const u16 *text2Ptr, UniCharCount text2Length,
                               u8 *equivalent, int *order) {
    cs_collator *k = 0;
    OSStatus st = cs_collator_new("root", options, &k);
    if (st) return st;
    st = cs_collate(k, text1Ptr, text1Length, text2Ptr, text2Length, equivalent, order);
    cs_collator_free(k);
    return st;
}

#define cs_kTECMissingTableErr (-8745)   /* kTECMissingTableErr */
/* ---- quebra de texto: o localizador guarda o locale e os tipos pedidos; a ICU (ubrk) acha as fronteiras */
#define UBL_MAGIC 0x55424c21u
typedef struct { unsigned magic; unsigned types; char locale[64]; } ubl_t;
static ubl_t *ubl_of(void *p) { ubl_t *b = p; return b && b->magic == UBL_MAGIC ? b : 0; }
OSStatus UCCreateTextBreakLocator(void *locale, u32 opVariant, unsigned breakTypes, void **breakRef) {
    (void)opVariant;
    if (!breakRef) return cs_paramErr;
    *breakRef = 0;
    if (!(breakTypes & 0x155)) return cs_paramErr;                       /* nenhum de Char/Cluster/Word/Line/Paragraph */
    ubl_t *b = calloc(1, sizeof *b);
    if (!b) return cs_memFullErr;
    b->magic = UBL_MAGIC;
    b->types = breakTypes;
    const char *l = locale ? (const char *)locale : cx_locale_id();
    if (l) { size_t n = strlen(l); if (n >= sizeof b->locale) n = sizeof b->locale - 1; memcpy(b->locale, l, n); }
    *breakRef = b;
    return 0;
}
OSStatus UCDisposeTextBreakLocator(void **breakRef) {
    if (!breakRef) return cs_paramErr;
    ubl_t *b = ubl_of(*breakRef);
    if (!b) return cs_paramErr;
    b->magic = 0;
    free(b);
    *breakRef = 0;
    return 0;
}
static int is_para_sep(u16 c) { return c == 0x0A || c == 0x0D || c == 0x2029 || c == 0x85 || c == 0x0B || c == 0x0C; }
/* fronteiras de parágrafo: depois de cada separador (CR LF conta como um só) */
static long para_next(const u16 *t, long n, long i) {
    while (i < n && !is_para_sep(t[i])) i++;
    if (i < n) { if (t[i] == 0x0D && i + 1 < n && t[i + 1] == 0x0A) i++; i++; }
    return i;
}
static long para_prev(const u16 *t, long i) {
    if (i <= 0) return 0;
    i--;
    while (i > 0 && !is_para_sep(t[i - 1])) i--;
    return i;
}
/* code point: só não parte par substituto */
static long char_next(const u16 *t, long n, long i) {
    if (i >= n) return n;
    return (t[i] & 0xfc00) == 0xd800 && i + 1 < n && (t[i + 1] & 0xfc00) == 0xdc00 ? i + 2 : i + 1;
}
static long char_prev(const u16 *t, long i) {
    if (i <= 0) return 0;
    return i >= 2 && (t[i - 1] & 0xfc00) == 0xdc00 && (t[i - 2] & 0xfc00) == 0xd800 ? i - 2 : i - 1;
}
#define kUCTextBreakLeadingEdgeMask 1u
#define kUCTextBreakGoBackwardsMask 2u
#define kUCTextBreakIterateMask 4u
/* Para a frente: a próxima fronteira depois de startOffset (com Iterate, estritamente depois; sem, o fim do
 * elemento que contém startOffset, que dá o mesmo). Para trás: a fronteira antes; com LeadingEdge o caractere em
 * startOffset conta como dentro do elemento (o começo do elemento que o contém). */
OSStatus UCFindTextBreak(void *breakRef, unsigned breakType, unsigned options, const u16 *textPtr, UniCharCount textLength,
                         unsigned long startOffset, unsigned long *breakOffset) {
    ubl_t *b = ubl_of(breakRef);
    if (!b || !breakOffset || (!textPtr && textLength) || startOffset > textLength) return cs_paramErr;
    if (!(breakType & b->types)) return cs_paramErr;                     /* o localizador não foi criado para esse tipo */
    long n = (long)textLength, s = (long)startOffset, r;
    int back = (options & kUCTextBreakGoBackwardsMask) != 0;
    long from = back && (options & kUCTextBreakLeadingEdgeMask) && s < n ? char_next(textPtr, n, s) : s;
    if (breakType & 0x100) {                                             /* parágrafo */
        r = back ? para_prev(textPtr, from) : para_next(textPtr, n, s);
    } else if (breakType == 1) {                                         /* caractere (par substituto = um) */
        r = back ? char_prev(textPtr, from) : char_next(textPtr, n, s);
    } else {
        int32_t kind = (breakType & 0x40) ? 2 : (breakType & 0x10) ? 1 : 0;   /* UBRK_LINE / UBRK_WORD / UBRK_CHARACTER */
        const fdn_icu_t *I = fdn_icu();
        if (!I || !I->ok || !I->ubrk_open) return cs_kTECMissingTableErr;   /* sem os dados de quebra da ICU */
        UErrorCode e = U_ZERO_ERROR;
        void *it = I->ubrk_open(kind, b->locale[0] ? b->locale : 0, textPtr, (int32_t)n, &e);
        if (U_FAILURE(e) || !it) return cs_kTECMissingTableErr;
        int32_t p = back ? (from <= 0 ? 0 : I->ubrk_preceding(it, (int32_t)from)) : (s >= n ? (int32_t)n : I->ubrk_following(it, (int32_t)s));
        I->ubrk_close(it);
        r = p < 0 ? (back ? 0 : n) : p;
    }
    *breakOffset = (unsigned long)r;
    return 0;
}

/* ---- type-select: buffer de teclas com tempo-limite, comparado pelo collator do locale */
typedef struct { long location, length; } cs_cfrange;
long CFStringGetLength(id s);
void CFStringGetCharacters(id s, cs_cfrange r, u16 *buf);
double GetCurrentEventTime(void);
#define UTS_MAGIC 0x55545321u
#define kUCTSNoKeysAddedToObjectErr (-25342)
#define kUCTSSearchListErr (-25343)
#define UTS_MAX 255
/* tempo-limite: 1 s depois da última tecla (o intervalo do type-select das listas do sistema) */
#define UTS_TIMEOUT 1.0
typedef struct { unsigned magic; cs_collator *col; u16 keys[UTS_MAX]; int nkeys; double last; } uts_t;
static uts_t *uts_of(void *p) { uts_t *t = p; return t && t->magic == UTS_MAGIC ? t : 0; }
OSStatus UCTypeSelectCreateSelector(void *locale, u32 opVariant, unsigned options, void **newSelector) {
    (void)opVariant;
    if (!newSelector) return cs_paramErr;
    *newSelector = 0;
    uts_t *t = calloc(1, sizeof *t);
    if (!t) return cs_memFullErr;
    OSStatus st = cs_collator_new(locale ? (const char *)locale : cx_locale_id(), options, &t->col);
    if (st) { free(t); return st; }
    t->magic = UTS_MAGIC;
    *newSelector = t;
    return 0;
}
OSStatus UCTypeSelectFlushSelectorData(void *ref) {
    uts_t *t = uts_of(ref);
    if (!t) return cs_paramErr;
    t->nkeys = 0;
    t->last = 0;
    return 0;
}
OSStatus UCTypeSelectReleaseSelector(void **ref) {
    if (!ref) return cs_paramErr;
    uts_t *t = uts_of(*ref);
    if (!t) return cs_paramErr;
    cs_collator_free(t->col);
    t->magic = 0;
    free(t);
    *ref = 0;
    return 0;
}
static double uts_now(double t) { return t != 0 ? t : GetCurrentEventTime(); }
/* teclas de controle (apagar, Enter, Esc, Clear...) sempre zeram o buffer */
static int uts_reset_key(id s) {
    if (!s || CFStringGetLength(s) < 1) return 0;
    u16 c = 0;
    cs_cfrange r = {0, 1};
    CFStringGetCharacters(s, r, &c);
    return c < 0x20 || c == 0x7F;
}
u8 UCTypeSelectWouldResetBuffer(void *inRef, id inText, double inEventTime) {
    uts_t *t = uts_of(inRef);
    if (!t) return 0;
    if (inText && uts_reset_key(inText)) return 1;
    return t->nkeys > 0 && uts_now(inEventTime) - t->last > UTS_TIMEOUT;
}
OSStatus UCTypeSelectAddKeyToSelector(void *inRef, id inText, double inEventTime, u8 *updateFlag) {
    uts_t *t = uts_of(inRef);
    if (!t || !inText) return cs_paramErr;
    double now = uts_now(inEventTime);
    if (updateFlag) *updateFlag = 0;
    if (uts_reset_key(inText)) { t->nkeys = 0; t->last = now; return 0; }
    if (t->nkeys > 0 && now - t->last > UTS_TIMEOUT) t->nkeys = 0;
    long n = CFStringGetLength(inText);
    if (n > UTS_MAX - t->nkeys) n = UTS_MAX - t->nkeys;
    if (n > 0) {
        cs_cfrange r = {0, n};
        CFStringGetCharacters(inText, r, t->keys + t->nkeys);
        t->nkeys += (int)n;
    }
    t->last = now;
    if (updateFlag) *updateFlag = n > 0;
    return 0;
}
/* compara o buffer com o começo do texto (do mesmo tamanho), como o TypeSelectCompare */
static OSStatus uts_cmp(uts_t *t, id text, int *res) {
    long n = text ? CFStringGetLength(text) : 0;
    long k = n < t->nkeys ? n : t->nkeys;
    u16 buf[UTS_MAX];
    if (k > 0) { cs_cfrange r = {0, k}; CFStringGetCharacters(text, r, buf); }
    int order = 0;
    OSStatus st = cs_collate(t->col, t->keys, (unsigned long)t->nkeys, buf, (unsigned long)k, 0, &order);
    *res = order;
    return st;
}
OSStatus UCTypeSelectCompare(void *ref, id inText, int *result) {
    uts_t *t = uts_of(ref);
    if (!t || !inText || !result) return cs_paramErr;
    if (!t->nkeys) return kUCTSNoKeysAddedToObjectErr;
    return uts_cmp(t, inText, result);
}
typedef u8 (*IndexToUCStringProcPtr)(u32 index, void *listDataPtr, void *refcon, id *outString, u16 *tsOptions);
IndexToUCStringProcPtr NewIndexToUCStringUPP(IndexToUCStringProcPtr r) { return r; }
void DisposeIndexToUCStringUPP(IndexToUCStringProcPtr u) { (void)u; }
u8 InvokeIndexToUCStringUPP(u32 index, void *listDataPtr, void *refcon, id *outString, u16 *tsOptions, IndexToUCStringProcPtr u) {
    return u ? u(index, listDataPtr, refcon, outString, tsOptions) : 0;
}
static int uts_item(IndexToUCStringProcPtr cb, u32 i, void *data, void *refcon, id *s, u16 *opts) {
    *s = 0; *opts = 0;
    return cb(i, data, refcon, s, opts) && *s;
}
static void uts_done(id s, u16 opts) { if (s && (opts & 1)) CFRelease(s); }   /* kUCTSOptionsReleaseStringMask */
/* o primeiro item que não fica antes do buffer; entre eles, o menor (a lista pode não estar em ordem) */
OSStatus UCTypeSelectFindItem(void *ref, u32 listSize, void *listDataPtr, void *refcon, IndexToUCStringProcPtr userUPP, u32 *closestItem) {
    uts_t *t = uts_of(ref);
    if (!t || !userUPP || !closestItem) return cs_paramErr;
    if (!t->nkeys) return kUCTSNoKeysAddedToObjectErr;
    long best = -1, last = -1;
    id bests = 0;
    u16 bopts = 0;
    for (u32 i = 0; i < listSize; i++) {
        id s; u16 o;
        if (!uts_item(userUPP, i, listDataPtr, refcon, &s, &o)) break;
        last = i;
        int r = 0;
        if (uts_cmp(t, s, &r)) { uts_done(s, o); return kUCTSSearchListErr; }
        if (r <= 0) {                                                    /* buffer <= começo do item */
            int better = best < 0;
            if (!better) {
                u8 eq = 0; int ord = 0;
                long ln = CFStringGetLength(s), lb = CFStringGetLength(bests);
                u16 *a = malloc((size_t)(ln + lb + 1) * 2);
                if (a) {
                    cs_cfrange ra = {0, ln}, rb = {0, lb};
                    CFStringGetCharacters(s, ra, a);
                    CFStringGetCharacters(bests, rb, a + ln);
                    cs_collate(t->col, a, (unsigned long)ln, a + ln, (unsigned long)lb, &eq, &ord);
                    free(a);
                }
                better = ord < 0;
            }
            if (better) { uts_done(bests, bopts); best = i; bests = s; bopts = o; continue; }
            if (o & 2) { uts_done(s, o); break; }                           /* lista ordenada: já passou */
        }
        uts_done(s, o);
    }
    uts_done(bests, bopts);
    if (last < 0) return kUCTSSearchListErr;
    *closestItem = (u32)(best >= 0 ? best : last);                        /* nada depois do buffer: o último */
    return 0;
}
/* vizinho de currSelect na ordem do collator: o menor maior (Next) ou o maior menor (Previous) */
OSStatus UCTypeSelectWalkList(void *ref, id currSelect, u16 direction, u32 listSize, void *listDataPtr, void *refcon, IndexToUCStringProcPtr userUPP,
                              u32 *closestItem) {
    uts_t *t = uts_of(ref);
    if (!t || !userUPP || !closestItem || direction > 1) return cs_paramErr;
    long cn = currSelect ? CFStringGetLength(currSelect) : 0;
    u16 *cur = malloc((size_t)(cn + 1) * 2);
    if (!cur) return cs_memFullErr;
    if (cn) { cs_cfrange r = {0, cn}; CFStringGetCharacters(currSelect, r, cur); }
    long best = -1;
    u16 *bs = 0; long bn = 0;
    for (u32 i = 0; i < listSize; i++) {
        id s; u16 o;
        if (!uts_item(userUPP, i, listDataPtr, refcon, &s, &o)) break;
        long n = CFStringGetLength(s);
        u16 *a = malloc((size_t)(n + 1) * 2);
        if (!a) { uts_done(s, o); break; }
        cs_cfrange r = {0, n};
        CFStringGetCharacters(s, r, a);
        uts_done(s, o);
        int vs = 0, vb = 0;
        cs_collate(t->col, a, (unsigned long)n, cur, (unsigned long)cn, 0, &vs);
        int ok = direction == 0 ? vs > 0 : vs < 0;
        if (ok && best >= 0) { cs_collate(t->col, a, (unsigned long)n, bs, (unsigned long)bn, 0, &vb); ok = direction == 0 ? vb < 0 : vb > 0; }
        if (ok) { free(bs); bs = a; bn = n; best = i; } else free(a);
    }
    free(bs); free(cur);
    if (best < 0) return kUCTSSearchListErr;                             /* já está na ponta da lista */
    *closestItem = (u32)best;
    return 0;
}

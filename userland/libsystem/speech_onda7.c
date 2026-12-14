/*
 * mOS libSystem — Speech.framework, as classes de dados que faltavam ao speech.c: SFAcousticFeature, SFVoiceAnalytics,
 * SFSpeechRecognitionMetadata (as métricas de voz e o metadado de um resultado), SFSpeechLanguageModelConfiguration
 * (onde fica um modelo de linguagem próprio) e SFSpeechLanguageModel (a compilação desse modelo).
 *
 * As três primeiras são objetos imutáveis que o reconhecedor monta; como o mOS não reconhece fala, nenhum resultado as
 * traz, mas elas existem para o app que as recebe de um arquivo (NSSecureCoding) ou as compara. A configuração guarda as
 * URLs e o peso como no macOS. O SFSpeechLanguageModel não tem o compilador de modelos da Apple: o completion recebe,
 * numa fila global, o erro de arquivo ausente (NSCocoaErrorDomain 260) se o asset não existe, ou o de serviço
 * indisponível (SFSpeechErrorDomain, código 1, SFSpeechErrorCodeInternalServiceError), que é o que o macOS devolve sem
 * o serviço de fala. Código original do mOS (MIT).
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *calloc(size_t n, size_t m);
void free(void *p);
void objc_msgSendSuper(void);
#define BLK_FN(b) (((void **)(b))[2])

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n), n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(SFAcousticFeature) CLS(SFVoiceAnalytics) CLS(SFSpeechRecognitionMetadata)
CLS(SFSpeechLanguageModelConfiguration) CLS(SFSpeechLanguageModel)

typedef struct { cx_class_t *isa; id valores; double quadro; } feat_t;
typedef struct { cx_class_t *isa; id jitter, shimmer, pitch, voicing; } va_t;
typedef struct { cx_class_t *isa; double taxa, pausa, inicio, duracao; id analise; } meta_t;
typedef struct { cx_class_t *isa; id modelo, vocab, peso; } conf_t;
#define FT(o) ((feat_t *)(o))
#define VA(o) ((va_t *)(o))
#define MT(o) ((meta_t *)(o))
#define CF(o) ((conf_t *)(o))

static void guarda(id *slot, id v) { if (v) objc_retain(v); if (*slot) objc_release(*slot); *slot = v; }
static void super_dealloc(id s) {
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("dealloc"));
}
static BOOL igual(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static BOOL seguro(id k, SEL c) { (void)k; (void)c; return YES; }
/* imutáveis: a cópia é o próprio objeto, como nas classes de valor da Foundation */
static id copia(id s, SEL c, void *zona) { (void)c; (void)zona; return objc_retain(s); }
static id vazio(void) { return MSG0(id, (id)cx_class_named("NSArray"), "array"); }
static id dec(id coder, const char *k) { return MSG(id, coder, "decodeObjectForKey:", cx_str(k)); }
static double dec_d(id coder, const char *k) { return MSG(double, coder, "decodeDoubleForKey:", cx_str(k)); }
static void enc(id coder, id v, const char *k) { if (v) MSG(void, coder, "encodeObject:forKey:", v, cx_str(k)); }
static void enc_d(id coder, double v, const char *k) { MSG(void, coder, "encodeDouble:forKey:", v, cx_str(k)); }

/* ---------------------------------------------------------------- SFAcousticFeature */
static id ft_valores(id s, SEL c) { (void)c; return FT(s)->valores ? FT(s)->valores : vazio(); }
static double ft_quadro(id s, SEL c) { (void)c; return FT(s)->quadro; }
static void ft_encode(id s, SEL c, id coder) {
    (void)c;
    enc(coder, FT(s)->valores, "acousticFeatureValuePerFrame");
    enc_d(coder, FT(s)->quadro, "frameDuration");
}
static id ft_init_coder(id s, SEL c, id coder) {
    (void)c;
    if (!s) return 0;
    guarda(&FT(s)->valores, dec(coder, "acousticFeatureValuePerFrame"));
    FT(s)->quadro = dec_d(coder, "frameDuration");
    return s;
}
static BOOL ft_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !MSG(BOOL, o, "isKindOfClass:", (id)&SFAcousticFeature_c)) return NO;
    return FT(s)->quadro == FT(o)->quadro && igual(ft_valores(s, 0), ft_valores(o, 0));
}
static u64 ft_hash(id s, SEL c) { (void)c; return MSG0(u64, ft_valores(s, 0), "count") ^ (u64)(FT(s)->quadro * 1e6); }
static void ft_dealloc(id s, SEL c) { (void)c; guarda(&FT(s)->valores, 0); super_dealloc(s); }

/* ---------------------------------------------------------------- SFVoiceAnalytics */
/* as quatro métricas não são nulas no SDK: sem valor, uma métrica vazia (nenhum quadro) */
static id va_metrica(id *slot) {
    if (!*slot) *slot = MSG0(id, cx_alloc_instance(&SFAcousticFeature_c), "init");
    return *slot;
}
static id va_jitter(id s, SEL c) { (void)c; return va_metrica(&VA(s)->jitter); }
static id va_shimmer(id s, SEL c) { (void)c; return va_metrica(&VA(s)->shimmer); }
static id va_pitch(id s, SEL c) { (void)c; return va_metrica(&VA(s)->pitch); }
static id va_voicing(id s, SEL c) { (void)c; return va_metrica(&VA(s)->voicing); }
static void va_encode(id s, SEL c, id coder) {
    (void)c;
    enc(coder, VA(s)->jitter, "jitter"); enc(coder, VA(s)->shimmer, "shimmer");
    enc(coder, VA(s)->pitch, "pitch"); enc(coder, VA(s)->voicing, "voicing");
}
static id va_init_coder(id s, SEL c, id coder) {
    (void)c;
    if (!s) return 0;
    guarda(&VA(s)->jitter, dec(coder, "jitter")); guarda(&VA(s)->shimmer, dec(coder, "shimmer"));
    guarda(&VA(s)->pitch, dec(coder, "pitch")); guarda(&VA(s)->voicing, dec(coder, "voicing"));
    return s;
}
static BOOL va_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !MSG(BOOL, o, "isKindOfClass:", (id)&SFVoiceAnalytics_c)) return NO;
    return igual(va_jitter(s, 0), va_jitter(o, 0)) && igual(va_shimmer(s, 0), va_shimmer(o, 0))
        && igual(va_pitch(s, 0), va_pitch(o, 0)) && igual(va_voicing(s, 0), va_voicing(o, 0));
}
static u64 va_hash(id s, SEL c) { (void)c; return MSG0(u64, va_pitch(s, 0), "hash") * 31 + MSG0(u64, va_voicing(s, 0), "hash"); }
static void va_dealloc(id s, SEL c) {
    (void)c;
    guarda(&VA(s)->jitter, 0); guarda(&VA(s)->shimmer, 0); guarda(&VA(s)->pitch, 0); guarda(&VA(s)->voicing, 0);
    super_dealloc(s);
}

/* ---------------------------------------------------------------- SFSpeechRecognitionMetadata */
static double mt_taxa(id s, SEL c) { (void)c; return MT(s)->taxa; }
static double mt_pausa(id s, SEL c) { (void)c; return MT(s)->pausa; }
static double mt_inicio(id s, SEL c) { (void)c; return MT(s)->inicio; }
static double mt_duracao(id s, SEL c) { (void)c; return MT(s)->duracao; }
static id mt_analise(id s, SEL c) { (void)c; return MT(s)->analise; }
static void mt_encode(id s, SEL c, id coder) {
    (void)c;
    enc_d(coder, MT(s)->taxa, "speakingRate"); enc_d(coder, MT(s)->pausa, "averagePauseDuration");
    enc_d(coder, MT(s)->inicio, "speechStartTimestamp"); enc_d(coder, MT(s)->duracao, "speechDuration");
    enc(coder, MT(s)->analise, "voiceAnalytics");
}
static id mt_init_coder(id s, SEL c, id coder) {
    (void)c;
    if (!s) return 0;
    MT(s)->taxa = dec_d(coder, "speakingRate"); MT(s)->pausa = dec_d(coder, "averagePauseDuration");
    MT(s)->inicio = dec_d(coder, "speechStartTimestamp"); MT(s)->duracao = dec_d(coder, "speechDuration");
    guarda(&MT(s)->analise, dec(coder, "voiceAnalytics"));
    return s;
}
static BOOL mt_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !MSG(BOOL, o, "isKindOfClass:", (id)&SFSpeechRecognitionMetadata_c)) return NO;
    return MT(s)->taxa == MT(o)->taxa && MT(s)->pausa == MT(o)->pausa && MT(s)->inicio == MT(o)->inicio
        && MT(s)->duracao == MT(o)->duracao && igual(MT(s)->analise, MT(o)->analise);
}
static u64 mt_hash(id s, SEL c) { (void)c; return (u64)(MT(s)->taxa * 1000) ^ (u64)(MT(s)->duracao * 1e6); }
static void mt_dealloc(id s, SEL c) { (void)c; guarda(&MT(s)->analise, 0); super_dealloc(s); }

/* ---------------------------------------------------------------- SFSpeechLanguageModelConfiguration */
static id cf_init3(id s, SEL c, id modelo, id vocab, id peso) {
    (void)c;
    if (!s) return 0;
    guarda(&CF(s)->modelo, modelo ? MSG0(id, modelo, "copy") : 0);
    if (CF(s)->modelo) objc_release(CF(s)->modelo);   /* copy devolve +1; guarda reteve de novo */
    guarda(&CF(s)->vocab, vocab ? MSG0(id, vocab, "copy") : 0);
    if (CF(s)->vocab) objc_release(CF(s)->vocab);
    guarda(&CF(s)->peso, peso);
    return s;
}
static id cf_init1(id s, SEL c, id modelo) { return cf_init3(s, c, modelo, 0, 0); }
static id cf_init2(id s, SEL c, id modelo, id vocab) { return cf_init3(s, c, modelo, vocab, 0); }
static id cf_modelo(id s, SEL c) { (void)c; return CF(s)->modelo; }
static id cf_vocab(id s, SEL c) { (void)c; return CF(s)->vocab; }
static id cf_peso(id s, SEL c) { (void)c; return CF(s)->peso; }
static void cf_encode(id s, SEL c, id coder) {
    (void)c;
    enc(coder, CF(s)->modelo, "languageModel"); enc(coder, CF(s)->vocab, "vocabulary"); enc(coder, CF(s)->peso, "weight");
}
static id cf_init_coder(id s, SEL c, id coder) {
    (void)c;
    if (!s) return 0;
    guarda(&CF(s)->modelo, dec(coder, "languageModel"));
    guarda(&CF(s)->vocab, dec(coder, "vocabulary"));
    guarda(&CF(s)->peso, dec(coder, "weight"));
    return s;
}
static BOOL cf_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !MSG(BOOL, o, "isKindOfClass:", (id)&SFSpeechLanguageModelConfiguration_c)) return NO;
    return igual(CF(s)->modelo, CF(o)->modelo) && igual(CF(s)->vocab, CF(o)->vocab) && igual(CF(s)->peso, CF(o)->peso);
}
static u64 cf_hash(id s, SEL c) { (void)c; return CF(s)->modelo ? MSG0(u64, CF(s)->modelo, "hash") : 0; }
static id cf_desc(id s, SEL c) {
    (void)c;
    id m = CF(s)->modelo ? MSG0(id, CF(s)->modelo, "path") : 0, v = CF(s)->vocab ? MSG0(id, CF(s)->vocab, "path") : 0;
    char b[1024];
    snprintf(b, sizeof b, "<SFSpeechLanguageModelConfiguration languageModel=%s vocabulary=%s weight=%s>",
             m ? cx_cstr(m) : "(nil)", v ? cx_cstr(v) : "(nil)",
             CF(s)->peso ? cx_cstr(MSG0(id, CF(s)->peso, "stringValue")) : "(nil)");
    return cx_str(b);
}
static void cf_dealloc(id s, SEL c) {
    (void)c;
    guarda(&CF(s)->modelo, 0); guarda(&CF(s)->vocab, 0); guarda(&CF(s)->peso, 0);
    super_dealloc(s);
}

/* ---------------------------------------------------------------- SFSpeechLanguageModel */
typedef struct { void *blk; id erro; } prep_t;
static void prep_fim(void *ctx) {
    prep_t *p = ctx;
    ((void (*)(void *, id))BLK_FN(p->blk))(p->blk, p->erro);
    _Block_release(p->blk);
    if (p->erro) objc_release(p->erro);
    free(p);
}
static id erro_de(id dominio, long codigo, const char *texto, id url) {
    id ui = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary");
    MSG(void, ui, "setObject:forKey:", cx_str(texto), cx_str("NSLocalizedDescription"));
    if (url) MSG(void, ui, "setObject:forKey:", url, cx_str("NSURL"));
    return MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", dominio, codigo, ui);
}
static void preparar(id asset, id conf, void *blk) {
    if (!blk) return;
    id erro;
    id caminho = asset ? MSG0(id, asset, "path") : 0;
    id fm = MSG0(id, (id)cx_class_named("NSFileManager"), "defaultManager");
    if (!conf)
        erro = erro_de(cx_str("SFSpeechErrorDomain"), 13 /* SFSpeechErrorCodeMissingParameter */,
                       "Falta a configuração do modelo de linguagem.", 0);
    else if (!caminho || !MSG(BOOL, fm, "fileExistsAtPath:", caminho))
        erro = erro_de(cx_str("NSCocoaErrorDomain"), 260 /* NSFileReadNoSuchFileError */,
                       "O arquivo de dados de treino não existe.", asset);
    else
        erro = erro_de(cx_str("SFSpeechErrorDomain"), 1 /* SFSpeechErrorCodeInternalServiceError */,
                       "O mOS não tem o compilador de modelos de linguagem de fala.", asset);
    prep_t *p = calloc(1, sizeof *p);
    if (!p) return;
    p->blk = _Block_copy(blk);
    p->erro = erro ? objc_retain(erro) : 0;
    dispatch_async_f(dispatch_get_global_queue(0, 0), p, prep_fim);
}
static void lm_prep(id k, SEL c, id asset, id conf, void *blk) { (void)k; (void)c; preparar(asset, conf, blk); }
static void lm_prep_cache(id k, SEL c, id asset, id conf, BOOL ignora, void *blk) {
    (void)k; (void)c; (void)ignora;   /* sem compilador, não há cache a respeitar nem a ignorar */
    preparar(asset, conf, blk);
}
static void lm_prep_cliente(id k, SEL c, id asset, id cliente, id conf, void *blk) {
    (void)k; (void)c; (void)cliente;   /* o identificador do cliente saiu da API no macOS 26 e não muda o resultado */
    preparar(asset, conf, blk);
}
static void lm_prep_cliente_cache(id k, SEL c, id asset, id cliente, id conf, BOOL ignora, void *blk) {
    (void)k; (void)c; (void)cliente; (void)ignora;
    preparar(asset, conf, blk);
}

static void K(cx_class_t *k, cx_class_t *m, const char *n, cx_class_t *sup, u32 sz) { if (!cx_class_named(n)) cx_define_class(k, m, n, sup, sz); }
#define A(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
#define AC(k, s, f) cx_add_cmethod(&k##_c, s, (void *)(f))
void cx_speech_onda7_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    K(&SFAcousticFeature_c, &SFAcousticFeature_m, "SFAcousticFeature", ob, sizeof(feat_t) - 8);
    A(SFAcousticFeature, "acousticFeatureValuePerFrame", ft_valores); A(SFAcousticFeature, "frameDuration", ft_quadro);
    A(SFAcousticFeature, "encodeWithCoder:", ft_encode); A(SFAcousticFeature, "initWithCoder:", ft_init_coder);
    A(SFAcousticFeature, "copyWithZone:", copia); AC(SFAcousticFeature, "supportsSecureCoding", seguro);
    A(SFAcousticFeature, "isEqual:", ft_equal); A(SFAcousticFeature, "hash", ft_hash);
    A(SFAcousticFeature, "dealloc", ft_dealloc);

    K(&SFVoiceAnalytics_c, &SFVoiceAnalytics_m, "SFVoiceAnalytics", ob, sizeof(va_t) - 8);
    A(SFVoiceAnalytics, "jitter", va_jitter); A(SFVoiceAnalytics, "shimmer", va_shimmer);
    A(SFVoiceAnalytics, "pitch", va_pitch); A(SFVoiceAnalytics, "voicing", va_voicing);
    A(SFVoiceAnalytics, "encodeWithCoder:", va_encode); A(SFVoiceAnalytics, "initWithCoder:", va_init_coder);
    A(SFVoiceAnalytics, "copyWithZone:", copia); AC(SFVoiceAnalytics, "supportsSecureCoding", seguro);
    A(SFVoiceAnalytics, "isEqual:", va_equal); A(SFVoiceAnalytics, "hash", va_hash);
    A(SFVoiceAnalytics, "dealloc", va_dealloc);

    K(&SFSpeechRecognitionMetadata_c, &SFSpeechRecognitionMetadata_m, "SFSpeechRecognitionMetadata", ob, sizeof(meta_t) - 8);
    A(SFSpeechRecognitionMetadata, "speakingRate", mt_taxa); A(SFSpeechRecognitionMetadata, "averagePauseDuration", mt_pausa);
    A(SFSpeechRecognitionMetadata, "speechStartTimestamp", mt_inicio); A(SFSpeechRecognitionMetadata, "speechDuration", mt_duracao);
    A(SFSpeechRecognitionMetadata, "voiceAnalytics", mt_analise);
    A(SFSpeechRecognitionMetadata, "encodeWithCoder:", mt_encode); A(SFSpeechRecognitionMetadata, "initWithCoder:", mt_init_coder);
    A(SFSpeechRecognitionMetadata, "copyWithZone:", copia); AC(SFSpeechRecognitionMetadata, "supportsSecureCoding", seguro);
    A(SFSpeechRecognitionMetadata, "isEqual:", mt_equal); A(SFSpeechRecognitionMetadata, "hash", mt_hash);
    A(SFSpeechRecognitionMetadata, "dealloc", mt_dealloc);

    K(&SFSpeechLanguageModelConfiguration_c, &SFSpeechLanguageModelConfiguration_m, "SFSpeechLanguageModelConfiguration", ob,
      sizeof(conf_t) - 8);
    A(SFSpeechLanguageModelConfiguration, "initWithLanguageModel:", cf_init1);
    A(SFSpeechLanguageModelConfiguration, "initWithLanguageModel:vocabulary:", cf_init2);
    A(SFSpeechLanguageModelConfiguration, "initWithLanguageModel:vocabulary:weight:", cf_init3);
    A(SFSpeechLanguageModelConfiguration, "languageModel", cf_modelo); A(SFSpeechLanguageModelConfiguration, "vocabulary", cf_vocab);
    A(SFSpeechLanguageModelConfiguration, "weight", cf_peso);
    A(SFSpeechLanguageModelConfiguration, "encodeWithCoder:", cf_encode);
    A(SFSpeechLanguageModelConfiguration, "initWithCoder:", cf_init_coder);
    A(SFSpeechLanguageModelConfiguration, "copyWithZone:", copia); AC(SFSpeechLanguageModelConfiguration, "supportsSecureCoding", seguro);
    A(SFSpeechLanguageModelConfiguration, "isEqual:", cf_equal); A(SFSpeechLanguageModelConfiguration, "hash", cf_hash);
    A(SFSpeechLanguageModelConfiguration, "description", cf_desc);
    A(SFSpeechLanguageModelConfiguration, "dealloc", cf_dealloc);

    K(&SFSpeechLanguageModel_c, &SFSpeechLanguageModel_m, "SFSpeechLanguageModel", ob, 0);
    AC(SFSpeechLanguageModel, "prepareCustomLanguageModelForUrl:configuration:completion:", lm_prep);
    AC(SFSpeechLanguageModel, "prepareCustomLanguageModelForUrl:configuration:ignoresCache:completion:", lm_prep_cache);
    AC(SFSpeechLanguageModel, "prepareCustomLanguageModelForUrl:clientIdentifier:configuration:completion:", lm_prep_cliente);
    AC(SFSpeechLanguageModel, "prepareCustomLanguageModelForUrl:clientIdentifier:configuration:ignoresCache:completion:",
       lm_prep_cliente_cache);
}

/*
 * mOS libSystem — SensitiveContentAnalysis: SCSensitivityAnalysis, SCSensitivityAnalyzer e SCVideoStreamAnalyzer.
 *
 * No macOS a análise é feita pelo serviço de mídia do sistema (MADService) e só roda para o app com o entitlement e com
 * o "Aviso de Conteúdo Sensível" ligado. Sem isso, o que foi medido num Mac (macOS 27.2, app sem entitlement):
 *   - analysisPolicy é SCSensitivityAnalysisPolicyDisabled (0);
 *   - analyzeImageFile:, analyzeCGImage: e analyzeVideoFile: terminam sem resultado e com o erro
 *     com.apple.SensitiveContentAnalysis 100 ("MADService request has failed with request error", e "video request" no
 *     vídeo), que traz em NSUnderlyingError o motivo: NSCocoaErrorDomain 4 (com NSFilePath e o POSIX 2) quando o
 *     arquivo não existe, entregue já na thread de quem chamou; senão NSOSStatusErrorDomain -18 ("User Safety either
 *     not entitled for client or not enabled"), entregue depois, numa fila global;
 *   - analyzeVideoFile: devolve um NSProgress de 100 unidades que fica em 0.
 * O mOS não tem o serviço: o comportamento é esse, para todo app. SCVideoStreamAnalyzer é API_UNAVAILABLE(macos) (no
 * Mac a classe existe e o init derruba o processo); aqui o init devolve nil com o erro do framework.
 * Código original do mOS (MIT).
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *calloc(size_t n, size_t m);
void free(void *p);
#define SCA_BLK_FN(b) (((void **)(b))[2])

#define SCA_CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n), n##_m __asm__("OBJC_METACLASS_$_" #n);
SCA_CLS(SCSensitivityAnalysis) SCA_CLS(SCSensitivityAnalyzer) SCA_CLS(SCVideoStreamAnalyzer)

/* as constantes de versão do framework, com os valores do binário do macOS */
const double SensitiveContentAnalysisVersionNumber = 1.0;
const unsigned char SensitiveContentAnalysisVersionString[] = "@(#)PROGRAM:SensitiveContentAnalysis  PROJECT:UserSafety-1\n";

typedef struct { cx_class_t *isa; BOOL sensitive; id types; } sca_res_t;
typedef struct { cx_class_t *isa; id analysis; void *handler; id uuid; i64 direction; } sca_vs_t;
#define SCA_RES(o) ((sca_res_t *)(o))
#define SCA_VS(o) ((sca_vs_t *)(o))

static const char *const sca_dominio = "com.apple.SensitiveContentAnalysis";
enum { SCA_ERRO_PEDIDO = 100 };

static id sca_cls(const char *n) { return (id)cx_class_named(n); }
static id sca_dic(void) { return MSG0(id, sca_cls("NSMutableDictionary"), "dictionary"); }
static void sca_poe(id d, id v, const char *k) { if (v) MSG(void, d, "setObject:forKey:", v, cx_str(k)); }
static id sca_erro(const char *dom, long code, id info) {
    return MSG(id, sca_cls("NSError"), "errorWithDomain:code:userInfo:", cx_str(dom), code, info);
}

/* o erro do framework sobre o motivo: o que a completion recebe */
static id sca_erro_pedido(BOOL video, id motivo) {
    id ui = sca_dic();
    sca_poe(ui, cx_str(video ? "MADService video request has failed with request error"
                             : "MADService request has failed with request error"), "NSLocalizedDescription");
    sca_poe(ui, motivo, "NSUnderlyingError");
    return sca_erro(sca_dominio, SCA_ERRO_PEDIDO, ui);
}
/* o serviço não está liberado para o app (sem entitlement ou com o aviso desligado) */
static id sca_motivo_servico(BOOL video) {
    id ui = sca_dic();
    sca_poe(ui, cx_str(video ? "[MADServiceVideoSafetyProcessingTask] User Safety either not entitled for client or not enabled"
                             : "User Safety either not entitled for client or not enabled"), "NSLocalizedDescription");
    return sca_erro("NSOSStatusErrorDomain", -18, ui);
}
/* NSFileNoSuchFileError (4) do Foundation, com o caminho e o ENOENT embaixo */
static id sca_motivo_sem_arquivo(id path) {
    char desc[600];
    const char *p = path ? cx_cstr(path) : "", *nome = p;
    for (const char *s = p; *s; s++) if (*s == '/' && s[1]) nome = s + 1;
    snprintf(desc, sizeof desc, "The file \xe2\x80\x9c%s\xe2\x80\x9d doesn\xe2\x80\x99t exist.", nome);
    id posix_ui = sca_dic();
    sca_poe(posix_ui, cx_str("No such file or directory"), "NSLocalizedDescription");
    id ui = sca_dic();
    sca_poe(ui, cx_str(desc), "NSLocalizedDescription");
    sca_poe(ui, path, "NSFilePath");
    sca_poe(ui, sca_erro("NSPOSIXErrorDomain", 2, posix_ui), "NSUnderlyingError");
    return sca_erro("NSCocoaErrorDomain", 4, ui);
}
static id sca_caminho(id url) {
    if (!url) return 0;
    if (!MSG0(BOOL, url, "isFileURL")) return 0;
    return MSG0(id, url, "path");
}
static BOOL sca_existe(id path) {
    if (!path) return NO;
    return MSG(BOOL, MSG0(id, sca_cls("NSFileManager"), "defaultManager"), "fileExistsAtPath:", path);
}

/* ---------------------------------------------------------------- entrega da completion */
typedef struct { void *blk; id erro; } sca_fim_t;
static void sca_chama(void *blk, id erro) {
    ((void (*)(void *, id, id))SCA_BLK_FN(blk))(blk, (id)0, erro);
}
static void sca_fim(void *ctx) {
    sca_fim_t *f = ctx;
    sca_chama(f->blk, f->erro);
    _Block_release(f->blk);
    objc_release(f->erro);
    free(f);
}
/* sem o arquivo, a resposta sai na hora; com ele, o pedido iria ao serviço e a resposta vem depois, numa fila global */
static void sca_responde(id url, void *blk, BOOL video) {
    if (!blk) return;
    id path = sca_caminho(url);
    if (!sca_existe(path)) {
        sca_chama(blk, sca_erro_pedido(video, sca_motivo_sem_arquivo(path)));
        return;
    }
    sca_fim_t *f = calloc(1, sizeof *f);
    if (!f) return;
    f->blk = _Block_copy(blk);
    f->erro = objc_retain(sca_erro_pedido(video, sca_motivo_servico(video)));
    dispatch_async_f(dispatch_get_global_queue(0, 0), f, sca_fim);
}

/* ---------------------------------------------------------------- SCSensitivityAnalysis */
static BOOL res_sensitive(id s, SEL c) { (void)c; return SCA_RES(s)->sensitive; }
static id res_types(id s, SEL c) {
    (void)c;
    if (SCA_RES(s)->types) return SCA_RES(s)->types;
    return MSG0(id, sca_cls("NSSet"), "set");
}
static BOOL res_nao(id s, SEL c) { (void)s; (void)c; return NO; }   /* shouldInterruptVideo, ...Sensitivity, ...MuteAudio */
static void res_dealloc(id s, SEL c) {
    (void)c;
    if (SCA_RES(s)->types) objc_release(SCA_RES(s)->types);
    SCA_RES(s)->types = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* ---------------------------------------------------------------- SCSensitivityAnalyzer */
static i64 an_policy(id s, SEL c) { (void)s; (void)c; return 0; }   /* SCSensitivityAnalysisPolicyDisabled */
static void an_image_file(id s, SEL c, id url, void *blk) { (void)s; (void)c; sca_responde(url, blk, NO); }
static void an_cgimage(id s, SEL c, void *img, void *blk) {
    (void)s; (void)c; (void)img;
    if (!blk) return;
    sca_fim_t *f = calloc(1, sizeof *f);
    if (!f) return;
    f->blk = _Block_copy(blk);
    f->erro = objc_retain(sca_erro_pedido(NO, sca_motivo_servico(NO)));
    dispatch_async_f(dispatch_get_global_queue(0, 0), f, sca_fim);
}
static id an_video_file(id s, SEL c, id url, void *blk) {
    (void)s; (void)c;
    id p = MSG(id, sca_cls("NSProgress"), "progressWithTotalUnitCount:", (long long)100);
    sca_responde(url, blk, YES);
    return p;
}

/* ---------------------------------------------------------------- SCVideoStreamAnalyzer */
static id vs_erro_indisponivel(void) {
    id ui = sca_dic();
    sca_poe(ui, cx_str("SCVideoStreamAnalyzer is not available on macOS"), "NSLocalizedDescription");
    return sca_erro(sca_dominio, SCA_ERRO_PEDIDO, ui);
}
static id vs_init(id s, SEL c, id uuid, i64 dir, id *error) {
    (void)c; (void)uuid; (void)dir;
    if (error) *error = vs_erro_indisponivel();
    objc_release(s);
    return 0;
}
static id vs_analysis(id s, SEL c) { (void)c; return SCA_VS(s)->analysis; }
static void *vs_handler(id s, SEL c) { (void)c; return SCA_VS(s)->handler; }
static void vs_set_handler(id s, SEL c, void *blk) {
    (void)c;
    void *novo = blk ? _Block_copy(blk) : 0;
    if (SCA_VS(s)->handler) _Block_release(SCA_VS(s)->handler);
    SCA_VS(s)->handler = novo;
}
static void vs_pixel_buffer(id s, SEL c, void *pb) { (void)s; (void)c; (void)pb; }   /* sem sessão de análise, o quadro é ignorado */
static BOOL vs_begin(id s, SEL c, void *fonte, id *error) {
    (void)s; (void)c; (void)fonte;
    if (error) *error = vs_erro_indisponivel();
    return NO;
}
static void vs_end(id s, SEL c) { (void)c; if (SCA_VS(s)->analysis) objc_release(SCA_VS(s)->analysis); SCA_VS(s)->analysis = 0; }
static void vs_continue(id s, SEL c) { (void)s; (void)c; }   /* nada interrompido: não há o que retomar */
static void vs_dealloc(id s, SEL c) {
    vs_end(s, c);
    if (SCA_VS(s)->handler) _Block_release(SCA_VS(s)->handler);
    SCA_VS(s)->handler = 0;
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* ---------------------------------------------------------------- registro */
#define SCA_M(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
void cx_sensitivecontentanalysis_onda8_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    if (!ob || cx_class_named("SCSensitivityAnalyzer")) return;
    cx_define_class(&SCSensitivityAnalysis_c, &SCSensitivityAnalysis_m, "SCSensitivityAnalysis", ob, sizeof(sca_res_t) - 8);
    SCA_M(SCSensitivityAnalysis, "isSensitive", res_sensitive);
    SCA_M(SCSensitivityAnalysis, "detectedTypes", res_types);
    SCA_M(SCSensitivityAnalysis, "shouldInterruptVideo", res_nao);
    SCA_M(SCSensitivityAnalysis, "shouldIndicateSensitivity", res_nao);
    SCA_M(SCSensitivityAnalysis, "shouldMuteAudio", res_nao);
    SCA_M(SCSensitivityAnalysis, "dealloc", res_dealloc);
    cx_define_class(&SCSensitivityAnalyzer_c, &SCSensitivityAnalyzer_m, "SCSensitivityAnalyzer", ob, 0);
    SCA_M(SCSensitivityAnalyzer, "analysisPolicy", an_policy);
    SCA_M(SCSensitivityAnalyzer, "analyzeImageFile:completionHandler:", an_image_file);
    SCA_M(SCSensitivityAnalyzer, "analyzeCGImage:completionHandler:", an_cgimage);
    SCA_M(SCSensitivityAnalyzer, "analyzeVideoFile:completionHandler:", an_video_file);
    cx_define_class(&SCVideoStreamAnalyzer_c, &SCVideoStreamAnalyzer_m, "SCVideoStreamAnalyzer", ob, sizeof(sca_vs_t) - 8);
    SCA_M(SCVideoStreamAnalyzer, "initWithParticipantUUID:streamDirection:error:", vs_init);
    SCA_M(SCVideoStreamAnalyzer, "analysis", vs_analysis);
    SCA_M(SCVideoStreamAnalyzer, "analysisChangedHandler", vs_handler);
    SCA_M(SCVideoStreamAnalyzer, "setAnalysisChangedHandler:", vs_set_handler);
    SCA_M(SCVideoStreamAnalyzer, "analyzePixelBuffer:", vs_pixel_buffer);
    SCA_M(SCVideoStreamAnalyzer, "beginAnalysisOfDecompressionSession:error:", vs_begin);
    SCA_M(SCVideoStreamAnalyzer, "beginAnalysisOfCaptureDeviceInput:error:", vs_begin);
    SCA_M(SCVideoStreamAnalyzer, "endAnalysis", vs_end);
    SCA_M(SCVideoStreamAnalyzer, "continueStream", vs_continue);
    SCA_M(SCVideoStreamAnalyzer, "dealloc", vs_dealloc);
}

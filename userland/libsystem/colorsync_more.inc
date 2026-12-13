/* mOS ColorSync — o resto da API pública do ColorSync.framework (incluído no fim de colorsync_cf.inc).
 *
 * Feito de verdade: lista de tags, cópia mutável, testes de perfil (matriz, gama largo, PQ, HLG), estimativa de gama,
 * a tag 'vcgt' (tabela e fórmula), instalar/desinstalar/iterar perfis nas pastas do ColorSync, propriedades e
 * sequência do ColorSyncTransform, o CMM embutido.
 * Stubs declarados (docs/graficos-texto-imagens.md): ColorSyncProfileCreateLink (sem gravador de perfil de ligação),
 * ColorSyncCMMCreate (não carrega CMM de terceiros), a curva de ganho adaptativa de headroom (macOS 26) e o registro
 * de dispositivos, que vale só dentro do processo.
 *
 * Valores das chaves: os que os headers do SDK documentam (A2B0, com.apple.cmm.Matrix, com.apple.ColorSync.ProfileClass...);
 * os que o SDK não documenta seguem o padrão com.apple.ColorSync.<nome> e não foram conferidos com o ColorSync da Apple. */

CSK(kCMMApplyTransformProcName, "CMMApplyTransformProcName")
CSK(kCMMCreateTransformPropertyProcName, "CMMCreateTransformPropertyProcName")
CSK(kCMMInitializeLinkProfileProcName, "CMMInitializeLinkProfileProcName")
CSK(kCMMInitializeTransformProcName, "CMMInitializeTransformProcName")
CSK(kColorSyncAlternateCurveCount, "com.apple.ColorSync.AlternateCurveCount")
CSK(kColorSyncAlternateCurveHeadroomStops, "com.apple.ColorSync.AlternateCurveHeadroomStops")
CSK(kColorSyncAlternateGainCurveInfo, "com.apple.ColorSync.AlternateGainCurveInfo")
CSK(kColorSyncBaselineHeadroomStops, "com.apple.ColorSync.BaselineHeadroomStops")
CSK(kColorSyncCoefficientBlue, "com.apple.ColorSync.CoefficientBlue")
CSK(kColorSyncCoefficientComponent, "com.apple.ColorSync.CoefficientComponent")
CSK(kColorSyncCoefficientGreen, "com.apple.ColorSync.CoefficientGreen")
CSK(kColorSyncCoefficientMaxRGB, "com.apple.ColorSync.CoefficientMaxRGB")
CSK(kColorSyncCoefficientMinRGB, "com.apple.ColorSync.CoefficientMinRGB")
CSK(kColorSyncCoefficientRed, "com.apple.ColorSync.CoefficientRed")
CSK(kColorSyncCommonComponentMixing, "com.apple.ColorSync.CommonComponentMixing")
CSK(kColorSyncCommonCurveParameters, "com.apple.ColorSync.CommonCurveParameters")
CSK(kColorSyncComponentCoefficients, "com.apple.ColorSync.ComponentCoefficients")
CSK(kColorSyncComponentMix, "com.apple.ColorSync.ComponentMix")
CSK(kColorSyncControlPointSlopes, "com.apple.ColorSync.ControlPointSlopes")
CSK(kColorSyncControlPointsX, "com.apple.ColorSync.ControlPointsX")
CSK(kColorSyncControlPointsY, "com.apple.ColorSync.ControlPointsY")
CSK(kColorSyncConversion1DLut, "com.apple.cmm.1D-LUT")
CSK(kColorSyncConversion3DLut, "com.apple.cmm.3D-LUT")
CSK(kColorSyncConversionBPC, "com.apple.cmm.BPC")
CSK(kColorSyncConversionChannelID, "com.apple.cmm.ChannelID")
CSK(kColorSyncConversionGridPoints, "com.apple.cmm.GridPointCount")
CSK(kColorSyncConversionInpChan, "com.apple.cmm.InputChannels")
CSK(kColorSyncConversionMatrix, "com.apple.cmm.Matrix")
CSK(kColorSyncConversionNDLut, "com.apple.cmm.ND-LUT")
CSK(kColorSyncConversionOutChan, "com.apple.cmm.OutputChannels")
CSK(kColorSyncConversionParamCurve0, "com.apple.cmm.ParamCurve0")
CSK(kColorSyncConversionParamCurve1, "com.apple.cmm.ParamCurve1")
CSK(kColorSyncConversionParamCurve2, "com.apple.cmm.ParamCurve2")
CSK(kColorSyncConversionParamCurve3, "com.apple.cmm.ParamCurve3")
CSK(kColorSyncConversionParamCurve4, "com.apple.cmm.ParamCurve4")
CSK(kColorSyncConvertUseExtendedRange, "com.apple.ColorSync.ConvertUseExtendedRange")
CSK(kColorSyncCustomHDRReferenceWhite, "com.apple.ColorSync.CustomHDRReferenceWhite")
CSK(kColorSyncDoNotSubstituteProfiles, "com.apple.ColorSync.DoNotSubstituteProfiles")
CSK(kColorSyncExtendedRange, "com.apple.ColorSync.ExtendedRange")
CSK(kColorSyncFixedPointRange, "com.apple.cmm.FixedPointRange")
CSK(kColorSyncGainCurveChromaticities, "com.apple.ColorSync.GainCurveChromaticities")
CSK(kColorSyncHDRDerivative, "com.apple.ColorSync.HDRDerivative")
CSK(kColorSyncHLGDerivative, "com.apple.ColorSync.HLGDerivative")
CSK(kColorSyncHeadroomAdaptiveGainCurveApplicationVersion, "com.apple.ColorSync.HeadroomAdaptiveGainCurveApplicationVersion")
CSK(kColorSyncHeadroomAdaptiveGainCurveColorVolumeTransform, "com.apple.ColorSync.HeadroomAdaptiveGainCurveColorVolumeTransform")
CSK(kColorSyncHeadroomAdaptiveGainCurveInfo, "com.apple.ColorSync.HeadroomAdaptiveGainCurveInfo")
CSK(kColorSyncHeadroomAdaptiveToneMappingInfo, "com.apple.ColorSync.HeadroomAdaptiveToneMappingInfo")
CSK(kColorSyncInterpolateSlopes, "com.apple.ColorSync.InterpolateSlopes")
CSK(kColorSyncMaxControlPointIndex, "com.apple.ColorSync.MaxControlPointIndex")
CSK(kColorSyncPQDerivative, "com.apple.ColorSync.PQDerivative")
CSK(kColorSyncPreferredCMM, "com.apple.ColorSync.PreferredCMM")
CSK(kColorSyncProfileCacheSeed, "com.apple.ColorSync.ProfileCacheSeed")
CSK(kColorSyncProfileClass, "com.apple.ColorSync.ProfileClass")
CSK(kColorSyncProfileColorSpace, "com.apple.ColorSync.ProfileColorSpace")
CSK(kColorSyncProfileComputerDomain, "com.apple.ColorSync.ProfileDomain.Computer")
CSK(kColorSyncProfileDescription, "com.apple.ColorSync.ProfileDescription")
CSK(kColorSyncProfileHeader, "com.apple.ColorSync.ProfileHeader")
CSK(kColorSyncProfileIsValid, "com.apple.ColorSync.ProfileIsValid")
CSK(kColorSyncProfileMD5Digest, "com.apple.ColorSync.ProfileMD5Digest")
CSK(kColorSyncProfilePCS, "com.apple.ColorSync.PCS")
CSK(kColorSyncProfileRepositoryChangeNotification, "com.apple.ColorSync.ProfileRepositoryChangeNotification")
CSK(kColorSyncProfileUserDomain, "com.apple.ColorSync.ProfileDomain.User")
CSK(kColorSyncRegistrationUpdateWindowServer, "com.apple.ColorSync.kColorSyncRegistrationUpdateWindowServer")
CSK(kColorSyncSigAToB0Tag, "A2B0")
CSK(kColorSyncSigAToB1Tag, "A2B1")
CSK(kColorSyncSigAToB2Tag, "A2B2")
CSK(kColorSyncSigAbstractClass, "abst")
CSK(kColorSyncSigBToA0Tag, "B2A0")
CSK(kColorSyncSigBToA1Tag, "B2A1")
CSK(kColorSyncSigBToA2Tag, "B2A2")
CSK(kColorSyncSigBlueColorantTag, "bXYZ")
CSK(kColorSyncSigBlueTRCTag, "bTRC")
CSK(kColorSyncSigCmykData, "CMYK")
CSK(kColorSyncSigColorSpaceClass, "spac")
CSK(kColorSyncSigCopyrightTag, "cprt")
CSK(kColorSyncSigDeviceMfgDescTag, "dmnd")
CSK(kColorSyncSigDeviceModelDescTag, "dmdd")
CSK(kColorSyncSigDisplayClass, "mntr")
CSK(kColorSyncSigGamutTag, "gamt")
CSK(kColorSyncSigGrayData, "GRAY")
CSK(kColorSyncSigGrayTRCTag, "kTRC")
CSK(kColorSyncSigGreenColorantTag, "gXYZ")
CSK(kColorSyncSigGreenTRCTag, "gTRC")
CSK(kColorSyncSigInputClass, "scnr")
CSK(kColorSyncSigLabData, "Lab ")
CSK(kColorSyncSigLinkClass, "link")
CSK(kColorSyncSigMediaBlackPointTag, "bkpt")
CSK(kColorSyncSigMediaWhitePointTag, "wtpt")
CSK(kColorSyncSigNamedColor2Tag, "ncl2")
CSK(kColorSyncSigNamedColorClass, "nmcl")
CSK(kColorSyncSigOutputClass, "prtr")
CSK(kColorSyncSigPreview0Tag, "pre0")
CSK(kColorSyncSigPreview1Tag, "pre1")
CSK(kColorSyncSigPreview2Tag, "pre2")
CSK(kColorSyncSigProfileDescriptionTag, "desc")
CSK(kColorSyncSigProfileSequenceDescTag, "pseq")
CSK(kColorSyncSigRedColorantTag, "rXYZ")
CSK(kColorSyncSigRedTRCTag, "rTRC")
CSK(kColorSyncSigRgbData, "RGB ")
CSK(kColorSyncSigTechnologyTag, "tech")
CSK(kColorSyncSigViewingCondDescTag, "vued")
CSK(kColorSyncSigViewingConditionsTag, "view")
CSK(kColorSyncSigXYZData, "XYZ ")
CSK(kColorSyncTransformCreator, "com.apple.ColorSync.TransformCreator")
CSK(kColorSyncTransformDstSpace, "com.apple.ColorSync.TransformDstSpace")
CSK(kColorSyncTransformFullConversionData, "com.apple.cmm.FullConversion")
CSK(kColorSyncTransformInfo, "com.apple.ColorSync.TransformInfo")
CSK(kColorSyncTransformParametricConversionData, "com.apple.cmm.ParametricConversion")
CSK(kColorSyncTransformProfileSequnce, "com.apple.cmm.ProfileSequnce")
CSK(kColorSyncTransformSimplifiedConversionData, "com.apple.cmm.SimplifiedConversion")
CSK(kColorSyncTransformSrcSpace, "com.apple.ColorSync.TransformSrcSpace")
CSK(kColorSyncTransformUseITU709OETF, "com.apple.cmm.TransformUseITU709OETF")
CSK(kColorSyncWaitForCacheReply, "com.apple.ColorSync.WaitForCacheReply")
CSK(kColorSyncWebSafeColorsProfile, "com.apple.ColorSync.WebSafeColors")

void *CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(void *a, const void *v);
void *CFNumberCreate(void *alloc, long type, const void *v);
void *CFDictionaryCreateMutableCopy(void *alloc, long cap, void *d);
int unlink(const char *p);
void *opendir(const char *p);
void *readdir(void *d);
int closedir(void *d);
extern const void *kColorSyncProfileURL;
struct cs_dirent { u64 d_ino; u64 d_seekoff; u16 d_reclen; u16 d_namlen; u8 d_type; char d_name[1024]; };

/* versão (major << 24 | minor << 16 | dot << 8 | api): o ColorSync do mOS se apresenta como 4.13.0, API 6 */
u32 ColorSyncAPIVersion(void) { return 4u << 24 | 13u << 16 | 0u << 8 | 6u; }

static void *cs_4cc(u32 s) {
    char c[5] = {(char)(s >> 24), (char)(s >> 16), (char)(s >> 8), (char)s, 0};
    return CFStringCreateWithCString(0, c, 0x08000100);
}
/* assinaturas das tags, na ordem da tabela do arquivo */
void *ColorSyncProfileCopyTagSignatures(void *prof) {
    csprof_t *p = as_prof(prof);
    if (!p) return 0;
    if (p->mutable_ && !p->data) cs_rebuild(p);
    void *a = CFArrayCreateMutable(0, 0, 0);
    if (!a || !p->data || p->n < 132) return a;
    u32 cnt = be32c(p->data + 128);
    for (u32 i = 0; i < cnt && 132 + (size_t)i * 12 + 12 <= p->n; i++) {
        void *s = cs_4cc(be32c(p->data + 132 + i * 12));
        if (s) { CFArrayAppendValue(a, s); CFRelease(s); }
    }
    return a;
}
/* cópia mutável: cabeçalho e cada tag viram o estado do perfil mutável (SetTag/RemoveTag/SetHeader) */
void *ColorSyncProfileCreateMutableCopy(void *prof) {
    csprof_t *p = as_prof(prof);
    if (!p) return 0;
    if (p->mutable_ && !p->data) cs_rebuild(p);
    csprof_t *m = (csprof_t *)ColorSyncProfileCreateMutable();
    if (!m || !p->data || p->n < 132) return m;
    memcpy(m->header, p->data, 128);
    u32 cnt = be32c(p->data + 128);
    for (u32 i = 0; i < cnt && 132 + (size_t)i * 12 + 12 <= p->n; i++) {
        const u8 *e = p->data + 132 + i * 12;
        u32 off = be32c(e + 4), l = be32c(e + 8);
        if (off + (size_t)l > p->n) continue;
        cs_tag *nt = realloc(m->tags, (size_t)(m->ntags + 1) * sizeof *nt);
        if (!nt) break;
        m->tags = nt;
        cs_tag *t = &m->tags[m->ntags];
        t->sig = be32c(e);
        t->b = malloc(l ? l : 1);
        if (!t->b) break;
        memcpy(t->b, p->data + off, l);
        t->n = l;
        m->ntags++;
    }
    cs_rebuild(m);
    return m;
}
void *ColorSyncProfileCreateWithURLAndOptions(void *url, void *options, void **err) { (void)options; return ColorSyncProfileCreateWithURL(url, err); }
/* a tela do mOS é sRGB (o mesmo perfil de ColorSyncDeviceCopyDeviceInfo) */
void *ColorSyncProfileCreateWithDisplayID(u32 displayID) { (void)displayID; return ColorSyncProfileCreateWithName(kColorSyncSRGBProfile); }

/* ---- testes do perfil */
bool ColorSyncProfileIsMatrixBased(void *prof) { csprof_t *p = as_prof(prof); return p && p->ok && p->prof.has_mtx && !p->prof.has_a2b; }
bool ColorSyncProfileIsPQBased(void *prof) { csprof_t *p = as_prof(prof); return p && p->ok && p->prof.trc[0].type == 4; }
bool ColorSyncProfileIsHLGBased(void *prof) { csprof_t *p = as_prof(prof); return p && p->ok && p->prof.trc[0].type == 5; }
/* área do triângulo das primárias em xy */
static double cs_gamut_area(const double *m) {
    double x[3], y[3];
    for (int i = 0; i < 3; i++) {
        double X = m[i], Y = m[3 + i], Z = m[6 + i], s = X + Y + Z;
        x[i] = s > 0 ? X / s : 0;
        y[i] = s > 0 ? Y / s : 0;
    }
    double a = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    return a < 0 ? -a : a;
}
/* gama largo: primárias com área pelo menos 10% maior que a do sRGB (as duas no PCS D50) */
bool ColorSyncProfileIsWideGamut(void *prof) {
    csprof_t *p = as_prof(prof);
    if (!p || !p->ok || p->prof.space != 0x52474220u || !p->prof.has_mtx) return false;
    cs_prof s;
    if (cs_builtin("sRGB", &s)) return false;
    double ref = cs_gamut_area(s.mtx);
    cs_free(&s);
    return cs_gamut_area(p->prof.mtx) > ref * 1.1;
}
/* gama aproximada: o expoente que leva 0,5 ao valor da curva em 0,5, na média dos canais */
static float cs_gamma_of(const cs_prof *c) {
    int n = c->space == 0x47524159u ? 1 : 3;
    double sum = 0;
    int k = 0;
    for (int i = 0; i < n; i++) {
        double y = cs_curve_eval(&c->trc[i], 0.5);
        if (y > 0 && y < 1) { sum += log(y) / log(0.5); k++; }
    }
    return k ? (float)(sum / k) : 0.0f;
}
float ColorSyncProfileEstimateGamma(void *prof, void **err) {
    csprof_t *p = as_prof(prof);
    if (err) *err = 0;
    if (!p || !p->ok || !(p->prof.has_mtx || p->prof.space == 0x47524159u)) return 0.0f;
    return cs_gamma_of(&p->prof);
}
float ColorSyncProfileEstimateGammaWithDisplayID(const int displayID, void **err) {
    (void)displayID;
    cs_prof s;
    if (err) *err = 0;
    if (cs_builtin("sRGB", &s)) return 0.0f;
    float g = cs_gamma_of(&s);
    cs_free(&s);
    return g;
}

/* ---- 'vcgt' (tabela de gama do vídeo, da Apple): tipo 0 = tabela (canais, entradas, bytes por entrada), tipo 1 =
 * fórmula (gama, mínimo, máximo em s15Fixed16, para R, G e B) */
static double cs_s15(const u8 *b) { return (double)(int32_t)be32c(b) / 65536.0; }
static const u8 *cs_vcgt(void *prof, u32 *len) {
    csprof_t *p = as_prof(prof);
    if (p && p->mutable_ && !p->data) cs_rebuild(p);
    const u8 *t = prof_tag(p, 0x76636774u, len);
    return t && *len >= 12 && be32c(t) == 0x76636774u ? t : 0;
}
void *ColorSyncProfileCreateDisplayTransferTablesFromVCGT(void *prof, size_t *nSamplesPerChannel) {
    u32 len;
    const u8 *t = cs_vcgt(prof, &len);
    if (nSamplesPerChannel) *nSamplesPerChannel = 0;
    if (!t) return 0;
    u32 type = be32c(t + 8);
    size_t n;
    float *v;
    if (type == 0 && len >= 18) {
        u32 ch = (u32)t[12] << 8 | t[13], cnt = (u32)t[14] << 8 | t[15], sz = (u32)t[16] << 8 | t[17];
        if ((ch != 1 && ch != 3) || !cnt || (sz != 1 && sz != 2) || 18 + (size_t)ch * cnt * sz > len) return 0;
        n = cnt;
        v = malloc(3 * n * sizeof *v);
        if (!v) return 0;
        for (u32 c = 0; c < 3; c++)
            for (u32 i = 0; i < cnt; i++) {
                const u8 *e = t + 18 + ((size_t)(ch == 1 ? 0 : c) * cnt + i) * sz;
                v[c * n + i] = sz == 1 ? e[0] / 255.0f : (float)((u32)e[0] << 8 | e[1]) / 65535.0f;
            }
    } else if (type == 1 && len >= 12 + 36) {
        n = 256;
        v = malloc(3 * n * sizeof *v);
        if (!v) return 0;
        for (u32 c = 0; c < 3; c++) {
            double g = cs_s15(t + 12 + c * 12), lo = cs_s15(t + 16 + c * 12), hi = cs_s15(t + 20 + c * 12);
            for (u32 i = 0; i < n; i++) v[c * n + i] = (float)(lo + (hi - lo) * pow(i / 255.0, g));
        }
    } else return 0;
    void *d = CFDataCreate(0, (const u8 *)v, (long)(3 * n * sizeof *v));
    free(v);
    if (d && nSamplesPerChannel) *nSamplesPerChannel = n;
    return d;
}
/* fórmula da 'vcgt': a do tipo 1 direto; a tabela vira mínimo, máximo e a gama do ponto do meio */
bool ColorSyncProfileGetDisplayTransferFormulaFromVCGT(void *prof, float *rMin, float *rMax, float *rG, float *gMin, float *gMax,
                                                       float *gG, float *bMin, float *bMax, float *bG) {
    float *mn[3] = {rMin, gMin, bMin}, *mx[3] = {rMax, gMax, bMax}, *gm[3] = {rG, gG, bG};
    u32 len;
    const u8 *t = cs_vcgt(prof, &len);
    if (!t) return false;
    if (be32c(t + 8) == 1 && len >= 48) {
        for (int c = 0; c < 3; c++) {
            if (gm[c]) *gm[c] = (float)cs_s15(t + 12 + c * 12);
            if (mn[c]) *mn[c] = (float)cs_s15(t + 16 + c * 12);
            if (mx[c]) *mx[c] = (float)cs_s15(t + 20 + c * 12);
        }
        return true;
    }
    size_t n = 0;
    void *d = ColorSyncProfileCreateDisplayTransferTablesFromVCGT(prof, &n);
    if (!d || n < 3) { if (d) CFRelease(d); return false; }
    const float *v = (const float *)CFDataGetBytePtr(d);
    bool ok = true;
    for (int c = 0; c < 3; c++) {
        const float *tb = v + c * n;
        double lo = tb[0], hi = tb[n - 1], mid = tb[(n - 1) / 2], xm = (double)((n - 1) / 2) / (double)(n - 1);
        double r = hi > lo ? (mid - lo) / (hi - lo) : 0;
        if (r <= 0 || r >= 1) { ok = false; break; }
        if (mn[c]) *mn[c] = (float)lo;
        if (mx[c]) *mx[c] = (float)hi;
        if (gm[c]) *gm[c] = (float)(log(r) / log(xm));
    }
    CFRelease(d);
    return ok;
}

/* ---- perfis instalados: ~/Library/ColorSync/Profiles (usuário), /Library/ColorSync/Profiles (computador) e
 * /System/Library/ColorSync/Profiles */
static int cs_domain_dir(const void *domain, char *out, size_t cap) {
    const char *d = domain && cx_is_str((id)domain) ? cx_cstr((id)domain) : "com.apple.ColorSync.ProfileDomain.User";
    if (!strcmp(d, "com.apple.ColorSync.ProfileDomain.Computer")) { snprintf(out, cap, "/Library/ColorSync/Profiles"); return 1; }
    if (strcmp(d, "com.apple.ColorSync.ProfileDomain.User")) return 0;
    const char *home = getenv("HOME");
    if (!home || !home[0]) return 0;
    char dir[400];
    snprintf(dir, sizeof dir, "%s/Library", home); mkdir(dir, 0755);
    snprintf(dir, sizeof dir, "%s/Library/ColorSync", home); mkdir(dir, 0755);
    snprintf(out, cap, "%s/Library/ColorSync/Profiles", home);
    mkdir(out, 0755);
    return 1;
}
bool ColorSyncProfileInstall(void *prof, const void *domain, const void *subpath, void **err) {
    csprof_t *p = as_prof(prof);
    if (err) *err = 0;
    const char *sp = subpath && cx_is_str((id)subpath) ? cx_cstr((id)subpath) : 0;
    char dir[600], path[1024];
    if (!p || !sp || !sp[0] || strstr(sp, "..") || !cs_domain_dir(domain, dir, sizeof dir)) return false;
    if (p->mutable_ && !p->data) cs_rebuild(p);
    if (!p->data || !p->n) return false;
    snprintf(path, sizeof path, "%s/%s", dir, sp);
    int fd = open(path, 577, 0644);                       /* O_WRONLY | O_CREAT | O_TRUNC */
    if (fd < 0) return false;
    ssize_t w = write(fd, p->data, p->n);
    close(fd);
    if (w != (ssize_t)p->n) return false;
    if (p->url) CFRelease(p->url);
    p->url = CFURLCreateFromFileSystemRepresentation(0, (const u8 *)path, (long)strlen(path), 0);
    return true;
}
bool ColorSyncProfileUninstall(void *prof, void **err) {
    csprof_t *p = as_prof(prof);
    char path[1024];
    if (err) *err = 0;
    if (!p || !p->url || !CFURLGetFileSystemRepresentation(p->url, 1, (u8 *)path, (long)sizeof path)) return false;
    if (strncmp(path, "/System/", 8) == 0 || unlink(path) != 0) return false;
    return true;
}
static void *cs_profile_info(csprof_t *p) {
    void *d = CFDictionaryCreateMutable(0, 0, 0, 0);
    if (!d) return 0;
    CFDictionarySetValue(d, kColorSyncProfile, p);
    if (p->url) CFDictionarySetValue(d, kColorSyncProfileURL, p->url);
    void *v;
    if ((v = cs_4cc(p->prof.cls))) { CFDictionarySetValue(d, kColorSyncProfileClass, v); CFRelease(v); }
    if ((v = cs_4cc(p->prof.space))) { CFDictionarySetValue(d, kColorSyncProfileColorSpace, v); CFRelease(v); }
    if ((v = cs_4cc(p->prof.pcs))) { CFDictionarySetValue(d, kColorSyncProfilePCS, v); CFRelease(v); }
    if ((v = ColorSyncProfileCopyDescriptionString(p))) { CFDictionarySetValue(d, kColorSyncProfileDescription, v); CFRelease(v); }
    if ((v = ColorSyncProfileCopyHeader(p))) { CFDictionarySetValue(d, kColorSyncProfileHeader, v); CFRelease(v); }
    ColorSyncMD5 md = ColorSyncProfileGetMD5(p);
    if ((v = CFDataCreate(0, md.digest, 16))) { CFDictionarySetValue(d, kColorSyncProfileMD5Digest, v); CFRelease(v); }
    CFDictionarySetValue(d, kColorSyncProfileIsValid, ColorSyncProfileVerify(p, 0, 0) ? kCFBooleanTrue : kCFBooleanFalse);
    return d;
}
typedef bool (*cs_prof_iter_fn)(void *profileInfo, void *userInfo);
static u32 cs_seed = 1;
/* 0 = o callback pediu para parar */
static int cs_iter_dir(const char *dir, cs_prof_iter_fn fn, void *ui) {
    void *dd = opendir(dir);
    if (!dd) return 1;
    struct cs_dirent *e;
    int go = 1;
    while (go && (e = (struct cs_dirent *)readdir(dd))) {
        size_t n = strlen(e->d_name);
        if (e->d_name[0] == '.' || n < 4) continue;
        const char *x = e->d_name + n - 4;
        if (strcmp(x, ".icc") && strcmp(x, ".icm") && strcmp(x, ".ICC") && strcmp(x, ".ICM") && strcmp(e->d_name + n - 3, ".pf")) continue;
        char path[1024];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        void *url = CFURLCreateFromFileSystemRepresentation(0, (const u8 *)path, (long)strlen(path), 0);
        csprof_t *p = url ? (csprof_t *)ColorSyncProfileCreateWithURL(url, 0) : 0;
        if (url) CFRelease(url);
        if (!p) continue;
        void *info = cs_profile_info(p);
        CFRelease(p);
        if (!info) continue;
        go = fn(info, ui);
        CFRelease(info);
    }
    closedir(dd);
    return go;
}
void ColorSyncIterateInstalledProfilesWithOptions(cs_prof_iter_fn fn, u32 *seed, void *userInfo, void *options, void **err) {
    (void)options;                       /* kColorSyncWaitForCacheReply: a varredura já é síncrona e completa */
    if (err) *err = 0;
    if (seed) {
        if (*seed == cs_seed) return;    /* nada mudou desde a última iteração de quem chama */
        *seed = cs_seed;
    }
    if (!fn) return;
    char user[600];
    (void)cs_display_url();              /* o perfil do monitor do mOS fica na pasta do usuário */
    if (cs_domain_dir(0, user, sizeof user) && !cs_iter_dir(user, fn, userInfo)) return;
    if (!cs_iter_dir("/Library/ColorSync/Profiles", fn, userInfo)) return;
    cs_iter_dir("/System/Library/ColorSync/Profiles", fn, userInfo);
}
void ColorSyncIterateInstalledProfiles(cs_prof_iter_fn fn, u32 *seed, void *userInfo, void **err) {
    ColorSyncIterateInstalledProfilesWithOptions(fn, seed, userInfo, 0, err);
}

/* ---- perfil de ligação: não há gravador de 'link' no motor */
void *ColorSyncProfileCreateLink(void *profileInfo, void *options) { (void)profileInfo; (void)options; return 0; }

/* ---- curva de ganho adaptativa de headroom (macOS 26): o motor não lê nem grava essa tag */
bool ColorSyncProfileContainsHeadroomAdaptiveGainCurve(void *prof) { (void)prof; return false; }
void *ColorSyncProfileCopyHeadroomAdaptiveGainCurveInfoDictionary(void *prof) { (void)prof; return 0; }
void *ColorSyncProfileCopyHeadroomAdaptiveGainCurveMetadata(void *prof) { (void)prof; return 0; }
void *ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveInfoDictionary(void *prof, void *info) { (void)prof; (void)info; return 0; }
void *ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveMetadata(void *prof, void *data, void *opts) { (void)prof; (void)data; (void)opts; return 0; }

/* ---- transform: sequência e propriedades */
static csxf_t *as_xf(const void *x) { const csxf_t *t = x; return t && t->magic == CSX_MAGIC ? (csxf_t *)t : 0; }
void *ColorSyncTransformGetProfileSequence(void *xf) { csxf_t *x = as_xf(xf); return x ? x->seq : 0; }
void ColorSyncTransformSetProperty(void *xf, const void *key, const void *value) {
    csxf_t *x = as_xf(xf);
    if (!x || !key) return;
    if (!x->props) x->props = CFDictionaryCreateMutable(0, 0, 0, 0);
    if (!x->props) return;
    if (value) CFDictionarySetValue(x->props, key, value);
    else {
        void CFDictionaryRemoveValue(void *d, const void *k);
        CFDictionaryRemoveValue(x->props, key);
    }
}
/* kColorSyncTransformInfo: quem criou e os espaços; as listas de conversão (Full/Simplified/Parametric) ficam
 * NULL: o motor não expõe as etapas como o CMM da Apple */
void *ColorSyncTransformCopyProperty(void *xf, const void *key, void *options) {
    (void)options;
    csxf_t *x = as_xf(xf);
    if (!x || !key) return 0;
    if (x->props) {
        void *v = CFDictionaryGetValue(x->props, key);
        if (v) return CFRetain(v);
    }
    const char *k = cx_is_str((id)key) ? cx_cstr((id)key) : "";
    if (!strcmp(k, "com.apple.ColorSync.TransformInfo")) {
        void *d = CFDictionaryCreateMutable(0, 0, 0, 0), *v;
        if (!d) return 0;
        if ((v = CFStringCreateWithCString(0, "com.apple.ColorSync", 0x08000100))) { CFDictionarySetValue(d, kColorSyncTransformCreator, v); CFRelease(v); }
        if ((v = cs_4cc(x->sspace))) { CFDictionarySetValue(d, kColorSyncTransformSrcSpace, v); CFRelease(v); }
        if ((v = cs_4cc(x->dspace))) { CFDictionarySetValue(d, kColorSyncTransformDstSpace, v); CFRelease(v); }
        return d;
    }
    return 0;
}

/* ---- dispositivos: registro e perfis próprios valem só neste processo (não há servidor de ColorSync) */
bool ColorSyncRegisterDevice(const void *deviceClass, void *deviceID, void *deviceInfo) {
    (void)deviceID;
    return deviceClass && cx_is_str((id)deviceClass) && deviceInfo;
}
bool ColorSyncUnregisterDevice(const void *deviceClass, void *deviceID) { (void)deviceID; return deviceClass && cx_is_str((id)deviceClass); }
bool ColorSyncDeviceSetCustomProfiles(const void *deviceClass, void *deviceID, void *profileInfo) {
    (void)deviceID;
    const char *c = deviceClass && cx_is_str((id)deviceClass) ? cx_cstr((id)deviceClass) : "";
    if (strcmp(c, "mntr") || !profileInfo) return false;
    if (cs_custom) CFRelease(cs_custom);
    cs_custom = CFRetain(profileInfo);
    cs_seed++;
    return true;
}

/* ---- CMM: só o embutido (o motor do mOS); CMMs de terceiros (bundles) não são carregados */
enum { CS_TID_CMM = 0x2C2 };
static cx_class_t C_c, C_m;
static struct { cx_class_t *isa; } cs_cmm;
static u64 cmm_tid(id self, SEL s) { (void)self; (void)s; return CS_TID_CMM; }
static void *cs_builtin_cmm(void) {
    if (!cs_cmm.isa) {
        cx_class_t *ns = cx_class_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&C_c, &C_m, "ColorSyncCMM", ns, 0);
        cx_add_method(&C_c, "_cfTypeID", (void *)cmm_tid);
        cs_cmm.isa = &C_c;
    }
    return &cs_cmm;
}
u64 ColorSyncCMMGetTypeID(void) { return CS_TID_CMM; }
void *ColorSyncCMMCreate(void *bundle) { (void)bundle; return 0; }
void *ColorSyncCMMGetBundle(void *cmm) { (void)cmm; return 0; }    /* NULL = o CMM embutido */
void *ColorSyncCMMCopyCMMIdentifier(void *cmm) { return cmm == (void *)&cs_cmm ? CFStringCreateWithCString(0, "com.apple.ColorSync", 0x08000100) : 0; }
void *ColorSyncCMMCopyLocalizedName(void *cmm) { return cmm == (void *)&cs_cmm ? CFStringCreateWithCString(0, "Apple CMM", 0x08000100) : 0; }
typedef bool (*cs_cmm_iter_fn)(void *cmm, void *userInfo);
void ColorSyncIterateInstalledCMMs(cs_cmm_iter_fn fn, void *userInfo) {
    void *c = cs_builtin_cmm();
    if (fn && c) (void)fn(c, userInfo);
}

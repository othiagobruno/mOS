/*
 * mOS libSystem — Vision: geometria, pontos e observações que não dependem de modelo.
 *
 *  - Constantes públicas do SDK: nomes das articulações e grupos (corpo 2D e 3D, mão, animal), chaves antigas
 *    VNBodyLandmark*, identificadores de animal, VNComputeStage*, VNVideoProcessingOption*, as simbologias
 *    GS1DataBarExpanded/Limited e MSIPlessey, VNNormalizedIdentityRect e VNVisionVersionNumber. O texto de cada chave
 *    é o mesmo que o Vision do macOS usa (os apps comparam pelo conteúdo).
 *  - Funções de VNUtils.h: conversões de pontos e retângulos com e sem região de interesse, pontos de marcos do rosto,
 *    VNElementTypeSize.
 *  - VNPoint, VNDetectedPoint, VNRecognizedPoint, VNPoint3D, VNRecognizedPoint3D, VNHumanBodyRecognizedPoint3D, VNVector
 *    e VNCircle: imutáveis, com NSCopying e NSSecureCoding.
 *  - VNGeometryUtils: menor círculo envolvente (Welzl, vision_core3.c), área orientada (fórmula de Gauss) e perímetro
 *    de VNContour, levando em conta o aspectRatio do contorno (x multiplicado pela razão largura/altura).
 *  - Observações: VNClassificationObservation, VNRecognizedObjectObservation, VNCoreMLFeatureValueObservation,
 *    VNHorizonObservation, VNImageHomographicAlignmentObservation, VNTrajectoryObservation, VNRecognizedPointsObservation
 *    e as de pose (corpo, mão, animal, corpo 3D, com as tabelas de grupos e o esqueleto 3D documentados),
 *    VNInstanceMaskObservation (máscaras por instância de verdade) e VNImageAestheticsScoresObservation. As de pose e
 *    de estética só nascem de pedidos que precisam de modelo (vision_req2.c devolve VNErrorUnsupportedRequest), mas
 *    as classes e os acessos funcionam para quem as recebe ou as testa com isKindOfClass:.
 *  - VNFaceLandmarks, VNFaceLandmarks2D, VNFaceLandmarkRegion e VNFaceLandmarkRegion2D (pontos na caixa do rosto).
 * Código original do mOS (MIT).
 */
#include "foundation.h"
#include "vision_core3.h"
#include "vision_geom.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id objc_msgSend_stret(id self, SEL op, ...);
void *malloc(size_t n);
void *calloc(size_t n, size_t m);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double sqrt(double), fabs(double), atan2(double, double), cos(double), sin(double);
int CVPixelBufferCreateWithBytes(void *a, u64 w, u64 h, u32 fmt, void *base, u64 bpr, void (*rel)(void *, const void *), void *ctx, id attrs, void **out);
void *CVPixelBufferGetBaseAddress(void *p);
u64 CVPixelBufferGetBytesPerRow(void *p);
u64 CVPixelBufferGetWidth(void *p);
u64 CVPixelBufferGetHeight(void *p);
int CVPixelBufferLockBaseAddress(void *p, u64 f);
int CVPixelBufferUnlockBaseAddress(void *p, u64 f);
void CVPixelBufferRelease(void *p);

typedef struct { double x, y; } cgp_t;
typedef struct { double x, y, w, h; } cgr_t;
typedef struct { double w, h; } cgs_t;
typedef struct { double a, b, c, d, tx, ty; } aff_t;
typedef float vf2 __attribute__((ext_vector_type(2)));
typedef float vf3 __attribute__((ext_vector_type(3)));
typedef float vf4 __attribute__((ext_vector_type(4)));
typedef struct { vf4 c[4]; } m44_t;                                 /* simd_float4x4 */
typedef struct { vf3 c[3]; } m33_t;                                 /* simd_float3x3 / matrix_float3x3 */
typedef struct { i64 value; i32 scale; u32 flags; i64 epoch; } cmt_t;
typedef struct { cmt_t start, duration; } cmr_t;

/* ================================================================ constantes (CFString constantes) */
extern char vg_cfisa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } vg_cfs_t;
#define KS(var, text) \
    static vg_cfs_t var##_kb = {(void *)vg_cfisa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_kb;

/* corpo humano 2D (e as chaves antigas VNBodyLandmark*, com o mesmo texto) */
KS(VNHumanBodyPoseObservationJointNameNose, "head_joint")
KS(VNHumanBodyPoseObservationJointNameLeftEye, "left_eye_joint")
KS(VNHumanBodyPoseObservationJointNameRightEye, "right_eye_joint")
KS(VNHumanBodyPoseObservationJointNameLeftEar, "left_ear_joint")
KS(VNHumanBodyPoseObservationJointNameRightEar, "right_ear_joint")
KS(VNHumanBodyPoseObservationJointNameLeftShoulder, "left_shoulder_1_joint")
KS(VNHumanBodyPoseObservationJointNameRightShoulder, "right_shoulder_1_joint")
KS(VNHumanBodyPoseObservationJointNameNeck, "neck_1_joint")
KS(VNHumanBodyPoseObservationJointNameLeftElbow, "left_forearm_joint")
KS(VNHumanBodyPoseObservationJointNameRightElbow, "right_forearm_joint")
KS(VNHumanBodyPoseObservationJointNameLeftWrist, "left_hand_joint")
KS(VNHumanBodyPoseObservationJointNameRightWrist, "right_hand_joint")
KS(VNHumanBodyPoseObservationJointNameLeftHip, "left_upLeg_joint")
KS(VNHumanBodyPoseObservationJointNameRightHip, "right_upLeg_joint")
KS(VNHumanBodyPoseObservationJointNameRoot, "root")
KS(VNHumanBodyPoseObservationJointNameLeftKnee, "left_leg_joint")
KS(VNHumanBodyPoseObservationJointNameRightKnee, "right_leg_joint")
KS(VNHumanBodyPoseObservationJointNameLeftAnkle, "left_foot_joint")
KS(VNHumanBodyPoseObservationJointNameRightAnkle, "right_foot_joint")
KS(VNHumanBodyPoseObservationJointsGroupNameFace, "VNBLKFACE")
KS(VNHumanBodyPoseObservationJointsGroupNameTorso, "VNBLKTORSO")
KS(VNHumanBodyPoseObservationJointsGroupNameLeftArm, "VNBLKLARM")
KS(VNHumanBodyPoseObservationJointsGroupNameRightArm, "VNBLKRARM")
KS(VNHumanBodyPoseObservationJointsGroupNameLeftLeg, "VNBLKLLEG")
KS(VNHumanBodyPoseObservationJointsGroupNameRightLeg, "VNBLKRLEG")
KS(VNHumanBodyPoseObservationJointsGroupNameAll, "VNIPOAll")
KS(VNBodyLandmarkKeyNose, "head_joint")
KS(VNBodyLandmarkKeyLeftEye, "left_eye_joint")
KS(VNBodyLandmarkKeyRightEye, "right_eye_joint")
KS(VNBodyLandmarkKeyLeftEar, "left_ear_joint")
KS(VNBodyLandmarkKeyRightEar, "right_ear_joint")
KS(VNBodyLandmarkKeyLeftShoulder, "left_shoulder_1_joint")
KS(VNBodyLandmarkKeyRightShoulder, "right_shoulder_1_joint")
KS(VNBodyLandmarkKeyNeck, "neck_1_joint")
KS(VNBodyLandmarkKeyLeftElbow, "left_forearm_joint")
KS(VNBodyLandmarkKeyRightElbow, "right_forearm_joint")
KS(VNBodyLandmarkKeyLeftWrist, "left_hand_joint")
KS(VNBodyLandmarkKeyRightWrist, "right_hand_joint")
KS(VNBodyLandmarkKeyLeftHip, "left_upLeg_joint")
KS(VNBodyLandmarkKeyRightHip, "right_upLeg_joint")
KS(VNBodyLandmarkKeyRoot, "root")
KS(VNBodyLandmarkKeyLeftKnee, "left_leg_joint")
KS(VNBodyLandmarkKeyRightKnee, "right_leg_joint")
KS(VNBodyLandmarkKeyLeftAnkle, "left_foot_joint")
KS(VNBodyLandmarkKeyRightAnkle, "right_foot_joint")
KS(VNBodyLandmarkRegionKeyFace, "VNBLKFACE")
KS(VNBodyLandmarkRegionKeyTorso, "VNBLKTORSO")
KS(VNBodyLandmarkRegionKeyLeftArm, "VNBLKLARM")
KS(VNBodyLandmarkRegionKeyRightArm, "VNBLKRARM")
KS(VNBodyLandmarkRegionKeyLeftLeg, "VNBLKLLEG")
KS(VNBodyLandmarkRegionKeyRightLeg, "VNBLKRLEG")
KS(VNRecognizedPointGroupKeyAll, "VNIPOAll")
KS(VNRecognizedPoint3DGroupKeyAll, "VNIPOAll")

/* mão */
KS(VNHumanHandPoseObservationJointNameWrist, "VNHLKWRI")
KS(VNHumanHandPoseObservationJointNameThumbCMC, "VNHLKTCMC")
KS(VNHumanHandPoseObservationJointNameThumbMP, "VNHLKTMP")
KS(VNHumanHandPoseObservationJointNameThumbIP, "VNHLKTIP")
KS(VNHumanHandPoseObservationJointNameThumbTip, "VNHLKTTIP")
KS(VNHumanHandPoseObservationJointNameIndexMCP, "VNHLKIMCP")
KS(VNHumanHandPoseObservationJointNameIndexPIP, "VNHLKIPIP")
KS(VNHumanHandPoseObservationJointNameIndexDIP, "VNHLKIDIP")
KS(VNHumanHandPoseObservationJointNameIndexTip, "VNHLKITIP")
KS(VNHumanHandPoseObservationJointNameMiddleMCP, "VNHLKMMCP")
KS(VNHumanHandPoseObservationJointNameMiddlePIP, "VNHLKMPIP")
KS(VNHumanHandPoseObservationJointNameMiddleDIP, "VNHLKMDIP")
KS(VNHumanHandPoseObservationJointNameMiddleTip, "VNHLKMTIP")
KS(VNHumanHandPoseObservationJointNameRingMCP, "VNHLKRMCP")
KS(VNHumanHandPoseObservationJointNameRingPIP, "VNHLKRPIP")
KS(VNHumanHandPoseObservationJointNameRingDIP, "VNHLKRDIP")
KS(VNHumanHandPoseObservationJointNameRingTip, "VNHLKRTIP")
KS(VNHumanHandPoseObservationJointNameLittleMCP, "VNHLKPMCP")
KS(VNHumanHandPoseObservationJointNameLittlePIP, "VNHLKPPIP")
KS(VNHumanHandPoseObservationJointNameLittleDIP, "VNHLKPDIP")
KS(VNHumanHandPoseObservationJointNameLittleTip, "VNHLKPTIP")
KS(VNHumanHandPoseObservationJointsGroupNameThumb, "VNHLRKT")
KS(VNHumanHandPoseObservationJointsGroupNameIndexFinger, "VNHLRKI")
KS(VNHumanHandPoseObservationJointsGroupNameMiddleFinger, "VNHLRKM")
KS(VNHumanHandPoseObservationJointsGroupNameRingFinger, "VNHLRKR")
KS(VNHumanHandPoseObservationJointsGroupNameLittleFinger, "VNHLRKP")
KS(VNHumanHandPoseObservationJointsGroupNameAll, "VNIPOAll")

/* animal (os textos "heck" e "gorelegs" são os do macOS) */
KS(VNAnimalBodyPoseObservationJointNameLeftEarTop, "animal_joint_left_ear_top")
KS(VNAnimalBodyPoseObservationJointNameRightEarTop, "animal_joint_right_ear_top")
KS(VNAnimalBodyPoseObservationJointNameLeftEarMiddle, "animal_joint_left_ear_middle")
KS(VNAnimalBodyPoseObservationJointNameRightEarMiddle, "animal_joint_right_ear_middle")
KS(VNAnimalBodyPoseObservationJointNameLeftEarBottom, "animal_joint_left_ear_bottom")
KS(VNAnimalBodyPoseObservationJointNameRightEarBottom, "animal_joint_right_ear_bottom")
KS(VNAnimalBodyPoseObservationJointNameLeftEye, "animal_joint_left_eye")
KS(VNAnimalBodyPoseObservationJointNameRightEye, "animal_joint_right_eye")
KS(VNAnimalBodyPoseObservationJointNameNose, "animal_joint_nose")
KS(VNAnimalBodyPoseObservationJointNameNeck, "animal_joint_heck")
KS(VNAnimalBodyPoseObservationJointNameLeftFrontElbow, "animal_joint_left_front_elbow")
KS(VNAnimalBodyPoseObservationJointNameRightFrontElbow, "animal_joint_right_front_elbow")
KS(VNAnimalBodyPoseObservationJointNameLeftFrontKnee, "animal_joint_left_front_knee")
KS(VNAnimalBodyPoseObservationJointNameRightFrontKnee, "animal_joint_right_front_knee")
KS(VNAnimalBodyPoseObservationJointNameLeftFrontPaw, "animal_joint_left_front_paw")
KS(VNAnimalBodyPoseObservationJointNameRightFrontPaw, "animal_joint_right_front_paw")
KS(VNAnimalBodyPoseObservationJointNameLeftBackElbow, "animal_joint_left_back_elbow")
KS(VNAnimalBodyPoseObservationJointNameRightBackElbow, "animal_joint_right_back_elbow")
KS(VNAnimalBodyPoseObservationJointNameLeftBackKnee, "animal_joint_left_back_knee")
KS(VNAnimalBodyPoseObservationJointNameRightBackKnee, "animal_joint_right_back_knee")
KS(VNAnimalBodyPoseObservationJointNameLeftBackPaw, "animal_joint_left_back_paw")
KS(VNAnimalBodyPoseObservationJointNameRightBackPaw, "animal_joint_right_back_paw")
KS(VNAnimalBodyPoseObservationJointNameTailTop, "animal_joint_tail_top")
KS(VNAnimalBodyPoseObservationJointNameTailMiddle, "animal_joint_tail_middle")
KS(VNAnimalBodyPoseObservationJointNameTailBottom, "animal_joint_tail_bottom")
KS(VNAnimalBodyPoseObservationJointsGroupNameHead, "animal_joint_group_head")
KS(VNAnimalBodyPoseObservationJointsGroupNameTrunk, "animal_joint_group_trunk")
KS(VNAnimalBodyPoseObservationJointsGroupNameForelegs, "animal_joint_group_gorelegs")
KS(VNAnimalBodyPoseObservationJointsGroupNameHindlegs, "animal_joint_group_hindlegs")
KS(VNAnimalBodyPoseObservationJointsGroupNameTail, "animal_joint_group_tail")
KS(VNAnimalBodyPoseObservationJointsGroupNameAll, "VNIPOAll")
KS(VNAnimalIdentifierDog, "Dog")
KS(VNAnimalIdentifierCat, "Cat")

/* corpo humano 3D */
KS(VNHumanBodyPose3DObservationJointNameRoot, "human_root_3D")
KS(VNHumanBodyPose3DObservationJointNameRightHip, "human_right_hip_3D")
KS(VNHumanBodyPose3DObservationJointNameRightKnee, "human_right_knee_3D")
KS(VNHumanBodyPose3DObservationJointNameRightAnkle, "human_right_ankle_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftHip, "human_left_hip_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftKnee, "human_left_knee_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftAnkle, "human_left_ankle_3D")
KS(VNHumanBodyPose3DObservationJointNameSpine, "human_spine_3D")
KS(VNHumanBodyPose3DObservationJointNameCenterShoulder, "human_center_shoulder_3D")
KS(VNHumanBodyPose3DObservationJointNameCenterHead, "human_center_head_3D")
KS(VNHumanBodyPose3DObservationJointNameTopHead, "human_top_head_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftShoulder, "human_left_shoulder_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftElbow, "human_left_elbow_3D")
KS(VNHumanBodyPose3DObservationJointNameLeftWrist, "human_left_wrist_3D")
KS(VNHumanBodyPose3DObservationJointNameRightShoulder, "human_right_shoulder_3D")
KS(VNHumanBodyPose3DObservationJointNameRightElbow, "human_right_elbow_3D")
KS(VNHumanBodyPose3DObservationJointNameRightWrist, "human_right_wrist_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameHead, "human_joint_group_head_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameTorso, "human_joint_group_torso_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameLeftArm, "human_joint_group_left_arm_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameRightArm, "human_joint_group_right_arm_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameLeftLeg, "human_joint_group_left_leg_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameRightLeg, "human_joint_group_right_leg_3D")
KS(VNHumanBodyPose3DObservationJointsGroupNameAll, "VNIPOAll")

/* outras */
KS(VNComputeStageMain, "VNComputeStageMain")
KS(VNComputeStagePostProcessing, "VNComputeStagePostProcessing")
KS(VNVideoProcessingOptionFrameCadence, "VNVideoProcessingOptionFrameCadence")
KS(VNVideoProcessingOptionTimeInterval, "VNVideoProcessingOptionTimeInterval")
KS(VNBarcodeSymbologyGS1DataBarExpanded, "VNBarcodeSymbologyGS1DataBarExpanded")
KS(VNBarcodeSymbologyGS1DataBarLimited, "VNBarcodeSymbologyGS1DataBarLimited")
KS(VNBarcodeSymbologyMSIPlessey, "VNBarcodeSymbologyMSIPlessey")

/* o valor que o Vision do macOS exporta */
double VNVisionVersionNumber = 10.1;
const cgr_t VNNormalizedIdentityRect = {0, 0, 1, 1};

/* ================================================================ VNUtils.h */
_Bool VNNormalizedRectIsIdentityRect(cgr_t r) { return r.x == 0 && r.y == 0 && r.w == 1 && r.h == 1; }
cgp_t VNImagePointForNormalizedPointUsingRegionOfInterest(cgp_t p, size_t w, size_t h, cgr_t roi) {
    cgp_t o = {(roi.x + p.x * roi.w) * (double)w, (roi.y + p.y * roi.h) * (double)h};
    return o;
}
cgp_t VNNormalizedPointForImagePoint(cgp_t p, size_t w, size_t h) {
    cgp_t o = {w ? p.x / (double)w : 0, h ? p.y / (double)h : 0};
    return o;
}
cgp_t VNNormalizedPointForImagePointUsingRegionOfInterest(cgp_t p, size_t w, size_t h, cgr_t roi) {
    cgp_t n = VNNormalizedPointForImagePoint(p, w, h);
    cgp_t o = {roi.w ? (n.x - roi.x) / roi.w : 0, roi.h ? (n.y - roi.y) / roi.h : 0};
    return o;
}
cgr_t VNImageRectForNormalizedRectUsingRegionOfInterest(cgr_t r, size_t w, size_t h, cgr_t roi) {
    cgr_t o = {(roi.x + r.x * roi.w) * (double)w, (roi.y + r.y * roi.h) * (double)h, r.w * roi.w * (double)w, r.h * roi.h * (double)h};
    return o;
}
cgr_t VNNormalizedRectForImageRectUsingRegionOfInterest(cgr_t r, size_t w, size_t h, cgr_t roi) {
    cgr_t o = {0, 0, 0, 0};
    if (!w || !h || !roi.w || !roi.h) return o;
    o.x = (r.x / (double)w - roi.x) / roi.w; o.y = (r.y / (double)h - roi.y) / roi.h;
    o.w = r.w / (double)w / roi.w; o.h = r.h / (double)h / roi.h;
    return o;
}
/* ponto de marco (normalizado na caixa do rosto) -> coordenadas da caixa do rosto em pixels, e -> pixels da imagem */
cgp_t VNNormalizedFaceBoundingBoxPointForLandmarkPoint(vf2 lp, cgr_t box, size_t w, size_t h) {
    cgp_t o = {lp.x * box.w * (double)w, lp.y * box.h * (double)h};
    return o;
}
cgp_t VNImagePointForFaceLandmarkPoint(vf2 lp, cgr_t box, size_t w, size_t h) {
    cgp_t o = {(box.x + lp.x * box.w) * (double)w, (box.y + lp.y * box.h) * (double)h};
    return o;
}
u64 VNElementTypeSize(u64 t) { return t == 1 ? 4 : t == 2 ? 8 : 0; }   /* VNElementTypeFloat, VNElementTypeDouble */

/* ================================================================ apoio */
static id cls(const char *n) { return (id)cx_class_named(n); }
static int is(id o, cx_class_t *k) { return o && cx_is_subclass(object_getClass(o), k); }
static id marr(void) { return MSG0(id, cls("NSMutableArray"), "array"); }
static id verr(long code, const char *msg) {
    id ui = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(msg), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("com.apple.vis"), code, ui);
}
static void seterr(id *err, long code, const char *msg) { if (err) *err = verr(code, msg); }
static BOOL streq(id a, id b) { return a && b && (a == b || MSG(BOOL, a, "isEqualToString:", b)); }
static id retn(id o) { return o ? objc_retain(o) : 0; }
static id num_d(double v) { return MSG(id, cls("NSNumber"), "numberWithDouble:", v); }
static id self_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }   /* imutáveis: cópia = o mesmo */
static BOOL yes_c(id k, SEL c) { (void)k; (void)c; return YES; }

#define CLS(n) cx_class_t n##_c __asm__("OBJC_CLASS_$_" #n), n##_m __asm__("OBJC_METACLASS_$_" #n);
CLS(VNPoint) CLS(VNDetectedPoint) CLS(VNRecognizedPoint) CLS(VNPoint3D) CLS(VNRecognizedPoint3D) CLS(VNHumanBodyRecognizedPoint3D)
CLS(VNVector) CLS(VNCircle) CLS(VNGeometryUtils)
CLS(VNClassificationObservation) CLS(VNRecognizedObjectObservation) CLS(VNCoreMLFeatureValueObservation)
CLS(VNHorizonObservation) CLS(VNImageHomographicAlignmentObservation) CLS(VNTrajectoryObservation)
CLS(VNRecognizedPointsObservation) CLS(VNHumanBodyPoseObservation) CLS(VNHumanHandPoseObservation) CLS(VNAnimalBodyPoseObservation)
CLS(VNRecognizedPoints3DObservation) CLS(VNHumanBodyPose3DObservation) CLS(VNInstanceMaskObservation)
CLS(VNImageAestheticsScoresObservation)
CLS(VNFaceLandmarks) CLS(VNFaceLandmarks2D) CLS(VNFaceLandmarkRegion) CLS(VNFaceLandmarkRegion2D)
extern cx_class_t VNObservation_c __asm__("OBJC_CLASS_$_VNObservation");
extern cx_class_t VNDetectedObjectObservation_c __asm__("OBJC_CLASS_$_VNDetectedObjectObservation");
extern cx_class_t VNImageAlignmentObservation_c __asm__("OBJC_CLASS_$_VNImageAlignmentObservation");
extern cx_class_t VNImageRequestHandler_c __asm__("OBJC_CLASS_$_VNImageRequestHandler");

/* ================================================================ VNPoint, VNDetectedPoint, VNRecognizedPoint */
typedef struct { cx_class_t *isa; double x, y; float conf; id ident; } vnpt_t;
#define PT(o) ((vnpt_t *)(o))
static id pt_make(cx_class_t *k, double x, double y, float conf, id ident) {
    vnpt_t *p = (vnpt_t *)cx_alloc_instance(k);
    p->x = x; p->y = y; p->conf = conf; p->ident = retn(ident);
    return objc_autorelease((id)p);
}
id cx_vn_point_new(double x, double y) { return pt_make(&VNPoint_c, x, y, 1, 0); }
static id pt_init_xy(id s, SEL c, double x, double y) { (void)c; PT(s)->x = x; PT(s)->y = y; PT(s)->conf = 1; return s; }
static id pt_init_loc(id s, SEL c, cgp_t p) { return pt_init_xy(s, c, p.x, p.y); }
static id pt_init(id s, SEL c) { return pt_init_xy(s, c, 0, 0); }
static double pt_x(id s, SEL c) { (void)c; return PT(s)->x; }
static double pt_y(id s, SEL c) { (void)c; return PT(s)->y; }
static cgp_t pt_loc(id s, SEL c) { (void)c; cgp_t p = {PT(s)->x, PT(s)->y}; return p; }
static float pt_conf(id s, SEL c) { (void)c; return PT(s)->conf; }
static id pt_ident(id s, SEL c) { (void)c; return PT(s)->ident; }
static double pt_dist_to(id s, SEL c, id o) {
    (void)c;
    if (!o) return 0;
    double dx = PT(s)->x - PT(o)->x, dy = PT(s)->y - PT(o)->y;
    return sqrt(dx * dx + dy * dy);
}
static double pt_dist_c(id k, SEL c, id a, id b) { (void)k; return a ? pt_dist_to(a, c, b) : 0; }
static id pt_zero_c(id k, SEL c) { (void)k; (void)c; return cx_vn_point_new(0, 0); }
static id pt_apply_c(id k, SEL c, id v, id p);
static BOOL pt_equal(id s, SEL c, id o) {
    (void)c;
    if (o == s) return YES;
    if (!is(o, &VNPoint_c)) return NO;
    if (PT(s)->x != PT(o)->x || PT(s)->y != PT(o)->y) return NO;
    if (is(s, &VNDetectedPoint_c) != is(o, &VNDetectedPoint_c)) return NO;
    if (is(s, &VNDetectedPoint_c) && PT(s)->conf != PT(o)->conf) return NO;
    if (is(s, &VNRecognizedPoint_c) && !(PT(s)->ident == PT(o)->ident || streq(PT(s)->ident, PT(o)->ident))) return NO;
    return YES;
}
static u64 pt_hash(id s, SEL c) {
    (void)c;
    union { double d; u64 u; } a = {PT(s)->x}, b = {PT(s)->y};
    return a.u * 31 ^ (b.u + 0x9E3779B97F4A7C15ull);
}
static void pt_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeDouble:forKey:", PT(s)->x, cx_str("x"));
    MSG(void, coder, "encodeDouble:forKey:", PT(s)->y, cx_str("y"));
    if (is(s, &VNDetectedPoint_c)) MSG(void, coder, "encodeDouble:forKey:", (double)PT(s)->conf, cx_str("confidence"));
    if (is(s, &VNRecognizedPoint_c) && PT(s)->ident) MSG(void, coder, "encodeObject:forKey:", PT(s)->ident, cx_str("identifier"));
}
static id pt_decode(id s, SEL c, id coder) {
    (void)c;
    PT(s)->x = MSG(double, coder, "decodeDoubleForKey:", cx_str("x"));
    PT(s)->y = MSG(double, coder, "decodeDoubleForKey:", cx_str("y"));
    PT(s)->conf = 1;
    if (is(s, &VNDetectedPoint_c)) PT(s)->conf = (float)MSG(double, coder, "decodeDoubleForKey:", cx_str("confidence"));
    if (is(s, &VNRecognizedPoint_c)) PT(s)->ident = retn(MSG(id, coder, "decodeObjectForKey:", cx_str("identifier")));
    return s;
}
static void pt_dealloc(id s, SEL c) { (void)c; if (PT(s)->ident) objc_release(PT(s)->ident); PT(s)->ident = 0; }

/* ================================================================ VNVector */
typedef struct { cx_class_t *isa; double x, y; } vnvec_t;
#define VE(o) ((vnvec_t *)(o))
static id vec_make(double x, double y) {
    vnvec_t *v = (vnvec_t *)cx_alloc_instance(&VNVector_c);
    v->x = x; v->y = y;
    return objc_autorelease((id)v);
}
static id vec_init_xy(id s, SEL c, double x, double y) { (void)c; VE(s)->x = x; VE(s)->y = y; return s; }
static id vec_init(id s, SEL c) { return vec_init_xy(s, c, 0, 0); }
static id vec_init_polar(id s, SEL c, double r, double th) { return vec_init_xy(s, c, r * cos(th), r * sin(th)); }
static id vec_init_ht(id s, SEL c, id head, id tail) {
    /* vetor da cauda até a cabeça */
    double hx = head ? PT(head)->x : 0, hy = head ? PT(head)->y : 0, tx = tail ? PT(tail)->x : 0, ty = tail ? PT(tail)->y : 0;
    return vec_init_xy(s, c, hx - tx, hy - ty);
}
static double vec_x(id s, SEL c) { (void)c; return VE(s)->x; }
static double vec_y(id s, SEL c) { (void)c; return VE(s)->y; }
static double vec_len(id s, SEL c) { (void)c; return sqrt(VE(s)->x * VE(s)->x + VE(s)->y * VE(s)->y); }
static double vec_len2(id s, SEL c) { (void)c; return VE(s)->x * VE(s)->x + VE(s)->y * VE(s)->y; }
static double vec_theta(id s, SEL c) {
    (void)c;
    if (VE(s)->x == 0 && VE(s)->y == 0) return __builtin_nan("");   /* o zeroVector não tem ângulo */
    return atan2(VE(s)->y, VE(s)->x);
}
static id vec_zero_c(id k, SEL c) { (void)k; (void)c; return vec_make(0, 0); }
static id vec_unit_c(id k, SEL c, id v) {
    (void)k; (void)c;
    if (!v) return vec_make(0, 0);
    double l = sqrt(VE(v)->x * VE(v)->x + VE(v)->y * VE(v)->y);
    return l > 0 ? vec_make(VE(v)->x / l, VE(v)->y / l) : vec_make(0, 0);
}
static id vec_mul_c(id k, SEL c, id v, double s) { (void)k; (void)c; return v ? vec_make(VE(v)->x * s, VE(v)->y * s) : vec_make(0, 0); }
static id vec_add_c(id k, SEL c, id a, id b) {
    (void)k; (void)c;
    return vec_make((a ? VE(a)->x : 0) + (b ? VE(b)->x : 0), (a ? VE(a)->y : 0) + (b ? VE(b)->y : 0));
}
/* v = v2 - v1 */
static id vec_sub_c(id k, SEL c, id v1, id v2) {
    (void)k; (void)c;
    return vec_make((v2 ? VE(v2)->x : 0) - (v1 ? VE(v1)->x : 0), (v2 ? VE(v2)->y : 0) - (v1 ? VE(v1)->y : 0));
}
static double vec_dot_c(id k, SEL c, id a, id b) { (void)k; (void)c; return a && b ? VE(a)->x * VE(b)->x + VE(a)->y * VE(b)->y : 0; }
static BOOL vec_equal(id s, SEL c, id o) { (void)c; return o == s || (is(o, &VNVector_c) && VE(o)->x == VE(s)->x && VE(o)->y == VE(s)->y); }
static u64 vec_hash(id s, SEL c) { return pt_hash(s, c); }        /* mesmo layout (isa, x, y) */
static void vec_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeDouble:forKey:", VE(s)->x, cx_str("x"));
    MSG(void, coder, "encodeDouble:forKey:", VE(s)->y, cx_str("y"));
}
static id vec_decode(id s, SEL c, id coder) {
    (void)c;
    VE(s)->x = MSG(double, coder, "decodeDoubleForKey:", cx_str("x"));
    VE(s)->y = MSG(double, coder, "decodeDoubleForKey:", cx_str("y"));
    return s;
}
static id pt_apply_c(id k, SEL c, id v, id p) {
    (void)k; (void)c;
    return cx_vn_point_new((p ? PT(p)->x : 0) + (v ? VE(v)->x : 0), (p ? PT(p)->y : 0) + (v ? VE(v)->y : 0));
}

/* ================================================================ VNCircle */
typedef struct { cx_class_t *isa; id center; double r; } vncirc_t;
#define CI(o) ((vncirc_t *)(o))
static id circ_make(double x, double y, double r) {
    vncirc_t *k = (vncirc_t *)cx_alloc_instance(&VNCircle_c);
    k->center = objc_retain(cx_vn_point_new(x, y)); k->r = r;
    return objc_autorelease((id)k);
}
static id circ_init_r(id s, SEL c, id center, double r) {
    (void)c;
    CI(s)->center = center ? objc_retain(center) : objc_retain(cx_vn_point_new(0, 0));
    CI(s)->r = r;
    return s;
}
static id circ_init_d(id s, SEL c, id center, double d) { return circ_init_r(s, c, center, d / 2); }
static id circ_init(id s, SEL c) { return circ_init_r(s, c, 0, 0); }
static id circ_zero_c(id k, SEL c) { (void)k; (void)c; return circ_make(0, 0, 0); }
static id circ_center(id s, SEL c) { (void)c; return CI(s)->center; }
static double circ_radius(id s, SEL c) { (void)c; return CI(s)->r; }
static double circ_diameter(id s, SEL c) { (void)c; return 2 * CI(s)->r; }
static double circ_dist(id s, id p) {
    double dx = PT(p)->x - PT(CI(s)->center)->x, dy = PT(p)->y - PT(CI(s)->center)->y;
    return sqrt(dx * dx + dy * dy);
}
static BOOL circ_contains(id s, SEL c, id p) { (void)c; return p && circ_dist(s, p) <= CI(s)->r; }
/* anel [raio - largura/2, raio + largura/2] */
static BOOL circ_ring(id s, SEL c, id p, double width) {
    (void)c;
    if (!p) return NO;
    double d = circ_dist(s, p);
    return d >= CI(s)->r - width / 2 && d <= CI(s)->r + width / 2;
}
static BOOL circ_equal(id s, SEL c, id o) {
    (void)c;
    return o == s || (is(o, &VNCircle_c) && CI(o)->r == CI(s)->r && pt_equal(CI(s)->center, 0, CI(o)->center));
}
static u64 circ_hash(id s, SEL c) { union { double d; u64 u; } r = {CI(s)->r}; return pt_hash(CI(s)->center, c) ^ r.u; }
static void circ_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", CI(s)->center, cx_str("center"));
    MSG(void, coder, "encodeDouble:forKey:", CI(s)->r, cx_str("radius"));
}
static id circ_decode(id s, SEL c, id coder) {
    id ctr = MSG(id, coder, "decodeObjectForKey:", cx_str("center"));
    return circ_init_r(s, c, is(ctr, &VNPoint_c) ? ctr : 0, MSG(double, coder, "decodeDoubleForKey:", cx_str("radius")));
}
static void circ_dealloc(id s, SEL c) { (void)c; if (CI(s)->center) objc_release(CI(s)->center); CI(s)->center = 0; }

/* ================================================================ VNPoint3D, VNRecognizedPoint3D, VNHumanBodyRecognizedPoint3D */
typedef struct { cx_class_t *isa; float pos[16], local[16]; id ident, parent; } vnpt3_t;
#define P3(o) ((vnpt3_t *)(o))
static m44_t m44_of(const float *f) { m44_t m; for (int i = 0; i < 4; i++) m.c[i] = (vf4){f[4 * i], f[4 * i + 1], f[4 * i + 2], f[4 * i + 3]}; return m; }
static void m44_put(float *f, m44_t m) { for (int i = 0; i < 4; i++) { f[4 * i] = m.c[i].x; f[4 * i + 1] = m.c[i].y; f[4 * i + 2] = m.c[i].z; f[4 * i + 3] = m.c[i].w; } }
static void m44_ident(float *f) { memset(f, 0, 16 * sizeof(float)); f[0] = f[5] = f[10] = f[15] = 1; }
static id p3_init_pos(id s, SEL c, m44_t m) { (void)c; m44_put(P3(s)->pos, m); m44_ident(P3(s)->local); return s; }
static id p3_init(id s, SEL c) { (void)c; m44_ident(P3(s)->pos); m44_ident(P3(s)->local); return s; }
static m44_t p3_pos(id s, SEL c) { (void)c; return m44_of(P3(s)->pos); }
static m44_t p3_local(id s, SEL c) { (void)c; return m44_of(P3(s)->local); }
static id p3_ident(id s, SEL c) { (void)c; return P3(s)->ident; }
static id p3_parent(id s, SEL c) { (void)c; return P3(s)->parent; }
static void p3_encode(id s, SEL c, id coder) {
    (void)c;
    for (int i = 0; i < 16; i++) {
        char k[8] = {'p', (char)('a' + i), 0};
        MSG(void, coder, "encodeDouble:forKey:", (double)P3(s)->pos[i], cx_str(k));
    }
    if (P3(s)->ident) MSG(void, coder, "encodeObject:forKey:", P3(s)->ident, cx_str("identifier"));
}
static id p3_decode(id s, SEL c, id coder) {
    (void)c;
    for (int i = 0; i < 16; i++) {
        char k[8] = {'p', (char)('a' + i), 0};
        P3(s)->pos[i] = (float)MSG(double, coder, "decodeDoubleForKey:", cx_str(k));
    }
    m44_ident(P3(s)->local);
    P3(s)->ident = retn(MSG(id, coder, "decodeObjectForKey:", cx_str("identifier")));
    return s;
}
static void p3_dealloc(id s, SEL c) {
    (void)c;
    if (P3(s)->ident) objc_release(P3(s)->ident);
    if (P3(s)->parent) objc_release(P3(s)->parent);
    P3(s)->ident = P3(s)->parent = 0;
}

/* ================================================================ VNGeometryUtils */
/* pontos do contorno com x * aspectRatio (forma geométrica correta); devolve a quantidade */
static int contour_pts(id ct, float **out, float *aspect) {
    *out = 0;
    if (!ct || !cx_responds(object_getClass(ct), sel_registerName("normalizedPoints"))) return -1;
    i64 n = MSG0(i64, ct, "pointCount");
    const float *p = MSG0(const float *, ct, "normalizedPoints");
    float ar = MSG0(float, ct, "aspectRatio");
    if (!(ar > 0)) ar = 1;
    *aspect = ar;
    if (n <= 0 || !p) return 0;
    float *q = malloc(sizeof(float) * 2 * (size_t)n);
    if (!q) return -1;
    for (i64 i = 0; i < n; i++) { q[2 * i] = p[2 * i] * ar; q[2 * i + 1] = p[2 * i + 1]; }
    *out = q;
    return (int)n;
}
static id circle_of(const float *xy, int n, float aspect, id *err) {
    double cx, cy, r;
    if (n <= 0 || vc_min_circle(xy, n, &cx, &cy, &r)) { seterr(err, 14 /* VNErrorInvalidArgument */, "Não há pontos para o círculo."); return 0; }
    if (err) *err = 0;
    return circ_make(cx / aspect, cy, r);
}
static id gu_circle_contour(id k, SEL c, id ct, id *err) {
    (void)k; (void)c;
    float *p, ar = 1;
    int n = contour_pts(ct, &p, &ar);
    if (n < 0) { seterr(err, 14, "O contorno não é um VNContour."); return 0; }
    id r = circle_of(p, n, ar, err);
    free(p);
    return r;
}
static id gu_circle_points(id k, SEL c, id pts, id *err) {
    (void)k; (void)c;
    u64 n = pts ? MSG0(u64, pts, "count") : 0;
    float *p = n ? malloc(sizeof(float) * 2 * n) : 0;
    int m = 0;
    for (u64 i = 0; p && i < n; i++) {
        id q = MSG(id, pts, "objectAtIndex:", i);
        if (!is(q, &VNPoint_c)) continue;
        p[2 * m] = (float)PT(q)->x; p[2 * m + 1] = (float)PT(q)->y; m++;
    }
    id r = circle_of(p, m, 1, err);
    free(p);
    return r;
}
static id gu_circle_simd(id k, SEL c, const float *pts, i64 n, id *err) {
    (void)k; (void)c;
    if (!pts || n <= 0) { seterr(err, 14, "Não há pontos para o círculo."); return 0; }
    return circle_of(pts, (int)n, 1, err);
}
static BOOL gu_area(id k, SEL c, double *area, id ct, BOOL oriented, id *err) {
    (void)k; (void)c;
    float *p, ar = 1;
    int n = contour_pts(ct, &p, &ar);
    if (n < 0 || !area) { free(p); seterr(err, 14, "Argumento inválido para a área."); return NO; }
    double s = 0;
    for (int i = 0; i < n; i++) {                                   /* Gauss: positivo no sentido anti-horário */
        int j = (i + 1) % n;
        s += (double)p[2 * i] * p[2 * j + 1] - (double)p[2 * j] * p[2 * i + 1];
    }
    free(p);
    s /= 2;
    *area = oriented ? s : fabs(s);
    if (err) *err = 0;
    return YES;
}
static BOOL gu_perimeter(id k, SEL c, double *per, id ct, id *err) {
    (void)k; (void)c;
    float *p, ar = 1;
    int n = contour_pts(ct, &p, &ar);
    if (n < 0 || !per) { free(p); seterr(err, 14, "Argumento inválido para o perímetro."); return NO; }
    double s = 0;
    for (int i = 0; i < n && n > 1; i++) {
        int j = (i + 1) % n;
        double dx = p[2 * j] - p[2 * i], dy = p[2 * j + 1] - p[2 * i + 1];
        s += sqrt(dx * dx + dy * dy);
    }
    free(p);
    *per = s;
    if (err) *err = 0;
    return YES;
}

/* ================================================================ observações: estado depois do VNObservation */
unsigned cx_vision_obs_size(void);
unsigned cx_vision_more_obs_size(void);
void cx_vision_obs_set_conf(id o, float c);
void cx_vision_obs_set_uuid(id o, id uuid);
typedef struct {
    id ident, labels, fvalue, fname;                                /* classificação, objeto reconhecido, CoreML */
    double angle;                                                   /* horizonte */
    float warp[9];                                                  /* homografia (colunas) */
    id detected, projected; float coef[3]; double mradius; cmr_t range;   /* trajetória */
    int pkind, n; id *keys, *pts;                                   /* pontos (2D ou 3D) */
    i64 chirality, hest; float cam[16]; float bheight;              /* mão, corpo 3D */
    void *mask; int ninst;                                          /* instâncias */
    BOOL utility; float score;                                      /* estética */
} gx_t;
static gx_t *GX(id o) {
    unsigned off = cx_vision_obs_size();
    if (is(o, &VNImageAlignmentObservation_c)) off += cx_vision_more_obs_size();
    return (gx_t *)((u8 *)o + off);
}
static id obs_make(cx_class_t *k) {
    typedef struct { double x, y, w, h; } rc_t;
    extern id cx_vision_obs_new_rc(cx_class_t *k, rc_t box) __asm__("cx_vision_obs_new");
    rc_t all = {0, 0, 1, 1};
    return cx_vision_obs_new_rc(k, all);
}

/* classificação e objetos reconhecidos */
static id cl_ident(id s, SEL c) { (void)c; return GX(s)->ident ? GX(s)->ident : cx_str(""); }
static BOOL cl_no(id s, SEL c) { (void)s; (void)c; return NO; }
static BOOL cl_no_ff(id s, SEL c, double a, double b) { (void)s; (void)c; (void)a; (void)b; return NO; }   /* sem curva de precisão e revocação */
static id ro_labels(id s, SEL c) { (void)c; return GX(s)->labels ? GX(s)->labels : MSG0(id, cls("NSArray"), "array"); }
static id fv_value(id s, SEL c) { (void)c; return GX(s)->fvalue; }
static id fv_name(id s, SEL c) { (void)c; return GX(s)->fname ? GX(s)->fname : cx_str(""); }

/* horizonte */
id cx_vn_horizon_new(double angle, float conf) {
    id o = obs_make(&VNHorizonObservation_c);
    GX(o)->angle = angle;
    cx_vision_obs_set_conf(o, conf);
    return o;
}
static double hz_angle(id s, SEL c) { (void)c; return GX(s)->angle; }
/* a transformação que nivela a imagem: rotação de -ângulo */
static aff_t hz_transform(id s, SEL c) {
    (void)c;
    double a = -GX(s)->angle;
    aff_t t = {cos(a), sin(a), -sin(a), cos(a), 0, 0};
    return t;
}
/* a mesma rotação em torno do centro da imagem, em pixels */
static aff_t hz_transform_wh(id s, SEL c, size_t w, size_t h) {
    aff_t t = hz_transform(s, c);
    double cx = w / 2.0, cy = h / 2.0;
    t.tx = cx - (t.a * cx + t.c * cy);
    t.ty = cy - (t.b * cx + t.d * cy);
    return t;
}

/* homografia */
id cx_vn_homography_new(const float cols[9]) {
    id o = obs_make(&VNImageHomographicAlignmentObservation_c);
    memcpy(GX(o)->warp, cols, sizeof(GX(o)->warp));
    return o;
}
static m33_t ho_warp(id s, SEL c) {
    (void)c;
    const float *w = GX(s)->warp;
    m33_t m;
    for (int i = 0; i < 3; i++) m.c[i] = (vf3){w[3 * i], w[3 * i + 1], w[3 * i + 2]};
    return m;
}

/* trajetória */
id cx_vn_trajectory_new(id detected, id projected, const float coef[3], double radius, id uuid, float conf, const void *range) {
    id o = obs_make(&VNTrajectoryObservation_c);
    gx_t *g = GX(o);
    g->detected = retn(detected); g->projected = retn(projected);
    memcpy(g->coef, coef, sizeof(g->coef));
    g->mradius = radius;
    if (range) memcpy(&g->range, range, sizeof(g->range));
    cx_vision_obs_set_conf(o, conf);
    if (uuid) cx_vision_obs_set_uuid(o, uuid);                      /* a mesma trajetória mantém o uuid entre quadros */
    return o;
}
static id tj_detected(id s, SEL c) { (void)c; return GX(s)->detected ? GX(s)->detected : MSG0(id, cls("NSArray"), "array"); }
static id tj_projected(id s, SEL c) { (void)c; return GX(s)->projected ? GX(s)->projected : MSG0(id, cls("NSArray"), "array"); }
static vf3 tj_coef(id s, SEL c) { (void)c; vf3 v = {GX(s)->coef[0], GX(s)->coef[1], GX(s)->coef[2]}; return v; }
static double tj_radius(id s, SEL c) { (void)c; return GX(s)->mradius; }
static cmr_t tj_range(id s, SEL c) { (void)c; return GX(s)->range; }

/* estética */
static BOOL ae_utility(id s, SEL c) { (void)c; return GX(s)->utility; }
static float ae_score(id s, SEL c) { (void)c; return GX(s)->score; }

/* ================================================================ pontos reconhecidos e poses */
enum { PK_GEN = 0, PK_BODY, PK_HAND, PK_ANIMAL, PK_BODY3D };
typedef const void *const *kref;                                   /* endereço de uma constante */
#define R(x) &x
static kref body_joints[] = {
    R(VNHumanBodyPoseObservationJointNameNose), R(VNHumanBodyPoseObservationJointNameLeftEye), R(VNHumanBodyPoseObservationJointNameRightEye),
    R(VNHumanBodyPoseObservationJointNameLeftEar), R(VNHumanBodyPoseObservationJointNameRightEar), R(VNHumanBodyPoseObservationJointNameLeftShoulder),
    R(VNHumanBodyPoseObservationJointNameRightShoulder), R(VNHumanBodyPoseObservationJointNameNeck), R(VNHumanBodyPoseObservationJointNameLeftElbow),
    R(VNHumanBodyPoseObservationJointNameRightElbow), R(VNHumanBodyPoseObservationJointNameLeftWrist), R(VNHumanBodyPoseObservationJointNameRightWrist),
    R(VNHumanBodyPoseObservationJointNameLeftHip), R(VNHumanBodyPoseObservationJointNameRightHip), R(VNHumanBodyPoseObservationJointNameRoot),
    R(VNHumanBodyPoseObservationJointNameLeftKnee), R(VNHumanBodyPoseObservationJointNameRightKnee), R(VNHumanBodyPoseObservationJointNameLeftAnkle),
    R(VNHumanBodyPoseObservationJointNameRightAnkle), 0};
static kref hand_joints[] = {
    R(VNHumanHandPoseObservationJointNameWrist), R(VNHumanHandPoseObservationJointNameThumbCMC), R(VNHumanHandPoseObservationJointNameThumbMP),
    R(VNHumanHandPoseObservationJointNameThumbIP), R(VNHumanHandPoseObservationJointNameThumbTip), R(VNHumanHandPoseObservationJointNameIndexMCP),
    R(VNHumanHandPoseObservationJointNameIndexPIP), R(VNHumanHandPoseObservationJointNameIndexDIP), R(VNHumanHandPoseObservationJointNameIndexTip),
    R(VNHumanHandPoseObservationJointNameMiddleMCP), R(VNHumanHandPoseObservationJointNameMiddlePIP), R(VNHumanHandPoseObservationJointNameMiddleDIP),
    R(VNHumanHandPoseObservationJointNameMiddleTip), R(VNHumanHandPoseObservationJointNameRingMCP), R(VNHumanHandPoseObservationJointNameRingPIP),
    R(VNHumanHandPoseObservationJointNameRingDIP), R(VNHumanHandPoseObservationJointNameRingTip), R(VNHumanHandPoseObservationJointNameLittleMCP),
    R(VNHumanHandPoseObservationJointNameLittlePIP), R(VNHumanHandPoseObservationJointNameLittleDIP), R(VNHumanHandPoseObservationJointNameLittleTip), 0};
static kref animal_joints[] = {
    R(VNAnimalBodyPoseObservationJointNameLeftEarTop), R(VNAnimalBodyPoseObservationJointNameRightEarTop), R(VNAnimalBodyPoseObservationJointNameLeftEarMiddle),
    R(VNAnimalBodyPoseObservationJointNameRightEarMiddle), R(VNAnimalBodyPoseObservationJointNameLeftEarBottom), R(VNAnimalBodyPoseObservationJointNameRightEarBottom),
    R(VNAnimalBodyPoseObservationJointNameLeftEye), R(VNAnimalBodyPoseObservationJointNameRightEye), R(VNAnimalBodyPoseObservationJointNameNose),
    R(VNAnimalBodyPoseObservationJointNameNeck), R(VNAnimalBodyPoseObservationJointNameLeftFrontElbow), R(VNAnimalBodyPoseObservationJointNameRightFrontElbow),
    R(VNAnimalBodyPoseObservationJointNameLeftFrontKnee), R(VNAnimalBodyPoseObservationJointNameRightFrontKnee), R(VNAnimalBodyPoseObservationJointNameLeftFrontPaw),
    R(VNAnimalBodyPoseObservationJointNameRightFrontPaw), R(VNAnimalBodyPoseObservationJointNameLeftBackElbow), R(VNAnimalBodyPoseObservationJointNameRightBackElbow),
    R(VNAnimalBodyPoseObservationJointNameLeftBackKnee), R(VNAnimalBodyPoseObservationJointNameRightBackKnee), R(VNAnimalBodyPoseObservationJointNameLeftBackPaw),
    R(VNAnimalBodyPoseObservationJointNameRightBackPaw), R(VNAnimalBodyPoseObservationJointNameTailTop), R(VNAnimalBodyPoseObservationJointNameTailMiddle),
    R(VNAnimalBodyPoseObservationJointNameTailBottom), 0};
static kref body3d_joints[] = {
    R(VNHumanBodyPose3DObservationJointNameRoot), R(VNHumanBodyPose3DObservationJointNameRightHip), R(VNHumanBodyPose3DObservationJointNameRightKnee),
    R(VNHumanBodyPose3DObservationJointNameRightAnkle), R(VNHumanBodyPose3DObservationJointNameLeftHip), R(VNHumanBodyPose3DObservationJointNameLeftKnee),
    R(VNHumanBodyPose3DObservationJointNameLeftAnkle), R(VNHumanBodyPose3DObservationJointNameSpine), R(VNHumanBodyPose3DObservationJointNameCenterShoulder),
    R(VNHumanBodyPose3DObservationJointNameCenterHead), R(VNHumanBodyPose3DObservationJointNameTopHead), R(VNHumanBodyPose3DObservationJointNameLeftShoulder),
    R(VNHumanBodyPose3DObservationJointNameLeftElbow), R(VNHumanBodyPose3DObservationJointNameLeftWrist), R(VNHumanBodyPose3DObservationJointNameRightShoulder),
    R(VNHumanBodyPose3DObservationJointNameRightElbow), R(VNHumanBodyPose3DObservationJointNameRightWrist), 0};
/* pai de cada articulação 3D, na ordem de body3d_joints (-1 = raiz) */
static const int body3d_parent[] = {-1, 0, 1, 2, 0, 4, 5, 0, 7, 8, 9, 8, 11, 12, 8, 14, 15};

/* grupos: nome do grupo e índices na tabela de articulações (-1 termina) */
typedef struct { kref name; int j[12]; } grp_t;
static const grp_t body_groups[] = {
    {R(VNHumanBodyPoseObservationJointsGroupNameFace), {0, 1, 2, 3, 4, -1}},
    {R(VNHumanBodyPoseObservationJointsGroupNameTorso), {5, 6, 7, 12, 13, 14, -1}},
    {R(VNHumanBodyPoseObservationJointsGroupNameLeftArm), {5, 8, 10, -1}},
    {R(VNHumanBodyPoseObservationJointsGroupNameRightArm), {6, 9, 11, -1}},
    {R(VNHumanBodyPoseObservationJointsGroupNameLeftLeg), {12, 15, 17, -1}},
    {R(VNHumanBodyPoseObservationJointsGroupNameRightLeg), {13, 16, 18, -1}},
    {0, {-1}}};
static const grp_t hand_groups[] = {
    {R(VNHumanHandPoseObservationJointsGroupNameThumb), {1, 2, 3, 4, -1}},
    {R(VNHumanHandPoseObservationJointsGroupNameIndexFinger), {5, 6, 7, 8, -1}},
    {R(VNHumanHandPoseObservationJointsGroupNameMiddleFinger), {9, 10, 11, 12, -1}},
    {R(VNHumanHandPoseObservationJointsGroupNameRingFinger), {13, 14, 15, 16, -1}},
    {R(VNHumanHandPoseObservationJointsGroupNameLittleFinger), {17, 18, 19, 20, -1}},
    {0, {-1}}};
static const grp_t animal_groups[] = {
    {R(VNAnimalBodyPoseObservationJointsGroupNameHead), {0, 1, 2, 3, 4, 5, 6, 7, 8, -1}},
    {R(VNAnimalBodyPoseObservationJointsGroupNameTrunk), {9, -1}},
    {R(VNAnimalBodyPoseObservationJointsGroupNameForelegs), {10, 11, 12, 13, 14, 15, -1}},
    {R(VNAnimalBodyPoseObservationJointsGroupNameHindlegs), {16, 17, 18, 19, 20, 21, -1}},
    {R(VNAnimalBodyPoseObservationJointsGroupNameTail), {22, 23, 24, -1}},
    {0, {-1}}};
static const grp_t body3d_groups[] = {
    {R(VNHumanBodyPose3DObservationJointsGroupNameHead), {9, 10, -1}},
    {R(VNHumanBodyPose3DObservationJointsGroupNameTorso), {11, 8, 14, 7, 0, 4, 1, -1}},
    {R(VNHumanBodyPose3DObservationJointsGroupNameLeftArm), {11, 12, 13, -1}},
    {R(VNHumanBodyPose3DObservationJointsGroupNameRightArm), {14, 15, 16, -1}},
    {R(VNHumanBodyPose3DObservationJointsGroupNameLeftLeg), {4, 5, 6, -1}},
    {R(VNHumanBodyPose3DObservationJointsGroupNameRightLeg), {1, 2, 3, -1}},
    {0, {-1}}};
static kref *joints_of(int k) { return k == PK_BODY ? body_joints : k == PK_HAND ? hand_joints : k == PK_ANIMAL ? animal_joints : k == PK_BODY3D ? body3d_joints : 0; }
static const grp_t *groups_of(int k) { return k == PK_BODY ? body_groups : k == PK_HAND ? hand_groups : k == PK_ANIMAL ? animal_groups : k == PK_BODY3D ? body3d_groups : 0; }
static id arr_of_refs(kref *t) {
    id a = marr();
    for (int i = 0; t && t[i]; i++) MSG(void, a, "addObject:", (id)*t[i]);
    return a;
}
static id group_names(int k) {
    id a = marr();
    const grp_t *g = groups_of(k);
    for (int i = 0; g && g[i].name; i++) MSG(void, a, "addObject:", (id)*g[i].name);
    if (g) MSG(void, a, "addObject:", (id)VNRecognizedPointGroupKeyAll);
    return a;
}
/* listas públicas para os pedidos de pose (vision_req2.c) */
id cx_vn_joint_names(int kind) { return arr_of_refs(joints_of(kind)); }
id cx_vn_group_names(int kind) { return group_names(kind); }
static int kind_of_obs(id s) {
    if (is(s, &VNHumanBodyPoseObservation_c)) return PK_BODY;
    if (is(s, &VNHumanHandPoseObservation_c)) return PK_HAND;
    if (is(s, &VNAnimalBodyPoseObservation_c)) return PK_ANIMAL;
    if (is(s, &VNHumanBodyPose3DObservation_c)) return PK_BODY3D;
    return GX(s)->pkind;
}
static int pt_index(id s, id key) { gx_t *g = GX(s); for (int i = 0; i < g->n; i++) if (streq(g->keys[i], key)) return i; return -1; }
static id po_keys(id s, SEL c) {
    (void)c;
    gx_t *g = GX(s);
    id a = marr();
    for (int i = 0; i < g->n; i++) MSG(void, a, "addObject:", g->keys[i]);
    return a;
}
static id po_group_keys(id s, SEL c) {
    (void)c;
    int k = kind_of_obs(s);
    if (k != PK_GEN) return group_names(k);
    return MSG(id, cls("NSArray"), "arrayWithObject:", (id)VNRecognizedPointGroupKeyAll);
}
static id po_point(id s, SEL c, id key, id *err) {
    (void)c;
    int i = pt_index(s, key);
    if (i < 0) { seterr(err, 14, "Esse ponto não está na observação."); return 0; }
    if (err) *err = 0;
    return GX(s)->pts[i];
}
static id po_group(id s, SEL c, id gkey, id *err) {
    (void)c;
    gx_t *g = GX(s);
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    if (streq(gkey, (id)VNRecognizedPointGroupKeyAll)) {
        for (int i = 0; i < g->n; i++) MSG(void, d, "setObject:forKey:", g->pts[i], g->keys[i]);
        if (err) *err = 0;
        return d;
    }
    const grp_t *gr = groups_of(kind_of_obs(s));
    kref *jt = joints_of(kind_of_obs(s));
    for (int i = 0; gr && gr[i].name; i++) {
        if (!streq(gkey, (id)*gr[i].name)) continue;
        for (int k = 0; gr[i].j[k] >= 0; k++) {
            int at = pt_index(s, (id)*jt[gr[i].j[k]]);
            if (at >= 0) MSG(void, d, "setObject:forKey:", g->pts[at], g->keys[at]);
        }
        if (err) *err = 0;
        return d;
    }
    seterr(err, 14, "Grupo de pontos desconhecido.");
    return 0;
}
/* MLMultiArray do CoreML não tem armazenamento no mOS (coreml.c): o método falha com o erro documentado */
static id po_multiarray(id s, SEL c, id *err) { (void)s; (void)c; seterr(err, 3 /* VNErrorOperationFailed */, "MLMultiArray não está disponível."); return 0; }
static i64 hand_chirality(id s, SEL c) { (void)c; return GX(s)->chirality; }
/* .cxx_destruct (o runtime chama o de cada classe da cadeia, e o -dealloc do NSObject continua valendo) */
static void gx_destruct(id s, SEL c) {
    (void)c;
    gx_t *g = GX(s);
    for (int i = 0; i < g->n; i++) { if (g->keys[i]) objc_release(g->keys[i]); if (g->pts[i]) objc_release(g->pts[i]); }
    free(g->keys); free(g->pts);
    g->keys = g->pts = 0; g->n = 0;
    id *ids[] = {&g->ident, &g->labels, &g->fvalue, &g->fname, &g->detected, &g->projected};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) if (*ids[i]) { objc_release(*ids[i]); *ids[i] = 0; }
    if (g->mask) { CVPixelBufferRelease(g->mask); g->mask = 0; }
}
/* corpo 3D */
static i64 b3_hest(id s, SEL c) { (void)c; return GX(s)->hest; }
static m44_t b3_cam(id s, SEL c) {
    (void)c;
    float z[16] = {0};
    int any = 0;
    for (int i = 0; i < 16; i++) if (GX(s)->cam[i] != 0) any = 1;
    if (!any) m44_ident(z); else memcpy(z, GX(s)->cam, sizeof(z));
    return m44_of(z);
}
static float b3_height(id s, SEL c) { (void)c; return GX(s)->bheight > 0 ? GX(s)->bheight : 1.8f; }   /* altura de referência */
static id b3_parent(id s, SEL c, id joint) {
    (void)s; (void)c;
    for (int i = 0; body3d_joints[i]; i++)
        if (streq(joint, (id)*body3d_joints[i])) return body3d_parent[i] >= 0 ? (id)*body3d_joints[body3d_parent[i]] : 0;
    return 0;
}
/* projeção no plano da imagem: x e y da translação do ponto (já normalizados pelo produtor) */
static id b3_image_point(id s, SEL c, id joint, id *err) {
    id p = po_point(s, c, joint, err);
    if (!p) return 0;
    return cx_vn_point_new(P3(p)->pos[12], P3(p)->pos[13]);
}
static BOOL b3_cam_rel(id s, SEL c, m44_t *out, id joint, id *err) {
    id p = po_point(s, c, joint, err);
    if (!p || !out) { if (!out) seterr(err, 14, "Saída nula."); return NO; }
    /* posição relativa à câmera = origem da câmera aplicada à posição do modelo */
    m44_t cam = b3_cam(s, c), pos = m44_of(P3(p)->pos), r;
    for (int col = 0; col < 4; col++) {
        vf4 v = pos.c[col];
        r.c[col] = cam.c[0] * v.x + cam.c[1] * v.y + cam.c[2] * v.z + cam.c[3] * v.w;
    }
    *out = r;
    return YES;
}

/* ================================================================ VNInstanceMaskObservation */
static void free_ctx(void *ctx, const void *b) { (void)b; free(ctx); }
id cx_vn_instance_mask_new(void *pb, int n) {
    id o = obs_make(&VNInstanceMaskObservation_c);
    GX(o)->mask = pb; GX(o)->ninst = n;
    return o;
}
static void *im_mask(id s, SEL c) { (void)c; return GX(s)->mask; }
static id im_all(id s, SEL c) {
    (void)c;
    id set = MSG0(id, cls("NSMutableIndexSet"), "indexSet");
    for (int i = 1; i <= GX(s)->ninst; i++) MSG(void, set, "addIndex:", (u64)i);
    return set;
}
/* máscara float (L00f) das instâncias pedidas, numa grade w x h amostrada da máscara de instâncias */
static void *mask_for(id s, id inst, int ow, int oh, id *err) {
    void *pb = GX(s)->mask;
    if (!pb) { seterr(err, 3, "Observação sem máscara."); return 0; }
    int mw = (int)CVPixelBufferGetWidth(pb), mh = (int)CVPixelBufferGetHeight(pb);
    if (ow <= 0) { ow = mw; oh = mh; }
    u8 want[256] = {0};
    int any = 0;
    for (int i = 1; i <= GX(s)->ninst && i < 256; i++) if (inst && MSG(BOOL, inst, "containsIndex:", (u64)i)) { want[i] = 1; any = 1; }
    if (inst && MSG(BOOL, inst, "containsIndex:", (u64)0)) { want[0] = 1; any = 1; }   /* 0 = fundo */
    if (!any) { seterr(err, 14, "Nenhuma instância válida no conjunto."); return 0; }
    float *f = malloc(sizeof(float) * (size_t)ow * oh);
    if (!f) { seterr(err, 10 /* VNErrorOutOfMemory */, "Sem memória para a máscara."); return 0; }
    CVPixelBufferLockBaseAddress(pb, 1);
    const u8 *m = CVPixelBufferGetBaseAddress(pb);
    u64 bpr = CVPixelBufferGetBytesPerRow(pb);
    for (int y = 0; y < oh; y++) {
        int sy = (int)((long)y * mh / oh);
        for (int x = 0; x < ow; x++) {
            int sx = (int)((long)x * mw / ow);
            f[y * ow + x] = m && want[m[sy * bpr + sx]] ? 1.0f : 0.0f;
        }
    }
    CVPixelBufferUnlockBaseAddress(pb, 1);
    void *out = 0;
    CVPixelBufferCreateWithBytes(0, (u64)ow, (u64)oh, 0x4C303066 /* 'L00f' */, f, (u64)ow * 4, free_ctx, f, 0, &out);
    if (!out) { free(f); seterr(err, 10, "Sem memória para a máscara."); return 0; }
    if (err) *err = 0;
    return out;                                                     /* CF_RETURNS_RETAINED */
}
static void *im_gen(id s, SEL c, id inst, id *err) { (void)c; return mask_for(s, inst, 0, 0, err); }
static void *im_scaled(id s, SEL c, id inst, id handler, id *err) {
    (void)c;
    extern int cx_vision_handler_luma(id h, const u8 **y, int *w, int *hh);
    const u8 *y; int w, h;
    if (cx_vision_handler_luma(handler, &y, &w, &h)) { seterr(err, 14, "O handler não tem imagem."); return 0; }
    return mask_for(s, inst, w, h, err);
}
/* o handler do mOS guarda só a luminância da imagem: devolve a luminância recortada pela máscara (OneComponent8) */
static void *im_masked(id s, SEL c, id inst, id handler, BOOL crop, id *err) {
    (void)c;
    extern int cx_vision_handler_luma(id h, const u8 **y, int *w, int *hh);
    const u8 *y; int w, h;
    if (cx_vision_handler_luma(handler, &y, &w, &h)) { seterr(err, 14, "O handler não tem imagem."); return 0; }
    void *mk = mask_for(s, inst, w, h, err);
    if (!mk) return 0;
    const float *m = CVPixelBufferGetBaseAddress(mk);
    int x0 = 0, y0 = 0, x1 = w - 1, y1 = h - 1;
    if (crop) {
        x0 = w; y0 = h; x1 = -1; y1 = -1;
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (m[j * w + i] > 0) {
            if (i < x0) x0 = i;
            if (i > x1) x1 = i;
            if (j < y0) y0 = j;
            if (j > y1) y1 = j;
        }
        if (x1 < x0) { CVPixelBufferRelease(mk); seterr(err, 14, "As instâncias estão vazias."); return 0; }
    }
    int ow = x1 - x0 + 1, oh = y1 - y0 + 1;
    u8 *d = malloc((size_t)ow * oh);
    if (!d) { CVPixelBufferRelease(mk); seterr(err, 10, "Sem memória."); return 0; }
    for (int j = 0; j < oh; j++) for (int i = 0; i < ow; i++) {
        int k = (y0 + j) * w + x0 + i;
        d[j * ow + i] = m[k] > 0 ? y[k] : 0;
    }
    CVPixelBufferRelease(mk);
    void *out = 0;
    CVPixelBufferCreateWithBytes(0, (u64)ow, (u64)oh, 0x4C303038 /* 'L008' */, d, (u64)ow, free_ctx, d, 0, &out);
    if (!out) { free(d); seterr(err, 10, "Sem memória."); return 0; }
    if (err) *err = 0;
    return out;
}

/* ================================================================ marcos do rosto */
typedef struct { cx_class_t *isa; u64 n; double *pts; double bx, by, bw, bh; id prec; i64 cls; float conf; } vnlmr_t;
typedef struct { cx_class_t *isa; float conf; id reg[13]; } vnlm_t;
#define LR(o) ((vnlmr_t *)(o))
#define LM(o) ((vnlm_t *)(o))
static u64 lr_count(id s, SEL c) { (void)c; return LR(s)->n; }
static const cgp_t *lr_points(id s, SEL c) { (void)c; return (const cgp_t *)LR(s)->pts; }
/* pontos em pixels de uma imagem do tamanho dado: o ponto é normalizado na caixa do rosto */
static const cgp_t *lr_points_in(id s, SEL c, cgs_t size) {
    (void)c;
    vnlmr_t *r = LR(s);
    if (!r->n || !r->pts) return 0;
    id buf = MSG(id, cls("NSMutableData"), "dataWithLength:", (u64)(r->n * sizeof(cgp_t)));
    cgp_t *o = MSG0(cgp_t *, buf, "mutableBytes");
    for (u64 i = 0; o && i < r->n; i++) {
        o[i].x = (r->bx + r->pts[2 * i] * r->bw) * size.w;
        o[i].y = (r->by + r->pts[2 * i + 1] * r->bh) * size.h;
    }
    return o;                                                       /* vive no pool de autorelease, como na Apple */
}
static id lr_prec(id s, SEL c) { (void)c; return LR(s)->prec; }
static i64 lr_class(id s, SEL c) { (void)c; return LR(s)->cls; }
static void lr_dealloc(id s, SEL c) { (void)c; free(LR(s)->pts); LR(s)->pts = 0; if (LR(s)->prec) objc_release(LR(s)->prec); LR(s)->prec = 0; }
static float lm_conf(id s, SEL c) { (void)c; return LM(s)->conf; }
static void lm_dealloc(id s, SEL c) { (void)c; for (int i = 0; i < 13; i++) if (LM(s)->reg[i]) { objc_release(LM(s)->reg[i]); LM(s)->reg[i] = 0; } }
#define LMR(name, i) static id lm_##name(id s, SEL c) { (void)c; return LM(s)->reg[i]; }
LMR(all, 0) LMR(contour, 1) LMR(leye, 2) LMR(reye, 3) LMR(lbrow, 4) LMR(rbrow, 5) LMR(nose, 6) LMR(crest, 7) LMR(median, 8)
LMR(outer, 9) LMR(inner, 10) LMR(lpupil, 11) LMR(rpupil, 12)

/* ================================================================ registro */
static void K(cx_class_t *k, cx_class_t *m, const char *name, cx_class_t *super, u32 size) { if (!cx_class_named(name)) cx_define_class(k, m, name, super, size); }
#define A(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
#define AC(k, s, f) cx_add_cmethod(&k##_c, s, (void *)(f))
void cx_vision_geom_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
    K(&VNPoint_c, &VNPoint_m, "VNPoint", ob, (u32)(sizeof(vnpt_t) - 8));
    A(VNPoint, "init", pt_init); A(VNPoint, "initWithX:y:", pt_init_xy); A(VNPoint, "initWithLocation:", pt_init_loc);
    A(VNPoint, "x", pt_x); A(VNPoint, "y", pt_y); A(VNPoint, "location", pt_loc); A(VNPoint, "distanceToPoint:", pt_dist_to);
    A(VNPoint, "copyWithZone:", self_copy); A(VNPoint, "isEqual:", pt_equal); A(VNPoint, "hash", pt_hash);
    A(VNPoint, "encodeWithCoder:", pt_encode); A(VNPoint, "initWithCoder:", pt_decode); A(VNPoint, ".cxx_destruct", pt_dealloc);
    AC(VNPoint, "zeroPoint", pt_zero_c); AC(VNPoint, "pointByApplyingVector:toPoint:", pt_apply_c);
    AC(VNPoint, "distanceBetweenPoint:point:", pt_dist_c); AC(VNPoint, "supportsSecureCoding", yes_c);
    K(&VNDetectedPoint_c, &VNDetectedPoint_m, "VNDetectedPoint", &VNPoint_c, 0);
    A(VNDetectedPoint, "confidence", pt_conf);
    K(&VNRecognizedPoint_c, &VNRecognizedPoint_m, "VNRecognizedPoint", &VNDetectedPoint_c, 0);
    A(VNRecognizedPoint, "identifier", pt_ident);

    K(&VNVector_c, &VNVector_m, "VNVector", ob, (u32)(sizeof(vnvec_t) - 8));
    A(VNVector, "init", vec_init); A(VNVector, "initWithXComponent:yComponent:", vec_init_xy); A(VNVector, "initWithR:theta:", vec_init_polar);
    A(VNVector, "initWithVectorHead:tail:", vec_init_ht); A(VNVector, "x", vec_x); A(VNVector, "y", vec_y);
    A(VNVector, "r", vec_len); A(VNVector, "theta", vec_theta); A(VNVector, "length", vec_len); A(VNVector, "squaredLength", vec_len2);
    A(VNVector, "copyWithZone:", self_copy); A(VNVector, "isEqual:", vec_equal); A(VNVector, "hash", vec_hash);
    A(VNVector, "encodeWithCoder:", vec_encode); A(VNVector, "initWithCoder:", vec_decode);
    AC(VNVector, "zeroVector", vec_zero_c); AC(VNVector, "unitVectorForVector:", vec_unit_c);
    AC(VNVector, "vectorByMultiplyingVector:byScalar:", vec_mul_c); AC(VNVector, "vectorByAddingVector:toVector:", vec_add_c);
    AC(VNVector, "vectorBySubtractingVector:fromVector:", vec_sub_c); AC(VNVector, "dotProductOfVector:vector:", vec_dot_c);
    AC(VNVector, "supportsSecureCoding", yes_c);

    K(&VNCircle_c, &VNCircle_m, "VNCircle", ob, (u32)(sizeof(vncirc_t) - 8));
    A(VNCircle, "init", circ_init); A(VNCircle, "initWithCenter:radius:", circ_init_r); A(VNCircle, "initWithCenter:diameter:", circ_init_d);
    A(VNCircle, "center", circ_center); A(VNCircle, "radius", circ_radius); A(VNCircle, "diameter", circ_diameter);
    A(VNCircle, "containsPoint:", circ_contains); A(VNCircle, "containsPoint:inCircumferentialRingOfWidth:", circ_ring);
    A(VNCircle, "copyWithZone:", self_copy); A(VNCircle, "isEqual:", circ_equal); A(VNCircle, "hash", circ_hash);
    A(VNCircle, "encodeWithCoder:", circ_encode); A(VNCircle, "initWithCoder:", circ_decode); A(VNCircle, ".cxx_destruct", circ_dealloc);
    AC(VNCircle, "zeroCircle", circ_zero_c); AC(VNCircle, "supportsSecureCoding", yes_c);

    K(&VNPoint3D_c, &VNPoint3D_m, "VNPoint3D", ob, (u32)(sizeof(vnpt3_t) - 8));
    A(VNPoint3D, "init", p3_init); A(VNPoint3D, "initWithPosition:", p3_init_pos); A(VNPoint3D, "position", p3_pos);
    A(VNPoint3D, "copyWithZone:", self_copy); A(VNPoint3D, "encodeWithCoder:", p3_encode); A(VNPoint3D, "initWithCoder:", p3_decode);
    A(VNPoint3D, ".cxx_destruct", p3_dealloc); AC(VNPoint3D, "supportsSecureCoding", yes_c);
    K(&VNRecognizedPoint3D_c, &VNRecognizedPoint3D_m, "VNRecognizedPoint3D", &VNPoint3D_c, 0);
    A(VNRecognizedPoint3D, "identifier", p3_ident);
    K(&VNHumanBodyRecognizedPoint3D_c, &VNHumanBodyRecognizedPoint3D_m, "VNHumanBodyRecognizedPoint3D", &VNRecognizedPoint3D_c, 0);
    A(VNHumanBodyRecognizedPoint3D, "localPosition", p3_local); A(VNHumanBodyRecognizedPoint3D, "parentJoint", p3_parent);

    K(&VNGeometryUtils_c, &VNGeometryUtils_m, "VNGeometryUtils", ob, 0);
    AC(VNGeometryUtils, "boundingCircleForContour:error:", gu_circle_contour);
    AC(VNGeometryUtils, "boundingCircleForPoints:error:", gu_circle_points);
    AC(VNGeometryUtils, "boundingCircleForSIMDPoints:pointCount:error:", gu_circle_simd);
    AC(VNGeometryUtils, "calculateArea:forContour:orientedArea:error:", gu_area);
    AC(VNGeometryUtils, "calculatePerimeter:forContour:error:", gu_perimeter);

    u32 gx = (u32)sizeof(gx_t);
    K(&VNClassificationObservation_c, &VNClassificationObservation_m, "VNClassificationObservation", &VNObservation_c, gx);
    A(VNClassificationObservation, ".cxx_destruct", gx_destruct);
    A(VNClassificationObservation, "identifier", cl_ident); A(VNClassificationObservation, "hasPrecisionRecallCurve", cl_no);
    A(VNClassificationObservation, "hasMinimumRecall:forPrecision:", cl_no_ff); A(VNClassificationObservation, "hasMinimumPrecision:forRecall:", cl_no_ff);
    K(&VNRecognizedObjectObservation_c, &VNRecognizedObjectObservation_m, "VNRecognizedObjectObservation", &VNDetectedObjectObservation_c, gx);
    A(VNRecognizedObjectObservation, ".cxx_destruct", gx_destruct);
    A(VNRecognizedObjectObservation, "labels", ro_labels);
    K(&VNCoreMLFeatureValueObservation_c, &VNCoreMLFeatureValueObservation_m, "VNCoreMLFeatureValueObservation", &VNObservation_c, gx);
    A(VNCoreMLFeatureValueObservation, ".cxx_destruct", gx_destruct);
    A(VNCoreMLFeatureValueObservation, "featureValue", fv_value); A(VNCoreMLFeatureValueObservation, "featureName", fv_name);
    K(&VNHorizonObservation_c, &VNHorizonObservation_m, "VNHorizonObservation", &VNObservation_c, gx);
    A(VNHorizonObservation, "angle", hz_angle); A(VNHorizonObservation, "transform", hz_transform);
    A(VNHorizonObservation, "transformForImageWidth:height:", hz_transform_wh);
    K(&VNImageHomographicAlignmentObservation_c, &VNImageHomographicAlignmentObservation_m, "VNImageHomographicAlignmentObservation", &VNImageAlignmentObservation_c, gx);
    A(VNImageHomographicAlignmentObservation, "warpTransform", ho_warp);
    K(&VNTrajectoryObservation_c, &VNTrajectoryObservation_m, "VNTrajectoryObservation", &VNObservation_c, gx);
    A(VNTrajectoryObservation, ".cxx_destruct", gx_destruct);
    A(VNTrajectoryObservation, "detectedPoints", tj_detected); A(VNTrajectoryObservation, "projectedPoints", tj_projected);
    A(VNTrajectoryObservation, "equationCoefficients", tj_coef); A(VNTrajectoryObservation, "movingAverageRadius", tj_radius);
    A(VNTrajectoryObservation, "timeRange", tj_range);
    K(&VNImageAestheticsScoresObservation_c, &VNImageAestheticsScoresObservation_m, "VNImageAestheticsScoresObservation", &VNObservation_c, gx);
    A(VNImageAestheticsScoresObservation, "isUtility", ae_utility); A(VNImageAestheticsScoresObservation, "overallScore", ae_score);

    K(&VNRecognizedPointsObservation_c, &VNRecognizedPointsObservation_m, "VNRecognizedPointsObservation", &VNObservation_c, gx);
    A(VNRecognizedPointsObservation, "availableKeys", po_keys); A(VNRecognizedPointsObservation, "availableGroupKeys", po_group_keys);
    A(VNRecognizedPointsObservation, "recognizedPointForKey:error:", po_point); A(VNRecognizedPointsObservation, "recognizedPointsForGroupKey:error:", po_group);
    A(VNRecognizedPointsObservation, "keypointsMultiArrayAndReturnError:", po_multiarray); A(VNRecognizedPointsObservation, ".cxx_destruct", gx_destruct);
    cx_class_t *rp = &VNRecognizedPointsObservation_c;
    K(&VNHumanBodyPoseObservation_c, &VNHumanBodyPoseObservation_m, "VNHumanBodyPoseObservation", rp, 0);
    K(&VNHumanHandPoseObservation_c, &VNHumanHandPoseObservation_m, "VNHumanHandPoseObservation", rp, 0);
    K(&VNAnimalBodyPoseObservation_c, &VNAnimalBodyPoseObservation_m, "VNAnimalBodyPoseObservation", rp, 0);
    A(VNHumanBodyPoseObservation, "availableJointNames", po_keys); A(VNHumanBodyPoseObservation, "availableJointsGroupNames", po_group_keys);
    A(VNHumanBodyPoseObservation, "recognizedPointForJointName:error:", po_point); A(VNHumanBodyPoseObservation, "recognizedPointsForJointsGroupName:error:", po_group);
    A(VNHumanHandPoseObservation, "availableJointNames", po_keys); A(VNHumanHandPoseObservation, "availableJointsGroupNames", po_group_keys);
    A(VNHumanHandPoseObservation, "recognizedPointForJointName:error:", po_point); A(VNHumanHandPoseObservation, "recognizedPointsForJointsGroupName:error:", po_group);
    A(VNHumanHandPoseObservation, "chirality", hand_chirality);
    A(VNAnimalBodyPoseObservation, "availableJointNames", po_keys); A(VNAnimalBodyPoseObservation, "availableJointGroupNames", po_group_keys);
    A(VNAnimalBodyPoseObservation, "recognizedPointForJointName:error:", po_point); A(VNAnimalBodyPoseObservation, "recognizedPointsForJointsGroupName:error:", po_group);
    K(&VNRecognizedPoints3DObservation_c, &VNRecognizedPoints3DObservation_m, "VNRecognizedPoints3DObservation", &VNObservation_c, gx);
    A(VNRecognizedPoints3DObservation, "availableKeys", po_keys); A(VNRecognizedPoints3DObservation, "availableGroupKeys", po_group_keys);
    A(VNRecognizedPoints3DObservation, "recognizedPointForKey:error:", po_point); A(VNRecognizedPoints3DObservation, "recognizedPointsForGroupKey:error:", po_group);
    A(VNRecognizedPoints3DObservation, ".cxx_destruct", gx_destruct);
    K(&VNHumanBodyPose3DObservation_c, &VNHumanBodyPose3DObservation_m, "VNHumanBodyPose3DObservation", &VNRecognizedPoints3DObservation_c, 0);
    cx_class_t *b3 = &VNHumanBodyPose3DObservation_c;
    cx_add_method(b3, "heightEstimation", (void *)b3_hest); cx_add_method(b3, "cameraOriginMatrix", (void *)b3_cam);
    cx_add_method(b3, "availableJointsGroupNames", (void *)po_group_keys); cx_add_method(b3, "availableJointNames", (void *)po_keys);
    cx_add_method(b3, "bodyHeight", (void *)b3_height); cx_add_method(b3, "recognizedPointsForJointsGroupName:error:", (void *)po_group);
    cx_add_method(b3, "recognizedPointForJointName:error:", (void *)po_point); cx_add_method(b3, "pointInImageForJointName:error:", (void *)b3_image_point);
    cx_add_method(b3, "parentJointNameForJointName:", (void *)b3_parent); cx_add_method(b3, "getCameraRelativePosition:forJointName:error:", (void *)b3_cam_rel);

    K(&VNInstanceMaskObservation_c, &VNInstanceMaskObservation_m, "VNInstanceMaskObservation", &VNObservation_c, gx);
    A(VNInstanceMaskObservation, ".cxx_destruct", gx_destruct);
    A(VNInstanceMaskObservation, "instanceMask", im_mask); A(VNInstanceMaskObservation, "allInstances", im_all);
    A(VNInstanceMaskObservation, "generateMaskForInstances:error:", im_gen);
    A(VNInstanceMaskObservation, "generateScaledMaskForImageForInstances:fromRequestHandler:error:", im_scaled);
    A(VNInstanceMaskObservation, "generateMaskedImageOfInstances:fromRequestHandler:croppedToInstancesExtent:error:", im_masked);

    K(&VNFaceLandmarkRegion_c, &VNFaceLandmarkRegion_m, "VNFaceLandmarkRegion", ob, (u32)(sizeof(vnlmr_t) - 8));
    A(VNFaceLandmarkRegion, "pointCount", lr_count); A(VNFaceLandmarkRegion, "copyWithZone:", self_copy);
    A(VNFaceLandmarkRegion, ".cxx_destruct", lr_dealloc); AC(VNFaceLandmarkRegion, "supportsSecureCoding", yes_c);
    K(&VNFaceLandmarkRegion2D_c, &VNFaceLandmarkRegion2D_m, "VNFaceLandmarkRegion2D", &VNFaceLandmarkRegion_c, 0);
    A(VNFaceLandmarkRegion2D, "normalizedPoints", lr_points); A(VNFaceLandmarkRegion2D, "pointsInImageOfSize:", lr_points_in);
    A(VNFaceLandmarkRegion2D, "precisionEstimatesPerPoint", lr_prec); A(VNFaceLandmarkRegion2D, "pointsClassification", lr_class);
    K(&VNFaceLandmarks_c, &VNFaceLandmarks_m, "VNFaceLandmarks", ob, (u32)(sizeof(vnlm_t) - 8));
    A(VNFaceLandmarks, "confidence", lm_conf); A(VNFaceLandmarks, "copyWithZone:", self_copy); A(VNFaceLandmarks, ".cxx_destruct", lm_dealloc);
    AC(VNFaceLandmarks, "supportsSecureCoding", yes_c);
    K(&VNFaceLandmarks2D_c, &VNFaceLandmarks2D_m, "VNFaceLandmarks2D", &VNFaceLandmarks_c, 0);
    A(VNFaceLandmarks2D, "allPoints", lm_all); A(VNFaceLandmarks2D, "faceContour", lm_contour); A(VNFaceLandmarks2D, "leftEye", lm_leye);
    A(VNFaceLandmarks2D, "rightEye", lm_reye); A(VNFaceLandmarks2D, "leftEyebrow", lm_lbrow); A(VNFaceLandmarks2D, "rightEyebrow", lm_rbrow);
    A(VNFaceLandmarks2D, "nose", lm_nose); A(VNFaceLandmarks2D, "noseCrest", lm_crest); A(VNFaceLandmarks2D, "medianLine", lm_median);
    A(VNFaceLandmarks2D, "outerLips", lm_outer); A(VNFaceLandmarks2D, "innerLips", lm_inner); A(VNFaceLandmarks2D, "leftPupil", lm_lpupil);
    A(VNFaceLandmarks2D, "rightPupil", lm_rpupil);
    (void)num_d;
}

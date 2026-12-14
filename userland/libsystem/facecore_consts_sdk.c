/*
 * mOS libSystem — faceCore: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o faceCore do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* exportadas sem header */
K(FCRDetectionParamDetectionRegion, "FCRDetectionRegion")
K(FCRDetectionParamEnhancedEyesAndMouthLocalization, "eye_and_mouth")
K(FCRDetectionParamInitialAngle, "initial_angle")
K(FCRDetectionParamKalmanFilter, "kalman_filter")
K(FCRExtractionParamEnhancedEyesAndMouthLocalization, "eye_and_mouth")
K(FCRExtractionParamExtractBlink, "FCRDetectBlink")
K(FCRExtractionParamExtractFaceBlur, "FCRDetectFaceBlur")
K(FCRExtractionParamExtractFaceprint, "FCRExtractFaceprint")
K(FCRExtractionParamExtractLandmarkPoints, "FCRExtractLandmarkPoints")
K(FCRExtractionParamExtractNaturalSmileFeatures, "FCRExtractNaturalSmileFeatures")
K(FCRExtractionParamExtractSmile, "FCRDetectSmile")
K(FCRExtractionParamInitialAngle, "initial_angle")
K(FCRExtractionParamKalmanFilter, "kalman_filter")
K(FCRFaceBlurScore, "FCRFaceBlurScore")
K(FCRFaceBlurred, "FCRFaceBlurred")
K(FCRFaceDetectorErrorDomain, "FCRFaceDetectorErrorDomain")
K(FCRFaceExpressionLeftEyeClosed, "FCRFaceExpressionLeftEyeClosed")
K(FCRFaceExpressionLeftEyeClosedScore, "FCRFaceExpressionLeftEyeClosedScore")
K(FCRFaceExpressionRightEyeClosed, "FCRFaceExpressionRightEyeClosed")
K(FCRFaceExpressionRightEyeClosedScore, "FCRFaceExpressionRightEyeClosedScore")
K(FCRFaceExpressionSmile, "FCRFaceExpressionSmile")
K(FCRFaceExpressionSmileScore, "FCRFaceExpressionSmileScore")
K(FCRSetupParamDetectProfiles, "FCRDetectProfiles")
K(FCRSetupParamDetectorType, "FCRDetectorType")
K(FCRSetupParamDetectorTypeFaceDetection, "FCRDetectorTypeFaceDetection")
K(FCRSetupParamDetectorTypeFastFaceDetection, "FCRDetectorTypeFastFaceDetection")
K(FCRSetupParamDetectorTypePBM, "FCRDetectorTypePBM")
K(FCRSetupParamDetectorTypePreciseFaceDetection, "FCRDetectorTypePreciseFaceDetection")
K(FCRSetupParamMinFaceSize, "min_face_size")
K(FCRSetupParamNumberOfAngles, "nb_angles")
K(FCRSetupParamTrackingType, "FCRTrackingType")
K(FCRSetupParamTrackingTypeKeypoints, "FCRTrackingTypeKeypoints")
K(FCRSetupParamTrackingTypeNone, "FCRTrackingTypeNone")
K(FCRSetupParamTrackingTypeStandard, "FCRTrackingTypeStandard")

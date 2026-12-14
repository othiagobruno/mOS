/*
 * mOS libSystem — SensorKit: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o SensorKit do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(SRErrorDomain, "SRErrorDomain")
K(SRSensorAccelerometer, "com.apple.SensorKit.motion.accelerometer")
K(SRSensorAcousticSettings, "com.apple.SensorKit.hearing.acousticSettings")
K(SRSensorAmbientLightSensor, "com.apple.SensorKit.als")
K(SRSensorAmbientPressure, "com.apple.SensorKit.ambientPressure")
K(SRSensorDeviceUsageReport, "com.apple.SensorKit.deviceUsageReport")
K(SRSensorElectrocardiogram, "com.apple.SensorKit.ECG")
K(SRSensorFaceMetrics, "com.apple.SensorKit.faceMetrics")
K(SRSensorHeadphoneMotion, "com.apple.SensorKit.motion.headphone")
K(SRSensorHeadphoneSettings, "com.apple.SensorKit.hearing.headphoneSettings")
K(SRSensorHeartRate, "com.apple.SensorKit.heart.rate")
K(SRSensorKeyboardMetrics, "com.apple.SensorKit.keyboardMetrics")
K(SRSensorMediaEvents, "com.apple.SensorKit.mediaEvents")
K(SRSensorMessagesUsageReport, "com.apple.SensorKit.messagesUsageReport")
K(SRSensorOdometer, "com.apple.SensorKit.odometer")
K(SRSensorOnWristState, "com.apple.SensorKit.onWristState")
K(SRSensorPedometerData, "com.apple.SensorKit.pedometer.data")
K(SRSensorPhoneUsageReport, "com.apple.SensorKit.phoneUsageReport")
K(SRSensorPhotoplethysmogram, "com.apple.SensorKit.PPG")
K(SRSensorRotationRate, "com.apple.SensorKit.motion.gyroscope")
K(SRSensorSiriSpeechMetrics, "com.apple.SensorKit.speechMetrics.siri")
K(SRSensorSleepSessions, "com.apple.SensorKit.sleep.sessions")
K(SRSensorTelephonySpeechMetrics, "com.apple.SensorKit.speechMetrics.telephony")
K(SRSensorVisits, "com.apple.SensorKit.visits")
K(SRSensorWristTemperature, "com.apple.SensorKit.wristTemperature")

/* exportadas sem header */
K(SRNotificationPreqUpdated, "com.apple.SensorKit.prerequisitesUpdated")
K(SRNotificationResetDatastore, "com.apple.SensorKit.resetDatastore")
K(SRNotificationSignificantTimeChange, "com.apple.SensorKit.significantTimeChange")
K(SRSensorBeddit, "com.apple.SensorKit.bedSensing.beddit")
K(SRSensorCardiovascularMetrics, "com.apple.SensorKit.cardioMetrics")
K(SRSensorDeletionRecordsSuffix, ".tombstones")
K(SRSensorECG, "com.apple.SensorKit.ECG")
K(SRSensorElevation, "com.apple.private.SensorKit.elevation")
K(SRSensorElevationPressure, "com.apple.SensorKit.ambientPressure")
K(SRSensorFacialMetrics, "com.apple.SensorKit.faceMetrics")
K(SRSensorFallStatistics, "com.apple.private.SensorKit.fallstatistics")
K(SRSensorFilterDeveloperOptOut, "DeveloperOptOut")
K(SRSensorFilterMessagingApp, "MessagingApp")
K(SRSensorFilterTelephonyApp, "TelephonyApp")
K(SRSensorGyroscope, "com.apple.SensorKit.motion.gyroscope")
K(SRSensorMobilityMetrics, "com.apple.SensorKit.mobilityMetrics")
K(SRSensorOdometerSuitability, "com.apple.private.SensorKit.odometer.suitability")
K(SRSensorPPG, "com.apple.SensorKit.PPG")
K(SRSensorPhysicalActivityEvents, "com.apple.SensorKit.physicalActivityEvents")
K(SRSensorSiriAudio, "com.apple.private.SensorKit.audio.siri")
K(SRSensorSiriSoundDetection, "com.apple.SensorKit.soundDetection.siri")
K(SRSensorSiriSpeechEmotion, "com.apple.SensorKit.speechEmotion.siri")
K(SRSensorSpeechMetrics, "com.apple.private.SensorKit.speech.metrics")
K(SRSensorStrideCalibration, "com.apple.private.SensorKit.pedometer.stridecalibration")
K(SRSensorTelephonyAudio, "com.apple.private.SensorKit.audio.telephony")
K(SRSensorTelephonySoundDetection, "com.apple.SensorKit.soundDetection.telephony")
K(SRSensorTelephonySpeechEmotion, "com.apple.SensorKit.speechEmotion.telephony")
K(kTCCOverrideDummyBundleId, "com.apple.sensorkit.dummy-bundle-id")

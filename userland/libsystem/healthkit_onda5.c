/*
 * mOS libSystem — HealthKit (onda 5 da cobertura): as constantes do HealthKit.framework do macOS que não são NSString
 * e ficam fora dos headers públicos, e o log do framework.
 *  - os nomes de notificação do notify(3) e as chaves de evento XPC são strings C (const char *);
 *  - os intervalos (NSTimeInterval) são double, as contagens de dias, idades mínimas, limites e identificadores
 *    "nenhum" são NSInteger, HKDayIndexRangeZero é um par de NSInteger e as versões "desconhecidas" são
 *    NSOperatingSystemVersion {-1, 0, 0};
 *  - os HKLog* são os os_log_t do HealthKit. No macOS eles começam nil e o _HKInitializeLogging() cria cada um com o
 *    subsistema com.apple.HealthKit e a categoria dele; aqui é igual (subsistema e categorias medidos no macOS com o
 *    OSLogStore depois do _HKInitializeLogging), e a criação roda uma vez só;
 *  - três objetos constantes: os sentinelas de erro das métricas de análise (@-1, int) e a lista dos caminhos de chave
 *    dos predicados de HKStateOfMind (um NSConstantArray, como o literal do framework; constobjs.c atende).
 * Cada valor foi lido do HealthKit do próprio Mac (dlsym e os bytes do símbolo), não inventado. As constantes NSString
 * estão em healthkit_onda5_consts.c.
 */
#include "foundation.h"

void *os_log_create(const char *subsystem, const char *category);

/* ---------------------------------------------------------------- strings C (notify e XPC) */
const char *const HKActivityMoveModeDidUpdateNotification = "HKActivityMoveModeDidUpdateNotification";
const char *const HKAuthorizationEventBundleIdentifierKey = "HKAuthorizationEventBundleIdentifier";
const char *const HKAuthorizationEventStream = "com.apple.healthd.authorization_events";
const char *const HKFitnessModeDidChangeNotification = "HKFitnessModeDidChangeNotification";
const char *const HKHeartRhythmOnboardingStateDidChangeNotification = "HKHeartRhythmOnboardingStateDidChangeNotification";
const char *const HKProtectedHealthDatabaseDidBecomeAvailableNotification = "HKProtectedHealthDatabaseDidBecomeAvailableNotification";
const char *const HKProtectedHealthDatabaseDidBecomeUnavailableNotification = "HKProtectedHealthDatabaseDidBecomeUnavailableNotification";
const char *const HKRemoteFeatureAvailabilityConditionsDidUpdateNotification = "HKRemoteFeatureAvailabilityConditionsDidUpdateNotification";
const char *const HKStandalonePhoneFitnessModeDidUpdateNotification = "HKStandalonePhoneFitnessModeDidUpdateNotification";
const char *const HKTinkerSharingOptInAcceptedNotification = "HKTinkerSharingOptInAcceptedNotification";
const char *const HKTinkerSharingOptInDeclinedNotification = "HKTinkerSharingOptInDeclinedNotification";
const char *const HKXPCEventSendToClientKey = "HKXPCEventSendToClientKey";
const char *const kHKAchievementStickerAvailbilityDidChangeNotification = "HKAchievementStickerAvailbilityDidChangeNotification";
const char *const kHKConnectedGymPreferencesChangedNotificationKey = "ConnectedGymPreferencesChangedNotification";
const char *const kHKDisableWristDetectNotification = "CSLDisableWristDetectionChangedNotification";
const char *const kHKFirstDayOfFitnessWeekDidChangeNotification = "FirstDayOfFitnessWeekDidChangeNotification";
const char *const kHKHealthAppBadgesDidUpdateNotification = "kHKHealthAppBadgesDidUpdateNotification";
const char *const kHKHealthDaemonActiveDataCollectionWillStartNotification = "HKHealthDaemonActiveDataCollectionWillStartNotification";
const char *const kHKHealthDaemonActiveWorkoutServersDidUpdateNotification = "HKHealthDaemonActiveWorkoutServersDidUpdateNotification";
const char *const kHKHealthDaemonDidFinishLaunchingNotification = "kHKHealthDaemonDidFinishLaunchingNotification";
const char *const kHKHealthPeripheralStatusDidChangeNotification = "HKHealthPeripheralStatusDidChangeNotification";
const char *const kHKMedicalIDDidChangeNotification = "kHKMedicalIDDidChangeNotification";
const char *const kHKMedicalIDEmergencyContactsDidChangeNotification = "kHKMedicalIDEmergencyContactsDidChangeNotification";
const char *const kHKNanoUserDefaultsSynchronized = "HKNanoUserDefaultsSynchronized";
const char *const kHKSourceListDidChangeNotification = "com.apple.healthd.sources.did-change";
const char *const kHKTCCAccessDidChangeNotification = "com.apple.tcc.access.changed";
const char *const kHKUserCharacteristicsDidChangeNotification = "com.apple.healthd.user-characteristics.did-change";

/* ---------------------------------------------------------------- intervalos (NSTimeInterval) */
const double HDDefaultTimeIntervalBeforeOwnershipTransfer = 0x1.2750000000000p+22;  /* 4838400.0 */
const double HDDefaultTimeIntervalForContextPruning = 0x1.baf8000000000p+21;  /* 3628800.0 */
const double HDDefaultTimeIntervalForContextUpdate = 0x1.a5e0000000000p+18;  /* 432000.0 */
const double HDTimeIntervalBeforeUnconditionalOwnershipTransfer = 0x1.2750000000000p+23;  /* 9676800.0 */
const double HKCardioFitnessDisplayVO2MaxLowerBound = 0x1.c000000000000p+3;  /* 14.0 */
const double HKDataCollectionMaximumInterval = 0x1.c200000000000p+11;  /* 3600.0 */
const double HKDistantPastTime = -0x1.fffffffffffffp+1023;  /* -1.7976931348623157e+308 */
const double HKInvalidCollectionDuration = -0x1.0000000000000p+0;  /* -1.0 */
const double HKSampleTypeDefaultMaximumSampleDuration = 0x1.5180000000000p+18;  /* 345600.0 */
const double HKSampleTypeMaximumSampleDuration = 0x1.e133800000000p+24;  /* 31536000.0 */
const double HKSampleTypeUnrestrictedSampleDuration = -0x1.0000000000000p+0;  /* -1.0 */
const double HKSleepDurationGoalLeeway = 0x1.c200000000000p+9;  /* 900.0 */
const double kHKActivityEpochDuration = 0x1.4000000000000p+3;  /* 10.0 */
const double kHKBaselineMETs = 0x1.4cccccccccccdp+0;  /* 1.3 */
double kHKCloudSyncLiteSyncActiveWindow = 0x1.3c68000000000p+20;  /* 1296000.0 */
double kHKCloudSyncRebaseDeadlineTriggerThreshold = 0x1.5180000000000p+16;  /* 86400.0 */
const double kHKDefaultUserWeightKG = 0x1.101eb851eb852p+6;  /* 68.03 */
const double kHKKeepAliveExpirationInterval = 0x1.2c00000000000p+9;  /* 600.0 */
const double kHKWorkoutHeartRateRecoveryDisplayInterval = 0x1.6800000000000p+7;  /* 180.0 */
const double kHKWorkoutHeartRateRecoveryMeasuringInterval = 0x1.9000000000000p+7;  /* 200.0 */
const double kHKWorkoutHeartRateRecoveryMinuteLeewayInterval = 0x1.4000000000000p+4;  /* 20.0 */

/* ---------------------------------------------------------------- inteiros (NSInteger) */
const long HKAnalyticsDefaultMaximumBucketingAge = 90;
const long HKApproximateSecondsInADay = 86400;
const long HKApproximateSecondsInAHour = 3600;
const long HKAttachmentDataChunkSize = 10485760;
const long HKCardioFitnessAgeUpperBound = 9223372036854775807;
const long HKCardioFitnessMaximumModelAge = 80;
const long HKConceptIdentifierNone = 0;
const long HKConceptVersionNone = 0;
const long HKDataCollectorPriorityDefault = 0;
const long HKDatabaseChangesQueryDefaultAnchorStrategyChangeCountLimit = 50000;
const long HKDaysInAWeek = 7;
const long HKDeletedSamplesAvailableDays = 14;
const long HKExternalSyncObjectCodeHKObject = -1;
const long HKHeadphoneAudioLevelsDoseCalculationRequiredRetentionDays = 7;
const long HKHealthServiceDiscoveryIdentifierInvalid = 0;
const long HKHealthServiceSessionIdentifierInvalid = 0;
const long HKHeartRhythmOnboardingVersionNotCompleted = 0;
const long HKImproveHealthRecordsDataSubmissionNotAllowed = -1;
const long HKImproveHealthRecordsDataSubmissionNotDetermined = 0;
const long HKIndexableObjectMaximumIndex = 127;
const long HKMinimumRequiredAuthorizationTypeIdentifiers = 3;
const long HKOnboardingMinimumRequiredAgeElectrocardiogram = 22;
const long HKOntologyShardRegistryEntrySizeUnknown = -1;
const long HKOntologyShardRegistryEntrySlotNone = -1;
const long HKOntologyShardRegistrySchemaVersionInvalid = -1;
const long HKQuantitySeriesSampleBuilderDefaultBatchSize = 1024;
const long HKSleepScheduleWeekdaysAll = 127;
const long HKWatchAudioExposureEventAvailabilityDays = 186;
const long HKWatchFilteredHeartRateSampleAvailabilityDays = 102;
const long HKWatchKitActivitySummaryAvailabilityDays = 57;
const long HKWatchKitDataAvailabilityDays = 8;
const long HKWatchLooseTypedAssociationAvailabilityDays = 57;
const long HKWatchMenstrualCycleDaySummaryAvailabilityDays = 550;
const long HKWatchMenstrualHealthSampleAvailabilityDays = 551;
const long HKWatchRestingHeartRateAvailabilityDays = 35;
const long HKWatchSampleAvailabilityToSupportBalanceDays = 57;
const long HKWatchSampleAvailabilityToSupportMenstrualCyclesAlgorithmDays = 102;
const long HKWatchSleepAnalysisSampleAvailabilityDays = 102;
const long HKWatchStateOfMindAvailabilityDays = 31;
const long HKWatchThirdPartyWorkoutSampleAvailabilityDays = 57;
const long HKWatchWalkingSteadinessAvailabilityDays = 90;
const long HKWatchWorkoutEffortScoreAvailabilityDays = 57;
const long _HKAppleECGAlgorithmVersionGreaterThanMax = 2147483647;
const long _HKAppleECGAlgorithmVersionUnknown = 0;
const long _HKBirthdayCalendarUnits = 30;
const long _HKBloodGlucoseMealTimeUnspecified = 0;
const long _HKDefaultDailyActiveHoursGoal = 12;
const long _HKDefaultDailyBriskMinutesGoal = 30;
const long _HKDefaultTinkerDailyActiveHoursGoal = 10;
const long _HKDefaultTinkerDailyBriskMinutesGoal = 30;
const long _HKMaxDatumThreshold = 5000;
const long _HKMaximumMedicalIDEmergencyContactCount = 10;
const long _HKRequiredCalendarUnitsForCacheIndexDateComponents = 30;
const long _HKWorkoutActivityFirstType = 1;
const long _HKWorkoutActivityLastDefinedType = 84;
const long _HKWorkoutActivityTypeNone = 0;
const long kHKAFibBurdenAgeGatingAge = 22;
const long kHKBloodPressureClassificationAgeGatingAge = 18;
const long kHKCardioFitnessAgeGatingAge = 18;
const long kHKDailyStatisticsIntervalInMinutes = 30;
const long kHKDefaultFirstDayOfFitnessWeek = 2;
const long kHKDefaultLastDayOfFitnessWeek = 1;
const long kHKGAD7AssessmentsAgeGatingAge = 18;
const long kHKHAKeyCurrentBuddyVersion = 2;
const long kHKHearingTestAgeGatingAge = 18;
const long kHKHeartAgeGatingAge = 13;
const long kHKHypertensionNotificationsAgeGatingAge = 22;
const long kHKInternalSettingsKeyPullStoresCountLimitForTTR = 600;
const long kHKOxygenSaturationRecordingAgeGatingAge = 18;
const long kHKPHQ9AssessmentsAgeGatingAge = 13;
const long kHKRespiratoryRateAgeGatingAge = 13;
const long kHKSleepApneaNotificationsAgeGatingAge = 18;
const long kHKSleepDayBoundaryHour = 18;
const long kHKSleepTrackingAgeGatingAge = 13;
const long kHKWalkingSteadinessAgeGatingAge = 18;
const long kHKWorkoutHeartRateRecoveryIntervalInMinutes = 3;
const long kHKWorkoutRouteSmoothedVersion = 2;
const long kHKWristTemperatureAgeGatingAge = 14;

/* ---------------------------------------------------------------- estruturas */
typedef struct { long start, duration; } hk5_day_index_range_t;
typedef struct { long majorVersion, minorVersion, patchVersion; } hk5_osv_t;
const hk5_day_index_range_t HKDayIndexRangeZero = {0, 0};
const hk5_osv_t HKNSOperatingSystemVersionUnknown = {-1, 0, 0};
const hk5_osv_t HKSemanticVersionUnknown = {-1, 0, 0};

/* ---------------------------------------------------------------- log */
void *HKLogActivity, *HKLogActivityCache, *HKLogAttachment, *HKLogCoaching, *HKLogDataCollection, *HKLogDatabase,
     *HKLogDatabaseSQL, *HKLogDeepBreathing, *HKLogDefault, *HKLogHealthRecords, *HKLogHearing, *HKLogHeartRate,
     *HKLogMenstrualCycles, *HKLogMentalHealth, *HKLogQuery, *HKLogServices, *HKLogSleep, *HKLogSync, *HKLogWorkouts;

static const struct { void **log; const char *category; } hk5_logs[] = {
    {&HKLogActivity, "activity"}, {&HKLogActivityCache, "activitycache"}, {&HKLogAttachment, "attachment"},
    {&HKLogCoaching, "coaching"}, {&HKLogDataCollection, "data_collection"}, {&HKLogDatabase, "database"},
    {&HKLogDatabaseSQL, "database_sql"}, {&HKLogDeepBreathing, "deep_breathing"}, {&HKLogDefault, "default"},
    {&HKLogHealthRecords, "health_records"}, {&HKLogHearing, "hearing"}, {&HKLogHeartRate, "heart_rate"},
    {&HKLogMenstrualCycles, "menstrual_cycles"}, {&HKLogMentalHealth, "mental_health"}, {&HKLogQuery, "query"},
    {&HKLogServices, "services"}, {&HKLogSleep, "sleep"}, {&HKLogSync, "sync"}, {&HKLogWorkouts, "workouts"},
};

void _HKInitializeLogging(void) {
    static volatile int state;                       /* 0 nunca, 1 criando, 2 pronto */
    if (state == 2) return;
    if (__sync_bool_compare_and_swap(&state, 0, 1)) {
        for (unsigned i = 0; i < sizeof hk5_logs / sizeof hk5_logs[0]; i++)
            *hk5_logs[i].log = os_log_create("com.apple.HealthKit", hk5_logs[i].category);
        __sync_synchronize();
        state = 2;
        return;
    }
    while (state != 2) __sync_synchronize();         /* outra thread está criando: espera terminar, como o dispatch_once */
}

/* ---------------------------------------------------------------- objetos constantes (literais @-1 e @[...] do framework) */
extern cx_class_t NSConstantIntegerNumber_c __asm__("OBJC_CLASS_$_NSConstantIntegerNumber");
extern cx_class_t NSConstantArray_c __asm__("OBJC_CLASS_$_NSConstantArray");
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { cx_class_t *isa; const char *enc; long v; } hk5_cint_t;
typedef struct { cx_class_t *isa; u64 count; const void *const *objects; } hk5_carr_t;
typedef struct { void *isa; u64 flags; const char *s; u64 n; } hk5_str_t;
/* o sentinela de erro das métricas de análise: @(-1) com codificação int, como no macOS */
static const hk5_cint_t hk5_minus_one = {&NSConstantIntegerNumber_c, "i", -1};
const void *const HKAnalyticsBooleanErrorSentinel = &hk5_minus_one;
const void *const HKAnalyticsBoundedIntegerErrorSentinel = &hk5_minus_one;
/* os caminhos de chave aceitos nos predicados de HKStateOfMind, na ordem do macOS */
#define HK5S(var, text) static hk5_str_t var = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1};
HK5S(hk5_kp_valence, "valence")
HK5S(hk5_kp_interval, "reflectiveInterval")
HK5S(hk5_kp_labels, "labels")
HK5S(hk5_kp_domains, "domains")
static const void *const hk5_som_keys[] = {&hk5_kp_valence, &hk5_kp_interval, &hk5_kp_labels, &hk5_kp_domains};
static const hk5_carr_t hk5_som_paths = {&NSConstantArray_c, 4, hk5_som_keys};
const void *const HKStateOfMindAllPredicateKeyPaths = &hk5_som_paths;

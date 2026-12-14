/*
 * mOS libSystem — CalendarStore: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o CalendarStore do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(CalAlarmActionDisplay, "DISPLAY")
K(CalAlarmActionEmail, "EMAIL")
K(CalAlarmActionProcedure, "PROCEDURE")
K(CalAlarmActionSound, "AUDIO")
K(CalAttendeeStatusAccepted, "ACCEPTED")
K(CalAttendeeStatusDeclined, "DECLINED")
K(CalAttendeeStatusNeedsAction, "NEEDS-ACTION")
K(CalAttendeeStatusTentative, "TENTATIVE")
K(CalCalendarStoreErrorDomain, "CalCalendarStoreErrorDomain")
K(CalCalendarTypeBirthday, "Birthday")
K(CalCalendarTypeCalDAV, "CalDAV")
K(CalCalendarTypeExchange, "Exchange")
K(CalCalendarTypeIMAP, "IMAP")
K(CalCalendarTypeLocal, "Local")
K(CalCalendarTypeSubscription, "Subscription")
K(CalCalendarsChangedExternallyNotification, "CalCalendarsChangedExternallyNotification")
K(CalCalendarsChangedNotification, "CalCalendarsChangedNotification")
K(CalDeletedRecordsKey, "CalDeletedRecordsKey")
K(CalEventsChangedExternallyNotification, "CalEventsChangedExternallyNotification")
K(CalEventsChangedNotification, "CalEventsChangedNotification")
K(CalInsertedRecordsKey, "CalInsertedRecordsKey")
K(CalSenderProcessIDKey, "CalSenderProcessIDKey")
K(CalTasksChangedExternallyNotification, "CalTasksChangedExternallyNotification")
K(CalTasksChangedNotification, "CalTasksChangedNotification")
K(CalUpdatedRecordsKey, "CalUpdatedRecordsKey")
K(CalUserUIDKey, "CalUserUIDKey")

/*
 * mOS libSystem — ClassKit: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o ClassKit do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(CLSContextTopicArtsAndMusic, "ArtsAndMusic")
K(CLSContextTopicComputerScienceAndEngineering, "ComputerScienceAndEngineering")
K(CLSContextTopicHealthAndFitness, "HealthAndFitness")
K(CLSContextTopicLiteracyAndWriting, "LiteracyAndWriting")
K(CLSContextTopicMath, "Math")
K(CLSContextTopicScience, "Science")
K(CLSContextTopicSocialScience, "SocialScience")
K(CLSContextTopicWorldLanguage, "WorldLanguage")
K(CLSErrorCodeDomain, "com.apple.ClassKit")
K(CLSErrorObjectKey, "CLSErrorObjectKey")
K(CLSErrorSuccessfulObjectsKey, "CLSErrorSuccessfulObjectsKey")
K(CLSErrorUnderlyingErrorsKey, "CLSErrorUnderlyingErrorsKey")
K(CLSPredicateKeyPathDateCreated, "dateCreated")
K(CLSPredicateKeyPathIdentifier, "identifier")
K(CLSPredicateKeyPathParent, "parent")
K(CLSPredicateKeyPathTitle, "title")
K(CLSPredicateKeyPathTopic, "topic")
K(CLSPredicateKeyPathUniversalLinkURL, "universalLinkURL")

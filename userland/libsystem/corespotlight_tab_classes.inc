/* Core Spotlight: classes públicas do SDK — gerado das assinaturas do SDK (nomes, tipos e nomes de parâmetro). Não edite à mão: o gerador
 * fica descrito no cabeçalho de intents_classes.c. */
cx_class_t CSCustomAttributeKey_c __asm__("OBJC_CLASS_$_CSCustomAttributeKey"), CSCustomAttributeKey_m __asm__("OBJC_METACLASS_$_CSCustomAttributeKey");
cx_class_t CSImportExtension_c __asm__("OBJC_CLASS_$_CSImportExtension"), CSImportExtension_m __asm__("OBJC_METACLASS_$_CSImportExtension");
cx_class_t CSIndexExtensionRequestHandler_c __asm__("OBJC_CLASS_$_CSIndexExtensionRequestHandler"), CSIndexExtensionRequestHandler_m __asm__("OBJC_METACLASS_$_CSIndexExtensionRequestHandler");
cx_class_t CSLocalizedString_c __asm__("OBJC_CLASS_$_CSLocalizedString"), CSLocalizedString_m __asm__("OBJC_METACLASS_$_CSLocalizedString");
cx_class_t CSPerson_c __asm__("OBJC_CLASS_$_CSPerson"), CSPerson_m __asm__("OBJC_METACLASS_$_CSPerson");
cx_class_t CSSearchQuery_c __asm__("OBJC_CLASS_$_CSSearchQuery"), CSSearchQuery_m __asm__("OBJC_METACLASS_$_CSSearchQuery");
cx_class_t CSSearchQueryContext_c __asm__("OBJC_CLASS_$_CSSearchQueryContext"), CSSearchQueryContext_m __asm__("OBJC_METACLASS_$_CSSearchQueryContext");
cx_class_t CSSearchableIndexDescription_c __asm__("OBJC_CLASS_$_CSSearchableIndexDescription"), CSSearchableIndexDescription_m __asm__("OBJC_METACLASS_$_CSSearchableIndexDescription");
cx_class_t CSSuggestion_c __asm__("OBJC_CLASS_$_CSSuggestion"), CSSuggestion_m __asm__("OBJC_METACLASS_$_CSSuggestion");

static const char *const P_CSCustomAttributeKey[] = {"r-o:keyName", "r-B:searchable:isSearchable", "r-B:searchableByDefault:isSearchableByDefault", "r-B:unique:isUnique", "r-B:multiValued:isMultiValued", 0};
static const inc_meth_t M_CSCustomAttributeKey[] = {{0, 0}};
static const char *const P_CSImportExtension[] = {0};
static const inc_meth_t M_CSImportExtension[] = {{0, 0}};
static const char *const P_CSIndexExtensionRequestHandler[] = {0};
static const inc_meth_t M_CSIndexExtensionRequestHandler[] = {{0, 0}};
static const char *const P_CSLocalizedString[] = {0};
static const inc_meth_t M_CSLocalizedString[] = {{0, 0}};
static const char *const P_CSPerson[] = {"r-o:displayName", "r-o:handles", "r-o:handleIdentifier", "wco:contactIdentifier", 0};
static const inc_meth_t M_CSPerson[] = {{"-initWithDisplayName:handles:handleIdentifier:", TH_i_ooo}, {0, 0}};
static const char *const P_CSSearchQuery[] = {"r-B:cancelled:isCancelled", "r-q:foundItemCount", "w-k:foundItemsHandler", "w-k:completionHandler", "wco:protectionClasses", 0};
static const inc_meth_t M_CSSearchQuery[] = {{0, 0}};
static const char *const P_CSSearchQueryContext[] = {"w-o:fetchAttributes", "wco:filterQueries", "w-o:keyboardLanguage", "w-q:sourceOptions", 0};
static const inc_meth_t M_CSSearchQueryContext[] = {{0, 0}};
static const char *const P_CSSearchableIndexDescription[] = {"r-o:protectionClass", 0};
static const inc_meth_t M_CSSearchableIndexDescription[] = {{0, 0}};
static const char *const P_CSSuggestion[] = {"r-o:localizedAttributedSuggestion", "r-q:suggestionKind", 0};
static const inc_meth_t M_CSSuggestion[] = {{0, 0}};

static const inc_class_t CS_TAB[] = {
    {&CSCustomAttributeKey_c, &CSCustomAttributeKey_m, "CSCustomAttributeKey", "NSObject", P_CSCustomAttributeKey, M_CSCustomAttributeKey, 1},
    {&CSImportExtension_c, &CSImportExtension_m, "CSImportExtension", "NSObject", P_CSImportExtension, M_CSImportExtension, 0},
    {&CSIndexExtensionRequestHandler_c, &CSIndexExtensionRequestHandler_m, "CSIndexExtensionRequestHandler", "NSObject", P_CSIndexExtensionRequestHandler, M_CSIndexExtensionRequestHandler, 0},
    {&CSLocalizedString_c, &CSLocalizedString_m, "CSLocalizedString", "NSString", P_CSLocalizedString, M_CSLocalizedString, 0},
    {&CSPerson_c, &CSPerson_m, "CSPerson", "NSObject", P_CSPerson, M_CSPerson, 1},
    {&CSSearchQuery_c, &CSSearchQuery_m, "CSSearchQuery", "NSObject", P_CSSearchQuery, M_CSSearchQuery, 0},
    {&CSSearchQueryContext_c, &CSSearchQueryContext_m, "CSSearchQueryContext", "NSObject", P_CSSearchQueryContext, M_CSSearchQueryContext, 1},
    {&CSSearchableIndexDescription_c, &CSSearchableIndexDescription_m, "CSSearchableIndexDescription", "NSObject", P_CSSearchableIndexDescription, M_CSSearchableIndexDescription, 1},
    {&CSSuggestion_c, &CSSuggestion_m, "CSSuggestion", "NSObject", P_CSSuggestion, M_CSSuggestion, 1},
};

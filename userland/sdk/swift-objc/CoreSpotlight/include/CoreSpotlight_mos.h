/*
 * mOS — a parte ObjC do Core Spotlight que o overlay Swift (../*.swift) usa, com os nomes, os seletores, os valores e
 * os nomes Swift (NS_SWIFT_NAME / NS_REFINED_FOR_SWIFT) do SDK da Apple, para os nomes mangled saírem iguais
 * ($sSo13CSSearchQueryC13CoreSpotlightE..., $sSo11CSUserQueryC13CoreSpotlightE...). As classes são as do libSystem do
 * mOS: CSSearchableIndex guarda os itens do processo (slack_frameworks.c), CSSearchQuery procura neles
 * (corespotlight_classes.c) e CSUserQuery faz a busca do usuário com sugestões (corespotlight_onda12.c).
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#import <Foundation/Foundation.h>

#ifndef NS_UNAVAILABLE
#define NS_UNAVAILABLE __attribute__((unavailable))
#endif

NS_ASSUME_NONNULL_BEGIN

/* o texto do NSAttributedString (o Foundation.h do mOS não declara a classe; o overlay só lê o texto) */
@protocol _CSTextoAtribuido
@property (readonly, copy) NSString *string;
@end

@interface CSSearchableItemAttributeSet : NSObject <NSCopying, NSSecureCoding>
- (instancetype)initWithContentType:(id)contentType;
@property (nullable, copy) NSString *displayName;
@property (nullable, copy) NSString *title;
@end

@interface CSSearchableItem : NSObject <NSSecureCoding, NSCopying>
- (instancetype)initWithUniqueIdentifier:(nullable NSString *)uniqueIdentifier domainIdentifier:(nullable NSString *)domainIdentifier attributeSet:(CSSearchableItemAttributeSet *)attributeSet;
@property (copy) NSString *uniqueIdentifier;
@property (nullable, copy) NSString *domainIdentifier;
@property (copy) NSDate *expirationDate;
@property (strong) CSSearchableItemAttributeSet *attributeSet;
- (NSComparisonResult)compareByRank:(CSSearchableItem *)other;
@end

@interface CSSearchableIndex : NSObject
+ (BOOL)isIndexingAvailable;
+ (instancetype)defaultSearchableIndex;
- (instancetype)initWithName:(NSString *)name;
- (void)indexSearchableItems:(NSArray<CSSearchableItem *> *)items completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
- (void)deleteSearchableItemsWithIdentifiers:(NSArray<NSString *> *)identifiers completionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
- (void)deleteAllSearchableItemsWithCompletionHandler:(void (^ _Nullable)(NSError * _Nullable error))completionHandler;
@end

typedef enum __attribute__((enum_extensibility(open))) CSSuggestionKind : NSInteger {
    CSSuggestionKindNone,
    CSSuggestionKindCustom,
    CSSuggestionKindDefault,
} CSSuggestionKind;

@interface CSSuggestion : NSObject <NSSecureCoding, NSCopying>
@property (nonnull, nonatomic, readonly) NSObject<_CSTextoAtribuido> *localizedAttributedSuggestion NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) CSSuggestionKind suggestionKind;
- (NSComparisonResult)compareByRank:(CSSuggestion *)other;
- (NSComparisonResult)compare:(CSSuggestion *)other;
@end

@interface CSSearchQueryContext : NSObject <NSSecureCoding, NSCopying>
@property (nonatomic, strong) NSArray<NSString *> *fetchAttributes;
@property (nonatomic, copy) NSArray<NSString *> *filterQueries;
@property (nullable, nonatomic, strong) NSString *keyboardLanguage;
@end

@interface CSSearchQuery : NSObject
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithQueryString:(NSString *)queryString queryContext:(nullable CSSearchQueryContext *)queryContext;
@property (readonly, getter=isCancelled) BOOL cancelled;
@property (readonly) NSUInteger foundItemCount;
@property (nullable, copy) void (^foundItemsHandler)(NSArray<CSSearchableItem *> *items);
@property (nullable, copy) void (^completionHandler)(NSError * _Nullable error);
- (void)start;
- (void)cancel;
@end

typedef enum __attribute__((enum_extensibility(open))) NS_SWIFT_NAME(CSUserQuery.UserInteractionKind) CSUserInteraction : NSInteger {
    CSUserInteractionSelect,
    CSUserInteractionDefault = CSUserInteractionSelect,
    CSUserInteractionFocus,
} CSUserInteraction;

@interface CSUserQueryContext : CSSearchQueryContext
+ (CSUserQueryContext *)userQueryContext;
+ (CSUserQueryContext *)userQueryContextWithCurrentSuggestion:(nullable CSSuggestion *)currentSuggestion;
@property (nonatomic, assign) BOOL enableRankedResults;
@property (nonatomic, assign) BOOL disableSemanticSearch;
@property (nonatomic, assign) NSInteger maxResultCount;
@property (nonatomic, assign) NSInteger maxSuggestionCount;
@property (nonatomic, assign) NSInteger maxRankedResultCount;
@end

@interface CSUserQuery : CSSearchQuery
+ (void)prepare;
- (instancetype)initWithUserQueryString:(nullable NSString *)userQueryString userQueryContext:(nullable CSUserQueryContext *)userQueryContext;
@property (readonly) NSInteger foundSuggestionCount;
@property (nullable, copy) void (^foundSuggestionsHandler)(NSArray<CSSuggestion *> *suggestions);
- (void)userEngagedWithItem:(CSSearchableItem *)item visibleItems:(NSArray<CSSearchableItem *> *)visibleItems userInteractionType:(CSUserInteraction)userInteractionType NS_REFINED_FOR_SWIFT;
- (void)userEngagedWithSuggestion:(CSSuggestion *)suggestion visibleSuggestions:(NSArray<CSSuggestion *> *)visibleSuggestions userInteractionType:(CSUserInteraction)userInteractionType NS_REFINED_FOR_SWIFT;
- (void)start;
- (void)cancel;
@end

NS_ASSUME_NONNULL_END

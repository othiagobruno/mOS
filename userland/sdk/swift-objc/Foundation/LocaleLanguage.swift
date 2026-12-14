// mOS — overlay Foundation: o que o Foundation do macOS tem em Locale.Language, nas listas ISO de Locale e em
// TimeZone, e que o swift-foundation deixa para o FoundationInternationalization (ICU). Aqui o trabalho é o do
// NSLocale/NSTimeZone do libSystem (fdn_i18n.c, sobre a ICU do disco). Os tipos de direção e de estilo de nome são os
// do ObjC (NSLocale.LanguageDirection, NSTimeZone.NameStyle), como no macOS: entram no nome mangled.

// MARK: - Locale.Language

#if !MOS_FI   // com o FoundationInternationalization (MOS_FI) isto vem de lá
extension Locale.Language {
    /// as partes de um identificador ("zh-Hant-TW", "pt_BR") pela ICU
    internal static func _mosComponents(_ identifier: String) -> Components {
        let d = NSLocale.components(fromLocaleIdentifier: _mosNSString(identifier))
        func part(_ k: String) -> String? { _mosDictString(d, k) }
        return Components(languageCode: part("kCFLocaleLanguageCodeKey").map { Locale.LanguageCode($0) },
                          script: part("kCFLocaleScriptCodeKey").map { Locale.Script($0) },
                          region: part("kCFLocaleCountryCodeKey").map { Locale.Region($0) })
    }

    public init(identifier: String) {
        self.init(components: Locale.Language._mosComponents(identifier))
    }

    /// o identificador das partes, no formato da ICU ("zh_Hant_TW")
    internal var _mosIdentifier: String {
        var s = components.languageCode?.identifier ?? ""
        if let sc = components.script?.identifier, !sc.isEmpty { s += "_" + sc }
        if let r = components.region?.identifier, !r.isEmpty { s += "_" + r }
        return s
    }

    public var languageCode: Locale.LanguageCode? { components.languageCode }
    public var script: Locale.Script? { components.script }
    public var region: Locale.Region? { components.region }

    /// com as subtags prováveis do CLDR: "zh-TW" -> "zh-Hant-TW"
    public var maximalIdentifier: String { _mosString(_MOSLocaleLikelySubtags(_mosNSString(_mosIdentifier), true)) }
    /// sem as subtags que o CLDR deduz: "en-Latn-US" -> "en"
    public var minimalIdentifier: String { _mosString(_MOSLocaleLikelySubtags(_mosNSString(_mosIdentifier), false)) }

    public var characterDirection: NSLocale.LanguageDirection {
        NSLocale.characterDirection(forLanguage: _mosNSString(_mosIdentifier))
    }

    public var lineLayoutDirection: NSLocale.LanguageDirection {
        NSLocale.lineDirection(forLanguage: _mosNSString(_mosIdentifier))
    }

    /// o idioma sem a região (com a região, "en-GB" -> "en"); sem região, nil
    public var parent: Locale.Language? {
        guard components.region != nil else { return nil }
        return Locale.Language(components: Components(languageCode: components.languageCode, script: components.script,
                                                       region: nil))
    }

    /// mesmo idioma e mesma escrita depois de maximizar ("zh-TW" e "zh-HK" têm Hant em comum; "zh-CN" não)
    public func hasCommonParent(with language: Locale.Language) -> Bool {
        let a = Locale.Language(identifier: maximalIdentifier), b = Locale.Language(identifier: language.maximalIdentifier)
        return a.languageCode == b.languageCode && a.script == b.script
    }

    /// o mesmo idioma depois de maximizar ("en" e "en-Latn-US")
    public func isEquivalent(to language: Locale.Language) -> Bool {
        maximalIdentifier == language.maximalIdentifier
    }
}

extension Locale.Language.Components {
    public init(identifier: String) {
        self = Locale.Language._mosComponents(identifier)
    }

    public init(language: Locale.Language) {
        self = language.components
    }
}

extension Locale.Components {
    /// as partes de um identificador de locale pela ICU: idioma, escrita e região, e as palavras-chave de colação,
    /// moeda e numeração ("de_DE@collation=phonebook;currency=EUR")
    public init(identifier: String) {
        let l = Locale.Language._mosComponents(identifier)
        self.init(languageCode: l.languageCode, script: l.script, languageRegion: l.region)
        let d = NSLocale.components(fromLocaleIdentifier: _mosNSString(identifier))
        if let v = _mosDictString(d, "collation") { collation = Locale.Collation(v) }
        if let v = _mosDictString(d, "currency") { currency = Locale.Currency(v) }
        if let v = _mosDictString(d, "numbers") { numberingSystem = Locale.NumberingSystem(v) }
    }
}
#endif

// MARK: - listas ISO e códigos do Windows

extension Locale {
    #if !MOS_FI   // com o FoundationInternationalization (MOS_FI) isto vem de lá
    public static var availableIdentifiers: [String] { _mosStrings(NSLocale.availableLocaleIdentifiers) }
    #endif
    public static var isoLanguageCodes: [String] { _mosStrings(NSLocale.isoLanguageCodes) }
    public static var isoRegionCodes: [String] { _mosStrings(NSLocale.isoCountryCodes) }

    public static func characterDirection(forLanguage isoLangCode: String) -> NSLocale.LanguageDirection {
        NSLocale.characterDirection(forLanguage: _mosNSString(isoLangCode))
    }

    public static func lineDirection(forLanguage isoLangCode: String) -> NSLocale.LanguageDirection {
        NSLocale.lineDirection(forLanguage: _mosNSString(isoLangCode))
    }

    /// o LCID do Windows (uloc_getLCID); nil quando a ICU não conhece
    #if !MOS_FI   // com o FoundationInternationalization (MOS_FI) isto vem de lá
    public static func windowsLocaleCode(fromIdentifier identifier: String) -> Int? {
        let c = NSLocale.windowsLocaleCode(fromLocaleIdentifier: _mosNSString(identifier))
        return c == 0 ? nil : Int(c)
    }

    public static func identifier(fromWindowsLocaleCode code: Int) -> String? {
        guard let c = UInt32(exactly: code), let s = NSLocale.localeIdentifier(fromWindowsLocaleCode: c) else { return nil }
        return _mosString(s)
    }
    #endif
}

#if !MOS_FI   // com o FoundationInternationalization (MOS_FI) isto vem de lá
extension Locale.LanguageCode {
    public static var isoLanguageCodes: [Locale.LanguageCode] { _mosStrings(NSLocale.isoLanguageCodes).map { Locale.LanguageCode($0) } }
}

extension Locale.Region {
    public static var isoRegions: [Locale.Region] { _mosStrings(NSLocale.isoCountryCodes).map { Locale.Region($0) } }
}

extension Locale.Currency {
    public static var isoCurrencies: [Locale.Currency] { _mosStrings(NSLocale.isoCurrencyCodes).map { Locale.Currency($0) } }
}
#endif

// MARK: - TimeZone

extension TimeZone {
    /// os fusos do tzdata da ICU
    #if !MOS_FI   // com o FoundationInternationalization (MOS_FI) isto vem de lá
    public static var knownTimeZoneIdentifiers: [String] { _mosStrings(NSTimeZone.knownTimeZoneNames) }
    #endif

    /// o nome do fuso no estilo do NSTimeZone ("Horário Padrão de Brasília", "BRT"), no idioma do locale
    public func localizedName(for style: NSTimeZone.NameStyle, locale: Locale?) -> String? {
        guard let tz = NSTimeZone(name: _mosNSString(identifier)) else { return nil }
        let l = NSLocale(localeIdentifier: _mosNSString((locale ?? Locale.current).identifier))
        return tz.localizedName(style, locale: l).map(_mosString)
    }
}

// MARK: - ajudantes

/// [String] de um NSArray de NSString (os genéricos do ObjC não fazem a ponte sozinhos neste módulo)
internal func _mosStrings(_ a: NSArray) -> [String] {
    [AnyObject]._mosElements(a).compactMap { ($0 as? NSString).map(_mosString) }
}

/// o valor NSString de uma chave, nil quando falta ou é vazio
internal func _mosDictString(_ d: NSDictionary, _ k: String) -> String? {
    guard let v = d.object(forKey: _mosNSString(k)) as? NSString else { return nil }
    let s = _mosString(v)
    return s.isEmpty ? nil : s
}

/// NSArray de NSString de um [String] (o caminho contrário do _mosStrings)
internal func _mosNSStringArray(_ a: [String]) -> NSArray {
    (a.map { _mosNSString($0) } as [NSString])._bridgeToObjectiveC()
}

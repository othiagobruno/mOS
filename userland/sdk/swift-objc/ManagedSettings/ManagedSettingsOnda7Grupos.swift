// mOS — ManagedSettings (Swift): os grupos de ajustes (gerado a partir da interface pública do SDK; um grupo é um
// valor com os ajustes que o app pôs, guardados em JSON; nil = o ajuste não foi definido nesta loja).

import Foundation

public struct AccountSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var lockAccounts: Bool? {
        get { _g.le("lockAccounts", Bool.self) }
        set { _g.grava("lockAccounts", newValue) }
    }
    public static let lockAccounts = SettingMetadata<Bool>(defaultValue: false)

}

public struct ApplicationSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var blockedApplications: Set<Application>? {
        get { _g.le("blockedApplications", [_MOSAplicativo].self).map { Set($0.map { $0.valor }) } }
        set { _g.grava("blockedApplications", newValue.map { $0.map { _MOSAplicativo($0) } }) }
    }
    public static let blockedApplications = SettingMetadata<Set<Application>>(defaultValue: [])

    public var denyAppInstallation: Bool? {
        get { _g.le("denyAppInstallation", Bool.self) }
        set { _g.grava("denyAppInstallation", newValue) }
    }
    public static let denyAppInstallation = SettingMetadata<Bool>(defaultValue: false)

    public var denyAppRemoval: Bool? {
        get { _g.le("denyAppRemoval", Bool.self) }
        set { _g.grava("denyAppRemoval", newValue) }
    }
    public static let denyAppRemoval = SettingMetadata<Bool>(defaultValue: false)

}

public struct AppStoreSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var denyInAppPurchases: Bool? {
        get { _g.le("denyInAppPurchases", Bool.self) }
        set { _g.grava("denyInAppPurchases", newValue) }
    }
    public static let denyInAppPurchases = SettingMetadata<Bool>(defaultValue: false)

    public var maximumRating: Int? {
        get { _g.le("maximumRating", Int.self) }
        set { _g.grava("maximumRating", newValue) }
    }
    public static let maximumRating = BoundedSettingMetadata<Int>(defaultValue: 1000, bounds: 0...1000)

    public var requirePasswordForPurchases: Bool? {
        get { _g.le("requirePasswordForPurchases", Bool.self) }
        set { _g.grava("requirePasswordForPurchases", newValue) }
    }
    public static let requirePasswordForPurchases = SettingMetadata<Bool>(defaultValue: false)

}

public struct CellularSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var lockAppCellularData: Bool? {
        get { _g.le("lockAppCellularData", Bool.self) }
        set { _g.grava("lockAppCellularData", newValue) }
    }
    public static let lockAppCellularData = SettingMetadata<Bool>(defaultValue: false)

    public var lockCellularPlan: Bool? {
        get { _g.le("lockCellularPlan", Bool.self) }
        set { _g.grava("lockCellularPlan", newValue) }
    }
    public static let lockCellularPlan = SettingMetadata<Bool>(defaultValue: false)

    public var lockESIM: Bool? {
        get { _g.le("lockESIM", Bool.self) }
        set { _g.grava("lockESIM", newValue) }
    }
    public static let lockESIM = SettingMetadata<Bool>(defaultValue: false)

}

public struct DateAndTimeSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var requireAutomaticDateAndTime: Bool? {
        get { _g.le("requireAutomaticDateAndTime", Bool.self) }
        set { _g.grava("requireAutomaticDateAndTime", newValue) }
    }
    public static let requireAutomaticDateAndTime = SettingMetadata<Bool>(defaultValue: false)

}

public struct GameCenterSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var denyAddingFriends: Bool? {
        get { _g.le("denyAddingFriends", Bool.self) }
        set { _g.grava("denyAddingFriends", newValue) }
    }
    public static let denyAddingFriends = SettingMetadata<Bool>(defaultValue: false)

    public var denyMultiplayerGaming: Bool? {
        get { _g.le("denyMultiplayerGaming", Bool.self) }
        set { _g.grava("denyMultiplayerGaming", newValue) }
    }
    public static let denyMultiplayerGaming = SettingMetadata<Bool>(defaultValue: false)

}

public struct MediaSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var denyBookstoreErotica: Bool? {
        get { _g.le("denyBookstoreErotica", Bool.self) }
        set { _g.grava("denyBookstoreErotica", newValue) }
    }
    public static let denyBookstoreErotica = SettingMetadata<Bool>(defaultValue: false)

    public var denyExplicitContent: Bool? {
        get { _g.le("denyExplicitContent", Bool.self) }
        set { _g.grava("denyExplicitContent", newValue) }
    }
    public static let denyExplicitContent = SettingMetadata<Bool>(defaultValue: false)

    public var denyMusicService: Bool? {
        get { _g.le("denyMusicService", Bool.self) }
        set { _g.grava("denyMusicService", newValue) }
    }
    public static let denyMusicService = SettingMetadata<Bool>(defaultValue: false)

    public var maximumMovieRating: Int? {
        get { _g.le("maximumMovieRating", Int.self) }
        set { _g.grava("maximumMovieRating", newValue) }
    }
    public static let maximumMovieRating = BoundedSettingMetadata<Int>(defaultValue: 1000, bounds: 0...1000)

    public var maximumTVShowRating: Int? {
        get { _g.le("maximumTVShowRating", Int.self) }
        set { _g.grava("maximumTVShowRating", newValue) }
    }
    public static let maximumTVShowRating = BoundedSettingMetadata<Int>(defaultValue: 1000, bounds: 0...1000)

}

public struct PasscodeSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var lockPasscode: Bool? {
        get { _g.le("lockPasscode", Bool.self) }
        set { _g.grava("lockPasscode", newValue) }
    }
    public static let lockPasscode = SettingMetadata<Bool>(defaultValue: false)

}

public struct SafariSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var cookiePolicy: SafariSettings.CookiePolicy? {
        get { _g.le("cookiePolicy", String.self).flatMap { SafariSettings.CookiePolicy(rawValue: $0) } }
        set { _g.grava("cookiePolicy", newValue?.rawValue) }
    }
    public static let cookiePolicy = SettingMetadata<SafariSettings.CookiePolicy>(defaultValue: .always)

    public var denyAutoFill: Bool? {
        get { _g.le("denyAutoFill", Bool.self) }
        set { _g.grava("denyAutoFill", newValue) }
    }
    public static let denyAutoFill = SettingMetadata<Bool>(defaultValue: false)

}

public struct ShieldSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var applications: Set<ApplicationToken>? {
        get { _g.le("applications", [ApplicationToken].self).map { Set($0) } }
        set { _g.grava("applications", newValue.map { Array($0) }) }
    }
    public static let applications = SettingMetadata<Set<ApplicationToken>>(defaultValue: [])

    public var applicationCategories: ShieldSettings.ActivityCategoryPolicy<Application>? {
        get { _g.le("applicationCategories", _MOSPoliticaDeCategoria<Application>.self).map { $0.valor } }
        set { _g.grava("applicationCategories", newValue.map { _MOSPoliticaDeCategoria($0) }) }
    }
    public static let applicationCategories = SettingMetadata<ShieldSettings.ActivityCategoryPolicy<Application>>(defaultValue: .none)

    public var webDomains: Set<WebDomainToken>? {
        get { _g.le("webDomains", [WebDomainToken].self).map { Set($0) } }
        set { _g.grava("webDomains", newValue.map { Array($0) }) }
    }
    public static let webDomains = SettingMetadata<Set<WebDomainToken>>(defaultValue: [])

    public var webDomainCategories: ShieldSettings.ActivityCategoryPolicy<WebDomain>? {
        get { _g.le("webDomainCategories", _MOSPoliticaDeCategoria<WebDomain>.self).map { $0.valor } }
        set { _g.grava("webDomainCategories", newValue.map { _MOSPoliticaDeCategoria($0) }) }
    }
    public static let webDomainCategories = SettingMetadata<ShieldSettings.ActivityCategoryPolicy<WebDomain>>(defaultValue: .none)

}

public struct SiriSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var denySiri: Bool? {
        get { _g.le("denySiri", Bool.self) }
        set { _g.grava("denySiri", newValue) }
    }
    public static let denySiri = SettingMetadata<Bool>(defaultValue: false)

}

public struct WebContentSettings: ManagedSettingsGroup {
    var _g: _MOSGrupo

    init(_g: _MOSGrupo) { self._g = _g }

    public var blockedByFilter: WebContentSettings.FilterPolicy? {
        get { _g.le("blockedByFilter", _MOSFiltro.self).map { $0.valor } }
        set { _g.grava("blockedByFilter", newValue.map { _MOSFiltro($0) }) }
    }
    public static let blockedByFilter = SettingMetadata<WebContentSettings.FilterPolicy>(defaultValue: .none)

}

// mOS — DeviceActivity (Swift): nomes, agendas, eventos, o DeviceActivityCenter, o DeviceActivityMonitor e a
// autorização.
//
// No sistema da Apple o DeviceActivityCenter registra as agendas no serviço do Tempo de Uso, que chama a extensão
// DeviceActivityMonitor no começo e no fim de cada intervalo. Esse serviço só aceita o app que o FamilyControls
// autorizou; o mOS não tem Tempo de Uso nem FamilyControls, e por isso o app nunca está autorizado:
// startMonitoring valida a agenda como o sistema (componentes de data, intervalo mínimo de 15 minutos, máximo de uma
// semana, até 20 atividades) e depois lança MonitoringError.unauthorized, e activities fica vazio. A exceção é o
// DeviceActivityAuthorization.isOverridden, que o macOS usa para liberar o acesso: com ele ligado as agendas ficam
// guardadas no processo (activities, schedule(for:), events(for:) e stopMonitoring), mas nenhum intervalo dispara,
// porque não há o serviço que chamaria o monitor.

import Foundation
import ManagedSettings
import Darwin

/// trava simples sobre pthread (o Foundation do mOS não tem o NSLock em Swift)
final class _MOSTrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

// MARK: - nomes

public struct DeviceActivityName: RawRepresentable, Equatable, Hashable {
    public var rawValue: String
    public init(_ rawValue: String) { self.rawValue = rawValue }
    public init(rawValue: String) { self.rawValue = rawValue }
    public typealias RawValue = String
}

// MARK: - agenda

public struct DeviceActivitySchedule: Equatable {
    public let intervalStart: DateComponents
    public let intervalEnd: DateComponents
    public let repeats: Bool
    public let warningTime: DateComponents?

    public init(intervalStart: DateComponents, intervalEnd: DateComponents, repeats: Bool,
                warningTime: DateComponents? = nil) {
        self.intervalStart = intervalStart
        self.intervalEnd = intervalEnd
        self.repeats = repeats
        self.warningTime = warningTime
    }

    /// o próximo intervalo (ou o atual, se agora está dentro dele) pelos componentes, no calendário do usuário
    public var nextInterval: DateInterval? {
        let cal = intervalStart.calendar ?? Calendar.current
        let agora = Date()
        // o começo mais recente que já passou: se o fim correspondente ainda não chegou, é o intervalo atual
        if let inicioPassado = cal.nextDate(after: agora, matching: _semCalendario(intervalStart),
                                            matchingPolicy: .nextTime, direction: .backward),
           let fim = cal.nextDate(after: inicioPassado, matching: _semCalendario(intervalEnd), matchingPolicy: .nextTime),
           fim > agora {
            if !repeats, let inicio = cal.date(from: intervalStart), inicio != inicioPassado { return nil }
            return DateInterval(start: inicioPassado, end: fim)
        }
        guard let inicio = cal.nextDate(after: agora, matching: _semCalendario(intervalStart), matchingPolicy: .nextTime),
              let fim = cal.nextDate(after: inicio, matching: _semCalendario(intervalEnd), matchingPolicy: .nextTime)
        else { return nil }
        // uma agenda que não se repete e já passou não tem próximo intervalo
        if !repeats, let absoluto = cal.date(from: intervalStart), absoluto < agora { return nil }
        return DateInterval(start: inicio, end: fim)
    }

    public static func == (a: DeviceActivitySchedule, b: DeviceActivitySchedule) -> Bool {
        a.intervalStart == b.intervalStart && a.intervalEnd == b.intervalEnd && a.repeats == b.repeats
            && a.warningTime == b.warningTime
    }
}

/// o Calendar.nextDate(matching:) recusa componentes com calendar/timeZone preenchidos
func _semCalendario(_ c: DateComponents) -> DateComponents {
    var c = c
    c.calendar = nil
    c.timeZone = nil
    return c
}

// MARK: - eventos

public struct DeviceActivityEvent: Equatable {
    public struct Name: RawRepresentable, Equatable, Hashable {
        public var rawValue: String
        public init(_ rawValue: String) { self.rawValue = rawValue }
        public init(rawValue: String) { self.rawValue = rawValue }
        public typealias RawValue = String
    }

    public let applications: Set<ApplicationToken>
    public let categories: Set<ActivityCategoryToken>
    public let webDomains: Set<WebDomainToken>
    public let threshold: DateComponents
    public let includesPastActivity: Bool

    public init(applications: Set<ApplicationToken> = [], categories: Set<ActivityCategoryToken> = [],
                webDomains: Set<WebDomainToken> = [], threshold: DateComponents) {
        self.init(applications: applications, categories: categories, webDomains: webDomains, threshold: threshold,
                  includesPastActivity: false)
    }

    public init(applications: Set<ApplicationToken> = [], categories: Set<ActivityCategoryToken> = [],
                webDomains: Set<WebDomainToken> = [], threshold: DateComponents, includesPastActivity: Bool) {
        self.applications = applications
        self.categories = categories
        self.webDomains = webDomains
        self.threshold = threshold
        self.includesPastActivity = includesPastActivity
    }

    /// sem apps, categorias nem domínios, o evento conta toda a atividade do aparelho
    public var includesAllActivity: Bool { applications.isEmpty && categories.isEmpty && webDomains.isEmpty }

    public static func == (a: DeviceActivityEvent, b: DeviceActivityEvent) -> Bool {
        a.applications == b.applications && a.categories == b.categories && a.webDomains == b.webDomains
            && a.threshold == b.threshold && a.includesPastActivity == b.includesPastActivity
    }
}

// MARK: - autorização

@objc public protocol DeviceActivityAuthorizing {
    @objc static var isAuthorized: Bool { get }
    @objc static func isAuthorized(_ bundleIdentifier: String) -> Bool
}

@objc public class DeviceActivityAuthorization: NSObject, DeviceActivityAuthorizing {
    static let _trava = _MOSTrava()
    static var _sobreposto = false

    /// só o app que o FamilyControls autorizou; sem o serviço nenhum está, a não ser com isOverridden
    @objc public static func isAuthorized(_ bundleIdentifier: String) -> Bool {
        isOverridden && authorizedClientIdentifiers.contains(bundleIdentifier)
    }

    @objc public static var isAuthorized: Bool { isOverridden }

    /// os ids que o processo atual representa quando a autorização está sobreposta
    @objc public static var authorizedClientIdentifiers: [String] {
        guard isOverridden, let id = Bundle.main.bundleIdentifier else { return [] }
        return [String(id)]
    }

    /// o compartilhamento entre aparelhos pertence à conta do Tempo de Uso, que o mOS não tem
    @objc public static var sharingEnabled: Bool { false }

    @objc public static var isOverridden: Bool {
        get { _trava.lock(); defer { _trava.unlock() }; return _sobreposto }
        set { _trava.lock(); _sobreposto = newValue; _trava.unlock() }
    }

    @objc override dynamic public init() { super.init() }
}

// MARK: - centro

/// as agendas aceitas no processo (só com a autorização sobreposta)
final class _MOSRegistroDeAtividades: @unchecked Sendable {
    static let compartilhado = _MOSRegistroDeAtividades()
    let trava = _MOSTrava()
    var agendas: [DeviceActivityName: DeviceActivitySchedule] = [:]
    var eventos: [DeviceActivityName: [DeviceActivityEvent.Name: DeviceActivityEvent]] = [:]
    var ordem: [DeviceActivityName] = []
}

public struct DeviceActivityCenter {
    public init() {}

    public var activities: [DeviceActivityName] {
        let r = _MOSRegistroDeAtividades.compartilhado
        r.trava.lock(); defer { r.trava.unlock() }
        return r.ordem
    }

    public func schedule(for activity: DeviceActivityName) -> DeviceActivitySchedule? {
        let r = _MOSRegistroDeAtividades.compartilhado
        r.trava.lock(); defer { r.trava.unlock() }
        return r.agendas[activity]
    }

    public func events(for activity: DeviceActivityName) -> [DeviceActivityEvent.Name: DeviceActivityEvent] {
        let r = _MOSRegistroDeAtividades.compartilhado
        r.trava.lock(); defer { r.trava.unlock() }
        return r.eventos[activity] ?? [:]
    }

    public enum MonitoringError: LocalizedError, Hashable {
        case excessiveActivities
        case intervalTooLong
        case intervalTooShort
        case invalidDateComponents
        case unauthorized

        public var errorDescription: String? {
            switch self {
            case .excessiveActivities: return "O app está monitorando atividades demais."
            case .intervalTooLong: return "O intervalo da agenda é longo demais."
            case .intervalTooShort: return "O intervalo da agenda é curto demais."
            case .invalidDateComponents: return "A agenda tem componentes de data inválidos."
            case .unauthorized: return "O app não tem autorização para monitorar a atividade do aparelho."
            }
        }

        public var recoverySuggestion: String? {
            switch self {
            case .excessiveActivities: return "Pare de monitorar outra atividade antes de começar esta."
            case .intervalTooLong: return "Use um intervalo de no máximo uma semana."
            case .intervalTooShort: return "Use um intervalo de pelo menos 15 minutos."
            case .invalidDateComponents: return "Use só componentes de calendário (hora, minuto, dia da semana...)."
            case .unauthorized: return "Peça autorização com o AuthorizationCenter do FamilyControls."
            }
        }
    }

    static let _maximoDeAtividades = 20
    static let _intervaloMinimo: TimeInterval = 15 * 60
    static let _intervaloMaximo: TimeInterval = 7 * 24 * 3600

    static func _valida(_ c: DateComponents) -> Bool {
        // só componentes que se repetem no calendário; segundos e nanossegundos não contam para a agenda
        if c.era != nil || c.yearForWeekOfYear != nil || c.quarter != nil { return false }
        let campos: [Int?] = [c.month, c.day, c.hour, c.minute, c.second, c.weekday, c.weekdayOrdinal,
                              c.weekOfMonth, c.weekOfYear, c.year]
        return campos.contains { $0 != nil } && (c.isValidDate || c.year == nil)
    }

    public func startMonitoring(_ activity: DeviceActivityName, during schedule: DeviceActivitySchedule,
                                events: [DeviceActivityEvent.Name: DeviceActivityEvent] = [:]) throws {
        guard Self._valida(schedule.intervalStart), Self._valida(schedule.intervalEnd) else {
            throw MonitoringError.invalidDateComponents
        }
        if let aviso = schedule.warningTime, aviso.hour == nil, aviso.minute == nil, aviso.second == nil {
            throw MonitoringError.invalidDateComponents
        }
        if let i = schedule.nextInterval {
            if i.duration < Self._intervaloMinimo { throw MonitoringError.intervalTooShort }
            if i.duration > Self._intervaloMaximo { throw MonitoringError.intervalTooLong }
        }
        guard DeviceActivityAuthorization.isAuthorized else { throw MonitoringError.unauthorized }
        let r = _MOSRegistroDeAtividades.compartilhado
        r.trava.lock(); defer { r.trava.unlock() }
        if r.agendas[activity] == nil {
            guard r.ordem.count < Self._maximoDeAtividades else { throw MonitoringError.excessiveActivities }
            r.ordem.append(activity)
        }
        r.agendas[activity] = schedule
        r.eventos[activity] = events
    }

    /// sem argumento para todas
    public func stopMonitoring(_ activities: [DeviceActivityName] = []) {
        let r = _MOSRegistroDeAtividades.compartilhado
        r.trava.lock(); defer { r.trava.unlock() }
        let alvo = activities.isEmpty ? r.ordem : activities
        for a in alvo {
            r.agendas[a] = nil
            r.eventos[a] = nil
        }
        r.ordem.removeAll { alvo.contains($0) }
    }
}

// MARK: - monitor

/// a classe base da extensão: no macOS os métodos da base não fazem nada (a subclasse sobrescreve o que quer
/// tratar), e o serviço do Tempo de Uso é quem os chama; no mOS nenhum intervalo dispara
@objc open class DeviceActivityMonitor: NSObject {
    open func intervalDidStart(for activity: DeviceActivityName) { _registra("intervalDidStart", activity) }
    open func intervalDidEnd(for activity: DeviceActivityName) { _registra("intervalDidEnd", activity) }
    open func eventDidReachThreshold(_ event: DeviceActivityEvent.Name, activity: DeviceActivityName) {
        _registra("eventDidReachThreshold:\(event.rawValue)", activity)
    }
    open func intervalWillStartWarning(for activity: DeviceActivityName) { _registra("intervalWillStartWarning", activity) }
    open func intervalWillEndWarning(for activity: DeviceActivityName) { _registra("intervalWillEndWarning", activity) }
    open func eventWillReachThresholdWarning(_ event: DeviceActivityEvent.Name, activity: DeviceActivityName) {
        _registra("eventWillReachThresholdWarning:\(event.rawValue)", activity)
    }

    /// o último aviso entregue à base (a subclasse que não sobrescreve cai aqui), para diagnóstico
    var _ultimoAviso: String?
    func _registra(_ aviso: String, _ atividade: DeviceActivityName) { _ultimoAviso = aviso + " " + atividade.rawValue }

    @objc override dynamic public init() { super.init() }
}

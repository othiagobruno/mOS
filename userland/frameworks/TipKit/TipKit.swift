// mOS — TipKit.framework (Swift, macOS 14+): dicas de uso que o app mostra uma vez e depois some.
// Reimplementação a partir da documentação pública. O estado de cada dica (vezes mostrada, tempo em tela, invalidada
// e por quê), os valores dos Tips.Parameter e as doações dos Tips.Event ficam num JSON em
// ~/Library/Application Support/<bundle id>/TipKit/tips.json (ou no local de Tips.configure) e sobrevivem a reinícios
// do app, como o datastore da Apple. Nenhuma dica aparece antes de Tips.configure().
//
// Este arquivo tem o núcleo (Tip, AnyTip, Tips, o datastore e a TipView). Os eventos, parâmetros e regras estão em
// TipKitOnda13Regras.swift; TipGroup, erros, opções e construtores em TipKitOnda13Grupo.swift; os estilos, os
// modificadores e o popover em TipKitOnda13Estilo.swift; TipNSView e TipNSPopover em TipKitOnda13AppKit.swift.

public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI" (sem -module-alias, que trocaria o nome mangled)
import Darwin

// MARK: - Protocolos

/// Uma opção de exibição de uma dica (Tips.MaxDisplayCount, Tips.IgnoresDisplayFrequency, Tips.MaxDisplayDuration).
public protocol TipOption: Sendable {}

/// Uma dica. O app declara o título e, se quiser, mensagem, imagem, ações, regras e opções.
@_typeEraser(AnyTip)
public protocol Tip: Identifiable, Sendable {
    var id: String { get }
    var title: Text { get }
    var message: Text? { get }
    var image: Image? { get }
    @Tips.ActionBuilder var actions: [Self.Action] { get }
    @Tips.RuleBuilder var rules: [Self.Rule] { get }
    @Tips.OptionsBuilder var options: [any TipOption] { get }
}

extension Tip {
    public typealias Status = Tips.Status
    public typealias InvalidationReason = Tips.InvalidationReason
    public typealias Action = Tips.Action
    public typealias Rule = Tips.Rule
    public typealias Event = Tips.Event
    public typealias Option = TipOption
    public typealias IgnoresDisplayFrequency = Tips.IgnoresDisplayFrequency
    public typealias MaxDisplayCount = Tips.MaxDisplayCount
    public typealias MaxDisplayDuration = Tips.MaxDisplayDuration
}

extension Tip {
    public var id: String { String(describing: Self.self) }
    public var message: Text? { nil }
    public var image: Image? { nil }
    public var actions: [Self.Action] { [] }
    public var rules: [Self.Rule] { [] }
    public var options: [any TipOption] { [] }

    /// A dica não aparece mais (gravado no datastore).
    public func invalidate(reason: Self.InvalidationReason) {
        _MOSTipStore.shared.invalidate(id, reason)
    }

    public var status: Self.Status { _MOSTipStore.shared.status(of: self) }
    public var shouldDisplay: Bool { status == .available }
}

/// Uma dica qualquer, com o tipo apagado.
public struct AnyTip: Tip {
    let base: any Tip
    public init(_ tip: some Tip) { base = (tip as? AnyTip)?.base ?? tip }
    public init(erasing tip: some Tip) { base = (tip as? AnyTip)?.base ?? tip }
    public var id: String { base.id }
    public var title: Text { base.title }
    public var message: Text? { base.message }
    public var image: Image? { base.image }
    public var actions: [AnyTip.Action] { base.actions }
    public var rules: [AnyTip.Rule] { base.rules }
    public var options: [any TipOption] { base.options }

    /// o tipo da dica de verdade (para showTipsForTesting/hideTipsForTesting)
    var tipoBase: ObjectIdentifier { ObjectIdentifier(type(of: base)) }
}

// MARK: - Tips

public enum Tips {
    public enum InvalidationReason: Hashable, Sendable {
        /// o usuário fez o que a dica ensinava
        case actionPerformed
        /// a dica passou de Tips.MaxDisplayCount
        case displayCountExceeded
        /// a dica passou de Tips.MaxDisplayDuration em tela
        case displayDurationExceeded
        /// o usuário fechou a dica
        case tipClosed

        public static func == (a: InvalidationReason, b: InvalidationReason) -> Bool { a.codigo == b.codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
        public var hashValue: Int { codigo.hashValue }

        /// o nome gravado no datastore
        var codigo: String {
            switch self {
            case .actionPerformed: return "actionPerformed"
            case .displayCountExceeded: return "displayCountExceeded"
            case .displayDurationExceeded: return "displayDurationExceeded"
            case .tipClosed: return "tipClosed"
            }
        }
        init?(codigo: String) {
            switch codigo {
            case "actionPerformed": self = .actionPerformed
            case "displayCountExceeded": self = .displayCountExceeded
            case "displayDurationExceeded": self = .displayDurationExceeded
            case "tipClosed": self = .tipClosed
            default: return nil
            }
        }
    }

    public enum Status: Sendable, Hashable {
        case pending
        case available
        case invalidated(InvalidationReason)
    }

    /// Um botão da dica. O ActionBuilder numera as ações (index) na ordem em que aparecem.
    public struct Action: Identifiable, Sendable {
        public let id: String
        public let index: Int?
        public let label: @Sendable () -> Text
        @preconcurrency public let handler: @MainActor @Sendable () -> Void

        @preconcurrency
        public init(id: String? = nil, perform handler: @escaping @MainActor @Sendable () -> Void = {},
                    _ label: @escaping @Sendable () -> Text) {
            self.id = id ?? UUID().uuidString
            index = nil
            self.label = label
            self.handler = handler
        }

        @preconcurrency
        nonisolated public init(id: String? = nil, title: some StringProtocol,
                                perform handler: @escaping @MainActor @Sendable () -> Void = {}) {
            let t = String(title)
            self.id = id ?? t
            index = nil
            label = { Text(t) }
            self.handler = handler
        }

        init(id: String, index: Int?, label: @escaping @Sendable () -> Text,
             handler: @escaping @MainActor @Sendable () -> Void) {
            self.id = id
            self.index = index
            self.label = label
            self.handler = handler
        }

        @usableFromInline
        internal func with(index: Int) -> Tips.Action {
            Tips.Action(id: id, index: index, label: label, handler: handler)
        }
    }

    /// Uma condição para a dica aparecer; todas as regras da dica precisam ser verdadeiras. Os inicializadores
    /// públicos (parâmetro, evento e composta) estão em TipKitOnda13Regras.swift.
    public struct Rule: Sendable {
        let check: @Sendable () -> Bool
        init(_ check: @escaping @Sendable () -> Bool) { self.check = check }
        var isSatisfied: Bool { check() }
    }

    /// Mostra a dica no máximo N vezes; depois ela é invalidada com .displayCountExceeded.
    public struct MaxDisplayCount: TipOption {
        let count: Int
        public init(_ maxDisplayCount: Int) { count = maxDisplayCount }
    }

    /// A dica aparece mesmo que outra tenha aparecido há pouco (ignora displayFrequency).
    public struct IgnoresDisplayFrequency: TipOption {
        let ignores: Bool
        public init(_ ignoresDisplayFrequency: Bool) { ignores = ignoresDisplayFrequency }
    }

    public struct ConfigurationOption: Sendable {
        enum Kind: Sendable {
            case location(DatastoreLocation)
            case frequency(DisplayFrequency)
            case cloudKit(CloudKitContainer?)
        }
        let kind: Kind

        public struct DatastoreLocation: Equatable, Sendable {
            let url: URL?
            public static var applicationDefault: DatastoreLocation { DatastoreLocation(url: nil) }
            public static func url(_ url: URL) -> DatastoreLocation { DatastoreLocation(url: url) }
            /// O datastore no contêiner do grupo de apps. Se o contêiner não existe e não pode ser criado (o app
            /// não tem acesso a ele), lança TipKitError.missingGroupContainerEntitlements, como na Apple.
            public static func groupContainer(identifier: String) throws -> DatastoreLocation {
                guard !identifier.isEmpty else { throw TipKitError.missingGroupContainerEntitlements }
                let dir = URL.homeDirectory.appending(path: "Library/Group Containers/\(identifier)")
                do {
                    try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
                } catch {
                    throw TipKitError.missingGroupContainerEntitlements
                }
                return DatastoreLocation(url: dir.appending(path: "Library/Application Support/TipKit"))
            }
            public static func == (a: DatastoreLocation, b: DatastoreLocation) -> Bool { a.url == b.url }
        }

        public struct DisplayFrequency: Equatable, Sendable {
            let interval: TimeInterval
            public static var immediate: DisplayFrequency { DisplayFrequency(interval: 0) }
            public static var hourly: DisplayFrequency { DisplayFrequency(interval: 3600) }
            public static var daily: DisplayFrequency { DisplayFrequency(interval: 86400) }
            public static var weekly: DisplayFrequency { DisplayFrequency(interval: 7 * 86400) }
            public static var monthly: DisplayFrequency { DisplayFrequency(interval: 30 * 86400) }
            init(interval: TimeInterval) { self.interval = interval }
            public static func == (a: DisplayFrequency, b: DisplayFrequency) -> Bool { a.interval == b.interval }
        }

        public static func datastoreLocation(_ storeLocation: DatastoreLocation) -> ConfigurationOption {
            ConfigurationOption(kind: .location(storeLocation))
        }
        public static func displayFrequency(_ displayFrequency: DisplayFrequency) -> ConfigurationOption {
            ConfigurationOption(kind: .frequency(displayFrequency))
        }
    }

    /// Liga o TipKit: abre o datastore e passa a mostrar as dicas. Uma segunda chamada lança
    /// TipKitError.tipsDatastoreAlreadyConfigured.
    public static func configure(_ configuration: [ConfigurationOption] = []) throws {
        try _MOSTipStore.shared.configure(configuration)
    }

    /// Apaga o estado de todas as dicas, parâmetros e eventos.
    public static func resetDatastore() throws { try _MOSTipStore.shared.reset() }

    public static func showAllTipsForTesting() { _MOSTipStore.shared.testar(todas: true) }
    public static func hideAllTipsForTesting() { _MOSTipStore.shared.testar(todas: false) }
    public static func showTipsForTesting(_ tips: [any Tip.Type]) {
        _MOSTipStore.shared.testar(tipos: tips.map { ObjectIdentifier($0) }, mostrar: true)
    }
}

// MARK: - Datastore

final class _MOSTipStore: @unchecked Sendable {
    static let shared = _MOSTipStore()

    struct Entry: Codable {
        var displayCount = 0
        /// Tips.InvalidationReason.codigo
        var invalidated: String?
        /// segundos em tela somados (Tips.MaxDisplayDuration)
        var displayDuration: TimeInterval?
    }
    struct Doacao: Codable {
        var date: Date
        /// o DonationInfo em JSON
        var info: Data
    }
    struct File: Codable {
        var tips: [String: Entry] = [:]
        var lastShown: Date?
        /// Tips.Parameter: id → valor em JSON
        var parameters: [String: Data]?
        /// Tips.Event: id → doações, da mais antiga para a mais nova
        var events: [String: [Doacao]]?
    }

    private let lock = _MOSMutex()
    private var file = File()
    private var url: URL?
    private var frequency: TimeInterval = 0
    private(set) var configured = false
    /// showAllTipsForTesting (true) / hideAllTipsForTesting (false)
    private var _override: Bool?
    private var _mostrarTipos: Set<ObjectIdentifier> = []
    private var _esconderTipos: Set<ObjectIdentifier> = []
    /// parâmetros .transient: só na memória
    private var transientes: [String: Data] = [:]
    /// início da exibição em curso de cada dica (para o tempo em tela)
    private var emTela: [String: Date] = [:]
    private var observadores: [UUID: @Sendable () -> Void] = [:]

    static func defaultURL() -> URL {
        let app = Bundle.main.bundleIdentifier ?? ProcessInfo.processInfo.processName
        return URL.homeDirectory.appending(path: "Library/Application Support/\(app)/TipKit")
    }

    func configure(_ opts: [Tips.ConfigurationOption]) throws {
        lock.lock()
        if configured {
            lock.unlock()
            throw TipKitError.tipsDatastoreAlreadyConfigured
        }
        var dir = Self.defaultURL()
        for o in opts {
            switch o.kind {
            case .location(let l): if let u = l.url { dir = u }
            case .frequency(let f): frequency = f.interval
            // Sem conta do iCloud no mOS: o datastore fica só local, como no macOS sem sessão no iCloud.
            case .cloudKit: break
            }
        }
        let u = dir.appending(path: "tips.json")
        if FileManager.default.fileExists(atPath: u.path) {
            file = (try? JSONDecoder().decode(File.self, from: Data(contentsOf: u))) ?? File()
        }
        url = u
        configured = true
        lock.unlock()
        avisar()
    }

    func reset() throws {
        lock.lock()
        file = File()
        transientes = [:]
        do { try writeLocked() } catch { lock.unlock(); throw error }
        lock.unlock()
        avisar()
    }

    private func writeLocked() throws {
        guard let url else { return }
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try JSONEncoder().encode(file).write(to: url, options: .atomic)
    }

    // MARK: observadores (statusUpdates, TipGroup, TipView)

    func observar(_ f: @escaping @Sendable () -> Void) -> UUID {
        let k = UUID()
        lock.lock()
        observadores[k] = f
        lock.unlock()
        return k
    }

    func parar(_ k: UUID) {
        lock.lock()
        observadores[k] = nil
        lock.unlock()
    }

    /// chama os observadores fora da trava
    func avisar() {
        lock.lock()
        let fs = Array(observadores.values)
        lock.unlock()
        for f in fs { f() }
    }

    // MARK: testes

    func testar(todas: Bool) {
        lock.lock()
        _override = todas
        _mostrarTipos = []
        _esconderTipos = []
        lock.unlock()
        avisar()
    }

    func testar(tipos: [ObjectIdentifier], mostrar: Bool) {
        lock.lock()
        for t in tipos {
            if mostrar {
                _mostrarTipos.insert(t)
                _esconderTipos.remove(t)
            } else {
                _esconderTipos.insert(t)
                _mostrarTipos.remove(t)
            }
        }
        lock.unlock()
        avisar()
    }

    // MARK: dicas

    func invalidate(_ id: String, _ r: Tips.InvalidationReason) {
        lock.lock()
        file.tips[id, default: Entry()].invalidated = r.codigo
        if let i = emTela.removeValue(forKey: id) {
            file.tips[id, default: Entry()].displayDuration = (file.tips[id]?.displayDuration ?? 0) + Date().timeIntervalSince(i)
        }
        try? writeLocked()
        lock.unlock()
        avisar()
    }

    /// Tip.resetEligibility(): a dica volta a ser elegível (sem invalidação, contagem nem tempo em tela)
    func reiniciar(_ id: String) {
        lock.lock()
        file.tips[id] = nil
        emTela[id] = nil
        try? writeLocked()
        lock.unlock()
        avisar()
    }

    func status<T: Tip>(of tip: T) -> Tips.Status {
        let rulesOK = tip.rules.allSatisfy { $0.isSatisfied }
        let opcoes = tip.options
        let max = opcoes.compactMap { $0 as? Tips.MaxDisplayCount }.last?.count
        let maxTempo = opcoes.compactMap { $0 as? Tips.MaxDisplayDuration }.last?.duration
        let ignoraFreq = opcoes.compactMap { $0 as? Tips.IgnoresDisplayFrequency }.last?.ignores ?? false
        let tipo = (tip as? AnyTip)?.tipoBase ?? ObjectIdentifier(T.self)
        lock.lock()
        defer { lock.unlock() }
        if _esconderTipos.contains(tipo) { return .pending }
        if _mostrarTipos.contains(tipo) { return .available }
        if let o = _override { return o ? .available : .pending }
        let e = file.tips[tip.id] ?? Entry()
        if let c = e.invalidated, let r = Tips.InvalidationReason(codigo: c) { return .invalidated(r) }
        guard configured, rulesOK else { return .pending }
        if let max, e.displayCount >= max, emTela[tip.id] == nil { return .invalidated(.displayCountExceeded) }
        if let maxTempo {
            var t = e.displayDuration ?? 0
            if let i = emTela[tip.id] { t += Date().timeIntervalSince(i) }
            if t >= maxTempo { return .invalidated(.displayDurationExceeded) }
        }
        // displayFrequency: outra dica apareceu há pouco (a que já está em exibição continua)
        if !ignoraFreq, e.displayCount == 0, frequency > 0, let last = file.lastShown,
           Date().timeIntervalSince(last) < frequency { return .pending }
        return .available
    }

    /// a dica apareceu na tela
    func didDisplay(_ id: String, max: Int?) {
        lock.lock()
        var e = file.tips[id] ?? Entry()
        e.displayCount += 1
        if let max, e.displayCount > max { e.invalidated = Tips.InvalidationReason.displayCountExceeded.codigo }
        file.tips[id] = e
        file.lastShown = Date()
        if emTela[id] == nil { emTela[id] = Date() }
        try? writeLocked()
        lock.unlock()
    }

    /// a dica saiu da tela: soma o tempo em tela
    func didHide(_ id: String) {
        lock.lock()
        if let i = emTela.removeValue(forKey: id) {
            file.tips[id, default: Entry()].displayDuration = (file.tips[id]?.displayDuration ?? 0) + Date().timeIntervalSince(i)
            try? writeLocked()
        }
        lock.unlock()
    }

    func displayCount(_ id: String) -> Int {
        lock.lock()
        defer { lock.unlock() }
        return file.tips[id]?.displayCount ?? 0
    }

    // MARK: parâmetros

    func parametro(_ id: String) -> Data? {
        lock.lock()
        defer { lock.unlock() }
        return transientes[id] ?? file.parameters?[id]
    }

    func gravarParametro(_ id: String, _ d: Data, transiente: Bool) {
        lock.lock()
        if transiente {
            transientes[id] = d
        } else {
            var p = file.parameters ?? [:]
            p[id] = d
            file.parameters = p
            try? writeLocked()
        }
        lock.unlock()
        avisar()
    }

    // MARK: eventos

    func doacoes(_ id: String) -> [Doacao] {
        lock.lock()
        defer { lock.unlock() }
        return file.events?[id] ?? []
    }

    /// Acrescenta uma doação e aplica o limite do evento (as mais antigas saem primeiro).
    func doar(_ id: String, _ d: Doacao, maximo: Int, idadeMaxima: TimeInterval?) {
        lock.lock()
        var ev = file.events ?? [:]
        var l = ev[id] ?? []
        l.append(d)
        if let idadeMaxima {
            let corte = Date().addingTimeInterval(-idadeMaxima)
            l.removeAll { $0.date < corte }
        }
        if l.count > maximo { l.removeFirst(l.count - maximo) }
        ev[id] = l
        file.events = ev
        try? writeLocked()
        lock.unlock()
        avisar()
    }

    func apagarDoacoes(_ id: String) throws {
        lock.lock()
        file.events?[id] = nil
        do { try writeLocked() } catch { lock.unlock(); throw error }
        lock.unlock()
        avisar()
    }
}

// MARK: - TipView

/// A dica embutida na interface: ícone, título, mensagem, ações e o botão de fechar. O desenho fica com o estilo
/// do ambiente (tipViewStyle), o padrão em _MOSEstiloPadraoTip (TipKitOnda13Estilo.swift).
public struct TipView<Content: Tip>: View {
    let tip: AnyTip?
    let arrowEdge: Edge?
    let isPresented: Binding<Bool>?
    let anchorID: AnyHashable?
    let action: @MainActor @Sendable (Tips.Action) -> Void
    /// dentro de um popover (popoverTip/TipNSPopover): sem o balão próprio, o popover já desenha a moldura
    var emPopover = false

    @_disfavoredOverload @preconcurrency
    public init(_ tip: Content, arrowEdge: Edge? = nil,
                action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) {
        self.tip = AnyTip(tip)
        self.arrowEdge = arrowEdge
        isPresented = nil
        anchorID = nil
        self.action = action
    }

    @_disfavoredOverload @preconcurrency
    public init(_ tip: (any Tip)?, arrowEdge: Edge? = nil,
                action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in })
        where Content == AnyTip {
        self.tip = tip.map { AnyTip($0) }
        self.arrowEdge = arrowEdge
        isPresented = nil
        anchorID = nil
        self.action = action
    }

    init(tip: AnyTip?, arrowEdge: Edge?, isPresented: Binding<Bool>?, anchorID: AnyHashable?,
         action: @escaping @MainActor @Sendable (Tips.Action) -> Void) {
        self.tip = tip
        self.arrowEdge = arrowEdge
        self.isPresented = isPresented
        self.anchorID = anchorID
        self.action = action
    }

    /// a mesma dica para dentro de um popover
    func noPopover() -> TipView {
        var c = self
        c.emPopover = true
        return c
    }

    public var body: some View {
        _MOSTipCorpo(tip: tip, arrowEdge: arrowEdge, isPresented: isPresented, anchorID: anchorID,
                     emPopover: emPopover, action: action)
    }
}

/// trava simples sobre pthread_mutex (o Foundation do mOS não traz NSLock)
final class _MOSMutex: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

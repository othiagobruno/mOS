// mOS — TipKit.framework: TipGroup (várias dicas, uma por vez), TipKitError, o acompanhamento do status
// (statusUpdates, shouldDisplayUpdates, resetEligibility), Tips.MaxDisplayDuration, o OptionsBuilder e a opção do
// contêiner do CloudKit.

public import Foundation
public import OpenSwiftUI
public import Observation

// MARK: - TipKitError

/// Os erros do TipKit.
public struct TipKitError: Error, LocalizedError, Hashable {
    let codigo: Int

    /// um valor do predicado de uma regra não pode ser comparado
    public static let invalidPredicateValueType = TipKitError(codigo: 1)
    /// o app não tem acesso ao contêiner do grupo pedido em DatastoreLocation.groupContainer(identifier:)
    public static let missingGroupContainerEntitlements = TipKitError(codigo: 2)
    /// Tips.configure já foi chamado
    public static let tipsDatastoreAlreadyConfigured = TipKitError(codigo: 3)

    public var description: String {
        switch codigo {
        case 1: return "The predicate value type is invalid."
        case 2: return "The app is missing the group container entitlements."
        case 3: return "The tips datastore is already configured."
        default: return "TipKit error \(codigo)."
        }
    }

    public var errorDescription: String? { description }

    public static func == (a: TipKitError, b: TipKitError) -> Bool { a.codigo == b.codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    public var hashValue: Int { codigo.hashValue }
}

extension TipKitError {
    /// `case TipKitError.x:` num catch
    public static func ~= (lhs: TipKitError, rhs: any Error) -> Bool {
        (rhs as? TipKitError) == lhs
    }
}

// MARK: - status ao longo do tempo

/// o último status mandado por um statusUpdates
final class _MOSUltimoStatus: @unchecked Sendable {
    private let trava = _MOSMutex()
    private var valor: Tips.Status?
    /// true se o status mudou (e guarda o novo)
    func trocar(_ s: Tips.Status) -> Bool {
        trava.lock()
        defer { trava.unlock() }
        if valor == s { return false }
        valor = s
        return true
    }
}

extension Tip {
    /// O status atual e cada mudança dele. Muda com o datastore (parâmetros, doações, invalidação) e com o tempo
    /// (a frequência de exibição e o tempo máximo em tela), que é conferido a cada meio segundo.
    public var statusUpdates: AsyncStream<Self.Status> {
        let tip = self
        return AsyncStream { cont in
            let ultimo = _MOSUltimoStatus()
            let conferir: @Sendable () -> Void = {
                let s = tip.status
                if ultimo.trocar(s) { cont.yield(s) }
            }
            conferir()
            let k = _MOSTipStore.shared.observar(conferir)
            let relogio = Task {
                while !Task.isCancelled {
                    try? await Task.sleep(nanoseconds: 500_000_000)
                    conferir()
                }
            }
            cont.onTermination = { _ in
                _MOSTipStore.shared.parar(k)
                relogio.cancel()
            }
        }
    }

    public var shouldDisplayUpdates: AsyncMapSequence<AsyncStream<Self.Status>, Bool> {
        statusUpdates.map { $0 == .available }
    }

    /// A dica volta a ser elegível: some a invalidação, a contagem de exibições e o tempo em tela.
    public func resetEligibility() async {
        _MOSTipStore.shared.reiniciar(id)
    }
}

// MARK: - MaxDisplayDuration

extension Tips {
    /// Mostra a dica por no máximo esse tempo em tela (somado entre as exibições); depois ela é invalidada com
    /// .displayDurationExceeded.
    public struct MaxDisplayDuration: TipOption {
        let duration: TimeInterval
        public init(_ maxDisplayDuration: TimeInterval) { duration = maxDisplayDuration }
    }
}

// MARK: - OptionsBuilder

/// as opções juntadas pelo OptionsBuilder
struct _MOSOpcoes: TipOption {
    var itens: [any TipOption]
    init(_ itens: [any TipOption]) { self.itens = itens }

    static func de(_ o: any TipOption) -> [any TipOption] {
        if let l = o as? _MOSOpcoes { return l.itens }
        return [o]
    }
}

extension Tips {
    @resultBuilder
    public struct OptionsBuilder {
        public static func buildExpression(_ child: some TipOption) -> some TipOption { _MOSOpcoes(_MOSOpcoes.de(child)) }
        @_disfavoredOverload
        public static func buildExpression(_ child: (any TipOption)?) -> some TipOption {
            _MOSOpcoes(child.map { _MOSOpcoes.de($0) } ?? [])
        }
        public static func buildExpression(_ child: [some TipOption]) -> some TipOption {
            _MOSOpcoes(child.flatMap { _MOSOpcoes.de($0) })
        }
        @_disfavoredOverload
        public static func buildExpression(_ child: [(any TipOption)?]) -> some TipOption {
            _MOSOpcoes(child.compactMap { $0 }.flatMap { _MOSOpcoes.de($0) })
        }
        public static func buildEither(first: some TipOption) -> some TipOption { _MOSOpcoes(_MOSOpcoes.de(first)) }
        public static func buildEither(second: some TipOption) -> some TipOption { _MOSOpcoes(_MOSOpcoes.de(second)) }
        public static func buildOptional(_ component: (any TipOption)?) -> some TipOption {
            _MOSOpcoes(component.map { _MOSOpcoes.de($0) } ?? [])
        }
        public static func buildOptional(_ component: [(any TipOption)?]) -> some TipOption {
            _MOSOpcoes(component.compactMap { $0 }.flatMap { _MOSOpcoes.de($0) })
        }
        public static func buildBlock() -> some TipOption { _MOSOpcoes([]) }
        public static func buildPartialBlock(first: some TipOption) -> some TipOption { _MOSOpcoes(_MOSOpcoes.de(first)) }
        public static func buildPartialBlock(accumulated: some TipOption, next: some TipOption) -> some TipOption {
            _MOSOpcoes(_MOSOpcoes.de(accumulated) + _MOSOpcoes.de(next))
        }
        public static func buildFinalResult(_ component: some TipOption) -> [any TipOption] { _MOSOpcoes.de(component) }
    }
}

extension Tips.OptionsBuilder: Sendable {}

// MARK: - CloudKit e testes

extension Tips.ConfigurationOption {
    /// Sincroniza o datastore pelo CloudKit. No mOS não há conta do iCloud: a opção é aceita e o datastore fica só
    /// local, como no macOS sem sessão no iCloud.
    public static func cloudKitContainer(_ cloudKitContainer: CloudKitContainer?) -> Tips.ConfigurationOption {
        Tips.ConfigurationOption(kind: .cloudKit(cloudKitContainer))
    }

    public struct CloudKitContainer: Equatable, Sendable {
        /// nil: o contêiner padrão do app
        let nome: String?
        public static var automatic: CloudKitContainer { CloudKitContainer(nome: nil) }
        public static func named(_ containerName: String) -> CloudKitContainer { CloudKitContainer(nome: containerName) }
        public static func == (a: CloudKitContainer, b: CloudKitContainer) -> Bool { a.nome == b.nome }
    }
}

extension Tips {
    /// Esconde estas dicas (para testes), mesmo que estejam elegíveis.
    public static func hideTipsForTesting(_ tips: [any Tip.Type]) {
        _MOSTipStore.shared.testar(tipos: tips.map { ObjectIdentifier($0) }, mostrar: false)
    }
}

// MARK: - TipGroup

/// Um grupo de dicas que aparecem uma de cada vez.
public final class TipGroup: Sendable {
    /// .firstAvailable: a primeira dica elegível; .ordered: as dicas na ordem, cada uma só depois que as de antes
    /// foram invalidadas.
    public enum Priority: Sendable {
        case firstAvailable
        case ordered

        public static func == (a: Priority, b: Priority) -> Bool {
            switch (a, b) {
            case (.firstAvailable, .firstAvailable), (.ordered, .ordered): return true
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(self == .ordered ? 1 : 0) }
        public var hashValue: Int { (self == .ordered ? 1 : 0).hashValue }
    }

    let prioridade: Priority
    let dicas: [AnyTip]
    private let registro = ObservationRegistrar()
    /// o observador do datastore que avisa a Observation quando a dica da vez pode ter mudado
    private let observador = _MOSCaixaObservador()

    public init(_ priority: Priority = .firstAvailable, @Tips.GroupBuilder _ builder: () -> [any Tip]) {
        prioridade = priority
        dicas = builder().map { AnyTip($0) }
        observador.k = _MOSTipStore.shared.observar { [weak self] in
            Task { @MainActor in self?.avisarObservacao() }
        }
    }

    deinit {
        if let k = observador.k { _MOSTipStore.shared.parar(k) }
    }

    /// a dica da vez, calculada agora
    func escolher() -> AnyTip? {
        switch prioridade {
        case .firstAvailable:
            return dicas.first { $0.status == .available }
        case .ordered:
            for d in dicas {
                switch d.status {
                case .invalidated: continue
                case .available: return d
                case .pending: return nil
                }
            }
            return nil
        }
    }

    @MainActor public final var currentTip: (any Tip)? {
        registro.access(self, keyPath: \.currentTip)
        return escolher()?.base
    }

    /// Cada nova dica da vez.
    public final var currentTipUpdates: some AsyncSequence<any Tip, Never> {
        let grupo = self
        return AsyncStream<any Tip> { cont in
            let ultimo = _MOSUltimaDica()
            let conferir: @Sendable () -> Void = {
                let d = grupo.escolher()
                if ultimo.trocar(d?.id), let d { cont.yield(d.base) }
            }
            conferir()
            let k = _MOSTipStore.shared.observar(conferir)
            let relogio = Task {
                while !Task.isCancelled {
                    try? await Task.sleep(nanoseconds: 500_000_000)
                    conferir()
                }
            }
            cont.onTermination = { _ in
                _MOSTipStore.shared.parar(k)
                relogio.cancel()
            }
        }
    }

    @MainActor func avisarObservacao() {
        registro.withMutation(of: self, keyPath: \.currentTip) {}
    }
}

extension TipGroup: Observable {}

final class _MOSCaixaObservador: @unchecked Sendable {
    var k: UUID?
}

/// o id da última dica da vez mandada por currentTipUpdates
final class _MOSUltimaDica: @unchecked Sendable {
    private let trava = _MOSMutex()
    private var valor: String??
    func trocar(_ s: String?) -> Bool {
        trava.lock()
        defer { trava.unlock() }
        if let v = valor, v == s { return false }
        valor = .some(s)
        return true
    }
}

extension Tips {
    @resultBuilder
    public struct GroupBuilder {
        public static func buildBlock() -> [any Tip] { [] }
        public static func buildBlock(_ components: any Tip...) -> [any Tip] { components }
        public static func buildPartialBlock(first: any Tip) -> [any Tip] { [first] }
        public static func buildPartialBlock(first: [any Tip]) -> [any Tip] { first }
        public static func buildPartialBlock(accumulated: [any Tip], next: any Tip) -> [any Tip] { accumulated + [next] }
        public static func buildPartialBlock(accumulated: [any Tip], next: [any Tip]) -> [any Tip] { accumulated + next }
        public static func buildPartialBlock(first: Void) -> [any Tip] { [] }
        public static func buildPartialBlock(first: Never) -> [any Tip] { switch first {} }
        public static func buildIf(_ element: [any Tip]?) -> [any Tip] { element ?? [] }
        public static func buildEither(first: [any Tip]) -> [any Tip] { first }
        public static func buildEither(second: [any Tip]) -> [any Tip] { second }
        public static func buildArray(_ components: [[any Tip]]) -> [any Tip] { components.flatMap { $0 } }
    }
}

extension Tips.GroupBuilder: Sendable {}

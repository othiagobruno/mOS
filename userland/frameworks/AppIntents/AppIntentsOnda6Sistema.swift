// mOS — AppIntents (onda 6): os intents de sistema que o app adota para a Siri, o Atalhos e o Centro de Controle
// (áudio, treino, mergulho, Live Activity, push-to-talk, câmera, apagar, controles), a depreciação de intents, o
// progresso, o "continuar em primeiro plano", as condições de confirmação e a posse das entidades. As assinaturas são
// as do AppIntents.swiftinterface do SDK, para os nomes mangled saírem iguais.
// Comportamento local, como num Mac sem os serviços do sistema: o intent roda no próprio processo do app, que já está
// em primeiro plano (o "continuar em primeiro plano" só roda a continuação); o filtro de Foco nunca está ativo (o
// current lança SetFocusFilterIntentError.notFound); o contexto da câmera fica guardado só neste processo.

import Foundation
import Darwin

// ---------------------------------------------------------------- trava (o Foundation Swift do mOS não tem NSLock)

final class _AITravaOnda6: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        m.initialize(to: pthread_mutex_t())
        pthread_mutex_init(m, nil)
    }
    deinit {
        pthread_mutex_destroy(m)
        m.deinitialize(count: 1)
        m.deallocate()
    }
    func com<T>(_ corpo: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try corpo()
    }
}

// ---------------------------------------------------------------- intents de sistema sem requisitos próprios

public protocol AudioPlaybackIntent: SystemIntent {}

@available(*, deprecated, renamed: "AudioPlaybackIntent")
public protocol AudioStartingIntent: SystemIntent {}

public protocol AudioRecordingIntent: SystemIntent {}

public protocol LiveActivityIntent: SystemIntent {}

@available(*, deprecated, message: "Use LiveActivityIntent instead.")
public protocol LiveActivityStartingIntent: SystemIntent {}

public protocol PauseWorkoutIntent: SystemIntent {}

public protocol ResumeWorkoutIntent: SystemIntent {}

public protocol PushToTalkTransmissionIntent: SystemIntent {}

public protocol StartDiveIntent: SystemIntent {}

// ---------------------------------------------------------------- apagar entidades

public protocol DeleteIntent: SystemIntent {
    associatedtype Entity: AppEntity
    var entities: [Self.Entity] { get }
}

// ---------------------------------------------------------------- definir um valor

public protocol SetValueIntent<ValueType>: AppIntent {
    associatedtype ValueType: _IntentValue
    var value: Self.ValueType { get set }
}

// ---------------------------------------------------------------- treino

public protocol StartWorkoutIntent: InstanceDisplayRepresentable, SystemIntent {
    associatedtype WorkoutStyle: AppValue
    var workoutStyle: Self.WorkoutStyle { get set }
    static var suggestedWorkouts: [Self] { get }
}

extension StartWorkoutIntent {
    /// começar um treino abre o app, como no macOS
    public static var openAppWhenRun: Bool { true }

    public init(style: Self.WorkoutStyle) {
        self.init()
        self.workoutStyle = style
    }
}

// ---------------------------------------------------------------- câmera

public protocol CameraCaptureIntent: SystemIntent {
    associatedtype AppContext: Decodable, Encodable, Sendable = Never
}

/// o contexto que o app guarda para a extensão de captura, codificado em JSON por tipo de intent; sem o serviço do
/// sistema que o leva à extensão, ele vale só neste processo
enum _AIContextoCameraOnda6 {
    static let trava = _AITravaOnda6()
    nonisolated(unsafe) static var dados: [ObjectIdentifier: Data] = [:]
}

extension CameraCaptureIntent {
    public static var appContext: Self.AppContext? {
        get async throws {
            let d = _AIContextoCameraOnda6.trava.com { _AIContextoCameraOnda6.dados[ObjectIdentifier(Self.self)] }
            guard let d else { return nil }
            return try JSONDecoder().decode(Self.AppContext.self, from: d)
        }
    }

    public static func updateAppContext(_ newContext: Self.AppContext?) async throws {
        let d = try newContext.map { try JSONEncoder().encode($0) }
        _AIContextoCameraOnda6.trava.com { _AIContextoCameraOnda6.dados[ObjectIdentifier(Self.self)] = d }
    }
}

// ---------------------------------------------------------------- controles do Centro de Controle

public protocol ControlConfigurationIntent: AppIntent {
    associatedtype NeverResult where Self.NeverResult == Never
}

extension ControlConfigurationIntent {
    /// um intent de configuração de controle só carrega parâmetros: o sistema não chama perform(). Como no macOS,
    /// chamar é erro de programação (o tipo de retorno é Never)
    public func perform() async throws -> Self.NeverResult {
        fatalError("AppIntents: perform() de um ControlConfigurationIntent (\(Self.self)) não deve ser chamado")
    }
}

// ---------------------------------------------------------------- posse das entidades

public struct EntityOwnership: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    // os valores crus são os deste módulo; o app usa as constantes pelo nome
    public static let unknown = EntityOwnership(rawValue: 1 << 0)
    public static let shared = EntityOwnership(rawValue: 1 << 1)
    public static let `public` = EntityOwnership(rawValue: 1 << 2)
}

public protocol OwnershipProvidingEntity: AppEntity {
    var ownership: EntityOwnership { get }
}

// ---------------------------------------------------------------- filtros de Foco

public enum SetFocusFilterIntentError: LocalizedError, Equatable {
    case notFound
    case missingParameterValue
}
// Hashable sem declarar (enum sem valores associados), como no macOS

extension SetFocusFilterIntent {
    /// o filtro de Foco ativo; o mOS não tem Foco, então nunca há um (o erro documentado para esse caso)
    public static var current: Self {
        get async throws { throw SetFocusFilterIntentError.notFound }
    }
}

// ---------------------------------------------------------------- continuar em primeiro plano

@available(*, deprecated, message: "Please include '.foreground(.dynamic)' in the 'supportedModes' of your app intent instead")
public protocol ForegroundContinuableIntent: AppIntent {}

@available(*, deprecated, message: "Please include '.foreground(.dynamic)' in the 'supportedModes' of your app intent instead")
extension ForegroundContinuableIntent {
    /// o erro que o perform() lança para pedir o primeiro plano
    public func needsToContinueInForegroundError(_ dialog: IntentDialog? = nil,
                                                 continuation: (@MainActor () async throws -> Void)? = nil) -> AppIntentError {
        AppIntentError(reason: "needs to continue in foreground")
    }

    /// o intent já roda dentro do app, que está em primeiro plano: segue direto para a continuação
    @discardableResult
    public func requestToContinueInForeground<ResultValue>(_ dialog: IntentDialog? = nil,
                                                           continuation: @MainActor () async throws -> ResultValue = { () }) async throws -> ResultValue
        where ResultValue: Sendable {
        try await continuation()
    }
}

// ---------------------------------------------------------------- intents depreciados

public struct IntentDeprecation<ReplacementIntent> where ReplacementIntent: AppIntent {
    public var message: LocalizedStringResource
    public var replacedBy: ReplacementIntent.Type?
    public init(message: LocalizedStringResource, replacedBy: ReplacementIntent.Type?) {
        self.message = message
        self.replacedBy = replacedBy
    }
    public init(message: LocalizedStringResource) where ReplacementIntent == Never {
        self.message = message
        replacedBy = nil
    }
    public init(replacedBy: ReplacementIntent.Type) {
        message = LocalizedStringResource(stringLiteral: "")
        self.replacedBy = replacedBy
    }
}

public protocol DeprecatedAppIntent: AppIntent {
    associatedtype ReplacementIntent: AppIntent = Never
    static var deprecation: IntentDeprecation<Self.ReplacementIntent> { get }
}

extension DeprecatedAppIntent {
    /// sem mensagem nem substituto (o padrão do macOS)
    public static var deprecation: IntentDeprecation<Never> { IntentDeprecation<Never>(message: LocalizedStringResource(stringLiteral: "")) }
}

// ---------------------------------------------------------------- progresso

public protocol ProgressReportingIntent: AppIntent {}

/// um Progress por tipo de intent, criado no primeiro acesso: o app atualiza totalUnitCount e completedUnitCount
/// durante o perform() e lê o mesmo objeto
enum _AIProgressoOnda6 {
    static let trava = _AITravaOnda6()
    nonisolated(unsafe) static var tabela: [ObjectIdentifier: Progress] = [:]
    static func progresso(_ tipo: Any.Type) -> Progress {
        trava.com {
            if let p = tabela[ObjectIdentifier(tipo)] { return p }
            let p = Progress.discreteProgress(totalUnitCount: 0)
            tabela[ObjectIdentifier(tipo)] = p
            return p
        }
    }
}

extension ProgressReportingIntent {
    public var progress: Progress { _AIProgressoOnda6.progresso(Self.self) }
}

// ---------------------------------------------------------------- condições de confirmação e tarefas longas

public struct ConfirmationConditions: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    public static let lowConfidenceSource = ConfirmationConditions(rawValue: 1 << 0)
}

public struct LongRunningTaskOptions: OptionSet, Sendable {
    public let rawValue: Int
    public static let requiresGPU = LongRunningTaskOptions(rawValue: 1 << 0)
    public init(rawValue: Int) { self.rawValue = rawValue }
}

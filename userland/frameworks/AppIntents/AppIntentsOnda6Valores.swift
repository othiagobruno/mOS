// mOS — AppIntents (onda 6): os valores pequenos da interface pública (os operadores de comparação do
// ParameterSummary, a família do widget, o tamanho de coleção, as opções de escolha e de confirmação, o motivo de
// cancelamento, o modo corrente do intent, os escopos de busca) e os pedidos ao usuário que o AppIntent faz durante o
// perform(). O mOS não tem a Siri nem o app Atalhos para mostrar o pedido: como no requestConfirmation() do
// AppIntents.swift, a confirmação segue sem perguntar e a escolha fica com a primeira opção que não cancela; uma Task
// cancelada interrompe o pedido com CancellationError. As assinaturas são as do AppIntents.swiftinterface do SDK.

import Foundation

// ---------------------------------------------------------------- operadores de comparação

public enum HasValueComparisonOperator {
    case hasNoValue
    case hasAnyValue
}

public enum EquatableComparisonOperator {
    case notEqualTo
    case equalTo
}

public enum OneOfComparisonOperator {
    case oneOf
}

public enum ComparableComparisonOperator {
    case lessThan
    case lessThanOrEqualTo
    case greaterThan
    case greaterThanOrEqualTo
}

public enum StringComparisonOperator {
    case doesNotContain
    case contains
    case hasPrefix
    case hasSuffix
}

// ---------------------------------------------------------------- widget e coleções

public enum IntentWidgetFamily: _IntentValue {
    case systemSmall
    case systemMedium
    case systemLarge
    case systemExtraLarge
    case systemExtraLargePortrait
    case accessoryCorner
    case accessoryCircular
    case accessoryRectangular
    case accessoryInline

    public typealias Specification = EmptyResolverSpecification<IntentWidgetFamily>
    public typealias UnwrappedType = IntentWidgetFamily
    public typealias ValueType = IntentWidgetFamily
    public static var defaultResolverSpecification: EmptyResolverSpecification<IntentWidgetFamily> {
        EmptyResolverSpecification<IntentWidgetFamily>()
    }
}

/// quantos itens um parâmetro de lista aceita
public struct IntentCollectionSize: ExpressibleByIntegerLiteral, Equatable {
    let minimo: Int
    let maximo: Int

    public init(min: _const Int, max: _const Int) {
        minimo = min
        maximo = max
    }
    public init(exactly: _const Int) {
        minimo = exactly
        maximo = exactly
    }
    public init(integerLiteral value: Int) {
        minimo = value
        maximo = value
    }
    public typealias IntegerLiteralType = Int
}

/// o contexto de áudio de um intent de reprodução
public struct AudioContext: Hashable, Sendable {
    let tipo: String
    public static var nowPlaying: AudioContext { AudioContext(tipo: "nowPlaying") }
}

// ---------------------------------------------------------------- modos

extension IntentModes {
    /// o modo em que o perform() está rodando agora
    public struct Current: Hashable, Equatable, Sendable, CustomDebugStringConvertible {
        let primeiroPlano: Bool

        public static var background: IntentModes.Current { IntentModes.Current(primeiroPlano: false) }
        public static var foreground: IntentModes.Current { IntentModes.Current(primeiroPlano: true) }
        /// o intent roda dentro do processo do app: de segundo plano ele pode ir para o primeiro; no primeiro já está
        public var canContinueInForeground: Bool { !primeiroPlano }
        public var debugDescription: String { primeiroPlano ? "foreground" : "background" }
    }
}

// ---------------------------------------------------------------- escolha, confirmação e cancelamento

public struct IntentChoiceOption: Equatable {
    public let title: LocalizedStringResource
    public let style: IntentChoiceOption.Style

    public init(title: LocalizedStringResource, style: IntentChoiceOption.Style = .default) {
        self.title = title
        self.style = style
    }

    public static var cancel: IntentChoiceOption { IntentChoiceOption(title: "Cancel", style: .cancel) }

    public struct Style: Equatable, Hashable {
        let valor: Int
        public static var cancel: IntentChoiceOption.Style { Style(valor: 1) }
        public static var destructive: IntentChoiceOption.Style { Style(valor: 2) }
        public static var `default`: IntentChoiceOption.Style { Style(valor: 0) }
    }
}

/// o verbo do botão de confirmação
public struct ConfirmationActionName: Sendable {
    let nome: String
    let aceitar: LocalizedStringResource?
    let aceitarAlternativas: [LocalizedStringResource]
    let negar: LocalizedStringResource?
    let negarAlternativas: [LocalizedStringResource]
    let destrutiva: Bool

    init(_ nome: String) {
        self.nome = nome
        aceitar = nil
        aceitarAlternativas = []
        negar = nil
        negarAlternativas = []
        destrutiva = false
    }

    init(aceitar: LocalizedStringResource, aceitarAlternativas: [LocalizedStringResource], negar: LocalizedStringResource,
         negarAlternativas: [LocalizedStringResource], destrutiva: Bool) {
        nome = "custom"
        self.aceitar = aceitar
        self.aceitarAlternativas = aceitarAlternativas
        self.negar = negar
        self.negarAlternativas = negarAlternativas
        self.destrutiva = destrutiva
    }

    public static var add: ConfirmationActionName { ConfirmationActionName("add") }
    public static var addData: ConfirmationActionName { ConfirmationActionName("addData") }
    public static var book: ConfirmationActionName { ConfirmationActionName("book") }
    public static var buy: ConfirmationActionName { ConfirmationActionName("buy") }
    public static var call: ConfirmationActionName { ConfirmationActionName("call") }
    public static var checkIn: ConfirmationActionName { ConfirmationActionName("checkIn") }
    public static var `continue`: ConfirmationActionName { ConfirmationActionName("continue") }
    public static var create: ConfirmationActionName { ConfirmationActionName("create") }
    public static var `do`: ConfirmationActionName { ConfirmationActionName("do") }
    public static var download: ConfirmationActionName { ConfirmationActionName("download") }
    public static var filter: ConfirmationActionName { ConfirmationActionName("filter") }
    public static var find: ConfirmationActionName { ConfirmationActionName("find") }
    public static var get: ConfirmationActionName { ConfirmationActionName("get") }
    public static var go: ConfirmationActionName { ConfirmationActionName("go") }
    public static var log: ConfirmationActionName { ConfirmationActionName("log") }
    public static var open: ConfirmationActionName { ConfirmationActionName("open") }
    public static var order: ConfirmationActionName { ConfirmationActionName("order") }
    public static var pay: ConfirmationActionName { ConfirmationActionName("pay") }
    public static var play: ConfirmationActionName { ConfirmationActionName("play") }
    public static var playSound: ConfirmationActionName { ConfirmationActionName("playSound") }
    public static var post: ConfirmationActionName { ConfirmationActionName("post") }
    public static var request: ConfirmationActionName { ConfirmationActionName("request") }
    public static var run: ConfirmationActionName { ConfirmationActionName("run") }
    public static var search: ConfirmationActionName { ConfirmationActionName("search") }
    public static var send: ConfirmationActionName { ConfirmationActionName("send") }
    public static var set: ConfirmationActionName { ConfirmationActionName("set") }
    public static var share: ConfirmationActionName { ConfirmationActionName("share") }
    public static var start: ConfirmationActionName { ConfirmationActionName("start") }
    public static var startNavigation: ConfirmationActionName { ConfirmationActionName("startNavigation") }
    public static var toggle: ConfirmationActionName { ConfirmationActionName("toggle") }
    public static var turnOff: ConfirmationActionName { ConfirmationActionName("turnOff") }
    public static var turnOn: ConfirmationActionName { ConfirmationActionName("turnOn") }
    public static var view: ConfirmationActionName { ConfirmationActionName("view") }

    public static func custom(acceptLabel: LocalizedStringResource, acceptAlternatives: [LocalizedStringResource],
                              denyLabel: LocalizedStringResource, denyAlternatives: [LocalizedStringResource],
                              destructive: Bool = false) -> ConfirmationActionName {
        ConfirmationActionName(aceitar: acceptLabel, aceitarAlternativas: acceptAlternatives, negar: denyLabel,
                               negarAlternativas: denyAlternatives, destrutiva: destructive)
    }
}

/// por que o sistema cancelou o intent
public struct IntentCancellationReason: Sendable, Equatable, CustomDebugStringConvertible {
    let motivo: String
    public static var timeout: IntentCancellationReason { IntentCancellationReason(motivo: "timeout") }
    public static var userCancelled: IntentCancellationReason { IntentCancellationReason(motivo: "userCancelled") }
    public var debugDescription: String { motivo }
}

public protocol CancellableIntent: AppIntent {}

extension CancellableIntent {
    /// roda a operação; o cancelamento da Task que roda o perform() chama o tratador como cancelamento do usuário
    public func withIntentCancellationHandler<T>(operation: () async throws -> T,
                                                 onCancel handler: @Sendable (IntentCancellationReason) -> Void,
                                                 isolation: isolated (any Actor)? = #isolation) async rethrows -> T {
        try await withTaskCancellationHandler(operation: operation, onCancel: { handler(.userCancelled) }, isolation: isolation)
    }
}

extension AppIntent {
    /// sem a Siri nem o Atalhos não há quem mostre o pedido: a confirmação segue, salvo se a Task foi cancelada
    public func requestConfirmation(conditions: ConfirmationConditions = [], actionName: ConfirmationActionName = .`continue`,
                                    dialog: IntentDialog) async throws {
        try Task.checkCancellation()
    }

    @available(*, deprecated, message: "Please use requestConfirmation(conditions:actionName:dialog:) or requestConfirmation(conditions:actionName:dialog:showDialogAsPrompt:content:)")
    public func requestConfirmation<Result>(result: Result, confirmationActionName: ConfirmationActionName = .`continue`,
                                            showPrompt: Bool = true) async throws where Result: IntentResult {
        try Task.checkCancellation()
    }

    @available(*, deprecated, message: "Please use requestConfirmation(conditions:actionName:dialog:) or requestConfirmation(conditions:actionName:dialog:showDialogAsPrompt:content:)")
    public func requestConfirmation<Result>(output: Result, confirmationActionName: ConfirmationActionName = .`continue`,
                                            showPrompt: Bool = true) async throws where Result: IntentResult {
        try Task.checkCancellation()
    }

    /// a primeira opção que não cancela (sem opções assim, o pedido termina como cancelado)
    public func requestChoice(between options: [IntentChoiceOption], dialog: IntentDialog? = nil) async throws -> IntentChoiceOption {
        try Task.checkCancellation()
        guard let escolha = options.first(where: { $0.style != .cancel }) else { throw CancellationError() }
        return escolha
    }

    public typealias Option = IntentChoiceOption

    /// o erro que o perform() lança para pedir o primeiro plano
    public func needsToContinueInForegroundError(_ dialog: IntentDialog? = nil, alwaysConfirm: Bool = true) -> AppIntentError {
        AppIntentError(reason: "needs to continue in foreground")
    }

    /// o intent já roda no processo do app: segue no mesmo lugar, salvo se a Task foi cancelada
    public func continueInForeground(_ dialog: IntentDialog? = nil, alwaysConfirm: Bool = true) async throws {
        try Task.checkCancellation()
    }
}

// ---------------------------------------------------------------- escopos de busca

public enum StringSearchScope: String, AppEnum {
    case general
    case movies
    case tv
    case freeformVideo

    public static var typeDisplayRepresentation: TypeDisplayRepresentation = "Search Scope"
    public static var caseDisplayRepresentations: [StringSearchScope: DisplayRepresentation] = [
        .general: "General",
        .movies: "Movies",
        .tv: "TV",
        .freeformVideo: "Video",
    ]
}

public enum VideoCategory: String, AppEnum {
    case movies
    case tv
    case freeform

    public static var typeDisplayRepresentation: TypeDisplayRepresentation = "Video Category"
    public static var caseDisplayRepresentations: [VideoCategory: DisplayRepresentation] = [
        .movies: "Movies",
        .tv: "TV",
        .freeform: "Video",
    ]
}

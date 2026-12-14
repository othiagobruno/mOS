// mOS: tipos do SwiftUI da fatia 1 da ABI (valores de comportamento, estilos, gesto de rotação, coleção indexada por
// identificador). As assinaturas seguem o swiftinterface do MacOSX.sdk; os corpos são do mOS. Os tipos de comportamento
// guardam um código inteiro: a igualdade e o hash vêm dele.
public import Foundation
@_spi(ForOpenSwiftUIOnly) public import OpenSwiftUICore
public import CoreGraphics
public import UniformTypeIdentifiers
public import AppKit

// MARK: - comportamentos com valores nomeados

/// Como as ferramentas de escrita agem sobre um texto.
@available(macOS 15.0, *)
public struct WritingToolsBehavior: Sendable, Hashable {
    let _codigo: Int
    public static let automatic = WritingToolsBehavior(_codigo: 0)
    public static let complete = WritingToolsBehavior(_codigo: 1)
    public static let limited = WritingToolsBehavior(_codigo: 2)
    public static let disabled = WritingToolsBehavior(_codigo: 3)
    public static func == (a: WritingToolsBehavior, b: WritingToolsBehavior) -> Bool { a._codigo == b._codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }
    public var hashValue: Int { _codigo.hashValue }
}

// (TabRole mora em UI/MOSFrenteTab.swift, da frente de abas.)

/// Como o campo de busca se comporta na barra de ferramentas.
@available(macOS 26.0, *)
public struct SearchToolbarBehavior: Hashable, Sendable {
    let _codigo: Int
    public static var automatic: SearchToolbarBehavior { SearchToolbarBehavior(_codigo: 0) }
    @available(macOS, unavailable)
    public static var minimize: SearchToolbarBehavior { SearchToolbarBehavior(_codigo: 1) }
    public static func == (a: SearchToolbarBehavior, b: SearchToolbarBehavior) -> Bool { a._codigo == b._codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }
    public var hashValue: Int { _codigo.hashValue }
}

/// Quando uma barra de ferramentas minimizada volta ao tamanho normal.
@available(macOS 26.0, *)
public struct ToolbarMinimizationRestoration: Hashable, Sendable {
    let _codigo: Int
    public static let automatic = ToolbarMinimizationRestoration(_codigo: 0)
    @available(macOS, unavailable)
    public static let atScrollEdge = ToolbarMinimizationRestoration(_codigo: 1)
    public static func == (a: ToolbarMinimizationRestoration, b: ToolbarMinimizationRestoration) -> Bool { a._codigo == b._codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }
    public var hashValue: Int { _codigo.hashValue }
}

/// Opções de personalização de um item de barra de ferramentas.
@available(macOS 13.0, *)
public struct ToolbarCustomizationOptions: OptionSet, Sendable {
    public typealias RawValue = Int
    public var rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    /// O item fica sempre disponível no painel de personalização.
    public static var alwaysAvailable: ToolbarCustomizationOptions { ToolbarCustomizationOptions(rawValue: 1 << 0) }
}

/// Quando os escopos de busca aparecem.
@available(macOS 13.3, *)
public struct SearchScopeActivation {
    let _codigo: Int
    public static var automatic: SearchScopeActivation { SearchScopeActivation(_codigo: 0) }
    public static var onTextEntry: SearchScopeActivation { SearchScopeActivation(_codigo: 1) }
    public static var onSearchPresentation: SearchScopeActivation { SearchScopeActivation(_codigo: 2) }
}

/// O efeito aplicado ao redor de uma cena imersiva. No mOS não há cena imersiva: o valor só é guardado.
@available(macOS 26.0, *)
public struct SurroundingsEffect: Equatable {
    enum _Tipo: Equatable {
        case escurecer(Double)
        case multiplicar(Color)
    }
    let _tipo: _Tipo
    @available(macOS, unavailable)
    public static var systemDark: SurroundingsEffect { .dark }
    public static func == (a: SurroundingsEffect, b: SurroundingsEffect) -> Bool { a._tipo == b._tipo }
}

@available(macOS 26.0, *)
extension SurroundingsEffect {
    public static var semiDark: SurroundingsEffect { SurroundingsEffect(_tipo: .escurecer(0.4)) }
    public static var dark: SurroundingsEffect { SurroundingsEffect(_tipo: .escurecer(0.7)) }
    public static var ultraDark: SurroundingsEffect { SurroundingsEffect(_tipo: .escurecer(0.9)) }
    public static func colorMultiply(_ color: Color) -> SurroundingsEffect { SurroundingsEffect(_tipo: .multiplicar(color)) }
    public static func dim(intensity: Double) -> SurroundingsEffect { SurroundingsEffect(_tipo: .escurecer(min(max(intensity, 0), 1))) }
}

/// O que um ambiente imersivo faz com os outros. Só existe no visionOS.
@available(macOS, unavailable)
public struct ImmersiveEnvironmentBehavior: Equatable, Sendable {
    let _codigo: Int
    public static var automatic: ImmersiveEnvironmentBehavior { ImmersiveEnvironmentBehavior(_codigo: 0) }
    public static var coexist: ImmersiveEnvironmentBehavior { ImmersiveEnvironmentBehavior(_codigo: 1) }
    public static var replace: ImmersiveEnvironmentBehavior { ImmersiveEnvironmentBehavior(_codigo: 2) }
    public static func == (a: ImmersiveEnvironmentBehavior, b: ImmersiveEnvironmentBehavior) -> Bool { a._codigo == b._codigo }
}

// MARK: - lápis (o mOS não tem lápis: estes valores só chegam por quem os cria)

/// A pose do lápis sobre a tela.
@available(macOS 14.5, *)
public struct PencilHoverPose: Hashable {
    public let location: CGPoint
    public let anchor: UnitPoint
    public let zDistance: CGFloat
    public let altitude: Angle
    public let azimuth: Angle
    public let roll: Angle
    public func hash(into hasher: inout Hasher) {
        hasher.combine(location.x); hasher.combine(location.y)
        hasher.combine(anchor.x); hasher.combine(anchor.y)
        hasher.combine(zDistance)
        hasher.combine(altitude.radians); hasher.combine(azimuth.radians); hasher.combine(roll.radians)
    }
    public static func == (a: PencilHoverPose, b: PencilHoverPose) -> Bool {
        a.location == b.location && a.anchor == b.anchor && a.zDistance == b.zDistance
            && a.altitude == b.altitude && a.azimuth == b.azimuth && a.roll == b.roll
    }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

/// A ação que o usuário prefere para o toque duplo ou o aperto do lápis.
@available(macOS 14.5, *)
public struct PencilPreferredAction: Hashable {
    let _codigo: Int
    public static let switchEraser = PencilPreferredAction(_codigo: 1)
    public static let switchPrevious = PencilPreferredAction(_codigo: 2)
    public static let showColorPalette = PencilPreferredAction(_codigo: 3)
    public static let showInkAttributes = PencilPreferredAction(_codigo: 4)
    public static let showContextualPalette = PencilPreferredAction(_codigo: 5)
    public static let runSystemShortcut = PencilPreferredAction(_codigo: 6)
    public static let ignore = PencilPreferredAction(_codigo: 0)
    public static func == (a: PencilPreferredAction, b: PencilPreferredAction) -> Bool { a._codigo == b._codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_codigo) }
    public var hashValue: Int { _codigo.hashValue }
}

// MARK: - documentos

/// A configuração de escrita de um documento: o tipo de conteúdo pedido.
@available(macOS 26.0, *)
public struct DocumentWriteConfiguration {
    let _tipo: UTType
    public var contentType: UTType { _tipo }
}

@available(macOS 26.0, *)
extension DocumentWriteConfiguration: CustomStringConvertible {
    public var description: String { "DocumentWriteConfiguration(contentType: \(_tipo.identifier))" }
}

/// Abre um documento num arquivo. No mOS o arquivo vai para o aplicativo que o sistema associa ao tipo.
@available(macOS 13.0, *)
@_Concurrency.MainActor public struct OpenDocumentAction {
    init() {}
    @_Concurrency.MainActor public func callAsFunction(at url: URL) async throws {
        if !NSWorkspace.shared.open(url) {
            throw CocoaError(.fileReadUnknown)
        }
    }
}

// MARK: - gesto de rotação

/// O gesto de girar com dois dedos. O mOS não recebe rotação do trackpad: o gesto nunca é reconhecido.
@available(macOS, introduced: 10.15, deprecated: 100000.0, renamed: "RotateGesture")
nonisolated public struct RotationGesture: PrimitiveGesture, PubliclyPrimitiveGesture, Gesture {
    public var minimumAngleDelta: Angle
    nonisolated public init(minimumAngleDelta: Angle = .degrees(1)) {
        self.minimumAngleDelta = minimumAngleDelta
    }
    /// O corpo interno: um gesto que sempre falha (o mOS não entrega rotação do trackpad).
    public var internalBody: some Gesture<Angle> { EmptyGesture<Angle>() }
    public static func _makeGesture(gesture: _GraphValue<RotationGesture>, inputs: _GestureInputs) -> _GestureOutputs<Angle> {
        makeGesture(gesture: gesture, inputs: inputs)
    }
    public typealias Value = Angle
    public typealias Body = Never
}

// MARK: - coleção indexada por identificador

/// A coleção que o ForEach monta sobre um Binding de coleção: cada elemento leva o índice na base e o identificador.
@available(macOS 13.0, *)
public struct IndexedIdentifierCollection<Base, ID>: Collection where Base: Collection, ID: Hashable {
    public struct Element {
        let _indice: Base.Index
        let _id: ID
    }
    public typealias Index = Base.Index
    let _base: Base
    let _idDe: (Base.Element) -> ID

    init(_base: Base, id: KeyPath<Base.Element, ID>) {
        self._base = _base
        self._idDe = { $0[keyPath: id] }
    }

    public var startIndex: IndexedIdentifierCollection<Base, ID>.Index { _base.startIndex }
    public var endIndex: IndexedIdentifierCollection<Base, ID>.Index { _base.endIndex }
    public subscript(position: IndexedIdentifierCollection<Base, ID>.Index) -> IndexedIdentifierCollection<Base, ID>.Element {
        Element(_indice: position, _id: _idDe(_base[position]))
    }
    public func index(after i: IndexedIdentifierCollection<Base, ID>.Index) -> IndexedIdentifierCollection<Base, ID>.Index {
        _base.index(after: i)
    }
}

@available(macOS 13.0, *)
extension IndexedIdentifierCollection: BidirectionalCollection where Base: BidirectionalCollection {
    public func index(before i: IndexedIdentifierCollection<Base, ID>.Index) -> IndexedIdentifierCollection<Base, ID>.Index {
        _base.index(before: i)
    }
}

@available(macOS 13.0, *)
extension IndexedIdentifierCollection: RandomAccessCollection where Base: RandomAccessCollection {
    public func index(_ i: IndexedIdentifierCollection<Base, ID>.Index, offsetBy distance: Int) -> IndexedIdentifierCollection<Base, ID>.Index {
        _base.index(i, offsetBy: distance)
    }
    public func distance(from start: IndexedIdentifierCollection<Base, ID>.Index, to end: IndexedIdentifierCollection<Base, ID>.Index) -> Int {
        _base.distance(from: start, to: end)
    }
}

// MARK: - folha de ações (API antiga)

/// Uma folha de ações: título, mensagem e botões. No mOS aparece como o cartão de alerta, com os mesmos botões.
@available(macOS, unavailable)
public struct ActionSheet {
    var _titulo: Text
    var _mensagem: Text?
    var _botoes: [ActionSheet.Button]
    public init(title: Text, message: Text? = nil, buttons: [ActionSheet.Button] = [.cancel()]) {
        _titulo = title
        _mensagem = message
        _botoes = buttons
    }
    public typealias Button = Alert.Button

    var _mosAlerta: Alert {
        var a = Alert(title: _titulo, message: _mensagem)
        a.buttons = _botoes
        return a
    }
}

/// O texto que um alerta de erro mostra: a descrição localizada do erro.
func _mosTextoDoErro(_ erro: any Error) -> String {
    (erro as? LocalizedError)?.errorDescription ?? erro.localizedDescription
}

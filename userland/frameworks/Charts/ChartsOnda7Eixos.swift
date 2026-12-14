// mOS — Charts.framework: os eixos. AxisContent (AxisMarks e as composições), AxisMark (AxisGridLine, AxisTick,
// AxisValueLabel e as composições), os construtores dos dois, AxisValue, os presets/posições/valores e os
// modificadores de View chartXAxis/chartYAxis/chartXAxisLabel/... e chartXAxisStyle. Os eixos também são coletados
// por valor: AxisMarks guarda a configuração e a função que monta as marcas de cada valor do eixo; o desenho está em
// ChartsOnda7Chart.swift.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - modelo interno

/// Uma peça de uma marca de eixo.
internal enum _CEixoPeca {
    case grade(centrada: Bool?, traco: StrokeStyle?)
    case tique(centrada: Bool?, comprimento: AxisTick.Length, traco: StrokeStyle?)
    case rotulo(_CEixoRotulo)
}

internal struct _CEixoRotulo {
    var centrado: Bool?
    var ancora: UnitPoint?
    var orientacao: AxisValueLabelOrientation
    var colisao: AxisValueLabelCollisionResolution
    var espacoH: CGFloat?
    var espacoV: CGFloat?
    var vista: AnyView?
    var formato: ((_CV) -> String)?
}

/// Uma peça com o estilo dos modificadores de AxisMark.
internal struct _CEixoPecaEstilizada {
    var peca: _CEixoPeca
    var estilo: AnyShapeStyle?
    var fonte: Font?
    var deslocamento: CGSize
}

internal final class _CEixoPecas {
    var pecas: [_CEixoPecaEstilizada] = []
}

/// Um AxisMarks coletado.
internal struct _CEixoMarcas {
    var preset: AxisMarkPreset
    var posicao: AxisMarkPosition
    var valores: AxisMarkValues
    var explicitos: [_CV]?
    var pecas: (AxisValue) -> [_CEixoPecaEstilizada]
    var camada: Bool
}

internal final class _CEixoColetor {
    var marcas: [_CEixoMarcas] = []
    var camada = false
}

// MARK: - AxisContent

public struct _AxisContentInputs {
    internal var _coletor: _CEixoColetor
    internal init(_coletor: _CEixoColetor) { self._coletor = _coletor }
}

public struct _AxisContentOutputs {
    internal init() {}
}

/// O conteúdo de um eixo: AxisMarks e as composições deles.
@available(macOS 13.0, iOS 16.0, *)
public protocol AxisContent {
    static func _makeAxisContent(_ content: Self, _ inputs: _AxisContentInputs) -> _AxisContentOutputs
}

@available(macOS 13.0, iOS 16.0, *)
extension Never: AxisContent {
    public static func _makeAxisContent(_ content: Never, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        switch content {}
    }
}

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct AnyAxisContent: AxisContent {
    @usableFromInline
    internal let storage: any AxisContent

    @inlinable nonisolated public init(_ content: any AxisContent) {
        storage = content
    }

    @inlinable nonisolated public init(erasing content: some AxisContent) {
        self.init(content)
    }

    public static func _makeAxisContent(_ content: AnyAxisContent, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        func abrir<C: AxisContent>(_ c: C) -> _AxisContentOutputs { C._makeAxisContent(c, inputs) }
        return abrir(content.storage)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Optional: AxisContent where Wrapped: AxisContent {
    public static func _makeAxisContent(_ content: Wrapped?, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        if let c = content { return Wrapped._makeAxisContent(c, inputs) }
        return _AxisContentOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension BuilderConditional: AxisContent where TrueContent: AxisContent, FalseContent: AxisContent {
    public static func _makeAxisContent(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        switch content.storage {
        case let .trueContent(t): return TrueContent._makeAxisContent(t, inputs)
        case let .falseContent(f): return FalseContent._makeAxisContent(f, inputs)
        }
    }
}

extension BuilderEmpty: AxisContent {
    @usableFromInline
    internal static func _makeAxisContent(_: BuilderEmpty, _: _AxisContentInputs) -> _AxisContentOutputs {
        _AxisContentOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
@resultBuilder public struct AxisContentBuilder {
    @_alwaysEmitIntoClient public static func buildBlock() -> some AxisContent {
        BuilderEmpty()
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock<T>(first content: T) -> T where T: AxisContent {
        content
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock(accumulated: some AxisContent, next: some AxisContent) -> some AxisContent {
        BuilderPair(accumulated, next)
    }

    @_alwaysEmitIntoClient public static func buildBlock<T>(_ content: T) -> T where T: AxisContent {
        content
    }

    @_alwaysEmitIntoClient @_disfavoredOverload public static func buildBlock<each T>(_ content: repeat each T) -> some AxisContent where repeat each T: AxisContent {
        BuilderTuple(elements: (repeat each content))
    }

    @_alwaysEmitIntoClient public static func buildIf<T>(_ content: T?) -> T? where T: AxisContent {
        content
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(first: T1) -> BuilderConditional<T1, T2> where T1: AxisContent, T2: AxisContent {
        .init(storage: .trueContent(first))
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(second: T2) -> BuilderConditional<T1, T2> where T1: AxisContent, T2: AxisContent {
        .init(storage: .falseContent(second))
    }

    @_alwaysEmitIntoClient public static func buildLimitedAvailability<Content>(_ content: Content) -> AnyAxisContent where Content: AxisContent {
        AnyAxisContent(content)
    }

    @_alwaysEmitIntoClient public static func buildExpression<Content>(_ content: Content) -> Content where Content: AxisContent {
        content
    }
}

extension BuilderTuple: AxisContent where repeat each T: AxisContent {
    @usableFromInline
    internal static func _makeAxisContent(_ content: BuilderTuple<repeat each T>, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        func um<C: AxisContent>(_ c: C) { _ = C._makeAxisContent(c, inputs) }
        repeat um(each content.elements)
        return _AxisContentOutputs()
    }
}

extension BuilderPair: AxisContent where T0: AxisContent, T1: AxisContent {
    @inlinable internal init(_ first: T0, _ second: T1) {
        self.first = first
        self.firstConformance = T0.conformanceToAxisContent
        self.second = second
        self.secondConformance = T1.conformanceToAxisContent
    }

    @usableFromInline
    internal static func _makeAxisContent(_ content: BuilderPair<T0, T1>, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        _ = T0._makeAxisContent(content.first, inputs)
        return T1._makeAxisContent(content.second, inputs)
    }
}

/// O conteúdo de eixo desenhado numa camada própria.
internal struct _CEixoCamada<C: AxisContent>: AxisContent {
    var conteudo: C

    static func _makeAxisContent(_ content: _CEixoCamada<C>, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        let k = _CEixoColetor()
        _ = C._makeAxisContent(content.conteudo, _AxisContentInputs(_coletor: k))
        for var m in k.marcas {
            m.camada = true
            inputs._coletor.marcas.append(m)
        }
        return _AxisContentOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AxisContent {
    /// as marcas do eixo são compostas numa camada à parte (como um compositingGroup)
    public func compositingLayer() -> some AxisContent {
        _CEixoCamada(conteudo: self)
    }
}

// MARK: - AxisMark

public struct _AxisMarkCollectInputs {
    internal var _pecas: _CEixoPecas
    internal var _estilo: AnyShapeStyle?
    internal var _fonte: Font?
    internal var _deslocamento: CGSize

    internal init(_pecas: _CEixoPecas) {
        self._pecas = _pecas
        self._estilo = nil
        self._fonte = nil
        self._deslocamento = .zero
    }

    internal func acrescentar(_ p: _CEixoPeca) {
        _pecas.pecas.append(_CEixoPecaEstilizada(peca: p, estilo: _estilo, fonte: _fonte, deslocamento: _deslocamento))
    }
}

public struct _AxisMarkCollectOutputs {
    internal init() {}
}

public struct _AxisMarkLayoutInputs {
    internal var _coleta: _AxisMarkCollectInputs
    internal init(_coleta: _AxisMarkCollectInputs) { self._coleta = _coleta }
}

public struct _AxisMarkRenderInputs {
    internal var _coleta: _AxisMarkCollectInputs
    internal init(_coleta: _AxisMarkCollectInputs) { self._coleta = _coleta }
}

public struct _AxisMarkRenderOutputs {
    internal init() {}
}

/// Uma marca de eixo: linha de grade, tique ou rótulo, e as composições delas.
@available(macOS 13.0, iOS 16.0, *)
public protocol AxisMark {
    static func _layoutAxisMark(_ content: Self, _ inputs: _AxisMarkLayoutInputs)
    static func _renderAxisMark(_ content: Self, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs
    static func _collectAxisMark(_ content: Self, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs
}

@available(macOS 13.0, iOS 16.0, *)
extension Never: AxisMark {
    public static func _layoutAxisMark(_ content: Never, _ inputs: _AxisMarkLayoutInputs) { switch content {} }
    public static func _renderAxisMark(_ content: Never, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs { switch content {} }
    public static func _collectAxisMark(_ content: Never, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs { switch content {} }
}

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct AnyAxisMark: AxisMark {
    @usableFromInline
    internal let storage: any AxisMark

    @inlinable nonisolated public init(_ content: any AxisMark) {
        storage = content
    }

    @inlinable nonisolated public init(erasing content: some AxisMark) {
        self.init(content)
    }

    public static func _layoutAxisMark(_ content: AnyAxisMark, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: AnyAxisMark, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: AnyAxisMark, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        func abrir<M: AxisMark>(_ m: M) -> _AxisMarkCollectOutputs { M._collectAxisMark(m, inputs) }
        return abrir(content.storage)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Optional: AxisMark where Wrapped: AxisMark {
    public static func _layoutAxisMark(_ content: Wrapped?, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: Wrapped?, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: Optional<Wrapped>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        if let m = content { return Wrapped._collectAxisMark(m, inputs) }
        return _AxisMarkCollectOutputs()
    }
}

extension BuilderEmpty: AxisMark {
    @usableFromInline
    internal static func _layoutAxisMark(_: BuilderEmpty, _: _AxisMarkLayoutInputs) {}

    @usableFromInline
    internal static func _renderAxisMark(_: BuilderEmpty, _: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _AxisMarkRenderOutputs()
    }

    /// vazio: nenhuma peça
    @usableFromInline
    internal static func _collectAxisMark(_: BuilderEmpty, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        _AxisMarkCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension BuilderConditional: AxisMark where TrueContent: AxisMark, FalseContent: AxisMark {
    public static func _layoutAxisMark(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        switch content.storage {
        case let .trueContent(t): return TrueContent._collectAxisMark(t, inputs)
        case let .falseContent(f): return FalseContent._collectAxisMark(f, inputs)
        }
    }
}

@available(macOS 13.0, iOS 16.0, *)
@resultBuilder public struct AxisMarkBuilder {
    @_alwaysEmitIntoClient public static func buildBlock() -> some AxisMark {
        BuilderEmpty()
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock<T>(first content: T) -> T where T: AxisMark {
        return content
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock(accumulated: some AxisMark, next: some AxisMark) -> some AxisMark {
        BuilderPair(accumulated, next)
    }

    @_alwaysEmitIntoClient public static func buildBlock<T>(_ content: T) -> T where T: AxisMark {
        content
    }

    @_alwaysEmitIntoClient @_disfavoredOverload public static func buildBlock<each T>(_ content: repeat each T) -> some AxisMark where repeat each T: AxisMark {
        BuilderTuple(elements: (repeat each content))
    }

    @_alwaysEmitIntoClient public static func buildIf<T>(_ content: T?) -> T? where T: AxisMark {
        return content
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(first: T1) -> BuilderConditional<T1, T2> where T1: AxisMark, T2: AxisMark {
        return .init(storage: .trueContent(first))
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(second: T2) -> BuilderConditional<T1, T2> where T1: AxisMark, T2: AxisMark {
        return .init(storage: .falseContent(second))
    }

    @_alwaysEmitIntoClient public static func buildLimitedAvailability<Content>(_ content: Content) -> AnyAxisMark where Content: AxisMark {
        return AnyAxisMark(content)
    }

    @_alwaysEmitIntoClient public static func buildExpression<Content>(_ content: Content) -> Content where Content: AxisMark {
        content
    }
}

extension BuilderTuple: AxisMark where repeat each T: AxisMark {
    @usableFromInline
    internal static func _layoutAxisMark(_ content: BuilderTuple<repeat each T>, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    @usableFromInline
    internal static func _renderAxisMark(_ content: BuilderTuple<repeat each T>, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    @usableFromInline
    internal static func _collectAxisMark(_ content: BuilderTuple<repeat each T>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        func um<M: AxisMark>(_ m: M) { _ = M._collectAxisMark(m, inputs) }
        repeat um(each content.elements)
        return _AxisMarkCollectOutputs()
    }
}

extension BuilderPair: AxisMark where T0: AxisMark, T1: AxisMark {
    @inlinable internal init(_ first: T0, _ second: T1) {
        self.first = first
        self.firstConformance = T0.conformanceToAxisMark
        self.second = second
        self.secondConformance = T1.conformanceToAxisMark
    }

    @usableFromInline
    internal static func _layoutAxisMark(_ content: BuilderPair<T0, T1>, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    @usableFromInline
    internal static func _renderAxisMark(_ content: BuilderPair<T0, T1>, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    @usableFromInline
    internal static func _collectAxisMark(_ content: BuilderPair<T0, T1>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        _ = T0._collectAxisMark(content.first, inputs)
        return T1._collectAxisMark(content.second, inputs)
    }
}

/// Um modificador de estilo de AxisMark.
internal struct _CEixoMarcaModificada<M: AxisMark>: AxisMark {
    var marca: M
    var aplicar: (inout _AxisMarkCollectInputs) -> Void

    static func _layoutAxisMark(_ content: _CEixoMarcaModificada<M>, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    static func _renderAxisMark(_ content: _CEixoMarcaModificada<M>, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    static func _collectAxisMark(_ content: _CEixoMarcaModificada<M>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        var i = inputs
        content.aplicar(&i)
        return M._collectAxisMark(content.marca, i)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AxisMark {
    public func foregroundStyle<S>(_ style: S) -> some AxisMark where S: ShapeStyle {
        let a = AnyShapeStyle(style)
        return _CEixoMarcaModificada(marca: self) { $0._estilo = a }
    }

    public func font(_ font: Font?) -> some AxisMark {
        _CEixoMarcaModificada(marca: self) { $0._fonte = font }
    }

    public func offset(x: CGFloat = 0, y: CGFloat = 0) -> some AxisMark {
        _CEixoMarcaModificada(marca: self) {
            $0._deslocamento = CGSize(width: $0._deslocamento.width + x, height: $0._deslocamento.height + y)
        }
    }

    public func offset(_ offset: CGSize) -> some AxisMark {
        self.offset(x: offset.width, y: offset.height)
    }
}

// MARK: - peças

@available(macOS 13.0, iOS 16.0, *)
public struct AxisGridLine: AxisMark {
    internal var _centrada: Bool?
    internal var _traco: StrokeStyle?

    nonisolated public init(centered: Bool? = nil, stroke: StrokeStyle? = nil) {
        self._centrada = centered
        self._traco = stroke
    }

    public static func _layoutAxisMark(_ content: AxisGridLine, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: AxisGridLine, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: AxisGridLine, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        inputs.acrescentar(.grade(centrada: content._centrada, traco: content._traco))
        return _AxisMarkCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisTick: AxisMark {
    internal var _centrada: Bool?
    internal var _comprimento: AxisTick.Length
    internal var _traco: StrokeStyle?

    nonisolated public init(centered: Bool? = nil, length: AxisTick.Length = .automatic, stroke: StrokeStyle? = nil) {
        self._centrada = centered
        self._comprimento = length
        self._traco = stroke
    }

    nonisolated public init(centered: Bool? = nil, length: CGFloat, stroke: StrokeStyle? = nil) {
        self.init(centered: centered, length: AxisTick.Length(_k: 3, _v: length), stroke: stroke)
    }

    public struct Length: CustomStringConvertible {
        /// 0 automático, 1 até o rótulo, 2 até o rótulo mais longo, 3 fixo
        internal let _k: Int
        internal let _v: CGFloat

        public static var automatic: AxisTick.Length { Length(_k: 0, _v: 0) }
        public static var label: AxisTick.Length { Length(_k: 1, _v: 0) }
        public static func label(extendPastBy: CGFloat = 0) -> AxisTick.Length { Length(_k: 1, _v: extendPastBy) }
        public static var longestLabel: AxisTick.Length { Length(_k: 2, _v: 0) }
        public static func longestLabel(extendPastBy: CGFloat = 0) -> AxisTick.Length { Length(_k: 2, _v: extendPastBy) }

        public var description: String {
            switch _k {
            case 1: return _v == 0 ? "label" : "label(extendPastBy: \(_v))"
            case 2: return _v == 0 ? "longestLabel" : "longestLabel(extendPastBy: \(_v))"
            case 3: return "\(_v)"
            default: return "automatic"
            }
        }
    }

    public static func _layoutAxisMark(_ content: AxisTick, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: AxisTick, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: AxisTick, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        inputs.acrescentar(.tique(centrada: content._centrada, comprimento: content._comprimento, traco: content._traco))
        return _AxisMarkCollectOutputs()
    }
}

/// Um valor do eixo, passado ao bloco de AxisMarks.
@available(macOS 13.0, iOS 16.0, *)
public struct AxisValue: Sendable {
    internal let _valor: _CV
    internal let _indice: Int
    internal let _total: Int

    internal init(_valor: _CV, _indice: Int, _total: Int) {
        self._valor = _valor
        self._indice = _indice
        self._total = _total
    }

    public func `as`<P>(_ type: P.Type) -> P? where P: Plottable {
        _cdeValor(_valor, como: type)
    }

    public var index: Int { _indice }
    public var count: Int { _total }
}

extension _CV: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisValueLabelOrientation: CustomStringConvertible {
    /// 0 automático, 1 horizontal, 2 vertical, 3 vertical invertido
    internal let _k: Int

    public static var automatic: AxisValueLabelOrientation { .init(_k: 0) }
    public static var horizontal: AxisValueLabelOrientation { .init(_k: 1) }
    public static var vertical: AxisValueLabelOrientation { .init(_k: 2) }
    public static var verticalReversed: AxisValueLabelOrientation { .init(_k: 3) }

    public var description: String {
        ["automatic", "horizontal", "vertical", "verticalReversed"][_k]
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisValueLabelCollisionResolution: CustomStringConvertible {
    /// 0 automático, 1 guloso, 2 truncar, 3 desligado
    internal let _k: Int
    internal let _prioridade: Double
    internal let _espacoMinimo: CGFloat?

    public static var automatic: AxisValueLabelCollisionResolution { .init(_k: 0, _prioridade: 0, _espacoMinimo: nil) }
    public static var greedy: AxisValueLabelCollisionResolution { .init(_k: 1, _prioridade: 0, _espacoMinimo: nil) }
    public static func greedy(priority: Double = 0, minimumSpacing: CGFloat? = nil) -> AxisValueLabelCollisionResolution {
        .init(_k: 1, _prioridade: priority, _espacoMinimo: minimumSpacing)
    }
    public static var truncate: AxisValueLabelCollisionResolution { .init(_k: 2, _prioridade: 0, _espacoMinimo: nil) }
    public static var disabled: AxisValueLabelCollisionResolution { .init(_k: 3, _prioridade: 0, _espacoMinimo: nil) }

    public var description: String {
        switch _k {
        case 1: return "greedy"
        case 2: return "truncate"
        case 3: return "disabled"
        default: return "automatic"
        }
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisValueLabel<Content>: AxisMark where Content: View {
    internal var _r: _CEixoRotulo

    internal init(_r: _CEixoRotulo) { self._r = _r }

    private static func _base(_ centered: Bool?, _ anchor: UnitPoint?, _ collisionResolution: AxisValueLabelCollisionResolution, _ orientation: AxisValueLabelOrientation, _ horizontalSpacing: CGFloat?, _ verticalSpacing: CGFloat?) -> _CEixoRotulo {
        _CEixoRotulo(centrado: centered, ancora: anchor, orientacao: orientation, colisao: collisionResolution,
                     espacoH: horizontalSpacing, espacoV: verticalSpacing, vista: nil, formato: nil)
    }

    nonisolated public init(centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) where Content == Never {
        self.init(_r: Self._base(centered, anchor, collisionResolution, orientation, horizontalSpacing, verticalSpacing))
    }

    nonisolated public init(centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil, @ViewBuilder content: () -> Content) {
        var r = Self._base(centered, anchor, collisionResolution, orientation, horizontalSpacing, verticalSpacing)
        r.vista = AnyView(content())
        self.init(_r: r)
    }

    nonisolated public init(_ titleKey: LocalizedStringKey, centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) where Content == Text {
        var r = Self._base(centered, anchor, collisionResolution, orientation, horizontalSpacing, verticalSpacing)
        r.vista = AnyView(Text(titleKey))
        self.init(_r: r)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public init(_ titleResource: LocalizedStringResource, centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) where Content == Text {
        self.init(
            centered: centered,
            anchor: anchor,
            multiLabelAlignment: multiLabelAlignment,
            collisionResolution: collisionResolution,
            offsetsMarks: offsetsMarks,
            orientation: orientation,
            horizontalSpacing: horizontalSpacing,
            verticalSpacing: verticalSpacing,
            content: { Text(titleResource) }
        )
    }

    @_disfavoredOverload nonisolated public init<S>(_ title: S, centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) where Content == Text, S: StringProtocol {
        var r = Self._base(centered, anchor, collisionResolution, orientation, horizontalSpacing, verticalSpacing)
        r.vista = AnyView(Text(title))
        self.init(_r: r)
    }

    nonisolated public init<Format>(format: Format, centered: Bool? = nil, anchor: UnitPoint? = nil, multiLabelAlignment: Alignment? = nil, collisionResolution: AxisValueLabelCollisionResolution = .automatic, offsetsMarks: Bool? = nil, orientation: AxisValueLabelOrientation = .automatic, horizontalSpacing: CGFloat? = nil, verticalSpacing: CGFloat? = nil) where Content == Never, Format: FormatStyle, Format.FormatInput: Plottable, Format.FormatOutput == String {
        var r = Self._base(centered, anchor, collisionResolution, orientation, horizontalSpacing, verticalSpacing)
        r.formato = _cFormatador(format)
        self.init(_r: r)
    }

    public static func _layoutAxisMark(_ content: AxisValueLabel<Content>, _ inputs: _AxisMarkLayoutInputs) {
        _ = _collectAxisMark(content, inputs._coleta)
    }

    public static func _renderAxisMark(_ content: AxisValueLabel<Content>, _ inputs: _AxisMarkRenderInputs) -> _AxisMarkRenderOutputs {
        _ = _collectAxisMark(content, inputs._coleta)
        return _AxisMarkRenderOutputs()
    }

    public static func _collectAxisMark(_ content: AxisValueLabel<Content>, _ inputs: _AxisMarkCollectInputs) -> _AxisMarkCollectOutputs {
        inputs.acrescentar(.rotulo(content._r))
        return _AxisMarkCollectOutputs()
    }
}

/// O formatador de rótulo de um FormatStyle cuja entrada é plotável.
internal func _cFormatador<F: FormatStyle>(_ f: F) -> (_CV) -> String where F.FormatInput: Plottable, F.FormatOutput == String {
    { cv in
        guard let v = _cdeValor(cv, como: F.FormatInput.self) else { return "" }
        return f.format(v)
    }
}

// MARK: - AxisMarks

@available(macOS 13.0, iOS 16.0, *)
public struct AxisMarkPreset: CustomStringConvertible {
    /// 0 automático, 1 estendido, 2 alinhado, 3 por dentro
    internal let _k: Int

    public static var automatic: AxisMarkPreset { .init(_k: 0) }
    public static var extended: AxisMarkPreset { .init(_k: 1) }
    public static var aligned: AxisMarkPreset { .init(_k: 2) }
    public static var inset: AxisMarkPreset { .init(_k: 3) }

    public var description: String { ["automatic", "extended", "aligned", "inset"][_k] }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisMarkPosition: CustomStringConvertible {
    /// 0 automático, 1 leading, 2 trailing, 3 top, 4 bottom
    internal let _k: Int

    public static var automatic: AxisMarkPosition { .init(_k: 0) }
    public static var leading: AxisMarkPosition { .init(_k: 1) }
    public static var trailing: AxisMarkPosition { .init(_k: 2) }
    public static var top: AxisMarkPosition { .init(_k: 3) }
    public static var bottom: AxisMarkPosition { .init(_k: 4) }

    public var description: String { ["automatic", "leading", "trailing", "top", "bottom"][_k] }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisMarkValues: CustomStringConvertible {
    internal enum _Tipo {
        case automatico(contagem: Int?, passoMinimo: Double?)
        case passoCalendario(Calendar.Component, Int, Calendar?)
        case passo(Double)
    }
    internal let _tipo: _Tipo
    internal let _arredondaInicio: Bool?
    internal let _arredondaFim: Bool?

    public static var automatic: AxisMarkValues {
        AxisMarkValues(_tipo: .automatico(contagem: nil, passoMinimo: nil), _arredondaInicio: nil, _arredondaFim: nil)
    }

    public static func automatic(desiredCount: Int? = nil, roundLowerBound: Bool? = nil, roundUpperBound: Bool? = nil) -> AxisMarkValues {
        AxisMarkValues(_tipo: .automatico(contagem: desiredCount, passoMinimo: nil), _arredondaInicio: roundLowerBound, _arredondaFim: roundUpperBound)
    }

    public static func automatic<P>(minimumStride: P, desiredCount: Int? = nil, roundLowerBound: Bool? = nil, roundUpperBound: Bool? = nil) -> AxisMarkValues where P: BinaryFloatingPoint {
        AxisMarkValues(_tipo: .automatico(contagem: desiredCount, passoMinimo: Double(minimumStride)), _arredondaInicio: roundLowerBound, _arredondaFim: roundUpperBound)
    }

    public static func stride(by component: Calendar.Component, count: Int = 1, roundLowerBound: Bool? = nil, roundUpperBound: Bool? = nil, calendar: Calendar? = nil) -> AxisMarkValues {
        AxisMarkValues(_tipo: .passoCalendario(component, max(count, 1), calendar), _arredondaInicio: roundLowerBound, _arredondaFim: roundUpperBound)
    }

    public static func stride<P>(by stepSize: P, roundLowerBound: Bool? = nil, roundUpperBound: Bool? = nil) -> AxisMarkValues where P: BinaryFloatingPoint {
        AxisMarkValues(_tipo: .passo(Double(stepSize)), _arredondaInicio: roundLowerBound, _arredondaFim: roundUpperBound)
    }

    public var description: String {
        switch _tipo {
        case let .automatico(c, p):
            if c == nil && p == nil { return "automatic" }
            return "automatic(desiredCount: \(c.map(String.init) ?? "nil"), minimumStride: \(p.map { "\($0)" } ?? "nil"))"
        case let .passoCalendario(c, n, _): return "stride(by: \(c), count: \(n))"
        case let .passo(p): return "stride(by: \(p))"
        }
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AxisMarks<Content>: AxisContent where Content: AxisMark {
    internal var _m: _CEixoMarcas

    private static func _pecas<M: AxisMark>(_ f: @escaping (AxisValue) -> M) -> (AxisValue) -> [_CEixoPecaEstilizada] {
        { v in
            let k = _CEixoPecas()
            _ = M._collectAxisMark(f(v), _AxisMarkCollectInputs(_pecas: k))
            return k.pecas
        }
    }

    /// grade + tique + rótulo, o padrão do macOS
    private static func _padrao(_ traco: StrokeStyle?, _ formato: ((_CV) -> String)?) -> (AxisValue) -> [_CEixoPecaEstilizada] {
        let rot = _CEixoRotulo(centrado: nil, ancora: nil, orientacao: .automatic, colisao: .automatic,
                               espacoH: nil, espacoV: nil, vista: nil, formato: formato)
        let pecas: [_CEixoPeca] = [.grade(centrada: nil, traco: traco), .tique(centrada: nil, comprimento: .automatic, traco: traco), .rotulo(rot)]
        return { _ in pecas.map { _CEixoPecaEstilizada(peca: $0, estilo: nil, fonte: nil, deslocamento: .zero) } }
    }

    nonisolated public init(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: AxisMarkValues = .automatic, @AxisMarkBuilder content: @escaping (AxisValue) -> Content) {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: values, explicitos: nil, pecas: Self._pecas(content), camada: false)
    }

    nonisolated public init<Value>(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: [Value], @AxisMarkBuilder content: @escaping (AxisValue) -> Content) where Value: Plottable {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: .automatic, explicitos: values.map { _cvalor($0) }, pecas: Self._pecas(content), camada: false)
    }

    nonisolated public init(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: AxisMarkValues = .automatic, @AxisMarkBuilder content: @escaping () -> Content) {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: values, explicitos: nil, pecas: Self._pecas { _ in content() }, camada: false)
    }

    nonisolated public init<Value>(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: [Value], @AxisMarkBuilder content: @escaping () -> Content) where Value: Plottable {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: .automatic, explicitos: values.map { _cvalor($0) }, pecas: Self._pecas { _ in content() }, camada: false)
    }

    nonisolated public init<Format>(format: Format, preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: AxisMarkValues = .automatic, stroke: StrokeStyle? = nil) where Content == Never, Format: FormatStyle, Format.FormatInput: Plottable, Format.FormatOutput == String {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: values, explicitos: nil, pecas: Self._padrao(stroke, _cFormatador(format)), camada: false)
    }

    nonisolated public init<Value, Format>(format: Format, preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: [Value], stroke: StrokeStyle? = nil) where Content == Never, Value: Plottable, Value == Format.FormatInput, Format: FormatStyle, Format.FormatOutput == String {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: .automatic, explicitos: values.map { _cvalor($0) }, pecas: Self._padrao(stroke, _cFormatador(format)), camada: false)
    }

    nonisolated public init(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: AxisMarkValues = .automatic, stroke: StrokeStyle? = nil) where Content == Never {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: values, explicitos: nil, pecas: Self._padrao(stroke, nil), camada: false)
    }

    nonisolated public init<Value>(preset: AxisMarkPreset = .automatic, position: AxisMarkPosition = .automatic, values: [Value], stroke: StrokeStyle? = nil) where Content == Never, Value: Plottable {
        _m = _CEixoMarcas(preset: preset, posicao: position, valores: .automatic, explicitos: values.map { _cvalor($0) }, pecas: Self._padrao(stroke, nil), camada: false)
    }

    public static func _makeAxisContent(_ content: AxisMarks<Content>, _ inputs: _AxisContentInputs) -> _AxisContentOutputs {
        inputs._coletor.marcas.append(content._m)
        return _AxisContentOutputs()
    }
}

// MARK: - modificadores de View dos eixos

/// O conteúdo de um eixo (as marcas desenhadas), entregue ao bloco de chartXAxisStyle/chartYAxisStyle.
@available(macOS 15.0, iOS 18.0, *)
public struct ChartAxisContent: View {
    internal var _vista: AnyView

    internal init(_vista: AnyView) { self._vista = _vista }

    public var body: some View { _vista }
}

@available(macOS 15.0, iOS 18.0, *)
extension ChartAxisContent: @unchecked Sendable {}

internal func _cColetarEixo<C: AxisContent>(_ c: C) -> [_CEixoMarcas] {
    let k = _CEixoColetor()
    _ = C._makeAxisContent(c, _AxisContentInputs(_coletor: k))
    return k.marcas
}

@available(macOS 13.0, iOS 16.0, *)
extension View {
    nonisolated public func chartXAxis(_ visibility: Visibility) -> some View {
        transformEnvironment(\._cConfig) { $0.eixoX.visivel = visibility }
    }

    nonisolated public func chartYAxis(_ visibility: Visibility) -> some View {
        transformEnvironment(\._cConfig) { $0.eixoY.visivel = visibility }
    }

    nonisolated public func chartXAxis<Content>(@AxisContentBuilder content: () -> Content) -> some View where Content: AxisContent {
        let m = _cColetarEixo(content())
        return transformEnvironment(\._cConfig) { $0.eixoX.marcas = m }
    }

    nonisolated public func chartYAxis<Content>(@AxisContentBuilder content: () -> Content) -> some View where Content: AxisContent {
        let m = _cColetarEixo(content())
        return transformEnvironment(\._cConfig) { $0.eixoY.marcas = m }
    }

    /// o eixo z é do Chart3D; um gráfico 2D guarda a configuração sem desenhá-la, como no macOS
    nonisolated public func chartZAxis(_ visibility: Visibility) -> some View {
        transformEnvironment(\._cConfig) { $0.eixoZ.visivel = visibility }
    }

    nonisolated public func chartZAxis<Content>(@AxisContentBuilder content: () -> Content) -> some View where Content: AxisContent {
        let m = _cColetarEixo(content())
        return transformEnvironment(\._cConfig) { $0.eixoZ.marcas = m }
    }

    nonisolated public func chartXAxisLabel<C>(position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil, @ViewBuilder content: () -> C) -> some View where C: View {
        let r = _CRotuloEixo(posicao: position, alinhamento: alignment, espaco: spacing, vista: AnyView(content()))
        return transformEnvironment(\._cConfig) { $0.eixoX.rotulo = r }
    }

    nonisolated public func chartXAxisLabel(_ labelKey: LocalizedStringKey, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        chartXAxisLabel(position: position, alignment: alignment, spacing: spacing) { Text(labelKey) }
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public func chartXAxisLabel(_ labelResource: LocalizedStringResource, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        chartXAxisLabel(position: position, alignment: alignment, spacing: spacing) {
            Text(labelResource)
        }
    }

    @_disfavoredOverload nonisolated public func chartXAxisLabel<S>(_ label: S, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View where S: StringProtocol {
        chartXAxisLabel(position: position, alignment: alignment, spacing: spacing) { Text(label) }
    }

    nonisolated public func chartYAxisLabel<C>(position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil, @ViewBuilder content: () -> C) -> some View where C: View {
        let r = _CRotuloEixo(posicao: position, alinhamento: alignment, espaco: spacing, vista: AnyView(content()))
        return transformEnvironment(\._cConfig) { $0.eixoY.rotulo = r }
    }

    nonisolated public func chartYAxisLabel(_ labelKey: LocalizedStringKey, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        chartYAxisLabel(position: position, alignment: alignment, spacing: spacing) { Text(labelKey) }
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public func chartYAxisLabel(_ labelResource: LocalizedStringResource, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        chartYAxisLabel(position: position, alignment: alignment, spacing: spacing) {
            Text(labelResource)
        }
    }

    @_disfavoredOverload nonisolated public func chartYAxisLabel<S>(_ label: S, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View where S: StringProtocol {
        chartYAxisLabel(position: position, alignment: alignment, spacing: spacing) { Text(label) }
    }

    nonisolated public func chartZAxisLabel(_ labelKey: LocalizedStringKey, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        let r = _CRotuloEixo(posicao: position, alinhamento: alignment, espaco: spacing, vista: AnyView(Text(labelKey)))
        return transformEnvironment(\._cConfig) { $0.eixoZ.rotulo = r }
    }

    @_disfavoredOverload nonisolated public func chartZAxisLabel(_ labelResource: LocalizedStringResource, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        let r = _CRotuloEixo(posicao: position, alinhamento: alignment, espaco: spacing, vista: AnyView(Text(labelResource)))
        return transformEnvironment(\._cConfig) { $0.eixoZ.rotulo = r }
    }

    @_disfavoredOverload nonisolated public func chartZAxisLabel(_ label: some StringProtocol, position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        let r = _CRotuloEixo(posicao: position, alinhamento: alignment, espaco: spacing, vista: AnyView(Text(label)))
        return transformEnvironment(\._cConfig) { $0.eixoZ.rotulo = r }
    }

    nonisolated public func chartXAxisStyle<Content>(@ViewBuilder content: @escaping (ChartAxisContent) -> Content) -> some View where Content: View {
        transformEnvironment(\._cConfig) { $0.eixoX.estilo = { AnyView(content($0)) } }
    }

    nonisolated public func chartYAxisStyle<Content>(@ViewBuilder content: @escaping (ChartAxisContent) -> Content) -> some View where Content: View {
        transformEnvironment(\._cConfig) { $0.eixoY.estilo = { AnyView(content($0)) } }
    }
}

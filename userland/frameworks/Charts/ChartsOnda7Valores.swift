// mOS — Charts.framework (Swift, macOS 13+): os valores que um gráfico plota. Plottable e PrimitivePlottableProtocol
// (os tipos primitivos do Charts: números, String e Date), PlottableValue e PlottableProjection (o rótulo e o valor
// de um canal de uma marca), ChartBinRange, NumberBins e DateBins (as faixas de um histograma).
// Assinaturas do Charts.swiftinterface do MacOSX.sdk; código do mOS. O resto do framework está nos outros
// ChartsOnda7*.swift: Conteudo (protocolo ChartContent e construtores), Marcas, Plots (vetorizados), Eixos, Escalas,
// Chart (a view, o ChartProxy e o desenho).
//
// Por dentro, todo valor plotável vira um _CV: número, data ou texto. As escalas decidem pela espécie: texto é
// categoria (faixas), número e data são contínuos.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - valor interno

/// Um valor já reduzido ao tipo primitivo do Charts.
internal enum _CV: Hashable {
    case numero(Double)
    case data(Date)
    case texto(String)

    /// a posição numa escala contínua (datas em segundos desde a data de referência)
    var continuo: Double? {
        switch self {
        case let .numero(d): return d
        case let .data(d): return d.timeIntervalSinceReferenceDate
        case .texto: return nil
        }
    }

    var ehTexto: Bool { if case .texto = self { return true } else { return false } }
    var ehData: Bool { if case .data = self { return true } else { return false } }
}

/// O valor de um Plottable qualquer, reduzido.
internal func _cvalor<P: Plottable>(_ v: P) -> _CV {
    P.PrimitivePlottable._primitivePlottableKind._para(v.primitivePlottable)
}

/// O caminho de volta: um _CV como o tipo pedido, se couber.
internal func _cdeValor<P: Plottable>(_ c: _CV, como: P.Type) -> P? {
    guard let prim = P.PrimitivePlottable._primitivePlottableKind._de(c) else { return nil }
    return P(primitivePlottable: prim)
}

// MARK: - Plottable

/// Um tipo que pode ser plotado: ele se reduz a um dos tipos primitivos do Charts.
@available(macOS 13.0, iOS 16.0, *)
public protocol Plottable {
    associatedtype PrimitivePlottable: PrimitivePlottableProtocol
    var primitivePlottable: PrimitivePlottable { get }
    init?(primitivePlottable: PrimitivePlottable)
}

/// Os tipos primitivos do Charts (Int*, UInt*, Float, Double, String, Date). Só o Charts declara conformidades.
@available(macOS 13.0, iOS 16.0, *)
public protocol PrimitivePlottableProtocol: Plottable where Self == Self.PrimitivePlottable {
    static var _primitivePlottableKind: _PrimitivePlottableKind<Self> { get }
}

@available(macOS 13.0, iOS 16.0, *)
extension PrimitivePlottableProtocol {
    public var primitivePlottable: Self { self }

    public init?(primitivePlottable: Self.PrimitivePlottable) {
        self = primitivePlottable
    }
}

/// Como um tipo primitivo vira valor de escala e volta.
@available(macOS 13.0, iOS 16.0, *)
public struct _PrimitivePlottableKind<Value> where Value: PrimitivePlottableProtocol {
    internal let _para: (Value) -> _CV
    internal let _de: (_CV) -> Value?

    internal init(_ para: @escaping (Value) -> _CV, _ de: @escaping (_CV) -> Value?) {
        self._para = para
        self._de = de
    }
}

/// enums com valor bruto String plotam como categoria
@available(macOS 13.0, iOS 16.0, *)
extension Plottable where Self: RawRepresentable, Self.RawValue == String {
    public var primitivePlottable: String { rawValue }

    public init?(primitivePlottable: Self.RawValue) {
        self.init(rawValue: primitivePlottable)
    }
}

// MARK: - conformidades dos tipos primitivos

private func _kindInteiro<I>(_: I.Type) -> _PrimitivePlottableKind<I> where I: BinaryInteger, I: PrimitivePlottableProtocol {
    _PrimitivePlottableKind<I>({ v in .numero(Double(v)) }, { c in
        guard case let .numero(d) = c, d.isFinite else { return nil }
        return I(exactly: d.rounded())
    })
}

@available(macOS 13.0, iOS 16.0, *)
extension Never: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Never

    public static var _primitivePlottableKind: _PrimitivePlottableKind<Never> {
        _PrimitivePlottableKind<Never>({ (n: Never) -> _CV in switch n {} }, { _ in nil })
    }

    public var primitivePlottable: Never { switch self {} }

    public init?(primitivePlottable: Never) { switch primitivePlottable {} }
}

@available(macOS 13.0, iOS 16.0, *)
extension Double: Plottable, PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Double

    public static var _primitivePlottableKind: _PrimitivePlottableKind<Double> {
        _PrimitivePlottableKind<Double>({ v in .numero(v) }, { c in
            if case let .numero(d) = c { return d }
            return nil
        })
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension String: Plottable, PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = String

    public static var _primitivePlottableKind: _PrimitivePlottableKind<String> {
        _PrimitivePlottableKind<String>({ v in .texto(v) }, { c in
            if case let .texto(s) = c { return s }
            return nil
        })
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Date: Plottable, PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Date

    public static var _primitivePlottableKind: _PrimitivePlottableKind<Date> {
        _PrimitivePlottableKind<Date>({ v in .data(v) }, { c in
            switch c {
            case let .data(d): return d
            case let .numero(n): return Date(timeIntervalSinceReferenceDate: n)
            case .texto: return nil
            }
        })
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Float: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Float

    public static var _primitivePlottableKind: _PrimitivePlottableKind<Float> {
        _PrimitivePlottableKind<Float>({ v in .numero(Double(v)) }, { c in
            if case let .numero(d) = c { return Float(d) }
            return nil
        })
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Decimal: Plottable {
    public typealias PrimitivePlottable = Double

    /// o Decimal plota como Double (pela representação decimal, sem passar por binário intermediário)
    public var primitivePlottable: Double { Double(self.description) ?? 0 }

    public init?(primitivePlottable: Double) {
        guard primitivePlottable.isFinite else { return nil }
        self.init(primitivePlottable)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Int: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Int
    public var primitivePlottable: Int { self }
    public init?(primitivePlottable: Int) { self = primitivePlottable }
    public static var _primitivePlottableKind: _PrimitivePlottableKind<Int> { _kindInteiro(Int.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension Int8: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Int8
    public static var _primitivePlottableKind: _PrimitivePlottableKind<Int8> { _kindInteiro(Int8.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension Int16: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Int16
    public var primitivePlottable: Int16 { self }
    public init?(primitivePlottable: Int16) { self = primitivePlottable }
    public static var _primitivePlottableKind: _PrimitivePlottableKind<Int16> { _kindInteiro(Int16.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension Int32: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Int32
    public static var _primitivePlottableKind: _PrimitivePlottableKind<Int32> { _kindInteiro(Int32.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension Int64: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = Int64
    public var primitivePlottable: Int64 { self }
    public init?(primitivePlottable: Int64) { self = primitivePlottable }
    public static var _primitivePlottableKind: _PrimitivePlottableKind<Int64> { _kindInteiro(Int64.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension UInt: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = UInt
    public static var _primitivePlottableKind: _PrimitivePlottableKind<UInt> { _kindInteiro(UInt.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension UInt8: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = UInt8
    public var primitivePlottable: UInt8 { self }
    public init?(primitivePlottable: UInt8) { self = primitivePlottable }
    public static var _primitivePlottableKind: _PrimitivePlottableKind<UInt8> { _kindInteiro(UInt8.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension UInt16: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = UInt16
    public static var _primitivePlottableKind: _PrimitivePlottableKind<UInt16> { _kindInteiro(UInt16.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension UInt32: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = UInt32
    public static var _primitivePlottableKind: _PrimitivePlottableKind<UInt32> { _kindInteiro(UInt32.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension UInt64: PrimitivePlottableProtocol {
    public typealias PrimitivePlottable = UInt64
    public static var _primitivePlottableKind: _PrimitivePlottableKind<UInt64> { _kindInteiro(UInt64.self) }
}

// MARK: - PlottableValue

/// O valor de um canal de uma marca (x, y, série, estilo...) com o rótulo dele.
@available(macOS 13.0, iOS 16.0, *)
public struct PlottableValue<Value> where Value: Plottable {
    internal var _rotulo: Text
    internal var _inicio: _CV
    /// fim da faixa (Range, ChartBinRange ou a unidade de calendário de uma data)
    internal var _fim: _CV?
    /// a faixa é a unidade de uma data: pontos e linhas ficam no meio dela
    internal var _unidade: Bool

    internal init(_rotulo: Text, _inicio: _CV, _fim: _CV?, _unidade: Bool) {
        self._rotulo = _rotulo
        self._inicio = _inicio
        self._fim = _fim
        self._unidade = _unidade
    }
}

/// O intervalo da unidade de calendário que contém a data.
internal func _chartsIntervalo(_ date: Date, _ unit: Calendar.Component, _ calendar: Calendar?) -> (Date, Date) {
    let cal = calendar ?? Calendar.current
    if let i = cal.dateInterval(of: unit, for: date) { return (i.start, i.end) }
    let fim = cal.date(byAdding: unit, value: 1, to: date) ?? date
    return (date, fim)
}

@available(macOS 13.0, iOS 16.0, *)
extension PlottableValue {
    public static func value(_ labelKey: LocalizedStringKey, _ value: Value) -> PlottableValue<Value> {
        PlottableValue.value(Text(labelKey), value)
    }

    @_disfavoredOverload
    public static func value<S>(_ label: S, _ value: Value) -> PlottableValue<Value> where S: StringProtocol {
        PlottableValue.value(Text(label), value)
    }

    public static func value(_ label: Text, _ value: Value) -> PlottableValue<Value> {
        PlottableValue(_rotulo: label, _inicio: _cvalor(value), _fim: nil, _unidade: false)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension PlottableValue {
    public static func value(_ labelKey: LocalizedStringKey, _ range: Range<Value>) -> PlottableValue<Value> where Value: Comparable {
        PlottableValue.value(Text(labelKey), range)
    }

    @_disfavoredOverload
    public static func value<S>(_ label: S, _ range: Range<Value>) -> PlottableValue<Value> where Value: Comparable, S: StringProtocol {
        PlottableValue.value(Text(label), range)
    }

    public static func value(_ label: Text, _ range: Range<Value>) -> PlottableValue<Value> where Value: Comparable {
        PlottableValue(_rotulo: label, _inicio: _cvalor(range.lowerBound), _fim: _cvalor(range.upperBound), _unidade: false)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension PlottableValue {
    public static func value(_ labelKey: LocalizedStringKey, _ date: Date, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableValue<Value> where Value == Date {
        PlottableValue.value(Text(labelKey), date, unit: unit, calendar: calendar)
    }

    @_disfavoredOverload
    public static func value<S>(_ label: S, _ date: Date, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableValue<Value> where Value == Date, S: StringProtocol {
        PlottableValue.value(Text(label), date, unit: unit, calendar: calendar)
    }

    public static func value(_ label: Text, _ date: Date, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableValue<Value> where Value == Date {
        let (a, b) = _chartsIntervalo(date, unit, calendar)
        return PlottableValue(_rotulo: label, _inicio: .data(a), _fim: .data(b), _unidade: true)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension PlottableValue {
    public static func value(_ labelKey: LocalizedStringKey, _ range: ChartBinRange<Value>) -> PlottableValue<Value> where Value: Comparable {
        PlottableValue.value(Text(labelKey), range)
    }

    @_disfavoredOverload
    public static func value<S>(_ label: S, _ range: ChartBinRange<Value>) -> PlottableValue<Value> where Value: Comparable, S: StringProtocol {
        PlottableValue.value(Text(label), range)
    }

    public static func value(_ label: Text, _ range: ChartBinRange<Value>) -> PlottableValue<Value> where Value: Comparable {
        PlottableValue(_rotulo: label, _inicio: _cvalor(range.lowerBound), _fim: _cvalor(range.upperBound), _unidade: false)
    }
}

// MARK: - PlottableProjection

/// Um canal de um plot vetorizado: o rótulo e como tirar o valor de cada elemento dos dados.
@available(macOS 15.0, iOS 18.0, *)
public struct PlottableProjection<DataElement, DataValue> where DataValue: Plottable {
    internal var _rotulo: Text
    internal var _valor: (DataElement) -> (_CV, _CV?, Bool)

    internal init(_rotulo: Text, _valor: @escaping (DataElement) -> (_CV, _CV?, Bool)) {
        self._rotulo = _rotulo
        self._valor = _valor
    }

    /// o canal de um elemento no formato das marcas
    internal func _canal(_ e: DataElement) -> _CCanal {
        let (a, b, u) = _valor(e)
        return .valor(a, b, unidade: u)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension PlottableProjection {
    public static func value(_ label: Text, _ value: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection(_rotulo: label, _valor: { e in (_cvalor(e[keyPath: value]), nil, false) })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ value: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(label), value)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ value: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(labelKey), value)
    }

    public static func value(_ label: Text, _ start: KeyPath<DataElement, DataValue>, _ end: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        PlottableProjection(_rotulo: label, _valor: { e in (_cvalor(e[keyPath: start]), _cvalor(e[keyPath: end]), false) })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ start: KeyPath<DataElement, DataValue>, _ end: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        PlottableProjection.value(Text(label), start, end)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ start: KeyPath<DataElement, DataValue>, _ end: KeyPath<DataElement, DataValue>) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        PlottableProjection.value(Text(labelKey), start, end)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension PlottableProjection where DataValue.PrimitivePlottable == Date {
    public static func value(_ label: Text, _ date: KeyPath<DataElement, DataValue>, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection(_rotulo: label, _valor: { e in
            let (a, b) = _chartsIntervalo(e[keyPath: date].primitivePlottable, unit, calendar)
            return (.data(a), .data(b), true)
        })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ date: KeyPath<DataElement, DataValue>, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(label), date, unit: unit, calendar: calendar)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ date: KeyPath<DataElement, DataValue>, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(labelKey), date, unit: unit, calendar: calendar)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension PlottableProjection {
    public static func value(_ label: Text, _ value: DataValue) -> PlottableProjection<DataElement, DataValue> {
        let v = _cvalor(value)
        return PlottableProjection(_rotulo: label, _valor: { _ in (v, nil, false) })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ value: DataValue) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(label), value)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ value: DataValue) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(labelKey), value)
    }

    public static func value(_ label: Text, _ start: DataValue, _ end: DataValue) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        let a = _cvalor(start), b = _cvalor(end)
        return PlottableProjection(_rotulo: label, _valor: { _ in (a, b, false) })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ start: DataValue, _ end: DataValue) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        PlottableProjection.value(Text(label), start, end)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ start: DataValue, _ end: DataValue) -> PlottableProjection<DataElement, DataValue> where DataValue: Comparable {
        PlottableProjection.value(Text(labelKey), start, end)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension PlottableProjection where DataValue == Date {
    public static func value(_ label: Text, _ date: DataValue, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        let (a, b) = _chartsIntervalo(date, unit, calendar)
        return PlottableProjection(_rotulo: label, _valor: { _ in (.data(a), .data(b), true) })
    }

    @_disfavoredOverload
    public static func value(_ label: some StringProtocol, _ date: DataValue, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(label), date, unit: unit, calendar: calendar)
    }

    public static func value(_ labelKey: LocalizedStringKey, _ date: DataValue, unit: Calendar.Component, calendar: Calendar? = nil) -> PlottableProjection<DataElement, DataValue> {
        PlottableProjection.value(Text(labelKey), date, unit: unit, calendar: calendar)
    }
}

// MARK: - faixas de histograma

/// Uma faixa [lowerBound, upperBound) de um NumberBins ou DateBins.
@available(macOS 13.0, iOS 16.0, *)
public struct ChartBinRange<Bound>: RangeExpression where Bound: Comparable {
    public let lowerBound: Bound
    public let upperBound: Bound

    internal init(lowerBound: Bound, upperBound: Bound) {
        self.lowerBound = lowerBound
        self.upperBound = upperBound
    }

    public func contains(_ element: Bound) -> Bool {
        lowerBound <= element && element < upperBound
    }

    public func relative<C>(to collection: C) -> Range<Bound> where Bound == C.Index, C: Collection {
        Range(uncheckedBounds: (lower: lowerBound, upper: upperBound))
    }
}

/// O passo "redondo" (1, 2 ou 5 vezes uma potência de 10) mais perto de amplitude/alvo. Só com a biblioteca padrão.
internal func _chartsPassoBonito(_ amplitude: Double, _ alvo: Int) -> Double {
    guard amplitude > 0, amplitude.isFinite, alvo > 0 else { return 1 }
    let bruto = amplitude / Double(alvo)
    var p = 1.0
    while p * 10 <= bruto { p *= 10 }
    while p > bruto { p /= 10 }
    let f = bruto / p
    let m: Double = f < 1.5 ? 1 : (f < 3 ? 2 : (f < 7 ? 5 : 10))
    return m * p
}

/// Limiares de passo fixo cobrindo [a, b]: começa no múltiplo do passo abaixo de a e termina no primeiro >= b.
internal func _chartsLimiares(_ a: Double, _ b: Double, passo: Double) -> [Double] {
    guard passo > 0, a.isFinite, b.isFinite else { return [a, b] }
    let ini = (a / passo).rounded(.down) * passo
    var out: [Double] = []
    var v = ini
    var guarda = 0
    repeat {
        out.append(v)
        v = ini + Double(out.count) * passo
        guarda += 1
    } while v < b + passo * 1e-9 && guarda < 10_000
    if out.count < 2 || out[out.count - 1] < b { out.append(v) }
    return out
}

/// Sturges: quantas faixas para n amostras.
private func _chartsSturges(_ n: Int) -> Int {
    var k = 1, m = 1
    while m < max(n, 1) { m *= 2; k += 1 }
    return max(k, 1)
}

/// As faixas de um histograma numérico, definidas pelos limiares.
@available(macOS 13.0, iOS 16.0, *)
public struct NumberBins<Value>: Collection, Equatable where Value: Comparable, Value: Numeric {
    public typealias Element = ChartBinRange<Value>
    public typealias Index = Int
    public typealias Indices = DefaultIndices<NumberBins<Value>>
    public typealias Iterator = IndexingIterator<NumberBins<Value>>
    public typealias SubSequence = Slice<NumberBins<Value>>

    public var thresholds: [Value] { _limiares }
    internal var _limiares: [Value]

    public init(thresholds: [Value]) {
        self._limiares = thresholds.sorted()
    }

    public init(size: Value, range: ClosedRange<Value>) where Value: BinaryFloatingPoint {
        let l = _chartsLimiares(Double(range.lowerBound), Double(range.upperBound), passo: Double(size))
        self._limiares = l.map { Value($0) }
    }

    public init(size: Value, range: ClosedRange<Value>) where Value: BinaryInteger {
        let l = _chartsLimiares(Double(range.lowerBound), Double(range.upperBound), passo: Double(Swift.max(size, 1)))
        self._limiares = l.map { Value($0.rounded()) }
    }

    public init(range: ClosedRange<Value>, count: Int) where Value: BinaryFloatingPoint {
        let n = Swift.max(count, 1)
        let a = range.lowerBound, b = range.upperBound
        self._limiares = (0...n).map { i in a + (b - a) * Value(i) / Value(n) }
    }

    public init(range: ClosedRange<Value>, count: Int) where Value: BinaryInteger {
        let n = Swift.max(count, 1)
        let a = Double(range.lowerBound), b = Double(range.upperBound)
        var l: [Value] = []
        for i in 0...n {
            let v = Value((a + (b - a) * Double(i) / Double(n)).rounded())
            if l.last != v { l.append(v) }
        }
        self._limiares = l
    }

    public init(range: ClosedRange<Value>, desiredCount: Int = 10, minimumStride: Value = 0) where Value: BinaryFloatingPoint {
        let a = Double(range.lowerBound), b = Double(range.upperBound)
        let passo = Swift.max(_chartsPassoBonito(b - a, desiredCount), Double(minimumStride))
        self._limiares = _chartsLimiares(a, b, passo: passo).map { Value($0) }
    }

    public init(range: ClosedRange<Value>, desiredCount: Int = 10, minimumStride: Value = 0) where Value: BinaryInteger {
        let a = Double(range.lowerBound), b = Double(range.upperBound)
        let passo = Swift.max(Swift.max(_chartsPassoBonito(b - a, desiredCount).rounded(.up), 1), Double(minimumStride))
        self._limiares = _chartsLimiares(a, b, passo: passo).map { Value($0.rounded()) }
    }

    public init(data: [Value], desiredCount: Int? = nil, minimumStride: Value = 0) where Value: BinaryFloatingPoint {
        guard let lo = data.min(), let hi = data.max() else { self.init(thresholds: []); return }
        self.init(range: lo...hi, desiredCount: desiredCount ?? _chartsSturges(data.count), minimumStride: minimumStride)
    }

    public init(data: [Value], desiredCount: Int? = nil, minimumStride: Value = 0) where Value: BinaryInteger {
        guard let lo = data.min(), let hi = data.max() else { self.init(thresholds: []); return }
        self.init(range: lo...hi, desiredCount: desiredCount ?? _chartsSturges(data.count), minimumStride: minimumStride)
    }

    public subscript(position: Int) -> ChartBinRange<Value> {
        ChartBinRange(lowerBound: _limiares[position], upperBound: _limiares[position + 1])
    }

    /// a faixa que contém o valor; a última faixa inclui o limite de cima; -1 fora de todas
    public func index(for value: Value) -> Int {
        guard _limiares.count >= 2 else { return -1 }
        if value == _limiares[_limiares.count - 1] { return _limiares.count - 2 }
        for i in 0..<(_limiares.count - 1) where _limiares[i] <= value && value < _limiares[i + 1] { return i }
        return -1
    }

    public func index(after i: Int) -> Int { i + 1 }
    public var startIndex: Int { 0 }
    public var endIndex: Int { Swift.max(_limiares.count - 1, 0) }

    public static func == (a: NumberBins<Value>, b: NumberBins<Value>) -> Bool { a._limiares == b._limiares }
}

/// As faixas de um histograma de datas.
@available(macOS 13.0, iOS 16.0, *)
public struct DateBins: Collection, Equatable {
    public typealias Element = ChartBinRange<Date>
    public typealias Index = Int
    public typealias Indices = DefaultIndices<DateBins>
    public typealias Iterator = IndexingIterator<DateBins>
    public typealias SubSequence = Slice<DateBins>

    public var thresholds: [Date] { _limiares }
    internal var _limiares: [Date]

    public init(thresholds: [Date]) {
        self._limiares = thresholds.sorted()
    }

    public init(timeInterval: TimeInterval, range: ClosedRange<Date>) {
        let l = _chartsLimiares(range.lowerBound.timeIntervalSinceReferenceDate, range.upperBound.timeIntervalSinceReferenceDate,
                                passo: Swift.max(timeInterval, 1e-3))
        self._limiares = l.map { Date(timeIntervalSinceReferenceDate: $0) }
    }

    public init(unit: Calendar.Component, by stride: Int = 1, range: ClosedRange<Date>, calendar: Calendar = .autoupdatingCurrent) {
        let passo = Swift.max(stride, 1)
        var d = calendar.dateInterval(of: unit, for: range.lowerBound)?.start ?? range.lowerBound
        var l: [Date] = [d]
        var guarda = 0
        while d < range.upperBound && guarda < 10_000 {
            guard let p = calendar.date(byAdding: unit, value: passo, to: d), p > d else { break }
            d = p
            l.append(d)
            guarda += 1
        }
        if l.count < 2 { l.append(calendar.date(byAdding: unit, value: passo, to: d) ?? d.addingTimeInterval(1)) }
        self._limiares = l
    }

    public init(range: ClosedRange<Date>, desiredCount: Int = 10, calendar: Calendar = .autoupdatingCurrent) {
        let span = range.upperBound.timeIntervalSince(range.lowerBound)
        let alvo = span / Double(Swift.max(desiredCount, 1))
        // passos de calendário em ordem crescente (segundos aproximados para escolher)
        let passos: [(Calendar.Component, Int, Double)] = [
            (.second, 1, 1), (.second, 5, 5), (.second, 15, 15), (.second, 30, 30),
            (.minute, 1, 60), (.minute, 5, 300), (.minute, 15, 900), (.minute, 30, 1800),
            (.hour, 1, 3600), (.hour, 3, 10_800), (.hour, 6, 21_600), (.hour, 12, 43_200),
            (.day, 1, 86_400), (.day, 2, 172_800), (.weekOfYear, 1, 604_800),
            (.month, 1, 2_629_746), (.month, 3, 7_889_238), (.month, 6, 15_778_476), (.year, 1, 31_556_952),
        ]
        var escolha = passos[passos.count - 1]
        for p in passos where p.2 >= alvo { escolha = p; break }
        if escolha.0 == .year && alvo > escolha.2 {
            let anos = Int((alvo / 31_556_952).rounded(.up))
            escolha = (.year, Swift.max(anos, 1), Double(anos) * 31_556_952)
        }
        self.init(unit: escolha.0, by: escolha.1, range: range, calendar: calendar)
    }

    public init(data: [Date], desiredCount: Int? = nil, calendar: Calendar = .autoupdatingCurrent) {
        guard let lo = data.min(), let hi = data.max() else { self.init(thresholds: []); return }
        self.init(range: lo...hi, desiredCount: desiredCount ?? _chartsSturges(data.count), calendar: calendar)
    }

    public subscript(position: Int) -> ChartBinRange<Date> {
        ChartBinRange(lowerBound: _limiares[position], upperBound: _limiares[position + 1])
    }

    public func index(for value: Date) -> Int {
        guard _limiares.count >= 2 else { return -1 }
        if value == _limiares[_limiares.count - 1] { return _limiares.count - 2 }
        for i in 0..<(_limiares.count - 1) where _limiares[i] <= value && value < _limiares[i + 1] { return i }
        return -1
    }

    public func index(after i: Int) -> Int { i + 1 }
    public var startIndex: Int { 0 }
    public var endIndex: Int { Swift.max(_limiares.count - 1, 0) }

    public static func == (a: DateBins, b: DateBins) -> Bool { a._limiares == b._limiares }
}

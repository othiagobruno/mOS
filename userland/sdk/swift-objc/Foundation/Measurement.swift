// mOS — overlay Foundation: Measurement, o struct da Apple sobre as unidades do libSystem (NSUnit, NSDimension e as
// NSUnit* de fdn_units.c, declaradas no Foundation.h do overlay com os nomes Swift da Apple: Unit, Dimension,
// UnitLength...). A conversão usa o converter de cada unidade, como no macOS; a ponte é com o NSMeasurement de lá.

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
public struct Measurement<UnitType: Unit>: ReferenceConvertible, Comparable, Equatable {
    public typealias ReferenceType = NSMeasurement

    /// a unidade
    public let unit: UnitType
    /// o valor, na unidade `unit`
    public var value: Double

    public init(value: Double, unit: UnitType) {
        self.value = value
        self.unit = unit
    }

    public func hash(into hasher: inout Hasher) {
        // como na Apple: medidas iguais em unidades diferentes da mesma dimensão dão o mesmo hash
        if let d = unit as? Dimension {
            hasher.combine(d.converter.baseUnitValue(fromValue: value))
        } else {
            hasher.combine(unit)
            hasher.combine(value)
        }
    }
}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement: @unchecked Sendable {}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { "\(value) \(_mosString(unit.symbol as NSString))" }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: ["value": value, "unit": _mosString(unit.symbol as NSString)], displayStyle: .struct)
    }
}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement where UnitType: Dimension {
    internal static func _base(_ u: UnitType) -> UnitType {
        // +baseUnit é de classe: a subclasse concreta da unidade responde com a sua
        (type(of: u).baseUnit() as? UnitType) ?? u
    }

    /// a medida em outra unidade da mesma dimensão
    public func converted(to otherUnit: UnitType) -> Measurement<UnitType> {
        if unit.isEqual(otherUnit) { return Measurement(value: value, unit: otherUnit) }
        let base = unit.converter.baseUnitValue(fromValue: value)
        return Measurement(value: otherUnit.converter.value(fromBaseUnitValue: base), unit: otherUnit)
    }

    public mutating func convert(to otherUnit: UnitType) { self = converted(to: otherUnit) }

    /// soma; com unidades diferentes o resultado sai na unidade base da dimensão
    public static func + (lhs: Measurement<UnitType>, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        if lhs.unit.isEqual(rhs.unit) { return Measurement(value: lhs.value + rhs.value, unit: lhs.unit) }
        let l = lhs.unit.converter.baseUnitValue(fromValue: lhs.value)
        let r = rhs.unit.converter.baseUnitValue(fromValue: rhs.value)
        return Measurement(value: l + r, unit: _base(lhs.unit))
    }

    public static func - (lhs: Measurement<UnitType>, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        if lhs.unit.isEqual(rhs.unit) { return Measurement(value: lhs.value - rhs.value, unit: lhs.unit) }
        let l = lhs.unit.converter.baseUnitValue(fromValue: lhs.value)
        let r = rhs.unit.converter.baseUnitValue(fromValue: rhs.value)
        return Measurement(value: l - r, unit: _base(lhs.unit))
    }
}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement {
    // as mensagens de erro são as do Foundation da Apple: somar ou comparar unidades que não se convertem é erro do
    // programa lá também
    public static func + (lhs: Measurement<UnitType>, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        if lhs.unit.isEqual(rhs.unit) { return Measurement(value: lhs.value + rhs.value, unit: lhs.unit) }
        preconditionFailure("Attempt to add measurements with non-equal units")
    }

    public static func - (lhs: Measurement<UnitType>, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        if lhs.unit.isEqual(rhs.unit) { return Measurement(value: lhs.value - rhs.value, unit: lhs.unit) }
        preconditionFailure("Attempt to subtract measurements with non-equal units")
    }

    public static func * (lhs: Measurement<UnitType>, rhs: Double) -> Measurement<UnitType> {
        Measurement(value: lhs.value * rhs, unit: lhs.unit)
    }

    public static func * (lhs: Double, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        Measurement(value: lhs * rhs.value, unit: rhs.unit)
    }

    public static func / (lhs: Measurement<UnitType>, rhs: Double) -> Measurement<UnitType> {
        Measurement(value: lhs.value / rhs, unit: lhs.unit)
    }

    public static func / (lhs: Double, rhs: Measurement<UnitType>) -> Measurement<UnitType> {
        Measurement(value: lhs / rhs.value, unit: rhs.unit)
    }

    /// os dois valores na unidade base, quando as unidades são dimensões da mesma classe
    internal static func _baseValues<L: Unit, R: Unit>(_ lhs: Measurement<L>, _ rhs: Measurement<R>) -> (Double, Double)? {
        guard let ld = lhs.unit as? Dimension, let rd = rhs.unit as? Dimension,
              type(of: ld).baseUnit().isEqual(type(of: rd).baseUnit()) else { return nil }
        return (ld.converter.baseUnitValue(fromValue: lhs.value), rd.converter.baseUnitValue(fromValue: rhs.value))
    }

    public static func == <LeftHandSideType, RightHandSideType>(lhs: Measurement<LeftHandSideType>,
                                                             rhs: Measurement<RightHandSideType>) -> Bool
        where LeftHandSideType: Unit, RightHandSideType: Unit {
        if lhs.unit.isEqual(rhs.unit) { return lhs.value == rhs.value }
        if let (l, r) = _baseValues(lhs, rhs) { return l == r }
        return false
    }

    public static func < <LeftHandSideType, RightHandSideType>(lhs: Measurement<LeftHandSideType>,
                                                            rhs: Measurement<RightHandSideType>) -> Bool
        where LeftHandSideType: Unit, RightHandSideType: Unit {
        if lhs.unit.isEqual(rhs.unit) { return lhs.value < rhs.value }
        if let (l, r) = _baseValues(lhs, rhs) { return l < r }
        preconditionFailure("Attempt to compare measurements with non-equal dimensions")
    }
}

@usableFromInline
internal typealias MeasurementBridgeType = _ObjectiveCBridgeable

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement: MeasurementBridgeType {
    @_semantics("convertToObjectiveC")
    public func _bridgeToObjectiveC() -> NSMeasurement { NSMeasurement(doubleValue: value, unit: unit) }

    public static func _forceBridgeFromObjectiveC(_ source: NSMeasurement, result: inout Measurement<UnitType>?) {
        result = Measurement(value: source.doubleValue, unit: source.unit as! UnitType)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ source: NSMeasurement, result: inout Measurement<UnitType>?) -> Bool {
        guard let u = source.unit as? UnitType else { result = nil; return false }
        result = Measurement(value: source.doubleValue, unit: u)
        return true
    }

    @_effects(readonly)
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSMeasurement?) -> Measurement<UnitType> {
        let s = source!
        return Measurement(value: s.doubleValue, unit: s.unit as! UnitType)
    }

    public typealias _ObjectiveCType = NSMeasurement
}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension NSMeasurement: _HasCustomAnyHashableRepresentation {
    @nonobjc public func _toCustomAnyHashable() -> AnyHashable? {
        AnyHashable(Measurement<Unit>(value: doubleValue, unit: unit))
    }
}

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension Measurement: Codable {
    // a forma da Apple: valor, e a unidade como símbolo mais o conversor linear (coeficiente e constante)
    private enum CodingKeys: Int, CodingKey { case value, unit }
    private enum UnitCodingKeys: Int, CodingKey { case symbol, converter }
    private enum LinearConverterCodingKeys: Int, CodingKey { case coefficient, constant }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let value = try c.decode(Double.self, forKey: .value)
        let uc = try c.nestedContainer(keyedBy: UnitCodingKeys.self, forKey: .unit)
        let symbol = _mosNSString(try uc.decode(String.self, forKey: .symbol))
        let unit: Unit
        if let dimType = UnitType.self as? Dimension.Type {
            let cc = try uc.nestedContainer(keyedBy: LinearConverterCodingKeys.self, forKey: .converter)
            let conv = UnitConverterLinear(coefficient: try cc.decode(Double.self, forKey: .coefficient),
                                           constant: try cc.decode(Double.self, forKey: .constant))
            unit = _MOSUnitMake.dimension(dimType, symbol, conv)
        } else {
            unit = _MOSUnitMake.unit(UnitType.self, symbol)
        }
        guard let u = unit as? UnitType else {
            throw DecodingError.dataCorruptedError(forKey: .unit, in: c, debugDescription: "Unit is not of the expected type")
        }
        self.init(value: value, unit: u)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(value, forKey: .value)
        var uc = c.nestedContainer(keyedBy: UnitCodingKeys.self, forKey: .unit)
        try uc.encode(_mosString(unit.symbol as NSString), forKey: .symbol)
        if let d = unit as? Dimension {
            guard let lin = d.converter as? UnitConverterLinear else {
                throw EncodingError.invalidValue(d.converter, .init(codingPath: encoder.codingPath,
                                                                    debugDescription: "Cannot encode non-linear unit converters"))
            }
            var cc = uc.nestedContainer(keyedBy: LinearConverterCodingKeys.self, forKey: .converter)
            try cc.encode(lin.coefficient, forKey: .coefficient)
            try cc.encode(lin.constant, forKey: .constant)
        }
    }
}

/// alloc + initWithSymbol:(converter:) numa classe de unidade escolhida em tempo de execução
internal enum _MOSUnitMake {
    static func unit(_ k: AnyClass, _ symbol: NSString) -> Unit {
        typealias A = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>
        typealias I = @convention(c) (AnyObject, Selector, NSString) -> Unmanaged<AnyObject>
        let a = unsafeBitCast(_MOSObjC.msgSend, to: A.self)(k, _MOSObjC.sel("alloc")).takeUnretainedValue()
        return unsafeBitCast(_MOSObjC.msgSend, to: I.self)(a, _MOSObjC.sel("initWithSymbol:"), symbol).takeRetainedValue() as! Unit
    }
    static func dimension(_ k: AnyClass, _ symbol: NSString, _ conv: UnitConverter) -> Unit {
        typealias A = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>
        typealias I = @convention(c) (AnyObject, Selector, NSString, UnitConverter) -> Unmanaged<AnyObject>
        let a = unsafeBitCast(_MOSObjC.msgSend, to: A.self)(k, _MOSObjC.sel("alloc")).takeUnretainedValue()
        return unsafeBitCast(_MOSObjC.msgSend, to: I.self)(a, _MOSObjC.sel("initWithSymbol:converter:"), symbol, conv)
            .takeRetainedValue() as! Unit
    }
}

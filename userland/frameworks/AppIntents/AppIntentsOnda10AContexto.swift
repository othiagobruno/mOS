// mOS — AppIntents, onda 10: o contexto de parâmetro que um Resolver recebe (as opções que o @Parameter declarou, os
// pedidos de valor, de escolha e de confirmação), os resolvedores de conversão que o sistema usa nos tipos básicos e o
// contexto de sistema do intent. O mOS não tem a Siri nem o Atalhos para perguntar nada ao usuário: os pedidos terminam
// com o erro que o macOS dá quando não há como pedir (needsValueError/needsDisambiguationError), e a confirmação segue
// como o requestConfirmation() do AppIntent (AppIntents.swift).

import Foundation

// ---------------------------------------------------------------- o contexto de um @Parameter

/// o mesmo caso de um enum sem payload aninhado no IntentParameter genérico, visto por outro parâmetro genérico
/// (IntentParameter<Measurement<U>?>.Length e IntentParameter<Measurement<U>>.Length têm o mesmo layout)
@inline(__always)
func _mosMesmoCaso<A, B>(_ a: A?) -> B? {
    guard let a else { return nil }
    precondition(MemoryLayout<A>.size == MemoryLayout<B>.size)
    return unsafeBitCast(a, to: B.self)
}

extension IntentParameter {
    /// o contexto que os resolvedores do parâmetro recebem
    var _mosContexto: IntentParameterContext<Value> { IntentParameterContext(_mosParametro: self) }
}

extension IntentParameterContext {
    /// o nome do parâmetro nos erros
    var _mosNome: String { String(localized: title) }

    /// a faixa de valores que o @Parameter declarou (inclusiveRange)
    func _mosFaixa<B>() -> (lowerBound: B, upperBound: B)? {
        _mosParametro?._mosOnda9.valor(["inclusiveRange"])
    }

    /// sem a Siri nem o Atalhos não há a quem pedir o valor: é o erro que o macOS dá quando não pode perguntar
    public func requestValue(_ dialog: IntentDialog? = nil) async throws -> Value.ValueType {
        if let v = _mosParametro?._value, let vt = (v as Any) as? Value.ValueType { return vt }
        throw needsValueError(dialog)
    }

    /// com um item só não há o que escolher; com vários, ninguém pode escolher por aqui
    public func requestDisambiguation(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil) async throws -> Value.ValueType {
        if itemsToDisambiguate.count == 1 { return itemsToDisambiguate[0] }
        throw needsDisambiguationError(among: itemsToDisambiguate, dialog: dialog)
    }

    /// como o requestConfirmation() do AppIntent no mOS: sem quem pergunte, segue como confirmado
    public func requestConfirmation(for itemToConfirm: Value.ValueType, dialog: IntentDialog? = nil) async throws -> Bool { true }

    public func needsValueError(_ dialog: IntentDialog? = nil) -> AppIntentError {
        AppIntentError(reason: "needs value for parameter \"\(_mosNome)\"" + (dialog.map { ": " + String(localized: $0.full) } ?? ""))
    }

    public func needsDisambiguationError(among itemsToDisambiguate: [Value.ValueType], dialog: IntentDialog? = nil) -> AppIntentError {
        AppIntentError(reason: "needs disambiguation among \(itemsToDisambiguate.count) values for parameter \"\(_mosNome)\""
                       + (dialog.map { ": " + String(localized: $0.full) } ?? ""))
    }
}

extension IntentParameterContext where Value.ValueType == Bool {
    public var displayName: Bool.IntentDisplayName? { _mosParametro?.displayName }
}

extension IntentParameterContext where Value.ValueType == CLPlacemark {
    public var displayStyle: IntentParameter<Value>.PlacemarkDisplayStyle? { _mosParametro?.displayStyle }
}

extension IntentParameterContext where Value.ValueType == Date {
    public var dateKind: IntentParameter<Value>.DateKind? { _mosParametro?.dateKind }
}

extension IntentParameterContext where Value.ValueType == DateComponents {
    public var dateKind: IntentParameter<Value>.DateKind? { _mosParametro?.dateKind }
}

extension IntentParameterContext where Value.ValueType == Double {
    public var controlStyle: IntentParameter<Value>.DoubleControlStyle? { _mosParametro?.controlStyle }
    public var inclusiveRange: IntentParameter<Value>.InclusiveRange<Double>? { _mosFaixa() }
}

extension IntentParameterContext where Value.ValueType == Int {
    public var controlStyle: IntentParameter<Value>.IntControlStyle? { _mosParametro?.controlStyle }
    public var inclusiveRange: IntentParameter<Value>.InclusiveRange<Int>? { _mosFaixa() }
}

extension IntentParameterContext where Value.ValueType == Swift.Duration {
    public var unit: IntentParameter<Swift.Duration>.DurationUnit? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Swift.Duration>.DurationUnit? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
}

extension IntentParameterContext where Value.ValueType == IntentCurrencyAmount {
    public var currencyCodes: [String]? { _mosParametro?.currencyCodes }
    public var inclusiveRange: IntentParameter<Value>.InclusiveRange<Decimal>? { _mosParametro?.inclusiveRange }
}

extension IntentParameterContext where Value.ValueType == IntentPerson {
    public var parameterMode: IntentPerson.ParameterMode? { _mosParametro?.parameterMode }
}

extension IntentParameterContext where Value.ValueType == Measurement<UnitAcceleration> {
    public var unit: IntentParameter<Measurement<UnitAcceleration>>.Acceleration? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitAcceleration>>.Acceleration? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitAngle> {
    public var unit: IntentParameter<Measurement<UnitAngle>>.Angle? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitAngle>>.Angle? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitArea> {
    public var unit: IntentParameter<Measurement<UnitArea>>.Area? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitArea>>.Area? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitConcentrationMass> {
    public var unit: IntentParameter<Measurement<UnitConcentrationMass>>.ConcentrationMass? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitConcentrationMass>>.ConcentrationMass? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitDispersion> {
    public var unit: IntentParameter<Measurement<UnitDispersion>>.Dispersion? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitDispersion>>.Dispersion? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitDuration> {
    public var unit: IntentParameter<Measurement<UnitDuration>>.Duration? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitDuration>>.Duration? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitElectricCharge> {
    public var unit: IntentParameter<Measurement<UnitElectricCharge>>.ElectricCharge? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitElectricCharge>>.ElectricCharge? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitElectricCurrent> {
    public var unit: IntentParameter<Measurement<UnitElectricCurrent>>.ElectricCurrent? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitElectricCurrent>>.ElectricCurrent? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    public var unit: IntentParameter<Measurement<UnitElectricPotentialDifference>>.ElectricPotentialDifference? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitElectricPotentialDifference>>.ElectricPotentialDifference? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitElectricResistance> {
    public var unit: IntentParameter<Measurement<UnitElectricResistance>>.ElectricResistance? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitElectricResistance>>.ElectricResistance? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitEnergy> {
    public var unit: IntentParameter<Measurement<UnitEnergy>>.Energy? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitEnergy>>.Energy? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitFrequency> {
    public var unit: IntentParameter<Measurement<UnitFrequency>>.Frequency? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitFrequency>>.Frequency? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitFuelEfficiency> {
    public var unit: IntentParameter<Measurement<UnitFuelEfficiency>>.FuelEfficiency? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitFuelEfficiency>>.FuelEfficiency? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitIlluminance> {
    public var unit: IntentParameter<Measurement<UnitIlluminance>>.Illuminance? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitIlluminance>>.Illuminance? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitInformationStorage> {
    public var unit: IntentParameter<Measurement<UnitInformationStorage>>.InformationStorage? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitInformationStorage>>.InformationStorage? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitLength> {
    public var unit: IntentParameter<Measurement<UnitLength>>.Length? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitLength>>.Length? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitMass> {
    public var unit: IntentParameter<Measurement<UnitMass>>.Mass? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitMass>>.Mass? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitPower> {
    public var unit: IntentParameter<Measurement<UnitPower>>.Power? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitPower>>.Power? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitPressure> {
    public var unit: IntentParameter<Measurement<UnitPressure>>.Pressure? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitPressure>>.Pressure? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitSpeed> {
    public var unit: IntentParameter<Measurement<UnitSpeed>>.Speed? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitSpeed>>.Speed? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitTemperature> {
    public var unit: IntentParameter<Measurement<UnitTemperature>>.Temperature? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitTemperature>>.Temperature? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}
extension IntentParameterContext where Value.ValueType == Measurement<UnitVolume> {
    public var unit: IntentParameter<Measurement<UnitVolume>>.Volume? { _mosMesmoCaso(_mosParametro?.unit) }
    public var defaultUnit: IntentParameter<Measurement<UnitVolume>>.Volume? { _mosMesmoCaso(_mosParametro?.defaultUnit) }
    public var unitAdjustForLocale: Bool? { _mosParametro?.unitAdjustForLocale }
    public var supportsNegativeNumbers: Bool? { _mosParametro?.supportsNegativeNumbers }
}

// ---------------------------------------------------------------- resolvedores com faixa de valores

public protocol RangeComparableProperty: _IntentValue, Comparable {}
extension Double: RangeComparableProperty {}
extension Int: RangeComparableProperty {}

public protocol RangeCheckingResolver: Resolver {}

extension RangeCheckingResolver {
    /// confere o valor contra a faixa que o @Parameter declarou (inclusiveRange); fora dela, o erro do resolvedor
    public func checkParameterRangeContains<Value>(value: Value, context: IntentParameterContext<Self.Output>) throws
        where Value: RangeComparableProperty, Value == Self.Output.ValueType, Self.Output: Sendable {
        guard let faixa: (lowerBound: Value, upperBound: Value) = context._mosFaixa() else { return }
        if value < faixa.lowerBound || value > faixa.upperBound {
            throw AppIntentError(reason: "value \(value) for parameter \"\(context._mosNome)\" is outside \(faixa.lowerBound)...\(faixa.upperBound)")
        }
    }
}

/// o separador decimal do idioma do usuário
func _mosSeparadorDecimal() -> String { Locale.current.decimalSeparator ?? "." }

/// o texto de um número como o usuário digita: com o ponto ou com o separador decimal do idioma
func _mosNumero(_ s: String) -> Double? {
    let t = s.trimmingCharacters(in: .whitespacesAndNewlines)
    if t.isEmpty { return nil }
    if let d = Double(t) { return d }
    let sep = _mosSeparadorDecimal()
    guard sep != "." else { return nil }
    let agrupar = sep == "," ? "." : ","
    return Double(t.replacingOccurrences(of: agrupar, with: "").replacingOccurrences(of: sep, with: "."))
}

public struct DoubleResolver: RangeCheckingResolver {
    public typealias Input = Double
    public typealias Output = Double
    public func resolve(from input: Double, context: IntentParameterContext<Double>) async throws -> Double? {
        try checkParameterRangeContains(value: input, context: context)
        return input
    }
}

public struct DoubleFromStringResolver: RangeCheckingResolver {
    public typealias Input = String
    public typealias Output = Double
    public func resolve(from input: String, context: IntentParameterContext<Double>) async throws -> Double? {
        guard let d = _mosNumero(input) else { return nil }
        try checkParameterRangeContains(value: d, context: context)
        return d
    }
}

public struct DoubleFromIntResolver: RangeCheckingResolver {
    public typealias Input = Int
    public typealias Output = Double
    public func resolve(from input: Int, context: IntentParameterContext<Double>) async throws -> Double? {
        let d = Double(input)
        try checkParameterRangeContains(value: d, context: context)
        return d
    }
}

public struct IntResolver: RangeCheckingResolver {
    public typealias Input = Int
    public typealias Output = Int
    public func resolve(from input: Int, context: IntentParameterContext<Int>) async throws -> Int? {
        try checkParameterRangeContains(value: input, context: context)
        return input
    }
}

public struct IntFromStringResolver: RangeCheckingResolver {
    public typealias Input = String
    public typealias Output = Int
    public var radix: Int
    public init(radix: Int = 10) { self.radix = radix }
    public func resolve(from input: String, context: IntentParameterContext<Int>) async throws -> Int? {
        let t = input.trimmingCharacters(in: .whitespacesAndNewlines)
        guard let n = Int(t, radix: radix) else { return nil }
        try checkParameterRangeContains(value: n, context: context)
        return n
    }
}

public struct IntFromDoubleResolver: RangeCheckingResolver {
    public typealias Input = Double
    public typealias Output = Int
    public var roundingRule: FloatingPointRoundingRule
    public init(roundingRule: FloatingPointRoundingRule = .towardZero) { self.roundingRule = roundingRule }
    public func resolve(from input: Double, context: IntentParameterContext<Int>) async throws -> Int? {
        guard let n = Int(exactly: input.rounded(roundingRule)) else { return nil }
        try checkParameterRangeContains(value: n, context: context)
        return n
    }
}

// ---------------------------------------------------------------- resolvedores de conversão

public struct StringFromIntResolver<Input, Output>: Resolver where Input: _IntentValue, Output: _IntentValue, Output.ValueType == String {
    public init() {}
    public func resolve(from input: Input, context: IntentParameterContext<Output>) async throws -> Output? {
        (String(describing: input) as Any) as? Output
    }
    public static func == (a: StringFromIntResolver<Input, Output>, b: StringFromIntResolver<Input, Output>) -> Bool { true }
    public func hash(into hasher: inout Hasher) {}
}

public struct StringFromDoubleResolver: Resolver {
    public typealias Input = Double
    public typealias Output = String
    /// o número no formato do idioma, sem casas decimais sobrando
    public func resolve(from input: Double, context: IntentParameterContext<String>) async throws -> String? {
        if input.isFinite, input == input.rounded(), abs(input) < 1e15 { return String(Int64(input)) }
        let t = String(input)
        return _mosSeparadorDecimal() == "." ? t : t.replacingOccurrences(of: ".", with: _mosSeparadorDecimal())
    }
}

public struct BoolFromStringResolver: Resolver {
    public typealias Input = String
    public typealias Output = Bool
    /// "true/yes/on/1" e "false/no/off/0" (sem caixa); outro texto não é um booleano
    public func resolve(from input: String, context: IntentParameterContext<Bool>) async throws -> Bool? {
        switch input.trimmingCharacters(in: .whitespacesAndNewlines).lowercased() {
        case "true", "yes", "on", "1": return true
        case "false", "no", "off", "0": return false
        default: return nil
        }
    }
}

public struct AttributedStringFromStringResolver: Resolver {
    public typealias Input = String
    public typealias Output = AttributedString
    public func resolve(from input: String, context: IntentParameterContext<AttributedString>) async throws -> AttributedString? {
        AttributedString(input)
    }
}

public struct URLFromStringResolver: Resolver {
    public typealias Input = String
    public typealias Output = URL
    /// só um endereço com esquema vira URL
    public func resolve(from input: String, context: IntentParameterContext<URL>) async throws -> URL? {
        let t = input.trimmingCharacters(in: .whitespacesAndNewlines)
        guard let u = URL(string: t), u.scheme != nil else { return nil }
        return u
    }
}

// ---------------------------------------------------------------- o contexto de sistema do intent

/// como o sistema está rodando o intent. No mOS o intent só roda pelo próprio app (callAsFunction/perform): sem
/// pedido de voz, sem a hora em que um pedido do sistema chegou, no idioma do usuário
public struct IntentSystemContext {
    let _hora: Date?
    let _soVoz: Bool
    let _idioma: Locale
    let _modo: IntentModes.Current

    init(hora: Date?, soVoz: Bool, idioma: Locale, modo: IntentModes.Current) {
        _hora = hora
        _soVoz = soVoz
        _idioma = idioma
        _modo = modo
    }

    /// a hora em que o sistema começou a rodar o intent; nil quando não foi o sistema que o pediu
    public var preciseTimestamp: Date? { _hora }
    public var isVoiceOnly: Bool { _soVoz }
    public var locale: Locale { _idioma }
    public var currentMode: IntentModes.Current { _modo }
}

extension AppIntent {
    public var systemContext: IntentSystemContext {
        let modos = Self.supportedModes
        let modo: IntentModes.Current = modos.contains(.background) || modos.isEmpty ? .background : .foreground
        return IntentSystemContext(hora: nil, soVoz: false, idioma: Locale.current, modo: modo)
    }
}

// mOS — Foundation (Swift): a ida e volta AttributedString ↔ NSAttributedString, com a API e os nomes da Apple.
//
// No swift-foundation, tudo isso fica atrás de `#if FOUNDATION_FRAMEWORK` (Conversion.swift, AttributedStringAttribute.swift
// e AttributeScope.swift). Copio o corpo da conversão como ele é. Só a tabela de chaves de cada escopo muda: a da Apple
// percorre os campos do escopo pelo ReflectionInternal (privado). Aqui o mesmo percurso é feito pelo _forEachField(of:)
// do stdlib, que lê os campos de um tipo sem precisar de instância.
//
// Os escopos padrão (init(_:) sem `including:`) são os mesmos da Apple: AppKit, UIKit, SwiftUI e Accessibility, cada um
// achado pelo nome mangled (_typeByName) quando o framework que o define está carregado, mais o FoundationAttributes.
// Chaves fora da tabela caem fora, como no macOS.

@_spi(Reflection) import Swift
internal import Synchronization
#if canImport(CollectionsInternal)
internal import CollectionsInternal
#elseif canImport(_RopeModule)
internal import _RopeModule
#elseif canImport(_FoundationCollections)
internal import _FoundationCollections
#endif

// MARK: - O protocolo da conversão ObjC

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
public protocol ObjectiveCConvertibleAttributedStringKey: AttributedStringKey {
    associatedtype ObjectiveCValue: NSObject
    static func objectiveCValue(for value: Value) throws -> ObjectiveCValue
    static func value(for object: ObjectiveCValue) throws -> Value
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ObjectiveCConvertibleAttributedStringKey where Value: RawRepresentable, Value.RawValue == Int, ObjectiveCValue == NSNumber {
    public static func objectiveCValue(for value: Value) throws -> ObjectiveCValue {
        return NSNumber(value: value.rawValue)
    }
    public static func value(for object: ObjectiveCValue) throws -> Value {
        if let val = Value(rawValue: object.intValue) {
            return val
        }
        throw CocoaError(.coderInvalidValue)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension ObjectiveCConvertibleAttributedStringKey where Value: RawRepresentable, Value.RawValue == String, ObjectiveCValue == NSString {
    public static func objectiveCValue(for value: Value) throws -> ObjectiveCValue {
        return value.rawValue as NSString
    }
    public static func value(for object: ObjectiveCValue) throws -> Value {
        if let val = Value(rawValue: object as String) {
            return val
        }
        throw CocoaError(.coderInvalidValue)
    }
}

internal struct _AttributeConversionOptions: OptionSet {
    let rawValue: Int
    // Um valor que não converte (value(for:)/objectiveCValue(for:) lança) cai fora, sem erro.
    static let dropThrowingAttributes = Self(rawValue: 1 << 0)
}

internal extension AttributedStringKey {
    static func _convertToObjectiveCValue(_ value: Value) throws -> AnyObject {
        if let convertibleType = Self.self as? any ObjectiveCConvertibleAttributedStringKey.Type {
            func project<K: ObjectiveCConvertibleAttributedStringKey>(_: K.Type) throws -> AnyObject {
                try K.objectiveCValue(for: value as! K.Value)
            }
            return try project(convertibleType)
        } else {
            return value as AnyObject
        }
    }

    static func _convertFromObjectiveCValue(_ value: AnyObject) throws -> Value {
        if let convertibleType = Self.self as? any ObjectiveCConvertibleAttributedStringKey.Type {
            func project<K: ObjectiveCConvertibleAttributedStringKey>(_: K.Type) throws -> Value {
                guard let objcValue = value as? K.ObjectiveCValue else {
                    throw CocoaError(.coderInvalidValue)
                }
                return try K.value(for: objcValue) as! Value
            }
            return try project(convertibleType)
        } else if let trueValue = value as? Value {
            return trueValue
        } else {
            throw CocoaError(.coderInvalidValue)
        }
    }
}

// MARK: - A tabela de chaves de um escopo

private struct _MOSScopeTables: @unchecked Sendable {
    var porEscopo: [ObjectIdentifier: [String: any AttributedStringKey.Type]] = [:]
}
private let _mosScopeTables = Mutex(_MOSScopeTables())

extension AttributeScope {
    /// Os campos do escopo: cada chave pelo nome dela (`K.name`); um campo que é outro escopo entra com as chaves dele.
    internal static func attributeKeyTypes() -> [String: any AttributedStringKey.Type] {
        _mosAttributeKeyTypes(of: Self.self)
    }
}

private func _mosAttributeKeyTypes(of scope: any AttributeScope.Type) -> [String: any AttributedStringKey.Type] {
    let id = ObjectIdentifier(scope)
    if let pronta = _mosScopeTables.withLock({ $0.porEscopo[id] }) { return pronta }
    var tabela: [String: any AttributedStringKey.Type] = [:]
    var subescopos: [any AttributeScope.Type] = []
    _ = _forEachField(of: scope, options: [.ignoreUnknown]) { _, _, tipo, _ in
        if let chave = tipo as? any AttributedStringKey.Type {
            tabela[chave.name] = chave
        } else if let sub = tipo as? any AttributeScope.Type {
            subescopos.append(sub)
        }
        return true
    }
    for sub in subescopos where ObjectIdentifier(sub) != id {
        tabela.merge(_mosAttributeKeyTypes(of: sub)) { atual, _ in atual }
    }
    let pronta = tabela
    _mosScopeTables.withLock { $0.porEscopo[id] = pronta }
    return pronta
}

/// Os escopos padrão que estiverem carregados (pela ordem da Apple, o último vence) e o FoundationAttributes.
internal func _loadDefaultAttributes() -> [String: any AttributedStringKey.Type] {
    let nomes = [
        "10Foundation15AttributeScopesO6AppKitE0dE10AttributesV",          // AppKit
        "10Foundation15AttributeScopesO5UIKitE0D10AttributesV",            // UIKit
        "10Foundation15AttributeScopesO7SwiftUIE0D12UIAttributesV",        // SwiftUI
        "10Foundation15AttributeScopesO13AccessibilityE0D10AttributesV",   // Accessibility
    ]
    let escopos = nomes.compactMap { _typeByName($0) as? any AttributeScope.Type }
    return (escopos + [AttributeScopes.FoundationAttributes.self]).map { _mosAttributeKeyTypes(of: $0) }
        .reduce([:]) { r, item in r.merging(item) { _, novo in novo } }
}

// MARK: - AttributeContainer ↔ [NSAttributedString.Key: Any]

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AttributeContainer {
    public init(_ dictionary: [NSAttributedString.Key: Any]) {
        try! self.init(dictionary, attributeTable: _loadDefaultAttributes(), options: .dropThrowingAttributes)
    }

    public init<S: AttributeScope>(_ dictionary: [NSAttributedString.Key: Any], including scope: KeyPath<AttributeScopes, S.Type>) throws {
        try self.init(dictionary, including: S.self)
    }

    public init<S: AttributeScope>(_ dictionary: [NSAttributedString.Key: Any], including scope: S.Type) throws {
        try self.init(dictionary, attributeTable: S.attributeKeyTypes())
    }

    fileprivate init(_ dictionary: [NSAttributedString.Key: Any], attributeTable: [String: any AttributedStringKey.Type],
                     options: _AttributeConversionOptions = []) throws {
        self.init()
        for (key, value) in dictionary {
            if let type = attributeTable[_mosString(key.rawValue)] {
                func project<K: AttributedStringKey>(_: K.Type) throws {
                    storage[assumingSendable: K.self] = try K._convertFromObjectiveCValue(value as AnyObject)
                }
                do {
                    try project(type)
                } catch let conversionError {
                    if !options.contains(.dropThrowingAttributes) {
                        throw conversionError
                    }
                }
            }
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension Dictionary where Key == NSAttributedString.Key, Value == Any {
    public init(_ container: AttributeContainer) {
        try! self.init(container, attributeTable: _loadDefaultAttributes(), options: .dropThrowingAttributes)
    }

    public init<S: AttributeScope>(_ container: AttributeContainer, including scope: KeyPath<AttributeScopes, S.Type>) throws {
        try self.init(container, including: S.self)
    }

    public init<S: AttributeScope>(_ container: AttributeContainer, including scope: S.Type) throws {
        try self.init(container, attributeTable: S.attributeKeyTypes())
    }

    fileprivate init(_ container: AttributeContainer, attributeTable: [String: any AttributedStringKey.Type],
                     options: _AttributeConversionOptions = []) throws {
        self.init()
        for key in container.storage.keys {
            if let type = attributeTable[key] {
                func project<K: AttributedStringKey>(_: K.Type) throws {
                    self[NSAttributedString.Key(rawValue: _mosNSString(key))] = try K._convertToObjectiveCValue(container.storage[assumingSendable: K.self]!)
                }
                do {
                    try project(type)
                } catch let conversionError {
                    if !options.contains(.dropThrowingAttributes) {
                        throw conversionError
                    }
                }
            }
        }
    }
}

// MARK: - NSAttributedString(AttributedString)

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension NSAttributedString {
    public convenience init(_ attrStr: AttributedString) {
        try! self.init(attrStr, attributeTable: _loadDefaultAttributes(), options: .dropThrowingAttributes)
    }

    public convenience init<S: AttributeScope>(_ attrStr: AttributedString, including scope: KeyPath<AttributeScopes, S.Type>) throws {
        try self.init(attrStr, including: S.self)
    }

    public convenience init<S: AttributeScope>(_ attrStr: AttributedString, including scope: S.Type) throws {
        try self.init(attrStr, attributeTable: scope.attributeKeyTypes())
    }

    internal convenience init(_ attrStr: AttributedString, attributeTable: [String: any AttributedStringKey.Type],
                              options: _AttributeConversionOptions = []) throws {
        let result = NSMutableAttributedString(string: _mosNSString(String(attrStr._guts.string)))
        var nsStartIndex = 0
        var stringStart = attrStr._guts.string.startIndex
        for run in attrStr._guts.runs {
            let stringEnd = attrStr._guts.string.utf8.index(stringStart, offsetBy: run.length)
            let utf16Length = attrStr._guts.string.utf16.distance(from: stringStart, to: stringEnd)
            if !run.attributes.isEmpty {
                let range = NSRange(location: nsStartIndex, length: utf16Length)
                let attributes = try Dictionary(AttributeContainer(run.attributes), attributeTable: attributeTable, options: options)
                if !attributes.isEmpty {
                    result.setAttributes(attributes._bridgeToObjectiveC(), range: range)
                }
            }
            nsStartIndex += utf16Length
            stringStart = stringEnd
        }
        self.init(attributedString: result)
    }
}

// MARK: - AttributedString(NSAttributedString)

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension AttributedString {
    public init(_ nsStr: NSAttributedString) {
        try! self.init(nsStr, attributeTable: _loadDefaultAttributes(), options: .dropThrowingAttributes)
    }

    public init<S: AttributeScope>(_ nsStr: NSAttributedString, including scope: KeyPath<AttributeScopes, S.Type>) throws {
        try self.init(nsStr, including: S.self)
    }

    public init<S: AttributeScope>(_ nsStr: NSAttributedString, including scope: S.Type) throws {
        try self.init(nsStr, attributeTable: S.attributeKeyTypes())
    }

    private init(_ nsStr: NSAttributedString, attributeTable: [String: any AttributedStringKey.Type],
                 options: _AttributeConversionOptions = []) throws {
        let string = BigString(_mosString(nsStr.string))
        var runs = _InternalRuns.Storage()
        var conversionError: Error?

        var unalignedEnd = string.startIndex
        var alignedEnd = unalignedEnd

        var pendingRun = _InternalRun(length: 0, attributes: .init())

        var hasConstrainedAttributes = false

        nsStr.enumerateAttributes(in: NSRange(location: 0, length: nsStr.length), options: []) { (nsDict, range, stop) in
            let nsAttrs = [NSAttributedString.Key: Any]._unconditionallyBridgeFromObjectiveC(nsDict)
            let container: AttributeContainer
            do {
                container = try AttributeContainer(nsAttrs, attributeTable: attributeTable, options: options)
            } catch {
                conversionError = error
                stop.pointee = true
                return
            }

            let alignedStart = alignedEnd
            unalignedEnd = string.utf16.index(unalignedEnd, offsetBy: range.length)
            // Como na Apple: o índice fora de escalar arredonda para cima (é o que a conversão sempre fez).
            alignedEnd = string.unicodeScalars.index(roundingUp: unalignedEnd)

            let runLength = string.utf8.distance(from: alignedStart, to: alignedEnd)
            guard runLength > 0 else { return }

            if pendingRun.length > 0, pendingRun.attributes == container.storage {
                pendingRun.length += runLength
            } else {
                if pendingRun.length > 0 {
                    runs.append(pendingRun)
                }
                pendingRun = _InternalRun(length: runLength, attributes: container.storage)
                if !hasConstrainedAttributes {
                    hasConstrainedAttributes = container.storage.hasConstrainedAttributes
                }
            }
        }
        if let error = conversionError {
            throw error
        }
        if pendingRun.length > 0 {
            runs.append(pendingRun)
        }
        self = AttributedString(Guts(string: string, runs: _InternalRuns(runs)))
        if hasConstrainedAttributes {
            self._guts.adjustConstrainedAttributesForUntrustedRuns()
        }
    }
}

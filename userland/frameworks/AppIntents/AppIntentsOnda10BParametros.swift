// mOS — AppIntents, onda 10: os inicializadores de @Parameter (IntentParameter) e @Property (EntityProperty) da
// interface pública que a onda 9 não trouxe (os marcados com atributo na mesma linha, como @_disfavoredOverload: os
// de valor Codable, as coleções de AppEntity e as variantes com resolvers/optionsProvider). Cada init guarda o título,
// a descrição e o padrão, e o resto das opções em _mosOnda9 (AppIntentsOnda9Base.swift), de onde o app as lê de
// volta. Gerado da interface pública do SDK: só assinaturas.

import Foundation
import UniformTypeIdentifiers

// #7
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any)])
    }
}
// #8
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("resolvers", resolvers as Any)])
    }
}
// #9
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    @_disfavoredOverload convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #63
extension IntentParameter where Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #64
extension IntentParameter where Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #65
extension IntentParameter where Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #66
extension IntentParameter where Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #67
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #68
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #69
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #70
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #71
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #72
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    @_disfavoredOverload convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #376
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #377
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #378
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #379
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #380
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #381
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #382
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #383
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #384
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #385
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #386
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #387
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #388
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #389
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #390
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #391
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #392
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #393
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #394
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #395
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #396
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #397
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #398
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #399
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #400
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #401
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #402
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #403
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #404
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #405
extension EntityProperty where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #406
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #407
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #408
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #409
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #410
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #411
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #412
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #413
extension IntentParameter where Value.ValueType : Decodable, Value.ValueType : Encodable {
    @_disfavoredOverload convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #536
extension IntentParameter where Value.ValueType == Double {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #537
extension IntentParameter where Value.ValueType == Double {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Double {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = controlStyle
    }
}
// #538
extension IntentParameter where Value.ValueType == Double {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Double {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #539
extension IntentParameter where Value.ValueType == Double {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = controlStyle
    }
}
// #540
extension IntentParameter where Value.ValueType == Double {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #541
extension IntentParameter where Value.ValueType == Double {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Double {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = controlStyle
    }
}
// #542
extension IntentParameter where Value.ValueType == Double {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.DoubleControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Double {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #650
extension IntentParameter where Value.ValueType == Int {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #651
extension IntentParameter where Value.ValueType == Int {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Int {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = controlStyle
    }
}
// #652
extension IntentParameter where Value.ValueType == Int {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Int {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #653
extension IntentParameter where Value.ValueType == Int {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = controlStyle
    }
}
// #654
extension IntentParameter where Value.ValueType == Int {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #655
extension IntentParameter where Value.ValueType == Int {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Int {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = controlStyle
    }
}
// #656
extension IntentParameter where Value.ValueType == Int {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, controlStyle: _const IntentParameter<Value>.IntControlStyle = .stepper, inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Value.ValueType>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Int {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("controlStyle", controlStyle as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = controlStyle
    }
}
// #1784
extension IntentParameter where Value.ValueType == IntentFile {
    @_disfavoredOverload convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, supportedTypeIdentifiers: _const [String] = ["public.item"], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedTypeIdentifiers", supportedTypeIdentifiers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1785
extension IntentParameter where Value.ValueType == IntentFile {
    @_disfavoredOverload convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, supportedTypeIdentifiers: _const [String] = ["public.item"], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedTypeIdentifiers", supportedTypeIdentifiers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1786
extension IntentParameter where Value.ValueType == IntentFile {
    @_disfavoredOverload convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, supportedTypeIdentifiers: _const [String] = ["public.item"], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("supportedTypeIdentifiers", supportedTypeIdentifiers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1787
extension IntentParameter where Value.ValueType == IntentFile {
    @_disfavoredOverload convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, supportedTypeIdentifiers: _const [String] = ["public.item"], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("supportedTypeIdentifiers", supportedTypeIdentifiers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}

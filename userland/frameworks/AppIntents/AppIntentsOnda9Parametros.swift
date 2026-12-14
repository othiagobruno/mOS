// mOS — AppIntents, onda 9: os inicializadores de @Parameter (IntentParameter) e @Property (EntityProperty) da
// interface pública, um por tipo de valor, e as unidades de medida e de duração dos parâmetros. Cada init guarda o
// título, a descrição e o padrão (as medidas montadas com a unidade dada) e o resto das opções em _mosOnda9
// (AppIntentsOnda9Base.swift), de onde o app as lê de volta. Gerado da interface pública do SDK: só assinaturas.

import Foundation
import UniformTypeIdentifiers

// #1
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any)])
    }
}
// #2
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any)])
    }
}
// #3
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("resolvers", resolvers as Any)])
    }
}
// #4
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("resolvers", resolvers as Any)])
    }
}
// #5
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #6
extension IntentParameter where Value.ValueType : AppEntity, Value.ValueType : AppEnum {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #7
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #9
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #10
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #11
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #12
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #13
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #14
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #15
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #16
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #17
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #18
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #19
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #20
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #21
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #22
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #23
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #24
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #25
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #26
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #27
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #28
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #29
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #30
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #31
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #32
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #33
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #34
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #35
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #36
extension EntityProperty where Value.ValueType : AppEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #38
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #39
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #40
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #41
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #42
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #43
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #44
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #45
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #46
extension IntentParameter where Value.ValueType : AppEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #47
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #48
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #49
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #50
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #51
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #52
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #53
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #54
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #55
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #56
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #57
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #58
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : AppEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
    }
}
// #59
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #60
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #61
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #62
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #63
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #64
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #65
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #66
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #67
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #68
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #69
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #70
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #71
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #72
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #73
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #74
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #75
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #76
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #77
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #78
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #79
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #80
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #81
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #82
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #83
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #84
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #85
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #86
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #87
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #88
extension EntityProperty where Value.ValueType : FileEntity {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #89
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #90
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #91
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #92
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #93
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = supportedContentTypes
    }
}
// #94
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = supportedContentTypes
    }
}
// #95
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #96
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #97
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #98
extension IntentParameter where Value.ValueType : FileEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #99
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #100
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #101
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #102
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #103
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #104
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #105
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #106
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #107
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #108
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Query>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #109
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #110
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : FileEntity {
    convenience public init<Query>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType]? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default, query: Query) where Query : EntityQuery, Value.ValueType == Query.Entity {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("query", query as Any)])
        _extra = supportedContentTypes
    }
}
// #112
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #113
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #114
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #115
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #116
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #117
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #118
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #119
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #120
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #121
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #122
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #123
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #124
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #125
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #126
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #127
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #128
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #129
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #130
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #131
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #132
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #133
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #134
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #135
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #136
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #137
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #138
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #139
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #140
extension EntityProperty where Value.ValueType : AppEnum {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #142
extension IntentParameter where Value.ValueType : AppEnum {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("resolvers", resolvers as Any)])
    }
}
// #143
extension IntentParameter where Value.ValueType : AppEnum {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #144
extension IntentParameter where Value.ValueType : AppEnum {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases)) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any)])
    }
}
// #145
extension IntentParameter where Value.ValueType : AppEnum {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("resolvers", resolvers as Any)])
    }
}
// #146
extension IntentParameter where Value.ValueType : AppEnum {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, supportedValues: [Value.ValueType] = Array(Value.ValueType.allCases), optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("supportedValues", supportedValues as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #150
extension IntentParameter {
    public enum ValueState {
        case unset
        case set(Value)
    }
}
// #151
extension IntentParameter.ValueState : Equatable where Value : Equatable {}
// #152
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #153
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #154
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #155
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #156
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #157
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #158
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #159
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #160
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #161
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #162
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #163
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #164
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #165
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #166
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #167
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #168
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #169
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #170
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #171
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #172
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #173
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #174
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #175
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #176
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #177
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #178
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #179
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #180
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #181
extension EntityProperty where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #182
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #183
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #184
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #185
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #186
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #187
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #188
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #189
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #190
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #191
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #192
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #193
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #194
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #195
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #196
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #197
extension IntentParameter where Value.ValueType : _IntentValueRepresentable {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #198
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #199
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _IntentValueRepresentable {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #200
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _IntentValueRepresentable {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #201
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _IntentValueRepresentable {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #202
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #203
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #204
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #205
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #206
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #207
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #208
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #209
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #210
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #211
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #212
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #213
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #214
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #215
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #216
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #217
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #218
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #219
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #220
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #221
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #222
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #223
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #224
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #225
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #226
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #227
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #228
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #229
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #230
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #231
extension EntityProperty where Value.ValueType : _SystemIntentValue {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #232
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #233
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #234
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #235
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #236
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #237
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #238
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #239
extension IntentParameter where Value.ValueType : _SystemIntentValue {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, Value.ValueType == OptionsProvider.DefaultValue.ValueType {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #240
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #241
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _SystemIntentValue {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #242
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _SystemIntentValue {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #243
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType : _SystemIntentValue {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #244
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #245
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #246
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #247
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #248
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #249
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #250
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #251
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #252
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #253
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #254
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #255
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #256
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #257
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #258
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #259
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #260
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #261
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #262
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #263
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #264
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #265
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #266
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #267
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #268
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #269
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #270
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #271
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #272
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #273
extension EntityProperty where Value.ValueType == AttributedString {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #274
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #275
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #276
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == AttributedString {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #277
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == AttributedString {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #278
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #279
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #280
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == AttributedString {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #281
extension IntentParameter where Value.ValueType == AttributedString {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == AttributedString {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #285
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #286
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #287
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #288
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #289
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #290
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #291
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #292
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #293
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #294
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #295
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #296
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #297
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #298
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #299
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #300
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #301
extension EntityProperty where Value.ValueType == Bool {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #302
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #303
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #304
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #305
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #306
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #307
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #308
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #309
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #310
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #311
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #312
extension EntityProperty where Value.ValueType == Bool {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #314
extension IntentParameter where Value.ValueType == Bool {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayName", displayName as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _displayName = displayName
    }
}
// #315
extension IntentParameter where Value.ValueType == Bool {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayName", displayName as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _displayName = displayName
    }
}
// #316
extension IntentParameter where Value.ValueType == Bool {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, displayName: Bool.IntentDisplayName? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayName", displayName as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _displayName = displayName
    }
}
// #317
extension IntentParameter {
    public enum PlacemarkDisplayStyle {
        case name
        case address
        case city
    }
}
// #318
extension IntentParameter.PlacemarkDisplayStyle: Hashable {}
// #319
extension IntentParameter where Value.ValueType == CLPlacemark {
    final public var displayStyle: IntentParameter<Value>.PlacemarkDisplayStyle? { _mosOnda9.valor(["displayStyle"]) }
}
// #320
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #321
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #322
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #323
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #324
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #325
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #326
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #327
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #328
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #329
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #330
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #331
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #332
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #333
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #334
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #335
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #336
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #337
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #338
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #339
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #340
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #341
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #342
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #343
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #344
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #345
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #346
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #347
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #348
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #349
extension EntityProperty where Value.ValueType == CLPlacemark {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #350
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #351
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #352
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #353
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #354
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #355
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #356
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #357
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #358
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #359
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #360
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #361
extension IntentParameter where Value.ValueType == CLPlacemark {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, displayStyle: _const IntentParameter<Value>.PlacemarkDisplayStyle = .name, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == CLPlacemark {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("displayStyle", displayStyle as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #362
extension IntentParameter {
    public enum DateKind {
        case date
        case time
        case dateTime
    }
}
// #363
extension IntentParameter.DateKind: Hashable {}
// #364
extension IntentParameter where Value.ValueType == Date {
    final public var dateKind: IntentParameter<Value>.DateKind? { _mosOnda9.valor(["kind"]) }
}
// #366
extension EntityProperty where Value.ValueType == Date {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #367
extension EntityProperty where Value.ValueType == Date {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #368
extension EntityProperty where Value.ValueType == Date {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #369
extension EntityProperty where Value.ValueType == Date {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #370
extension EntityProperty where Value.ValueType == Date {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #371
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #372
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #373
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #374
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #375
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #376
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #377
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #378
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #379
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #380
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #381
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #382
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #383
extension EntityProperty where Value.ValueType == Date {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #384
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #385
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #386
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #387
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #388
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #389
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #390
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #391
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #392
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #393
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #394
extension EntityProperty where Value.ValueType == Date {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #395
extension IntentParameter where Value.ValueType == Date {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #396
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #397
extension IntentParameter where Value.ValueType == Date {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #398
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #399
extension IntentParameter where Value.ValueType == Date {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #400
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #401
extension IntentParameter where Value.ValueType == Date {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #402
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #403
extension IntentParameter where Value.ValueType == Date {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #404
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #405
extension IntentParameter where Value.ValueType == Date {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #406
extension IntentParameter where Value.ValueType == Date {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Date {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #407
extension IntentParameter where Value.ValueType == DateComponents {
    final public var dateKind: IntentParameter<Value>.DateKind? { _mosOnda9.valor(["kind"]) }
}
// #408
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #409
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #410
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #411
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #412
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #413
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #414
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #415
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #416
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #417
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #418
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #419
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #420
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #421
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #422
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #423
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #424
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #425
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #426
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #427
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #428
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #429
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #430
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #431
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #432
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #433
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #434
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #435
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #436
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #437
extension EntityProperty where Value.ValueType == DateComponents {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #438
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #439
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #440
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #441
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #442
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #443
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #444
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #445
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #446
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #447
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #448
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #449
extension IntentParameter where Value.ValueType == DateComponents {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, kind: _const IntentParameter<Value>.DateKind = .dateTime, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == DateComponents {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("kind", kind as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #453
extension EntityProperty where Value.ValueType == Double {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #454
extension EntityProperty where Value.ValueType == Double {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #455
extension EntityProperty where Value.ValueType == Double {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #456
extension EntityProperty where Value.ValueType == Double {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #457
extension EntityProperty where Value.ValueType == Double {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #458
extension EntityProperty where Value.ValueType == Double {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #459
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #460
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #461
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #462
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #463
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #464
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #465
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #466
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #467
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #468
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #469
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #470
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #471
extension EntityProperty where Value.ValueType == Double {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #472
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #473
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #474
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #475
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #476
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #477
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #478
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #479
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #480
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #481
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #482
extension EntityProperty where Value.ValueType == Double {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #491
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #492
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #493
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #494
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #495
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #496
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #497
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #498
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #499
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #500
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #501
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #502
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #503
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #504
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #505
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #506
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #507
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #508
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #509
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #510
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #511
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #512
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #513
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #514
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #515
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #516
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #517
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #518
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #519
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #520
extension EntityProperty where Value.ValueType == Swift.Duration {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #521
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #522
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #523
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Swift.Duration {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #524
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Swift.Duration {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #525
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #526
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #527
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Swift.Duration {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #528
extension IntentParameter where Value.ValueType == Swift.Duration {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, defaultUnit: _const IntentParameter<Value>.DurationUnit? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Swift.Duration {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("defaultUnit", defaultUnit as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #529
extension IntentParameter where Value.ValueType == Swift.Duration {
    final public var unit: IntentParameter<Value>.DurationUnit? { _mosOnda9.valor(["unit"]) }
}
// #530
extension IntentParameter where Value.ValueType == Swift.Duration {
    final public var defaultUnit: IntentParameter<Value>.DurationUnit? { _mosOnda9.valor(["defaultUnit"]) }
}
// #531
extension IntentParameter where Value.ValueType == Swift.Duration {
    public enum DurationUnit : String {
        case hours
        case microseconds
        case milliseconds
        case minutes
        case nanoseconds
        case picoseconds
        case seconds
    }
}
// #532
extension IntentParameter.DurationUnit : CaseIterable {}
// #533
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #534
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #535
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #536
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #537
extension EntityProperty {
    convenience public init<Entity>(title: LocalizedStringResource) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
    }
}
// #538
extension EntityProperty {
    convenience public init<Entity>() where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
    }
}
// #539
extension EntityProperty {
    convenience public init<Entity>(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #540
extension EntityProperty {
    convenience public init<Entity>(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #541
extension EntityProperty {
    convenience public init<Entity>(customIndexingKey: CSCustomAttributeKey) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #542
extension EntityProperty {
    convenience public init<Entity>(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #543
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #544
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #545
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #546
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #547
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #548
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #549
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #550
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #551
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #552
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #553
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #554
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #555
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #556
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #557
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #558
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #559
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #560
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #561
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #562
extension EntityProperty {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #563
extension IntentParameter {
    convenience public init<Entity>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, requestDisambiguationDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) where Entity : AppEntity, Value.ValueType == EntityCollection<Entity> {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("requestDisambiguationDialog", requestDisambiguationDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #568
extension EntityProperty where Value.ValueType == Int {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #569
extension EntityProperty where Value.ValueType == Int {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #570
extension EntityProperty where Value.ValueType == Int {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #571
extension EntityProperty where Value.ValueType == Int {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #572
extension EntityProperty where Value.ValueType == Int {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #573
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #574
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #575
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #576
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #577
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #578
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #579
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #580
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #581
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #582
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #583
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #584
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #585
extension EntityProperty where Value.ValueType == Int {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #586
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #587
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #588
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #589
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #590
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #591
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #592
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #593
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #594
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #595
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #596
extension EntityProperty where Value.ValueType == Int {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #605
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #606
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #607
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #608
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #609
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #610
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #611
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #612
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #613
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #614
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #615
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #616
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #617
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #618
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #619
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #620
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #621
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #622
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #623
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #624
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #625
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #626
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #627
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #628
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #629
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #630
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #631
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #632
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #633
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #634
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #635
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #636
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #637
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #638
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #639
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #640
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #641
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #642
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #643
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #644
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #645
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #646
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #647
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #648
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #649
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #650
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #651
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #652
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #653
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #654
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #655
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #656
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #657
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #658
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #659
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #660
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #661
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #662
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #663
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #664
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #665
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #666
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #667
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #668
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #669
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #670
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #671
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #672
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #673
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #674
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #675
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #676
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #677
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #678
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #679
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #680
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #681
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #682
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #683
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #684
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #685
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #686
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #687
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #688
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #689
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #690
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #691
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #692
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #693
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #694
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #695
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #696
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #697
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #698
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #699
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #700
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #701
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #702
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #703
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #704
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #705
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #706
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #707
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #708
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #709
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #710
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #711
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #712
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #713
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #714
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #715
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #716
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #717
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #718
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #719
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #720
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #721
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #722
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #723
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #724
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #725
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #726
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #727
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #728
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #729
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #730
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #731
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #732
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #733
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #734
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #735
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #736
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #737
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #738
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #739
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #740
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #741
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #742
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #743
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #744
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #745
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #746
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #747
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #748
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #749
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #750
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #751
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #752
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #753
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #754
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #755
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #756
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #757
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #758
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #759
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #760
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #761
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #762
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #763
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #764
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #765
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #766
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #767
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #768
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #769
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #770
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #771
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #772
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #773
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #774
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #775
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #776
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #777
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #778
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #779
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #780
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #781
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #782
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #783
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #784
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #785
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #786
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #787
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #788
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #789
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #790
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #791
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #792
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #793
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #794
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #795
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #796
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #797
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #798
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #799
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #800
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #801
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #802
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #803
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #804
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #805
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #806
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #807
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #808
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #809
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #810
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #811
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #812
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #813
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #814
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #815
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #816
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #817
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #818
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #819
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #820
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #821
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #822
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #823
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #824
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #825
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #826
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #827
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #828
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #829
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #830
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #831
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #832
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #833
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #834
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #835
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #836
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #837
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #838
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #839
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #840
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #841
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #842
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #843
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #844
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #845
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #846
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #847
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #848
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #849
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #850
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #851
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #852
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #853
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #854
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #855
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #856
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #857
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #858
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #859
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #860
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #861
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #862
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #863
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #864
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #865
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #866
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #867
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #868
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #869
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #870
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #871
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #872
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #873
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #874
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #875
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #876
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #877
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #878
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #879
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #880
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #881
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #882
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #883
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #884
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #885
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #886
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #887
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #888
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #889
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #890
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #891
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #892
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #893
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #894
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #895
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #896
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #897
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #898
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #899
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #900
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #901
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #902
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #903
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #904
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #905
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #906
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #907
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #908
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #909
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #910
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #911
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #912
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #913
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #914
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #915
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #916
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #917
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #918
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #919
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #920
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #921
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #922
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #923
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #924
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #925
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #926
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #927
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #928
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #929
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #930
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #931
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #932
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #933
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #934
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #935
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #936
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #937
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #938
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #939
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #940
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #941
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #942
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #943
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #944
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #945
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #946
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #947
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #948
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #949
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #950
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #951
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #952
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #953
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #954
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #955
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #956
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #957
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #958
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #959
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #960
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #961
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #962
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #963
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #964
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #965
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #966
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #967
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #968
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #969
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #970
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #971
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #972
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #973
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #974
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #975
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #976
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #977
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #978
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #979
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #980
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #981
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #982
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #983
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #984
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #985
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #986
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #987
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #988
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #989
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #990
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #991
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #992
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #993
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #994
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #995
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #996
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #997
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #998
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #999
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1000
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1001
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1002
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1003
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1004
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1005
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1006
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1007
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1008
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1009
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1010
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1011
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1012
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1013
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1014
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1015
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1016
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1017
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1018
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1019
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1020
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1021
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1022
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1023
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1024
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1025
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1026
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1027
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1028
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1029
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1030
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1031
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1032
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1033
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1034
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1035
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1036
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1037
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1038
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1039
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1040
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1041
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1042
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1043
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1044
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1045
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1046
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1047
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1048
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1049
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1050
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1051
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1052
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1053
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1054
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1055
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1056
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1057
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1058
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1059
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1060
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1061
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1062
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1063
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1064
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1065
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1066
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1067
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1068
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1069
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1070
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1071
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1072
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1073
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1074
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1075
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1076
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1077
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1078
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1079
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1080
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1081
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1082
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1083
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1084
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1085
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1086
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1087
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1088
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1089
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1090
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1091
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1092
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1093
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1094
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1095
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1096
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1097
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1098
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1099
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1100
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1101
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1102
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1103
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1104
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1105
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1106
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1107
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1108
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1109
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1110
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1111
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1112
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1113
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1114
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1115
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1116
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1117
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1118
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1119
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1120
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1121
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1122
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1123
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1124
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1125
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1126
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1127
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1128
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1129
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1130
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1131
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1132
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1133
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1134
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1135
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1136
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1137
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1138
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1139
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1140
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1141
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1142
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1143
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1144
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1145
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1146
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1147
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1148
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1149
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1150
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1151
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1152
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1153
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1154
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1155
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1156
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1157
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1158
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1159
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1160
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1161
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1162
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1163
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1164
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1165
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1166
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1167
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1168
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1169
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1170
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1171
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1172
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1173
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1174
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1175
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1176
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1177
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1178
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1179
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1180
extension EntityProperty where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1181
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1182
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1183
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1184
extension EntityProperty where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1185
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1186
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1187
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1188
extension EntityProperty where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1189
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1190
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1191
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1192
extension EntityProperty where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1193
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1194
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1195
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1196
extension EntityProperty where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1197
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1198
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1199
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1200
extension EntityProperty where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1201
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1202
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1203
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1204
extension EntityProperty where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1205
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1206
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1207
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1208
extension EntityProperty where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1209
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1210
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1211
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1212
extension EntityProperty where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1213
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1214
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1215
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1216
extension EntityProperty where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1217
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1218
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1219
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1220
extension EntityProperty where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1221
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1222
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1223
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1224
extension EntityProperty where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1225
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1226
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1227
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1228
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1229
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1230
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1231
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1232
extension EntityProperty where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1233
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1234
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1235
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1236
extension EntityProperty where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1237
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1238
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1239
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1240
extension EntityProperty where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1241
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1242
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1243
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1244
extension EntityProperty where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1245
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1246
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1247
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1248
extension EntityProperty where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1249
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1250
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1251
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1252
extension EntityProperty where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1253
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1254
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1255
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1256
extension EntityProperty where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1257
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1258
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1259
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1260
extension EntityProperty where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1261
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1262
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1263
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1264
extension EntityProperty where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1265
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Duration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1266
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Duration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1267
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Duration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1268
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Duration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1269
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDuration> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1270
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDuration> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1271
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Energy? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1272
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Energy, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1273
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Energy? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1274
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Energy, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1275
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitEnergy> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1276
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitEnergy> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1277
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Length? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1278
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Length, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1279
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Length? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1280
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Length, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1281
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitLength> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1282
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitLength> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1283
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Mass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1284
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Mass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1285
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Mass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1286
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Mass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1287
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitMass> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1288
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitMass> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1289
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Speed? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1290
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Speed, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1291
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Speed? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1292
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Speed, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1293
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitSpeed> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1294
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitSpeed> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1295
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Temperature? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1296
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Temperature, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1297
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Temperature? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1298
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Temperature, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1299
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitTemperature> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1300
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitTemperature> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1301
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Volume? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1302
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Volume, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1303
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Volume? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1304
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Volume, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1305
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitVolume> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1306
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitVolume> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1307
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Acceleration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1308
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Acceleration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1309
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Acceleration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1310
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Acceleration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1311
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAcceleration> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1312
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAcceleration> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1313
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Angle? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1314
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Angle, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1315
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Angle? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1316
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Angle, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1317
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAngle> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1318
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAngle> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1319
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Area? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1320
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Area, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1321
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Area? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1322
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Area, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1323
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitArea> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1324
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitArea> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1325
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ConcentrationMass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1326
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ConcentrationMass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1327
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ConcentrationMass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1328
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ConcentrationMass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1329
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitConcentrationMass> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1330
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitConcentrationMass> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1331
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Dispersion? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1332
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Dispersion, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1333
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Dispersion? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1334
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Dispersion, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1335
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDispersion> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1336
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDispersion> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1337
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCharge? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1338
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCharge, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1339
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCharge? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1340
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCharge, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1341
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCharge> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1342
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCharge> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1343
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCurrent? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1344
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCurrent, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1345
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCurrent? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1346
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCurrent, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1347
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCurrent> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1348
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCurrent> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1349
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricPotentialDifference? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1350
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricPotentialDifference, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1351
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricPotentialDifference? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1352
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricPotentialDifference, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1353
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricPotentialDifference> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1354
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricPotentialDifference> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1355
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricResistance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1356
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricResistance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1357
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricResistance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1358
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricResistance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1359
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricResistance> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1360
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricResistance> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1361
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Frequency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1362
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Frequency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1363
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Frequency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1364
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Frequency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1365
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFrequency> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1366
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFrequency> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1367
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.FuelEfficiency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1368
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.FuelEfficiency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1369
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.FuelEfficiency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1370
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.FuelEfficiency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1371
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFuelEfficiency> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1372
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFuelEfficiency> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1373
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Illuminance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1374
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Illuminance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1375
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Illuminance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1376
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Illuminance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1377
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitIlluminance> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1378
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitIlluminance> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1379
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.InformationStorage? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1380
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.InformationStorage, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1381
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.InformationStorage? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1382
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.InformationStorage, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1383
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitInformationStorage> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1384
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitInformationStorage> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1385
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Power? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1386
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Power, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1387
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Power? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1388
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Power, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1389
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPower> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1390
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPower> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1391
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Pressure? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1392
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Pressure, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1393
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Pressure? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1394
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Pressure, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1395
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPressure> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1396
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPressure> {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1397
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Duration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1398
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Duration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1399
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Duration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1400
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Duration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1401
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDuration> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1402
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDuration> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1403
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Energy? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1404
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Energy, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1405
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Energy? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1406
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Energy, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1407
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitEnergy> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1408
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitEnergy> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1409
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Length? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1410
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Length, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1411
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Length? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1412
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Length, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1413
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitLength> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1414
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitLength> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1415
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Mass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1416
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Mass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1417
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Mass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1418
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Mass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1419
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitMass> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1420
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitMass> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1421
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Speed? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1422
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Speed, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1423
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Speed? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1424
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Speed, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1425
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitSpeed> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1426
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitSpeed> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1427
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Temperature? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1428
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Temperature, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1429
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Temperature? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1430
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Temperature, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1431
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitTemperature> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1432
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitTemperature> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1433
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Volume? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1434
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Volume, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1435
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Volume? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1436
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Volume, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1437
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitVolume> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1438
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitVolume> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1439
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Acceleration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1440
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Acceleration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1441
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Acceleration? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1442
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Acceleration, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1443
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAcceleration> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1444
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAcceleration> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1445
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Angle? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1446
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Angle, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1447
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Angle? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1448
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Angle, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1449
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAngle> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1450
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitAngle> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1451
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Area? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1452
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Area, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1453
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Area? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1454
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Area, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1455
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitArea> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1456
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitArea> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1457
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ConcentrationMass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1458
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ConcentrationMass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1459
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ConcentrationMass? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1460
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ConcentrationMass, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1461
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitConcentrationMass> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1462
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitConcentrationMass> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1463
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Dispersion? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1464
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Dispersion, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1465
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Dispersion? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1466
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Dispersion, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1467
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDispersion> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1468
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitDispersion> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1469
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCharge? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1470
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCharge, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1471
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCharge? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1472
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCharge, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1473
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCharge> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1474
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCharge> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1475
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCurrent? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1476
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCurrent, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1477
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricCurrent? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1478
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricCurrent, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1479
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCurrent> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1480
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricCurrent> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1481
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricPotentialDifference? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1482
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricPotentialDifference, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1483
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricPotentialDifference? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1484
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricPotentialDifference, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1485
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricPotentialDifference> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1486
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricPotentialDifference> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1487
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricResistance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1488
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricResistance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1489
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.ElectricResistance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1490
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.ElectricResistance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1491
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricResistance> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1492
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitElectricResistance> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1493
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Frequency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1494
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Frequency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1495
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Frequency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1496
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Frequency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1497
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFrequency> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1498
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFrequency> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1499
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.FuelEfficiency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1500
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.FuelEfficiency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1501
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.FuelEfficiency? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1502
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.FuelEfficiency, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1503
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFuelEfficiency> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1504
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitFuelEfficiency> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1505
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Illuminance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1506
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Illuminance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1507
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Illuminance? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1508
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Illuminance, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1509
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitIlluminance> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1510
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitIlluminance> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1511
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.InformationStorage? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1512
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.InformationStorage, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1513
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.InformationStorage? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1514
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.InformationStorage, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1515
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitInformationStorage> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1516
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitInformationStorage> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1517
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Power? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1518
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Power, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1519
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Power? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1520
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Power, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1521
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPower> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1522
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPower> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1523
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Pressure? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1524
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Pressure, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1525
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, defaultUnit: _const IntentParameter<Value>.Pressure? = nil, defaultUnitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, defaultUnit?._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("defaultUnit", defaultUnit as Any), ("defaultUnitAdjustForLocale", defaultUnitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1526
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, defaultValue: _const Double? = nil, unit: _const IntentParameter<Value>.Pressure, unitAdjustForLocale: _const Bool = false, supportsNegativeNumbers: _const Bool = true, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(IntentParameter<Value>._mosMedida(defaultValue, unit._mosUnidade)))
        _mosOnda9.guardar([("defaultValue", defaultValue as Any), ("unit", unit as Any), ("unitAdjustForLocale", unitAdjustForLocale as Any), ("supportsNegativeNumbers", supportsNegativeNumbers as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1527
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPressure> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1528
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec, optionsProvider: OptionsProvider) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Measurement<UnitPressure> {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1529
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #1530
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #1531
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1532
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1533
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1534
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1535
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1536
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1537
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1538
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1539
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1540
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1541
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1542
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1543
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1544
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1545
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1546
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1547
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1548
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1549
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1550
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1551
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1552
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1553
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1554
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1555
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1556
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1557
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1558
extension EntityProperty where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1559
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1560
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1561
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Calendar.RecurrenceRule {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1562
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Calendar.RecurrenceRule {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1563
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1564
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1565
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Calendar.RecurrenceRule {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1566
extension IntentParameter where Value.ValueType == Calendar.RecurrenceRule {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == Calendar.RecurrenceRule {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1570
extension EntityProperty where Value.ValueType == String {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1571
extension EntityProperty where Value.ValueType == String {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1572
extension EntityProperty where Value.ValueType == String {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1573
extension EntityProperty where Value.ValueType == String {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1574
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1575
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1576
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1577
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1578
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1579
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1580
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1581
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1582
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1583
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1584
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1585
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1586
extension EntityProperty where Value.ValueType == String {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1587
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1588
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1589
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1590
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1591
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1592
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1593
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1594
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1595
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1596
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1597
extension EntityProperty where Value.ValueType == String {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1599
extension IntentParameter where Value.ValueType == String {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = inputOptions
    }
}
// #1600
extension IntentParameter where Value.ValueType == String {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == String {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = inputOptions
    }
}
// #1601
extension IntentParameter where Value.ValueType == String {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == String {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = inputOptions
    }
}
// #1602
extension IntentParameter where Value.ValueType == String {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = inputOptions
    }
}
// #1603
extension IntentParameter where Value.ValueType == String {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: _const Value.UnwrappedType? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = inputOptions
    }
}
// #1604
extension IntentParameter where Value.ValueType == String {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == String {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = inputOptions
    }
}
// #1605
extension IntentParameter where Value.ValueType == String {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, inputOptions: String.IntentInputOptions? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == String {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("inputOptions", inputOptions as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = inputOptions
    }
}
// #1607
extension EntityProperty where Value.ValueType == URL {
    convenience public init() {
        self.init(_mosTitle: "")
    }
}
// #1608
extension EntityProperty where Value.ValueType == URL {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1609
extension EntityProperty where Value.ValueType == URL {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1610
extension EntityProperty where Value.ValueType == URL {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1611
extension EntityProperty where Value.ValueType == URL {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1612
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1613
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1614
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1615
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1616
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1617
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1618
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1619
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1620
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1621
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1622
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1623
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1624
extension EntityProperty where Value.ValueType == URL {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1625
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1626
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1627
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1628
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1629
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1630
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1631
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1632
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1633
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1634
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1635
extension EntityProperty where Value.ValueType == URL {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1636
extension IntentParameter where Value.ValueType == URL {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1637
extension IntentParameter where Value.ValueType == URL {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1638
extension IntentParameter where Value.ValueType == URL {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == URL {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1639
extension IntentParameter where Value.ValueType == URL {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == URL {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1640
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == URL {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: [Value.ValueType?], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1641
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == URL {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: [Value.ValueType?], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1642
extension IntentParameter where Value.ValueType == URL {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1643
extension IntentParameter where Value.ValueType == URL {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1644
extension IntentParameter where Value.ValueType == URL {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == URL {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1645
extension IntentParameter where Value.ValueType == URL {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == URL {
        self.init(title: "", description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1646
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == URL {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: [Value.ValueType?], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1647
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == URL {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: [Value.ValueType?], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1654
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1655
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1656
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1657
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1658
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1659
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1660
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1661
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1662
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1663
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1664
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1665
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1666
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1667
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1668
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1669
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1670
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1671
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1672
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1673
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1674
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1675
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1676
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1677
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1678
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1679
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1680
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1681
extension EntityProperty where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1683
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1684
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1685
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1687
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1688
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1689
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1691
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1692
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1693
extension IntentParameter where Value.ValueType == IntentCurrencyAmount {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, currencyCodes: _const [String] = [], inclusiveRange: _const IntentParameter<Value>.InclusiveRange<Decimal>? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentCurrencyAmount {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("currencyCodes", currencyCodes as Any), ("inclusiveRange", inclusiveRange as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1694
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(title: LocalizedStringResource) {
        self.init(_mosTitle: title)
    }
}
// #1696
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1697
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1698
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1699
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1700
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1701
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1702
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1703
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1704
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1705
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1706
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1707
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1708
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1709
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1710
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1711
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1712
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1713
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1714
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1715
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1716
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1717
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1718
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1719
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1720
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1721
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1722
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1723
extension EntityProperty where Value.ValueType == IntentFile {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1725
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #1726
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = supportedContentTypes
    }
}
// #1727
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #1728
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
        _extra = supportedContentTypes
    }
}
// #1729
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #1730
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
        _extra = supportedContentTypes
    }
}
// #1731
extension IntentParameter where Value.ValueType == IntentFile {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, supportedContentTypes: [UTType] = [UTType.item], requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentFile {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("supportedContentTypes", supportedContentTypes as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
        _extra = supportedContentTypes
    }
}
// #1734
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1735
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1736
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1737
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1738
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1739
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1740
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1741
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1742
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1743
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1744
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1745
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1746
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1747
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1748
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1749
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1750
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1751
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1752
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1753
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1754
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1755
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1756
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1757
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1758
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1759
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1760
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1761
extension EntityProperty where Value.ValueType == IntentPaymentMethod {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1763
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1764
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1765
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1767
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1768
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1769
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1771
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1772
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1773
extension IntentParameter where Value.ValueType == IntentPaymentMethod {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPaymentMethod {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1777
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1778
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1779
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1780
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1781
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
    }
}
// #1782
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String, title: LocalizedStringResource) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
    }
}
// #1783
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1784
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1785
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1786
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1787
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1788
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1789
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1790
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1791
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1792
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
    }
}
// #1793
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey) {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
    }
}
// #1794
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1795
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1796
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1797
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1798
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1799
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getter: KeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getter] } }
    }
}
// #1800
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, getSetter: WritableKeyPath<Entity, Value>) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitor = { ($0 as? Entity).map { e in e[keyPath: getSetter] } }
        _mosOnda9.gravavel = true
    }
}
// #1801
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1802
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: "")
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1803
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, indexingKey: PartialKeyPath<CSSearchableItemAttributeSet>, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveIndice = indexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1804
extension EntityProperty where Value.ValueType == IntentPerson {
    convenience public init<Entity>(identifier: _const String, title: LocalizedStringResource, customIndexingKey: CSCustomAttributeKey, asyncGetter: @escaping @Sendable (Entity) async throws -> Value) where Entity : AppEntity {
        self.init(_mosTitle: title)
        _mosOnda9.identificador = identifier
        _mosOnda9.chaveCustom = customIndexingKey
        _mosOnda9.leitorAssincrono = { x in guard let e = x as? Entity else { return nil }; return try await asyncGetter(e) }
    }
}
// #1806
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1807
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1808
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1809
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1810
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: nil)
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1812
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1813
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1814
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec, OptionsProvider>(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1816
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("resolvers", resolvers as Any)])
    }
}
// #1817
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider) where OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any)])
    }
}
// #1818
extension IntentParameter where Value.ValueType == IntentPerson {
    convenience public init<Spec, OptionsProvider>(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, requestValueDialog: IntentDialog? = nil, inputConnectionBehavior: _const InputConnectionBehavior = .default, optionsProvider: OptionsProvider, @ResolverSpecificationBuilder<Value.UnwrappedType> resolvers: @escaping () -> Spec) where Spec : ResolverSpecification, OptionsProvider : DynamicOptionsProvider, OptionsProvider.DefaultValue.ValueType == IntentPerson {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("requestValueDialog", requestValueDialog as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any), ("optionsProvider", optionsProvider as Any), ("resolvers", resolvers as Any)])
    }
}
// #1819
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1820
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(title: LocalizedStringResource, description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: title, description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1821
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: IntentCollectionSize, inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1822
extension IntentParameter where Value.UnwrappedType : Collection, Value.ValueType == IntentPerson {
    convenience public init(description: LocalizedStringResource? = nil, default defaultValue: Value.UnwrappedType? = nil, mode: _const IntentPerson.ParameterMode = .contact, size: [IntentWidgetFamily : IntentCollectionSize], inputConnectionBehavior: _const InputConnectionBehavior = .default) {
        self.init(title: "", description: description, defaultValue: IntentParameter<Value>._mosPadrao(defaultValue))
        _mosOnda9.guardar([("mode", mode as Any), ("size", size as Any), ("inputConnectionBehavior", inputConnectionBehavior as Any)])
    }
}
// #1823
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    final public var unit: IntentParameter<Value>.Acceleration? { _mosOnda9.valor(["unit"]) }
}
// #1824
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    final public var defaultUnit: IntentParameter<Value>.Acceleration? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1825
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1826
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1827
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    final public var unit: IntentParameter<Value>.Angle? { _mosOnda9.valor(["unit"]) }
}
// #1828
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    final public var defaultUnit: IntentParameter<Value>.Angle? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1829
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1830
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1831
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    final public var unit: IntentParameter<Value>.Area? { _mosOnda9.valor(["unit"]) }
}
// #1832
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    final public var defaultUnit: IntentParameter<Value>.Area? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1833
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1834
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1835
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    final public var unit: IntentParameter<Value>.ConcentrationMass? { _mosOnda9.valor(["unit"]) }
}
// #1836
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    final public var defaultUnit: IntentParameter<Value>.ConcentrationMass? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1837
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1838
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1839
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    final public var unit: IntentParameter<Value>.Dispersion? { _mosOnda9.valor(["unit"]) }
}
// #1840
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    final public var defaultUnit: IntentParameter<Value>.Dispersion? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1841
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1842
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1843
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    final public var unit: IntentParameter<Value>.Duration? { _mosOnda9.valor(["unit"]) }
}
// #1844
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    final public var defaultUnit: IntentParameter<Value>.Duration? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1845
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1846
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1847
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    final public var unit: IntentParameter<Value>.ElectricCharge? { _mosOnda9.valor(["unit"]) }
}
// #1848
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    final public var defaultUnit: IntentParameter<Value>.ElectricCharge? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1849
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1850
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1851
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    final public var unit: IntentParameter<Value>.ElectricCurrent? { _mosOnda9.valor(["unit"]) }
}
// #1852
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    final public var defaultUnit: IntentParameter<Value>.ElectricCurrent? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1853
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1854
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1855
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    final public var unit: IntentParameter<Value>.ElectricPotentialDifference? { _mosOnda9.valor(["unit"]) }
}
// #1856
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    final public var defaultUnit: IntentParameter<Value>.ElectricPotentialDifference? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1857
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1858
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1859
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    final public var unit: IntentParameter<Value>.ElectricResistance? { _mosOnda9.valor(["unit"]) }
}
// #1860
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    final public var defaultUnit: IntentParameter<Value>.ElectricResistance? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1861
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1862
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1863
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    final public var unit: IntentParameter<Value>.Energy? { _mosOnda9.valor(["unit"]) }
}
// #1864
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    final public var defaultUnit: IntentParameter<Value>.Energy? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1865
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1866
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1867
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    final public var unit: IntentParameter<Value>.Frequency? { _mosOnda9.valor(["unit"]) }
}
// #1868
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    final public var defaultUnit: IntentParameter<Value>.Frequency? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1869
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1870
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1871
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    final public var unit: IntentParameter<Value>.FuelEfficiency? { _mosOnda9.valor(["unit"]) }
}
// #1872
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    final public var defaultUnit: IntentParameter<Value>.FuelEfficiency? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1873
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1874
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1875
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    final public var unit: IntentParameter<Value>.Illuminance? { _mosOnda9.valor(["unit"]) }
}
// #1876
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    final public var defaultUnit: IntentParameter<Value>.Illuminance? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1877
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1878
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1879
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    final public var unit: IntentParameter<Value>.InformationStorage? { _mosOnda9.valor(["unit"]) }
}
// #1880
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    final public var defaultUnit: IntentParameter<Value>.InformationStorage? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1881
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1882
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1883
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    final public var unit: IntentParameter<Value>.Length? { _mosOnda9.valor(["unit"]) }
}
// #1884
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    final public var defaultUnit: IntentParameter<Value>.Length? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1885
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1886
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1887
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    final public var unit: IntentParameter<Value>.Mass? { _mosOnda9.valor(["unit"]) }
}
// #1888
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    final public var defaultUnit: IntentParameter<Value>.Mass? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1889
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1890
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1891
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    final public var unit: IntentParameter<Value>.Power? { _mosOnda9.valor(["unit"]) }
}
// #1892
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    final public var defaultUnit: IntentParameter<Value>.Power? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1893
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1894
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1895
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    final public var unit: IntentParameter<Value>.Pressure? { _mosOnda9.valor(["unit"]) }
}
// #1896
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    final public var defaultUnit: IntentParameter<Value>.Pressure? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1897
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1898
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1899
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    final public var unit: IntentParameter<Value>.Speed? { _mosOnda9.valor(["unit"]) }
}
// #1900
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    final public var defaultUnit: IntentParameter<Value>.Speed? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1901
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1902
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1903
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    final public var unit: IntentParameter<Value>.Temperature? { _mosOnda9.valor(["unit"]) }
}
// #1904
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    final public var defaultUnit: IntentParameter<Value>.Temperature? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1905
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1906
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1907
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    final public var unit: IntentParameter<Value>.Volume? { _mosOnda9.valor(["unit"]) }
}
// #1908
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    final public var defaultUnit: IntentParameter<Value>.Volume? { _mosOnda9.valor(["defaultUnit"]) }
}
// #1909
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    final public var unitAdjustForLocale: Bool? { _mosOnda9.valor(["unitAdjustForLocale", "defaultUnitAdjustForLocale"]) }
}
// #1910
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    final public var supportsNegativeNumbers: Bool? { _mosOnda9.valor(["supportsNegativeNumbers"]) }
}
// #1911
extension IntentParameter where Value.ValueType == Measurement<UnitAcceleration> {
    public enum Acceleration {
        case gravity
        case metersPerSecondSquared
    }
}
// #1912
extension IntentParameter.Acceleration: Hashable {}
// #1913
extension IntentParameter.Acceleration {
    var _mosUnidade: UnitAcceleration {
        switch self {
        case .gravity: return .gravity
        case .metersPerSecondSquared: return .metersPerSecondSquared
        }
    }
}
// #1914
extension IntentParameter.Acceleration : CaseIterable {}
// #1915
extension IntentParameter where Value.ValueType == Measurement<UnitAngle> {
    public enum Angle {
        case arcMinutes
        case arcSeconds
        case degrees
        case gradians
        case radians
        case revolutions
    }
}
// #1916
extension IntentParameter.Angle: Hashable {}
// #1917
extension IntentParameter.Angle {
    var _mosUnidade: UnitAngle {
        switch self {
        case .arcMinutes: return .arcMinutes
        case .arcSeconds: return .arcSeconds
        case .degrees: return .degrees
        case .gradians: return .gradians
        case .radians: return .radians
        case .revolutions: return .revolutions
        }
    }
}
// #1918
extension IntentParameter.Angle : CaseIterable {}
// #1919
extension IntentParameter where Value.ValueType == Measurement<UnitArea> {
    public enum Area {
        case acres
        case ares
        case hectares
        case squareCentimeters
        case squareFeet
        case squareInches
        case squareKilometers
        case squareMegameters
        case squareMeters
        case squareMicrometers
        case squareMiles
        case squareMillimeters
        case squareNanometers
        case squareYards
    }
}
// #1920
extension IntentParameter.Area: Hashable {}
// #1921
extension IntentParameter.Area {
    var _mosUnidade: UnitArea {
        switch self {
        case .acres: return .acres
        case .ares: return .ares
        case .hectares: return .hectares
        case .squareCentimeters: return .squareCentimeters
        case .squareFeet: return .squareFeet
        case .squareInches: return .squareInches
        case .squareKilometers: return .squareKilometers
        case .squareMegameters: return .squareMegameters
        case .squareMeters: return .squareMeters
        case .squareMicrometers: return .squareMicrometers
        case .squareMiles: return .squareMiles
        case .squareMillimeters: return .squareMillimeters
        case .squareNanometers: return .squareNanometers
        case .squareYards: return .squareYards
        }
    }
}
// #1922
extension IntentParameter.Area : CaseIterable {}
// #1923
extension IntentParameter where Value.ValueType == Measurement<UnitConcentrationMass> {
    public enum ConcentrationMass {
        case gramsPerLiter
        case milligramsPerDeciliter
    }
}
// #1924
extension IntentParameter.ConcentrationMass: Hashable {}
// #1925
extension IntentParameter.ConcentrationMass {
    var _mosUnidade: UnitConcentrationMass {
        switch self {
        case .gramsPerLiter: return .gramsPerLiter
        case .milligramsPerDeciliter: return .milligramsPerDeciliter
        }
    }
}
// #1926
extension IntentParameter.ConcentrationMass : CaseIterable {}
// #1927
extension IntentParameter where Value.ValueType == Measurement<UnitDispersion> {
    public enum Dispersion {
        case partsPerMillion
    }
}
// #1928
extension IntentParameter.Dispersion: Hashable {}
// #1929
extension IntentParameter.Dispersion {
    var _mosUnidade: UnitDispersion {
        switch self {
        case .partsPerMillion: return .partsPerMillion
        }
    }
}
// #1930
extension IntentParameter.Dispersion : CaseIterable {}
// #1931
extension IntentParameter where Value.ValueType == Measurement<UnitDuration> {
    public enum Duration {
        case hours
        case microseconds
        case milliseconds
        case minutes
        case nanoseconds
        case picoseconds
        case seconds
    }
}
// #1932
extension IntentParameter.Duration: Hashable {}
// #1933
extension IntentParameter.Duration {
    var _mosUnidade: UnitDuration {
        switch self {
        case .hours: return .hours
        case .microseconds: return .microseconds
        case .milliseconds: return .milliseconds
        case .minutes: return .minutes
        case .nanoseconds: return .nanoseconds
        case .picoseconds: return .picoseconds
        case .seconds: return .seconds
        }
    }
}
// #1934
extension IntentParameter.Duration : CaseIterable {}
// #1935
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCharge> {
    public enum ElectricCharge {
        case ampereHours
        case coulombs
        case kiloampereHours
        case megaampereHours
        case microampereHours
        case milliampereHours
    }
}
// #1936
extension IntentParameter.ElectricCharge: Hashable {}
// #1937
extension IntentParameter.ElectricCharge {
    var _mosUnidade: UnitElectricCharge {
        switch self {
        case .ampereHours: return .ampereHours
        case .coulombs: return .coulombs
        case .kiloampereHours: return .kiloampereHours
        case .megaampereHours: return .megaampereHours
        case .microampereHours: return .microampereHours
        case .milliampereHours: return .milliampereHours
        }
    }
}
// #1938
extension IntentParameter.ElectricCharge : CaseIterable {}
// #1939
extension IntentParameter where Value.ValueType == Measurement<UnitElectricCurrent> {
    public enum ElectricCurrent {
        case amperes
        case kiloamperes
        case megaamperes
        case microamperes
        case milliamperes
    }
}
// #1940
extension IntentParameter.ElectricCurrent: Hashable {}
// #1941
extension IntentParameter.ElectricCurrent {
    var _mosUnidade: UnitElectricCurrent {
        switch self {
        case .amperes: return .amperes
        case .kiloamperes: return .kiloamperes
        case .megaamperes: return .megaamperes
        case .microamperes: return .microamperes
        case .milliamperes: return .milliamperes
        }
    }
}
// #1942
extension IntentParameter.ElectricCurrent : CaseIterable {}
// #1943
extension IntentParameter where Value.ValueType == Measurement<UnitElectricPotentialDifference> {
    public enum ElectricPotentialDifference {
        case kilovolts
        case megavolts
        case microvolts
        case millivolts
        case volts
    }
}
// #1944
extension IntentParameter.ElectricPotentialDifference: Hashable {}
// #1945
extension IntentParameter.ElectricPotentialDifference {
    var _mosUnidade: UnitElectricPotentialDifference {
        switch self {
        case .kilovolts: return .kilovolts
        case .megavolts: return .megavolts
        case .microvolts: return .microvolts
        case .millivolts: return .millivolts
        case .volts: return .volts
        }
    }
}
// #1946
extension IntentParameter.ElectricPotentialDifference : CaseIterable {}
// #1947
extension IntentParameter where Value.ValueType == Measurement<UnitElectricResistance> {
    public enum ElectricResistance {
        case kiloohms
        case megaohms
        case microohms
        case milliohms
        case ohms
    }
}
// #1948
extension IntentParameter.ElectricResistance: Hashable {}
// #1949
extension IntentParameter.ElectricResistance {
    var _mosUnidade: UnitElectricResistance {
        switch self {
        case .kiloohms: return .kiloohms
        case .megaohms: return .megaohms
        case .microohms: return .microohms
        case .milliohms: return .milliohms
        case .ohms: return .ohms
        }
    }
}
// #1950
extension IntentParameter.ElectricResistance : CaseIterable {}
// #1951
extension IntentParameter where Value.ValueType == Measurement<UnitEnergy> {
    public enum Energy {
        case calories
        case joules
        case kilocalories
        case kilojoules
        case kilowattHours
    }
}
// #1952
extension IntentParameter.Energy: Hashable {}
// #1953
extension IntentParameter.Energy {
    var _mosUnidade: UnitEnergy {
        switch self {
        case .calories: return .calories
        case .joules: return .joules
        case .kilocalories: return .kilocalories
        case .kilojoules: return .kilojoules
        case .kilowattHours: return .kilowattHours
        }
    }
}
// #1954
extension IntentParameter.Energy : CaseIterable {}
// #1955
extension IntentParameter where Value.ValueType == Measurement<UnitFrequency> {
    public enum Frequency {
        case framesPerSecond
        case gigahertz
        case hertz
        case kilohertz
        case megahertz
        case microhertz
        case millihertz
        case nanohertz
        case terahertz
    }
}
// #1956
extension IntentParameter.Frequency: Hashable {}
// #1957
extension IntentParameter.Frequency {
    var _mosUnidade: UnitFrequency {
        switch self {
        case .framesPerSecond: return .framesPerSecond
        case .gigahertz: return .gigahertz
        case .hertz: return .hertz
        case .kilohertz: return .kilohertz
        case .megahertz: return .megahertz
        case .microhertz: return .microhertz
        case .millihertz: return .millihertz
        case .nanohertz: return .nanohertz
        case .terahertz: return .terahertz
        }
    }
}
// #1958
extension IntentParameter.Frequency : CaseIterable {}
// #1959
extension IntentParameter where Value.ValueType == Measurement<UnitFuelEfficiency> {
    public enum FuelEfficiency {
        case litersPer100Kilometers
        case milesPerGallon
        case milesPerImperialGallon
    }
}
// #1960
extension IntentParameter.FuelEfficiency: Hashable {}
// #1961
extension IntentParameter.FuelEfficiency {
    var _mosUnidade: UnitFuelEfficiency {
        switch self {
        case .litersPer100Kilometers: return .litersPer100Kilometers
        case .milesPerGallon: return .milesPerGallon
        case .milesPerImperialGallon: return .milesPerImperialGallon
        }
    }
}
// #1962
extension IntentParameter.FuelEfficiency : CaseIterable {}
// #1963
extension IntentParameter where Value.ValueType == Measurement<UnitIlluminance> {
    public enum Illuminance {
        case lux
    }
}
// #1964
extension IntentParameter.Illuminance: Hashable {}
// #1965
extension IntentParameter.Illuminance {
    var _mosUnidade: UnitIlluminance {
        switch self {
        case .lux: return .lux
        }
    }
}
// #1966
extension IntentParameter.Illuminance : CaseIterable {}
// #1967
extension IntentParameter where Value.ValueType == Measurement<UnitInformationStorage> {
    public enum InformationStorage {
        case bits
        case bytes
        case exabits
        case exabytes
        case exbibits
        case exbibytes
        case gibibits
        case gibibytes
        case gigabits
        case gigabytes
        case kibibits
        case kibibytes
        case kilobits
        case kilobytes
        case mebibits
        case mebibytes
        case megabits
        case megabytes
        case nibbles
        case pebibits
        case pebibytes
        case petabits
        case petabytes
        case tebibits
        case tebibytes
        case terabits
        case terabytes
        case yobibits
        case yobibytes
        case yottabits
        case yottabytes
        case zebibits
        case zebibytes
        case zettabits
        case zettabytes
    }
}
// #1968
extension IntentParameter.InformationStorage: Hashable {}
// #1969
extension IntentParameter.InformationStorage {
    var _mosUnidade: UnitInformationStorage {
        switch self {
        case .bits: return .bits
        case .bytes: return .bytes
        case .exabits: return .exabits
        case .exabytes: return .exabytes
        case .exbibits: return .exbibits
        case .exbibytes: return .exbibytes
        case .gibibits: return .gibibits
        case .gibibytes: return .gibibytes
        case .gigabits: return .gigabits
        case .gigabytes: return .gigabytes
        case .kibibits: return .kibibits
        case .kibibytes: return .kibibytes
        case .kilobits: return .kilobits
        case .kilobytes: return .kilobytes
        case .mebibits: return .mebibits
        case .mebibytes: return .mebibytes
        case .megabits: return .megabits
        case .megabytes: return .megabytes
        case .nibbles: return .nibbles
        case .pebibits: return .pebibits
        case .pebibytes: return .pebibytes
        case .petabits: return .petabits
        case .petabytes: return .petabytes
        case .tebibits: return .tebibits
        case .tebibytes: return .tebibytes
        case .terabits: return .terabits
        case .terabytes: return .terabytes
        case .yobibits: return .yobibits
        case .yobibytes: return .yobibytes
        case .yottabits: return .yottabits
        case .yottabytes: return .yottabytes
        case .zebibits: return .zebibits
        case .zebibytes: return .zebibytes
        case .zettabits: return .zettabits
        case .zettabytes: return .zettabytes
        }
    }
}
// #1970
extension IntentParameter.InformationStorage : CaseIterable {}
// #1971
extension IntentParameter where Value.ValueType == Measurement<UnitLength> {
    public enum Length {
        case astronomicalUnits
        case centimeters
        case decameters
        case decimeters
        case fathoms
        case feet
        case furlongs
        case hectometers
        case inches
        case kilometers
        case lightyears
        case megameters
        case meters
        case micrometers
        case miles
        case millimeters
        case nanometers
        case nauticalMiles
        case parsecs
        case picometers
        case scandinavianMiles
        case yards
    }
}
// #1972
extension IntentParameter.Length: Hashable {}
// #1973
extension IntentParameter.Length {
    var _mosUnidade: UnitLength {
        switch self {
        case .astronomicalUnits: return .astronomicalUnits
        case .centimeters: return .centimeters
        case .decameters: return .decameters
        case .decimeters: return .decimeters
        case .fathoms: return .fathoms
        case .feet: return .feet
        case .furlongs: return .furlongs
        case .hectometers: return .hectometers
        case .inches: return .inches
        case .kilometers: return .kilometers
        case .lightyears: return .lightyears
        case .megameters: return .megameters
        case .meters: return .meters
        case .micrometers: return .micrometers
        case .miles: return .miles
        case .millimeters: return .millimeters
        case .nanometers: return .nanometers
        case .nauticalMiles: return .nauticalMiles
        case .parsecs: return .parsecs
        case .picometers: return .picometers
        case .scandinavianMiles: return .scandinavianMiles
        case .yards: return .yards
        }
    }
}
// #1974
extension IntentParameter.Length : CaseIterable {}
// #1975
extension IntentParameter where Value.ValueType == Measurement<UnitMass> {
    public enum Mass {
        case carats
        case centigrams
        case decigrams
        case grams
        case kilograms
        case metricTons
        case micrograms
        case milligrams
        case nanograms
        case ounces
        case ouncesTroy
        case picograms
        case pounds
        case shortTons
        case slugs
        case stones
    }
}
// #1976
extension IntentParameter.Mass: Hashable {}
// #1977
extension IntentParameter.Mass {
    var _mosUnidade: UnitMass {
        switch self {
        case .carats: return .carats
        case .centigrams: return .centigrams
        case .decigrams: return .decigrams
        case .grams: return .grams
        case .kilograms: return .kilograms
        case .metricTons: return .metricTons
        case .micrograms: return .micrograms
        case .milligrams: return .milligrams
        case .nanograms: return .nanograms
        case .ounces: return .ounces
        case .ouncesTroy: return .ouncesTroy
        case .picograms: return .picograms
        case .pounds: return .pounds
        case .shortTons: return .shortTons
        case .slugs: return .slugs
        case .stones: return .stones
        }
    }
}
// #1978
extension IntentParameter.Mass : CaseIterable {}
// #1979
extension IntentParameter where Value.ValueType == Measurement<UnitPower> {
    public enum Power {
        case femtowatts
        case gigawatts
        case horsepower
        case kilowatts
        case megawatts
        case microwatts
        case milliwatts
        case nanowatts
        case picowatts
        case terawatts
        case watts
    }
}
// #1980
extension IntentParameter.Power: Hashable {}
// #1981
extension IntentParameter.Power {
    var _mosUnidade: UnitPower {
        switch self {
        case .femtowatts: return .femtowatts
        case .gigawatts: return .gigawatts
        case .horsepower: return .horsepower
        case .kilowatts: return .kilowatts
        case .megawatts: return .megawatts
        case .microwatts: return .microwatts
        case .milliwatts: return .milliwatts
        case .nanowatts: return .nanowatts
        case .picowatts: return .picowatts
        case .terawatts: return .terawatts
        case .watts: return .watts
        }
    }
}
// #1982
extension IntentParameter.Power : CaseIterable {}
// #1983
extension IntentParameter where Value.ValueType == Measurement<UnitPressure> {
    public enum Pressure {
        case bars
        case gigapascals
        case hectopascals
        case inchesOfMercury
        case kilopascals
        case megapascals
        case millibars
        case millimetersOfMercury
        case newtonsPerMetersSquared
        case poundsForcePerSquareInch
    }
}
// #1984
extension IntentParameter.Pressure: Hashable {}
// #1985
extension IntentParameter.Pressure {
    var _mosUnidade: UnitPressure {
        switch self {
        case .bars: return .bars
        case .gigapascals: return .gigapascals
        case .hectopascals: return .hectopascals
        case .inchesOfMercury: return .inchesOfMercury
        case .kilopascals: return .kilopascals
        case .megapascals: return .megapascals
        case .millibars: return .millibars
        case .millimetersOfMercury: return .millimetersOfMercury
        case .newtonsPerMetersSquared: return .newtonsPerMetersSquared
        case .poundsForcePerSquareInch: return .poundsForcePerSquareInch
        }
    }
}
// #1986
extension IntentParameter.Pressure : CaseIterable {}
// #1987
extension IntentParameter where Value.ValueType == Measurement<UnitSpeed> {
    public enum Speed {
        case kilometersPerHour
        case knots
        case metersPerSecond
        case milesPerHour
    }
}
// #1988
extension IntentParameter.Speed: Hashable {}
// #1989
extension IntentParameter.Speed {
    var _mosUnidade: UnitSpeed {
        switch self {
        case .kilometersPerHour: return .kilometersPerHour
        case .knots: return .knots
        case .metersPerSecond: return .metersPerSecond
        case .milesPerHour: return .milesPerHour
        }
    }
}
// #1990
extension IntentParameter.Speed : CaseIterable {}
// #1991
extension IntentParameter where Value.ValueType == Measurement<UnitTemperature> {
    public enum Temperature {
        case celsius
        case fahrenheit
        case kelvin
    }
}
// #1992
extension IntentParameter.Temperature: Hashable {}
// #1993
extension IntentParameter.Temperature {
    var _mosUnidade: UnitTemperature {
        switch self {
        case .celsius: return .celsius
        case .fahrenheit: return .fahrenheit
        case .kelvin: return .kelvin
        }
    }
}
// #1994
extension IntentParameter.Temperature : CaseIterable {}
// #1995
extension IntentParameter where Value.ValueType == Measurement<UnitVolume> {
    public enum Volume {
        case acreFeet
        case bushels
        case centiliters
        case cubicCentimeters
        case cubicDecimeters
        case cubicFeet
        case cubicInches
        case cubicKilometers
        case cubicMeters
        case cubicMiles
        case cubicMillimeters
        case cubicYards
        case cups
        case deciliters
        case fluidOunces
        case gallons
        case imperialFluidOunces
        case imperialGallons
        case imperialPints
        case imperialQuarts
        case imperialTablespoons
        case imperialTeaspoons
        case kiloliters
        case liters
        case megaliters
        case metricCups
        case milliliters
        case pints
        case quarts
        case tablespoons
        case teaspoons
    }
}
// #1996
extension IntentParameter.Volume: Hashable {}
// #1997
extension IntentParameter.Volume {
    var _mosUnidade: UnitVolume {
        switch self {
        case .acreFeet: return .acreFeet
        case .bushels: return .bushels
        case .centiliters: return .centiliters
        case .cubicCentimeters: return .cubicCentimeters
        case .cubicDecimeters: return .cubicDecimeters
        case .cubicFeet: return .cubicFeet
        case .cubicInches: return .cubicInches
        case .cubicKilometers: return .cubicKilometers
        case .cubicMeters: return .cubicMeters
        case .cubicMiles: return .cubicMiles
        case .cubicMillimeters: return .cubicMillimeters
        case .cubicYards: return .cubicYards
        case .cups: return .cups
        case .deciliters: return .deciliters
        case .fluidOunces: return .fluidOunces
        case .gallons: return .gallons
        case .imperialFluidOunces: return .imperialFluidOunces
        case .imperialGallons: return .imperialGallons
        case .imperialPints: return .imperialPints
        case .imperialQuarts: return .imperialQuarts
        case .imperialTablespoons: return .imperialTablespoons
        case .imperialTeaspoons: return .imperialTeaspoons
        case .kiloliters: return .kiloliters
        case .liters: return .liters
        case .megaliters: return .megaliters
        case .metricCups: return .metricCups
        case .milliliters: return .milliliters
        case .pints: return .pints
        case .quarts: return .quarts
        case .tablespoons: return .tablespoons
        case .teaspoons: return .teaspoons
        }
    }
}
// #1998
extension IntentParameter.Volume : CaseIterable {}
// #1999
extension IntentParameter.PlacemarkDisplayStyle : Equatable {}
// #2001
extension IntentParameter.DateKind : Equatable {}

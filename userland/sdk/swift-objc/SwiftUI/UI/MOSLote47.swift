// mOS — lote 47 do SwiftUI: as conformidades do TupleContent (o resultado do buildBlock do SDK do macOS 27) no
// SwiftUI, com os nomes do x86_64-apple-macos.swiftinterface. Cada uma repassa para a tupla que o mOS já tinha:
// TupleToolbarContent, TupleCommandContent e AccessibilityTupleRotorContent, com a mesma tupla. Os três têm um campo só,
// a tupla, como o TupleContent: o valor do grafo é convertido direto, sem key path (ver o MOSLote47Core.swift).

@available(macOS 26.0, *)
extension TupleContent: ToolbarContent where repeat each Content: ToolbarContent {
    var _mosTuplaToolbar: TupleToolbarContent<(repeat each Content)> { TupleToolbarContent((repeat each content)) }

    nonisolated public static func _makeToolbar(content: _GraphValue<TupleContent<repeat each Content>>,
                                                inputs: _ToolbarInputs) -> _ToolbarOutputs {
        TupleToolbarContent<(repeat each Content)>._makeToolbar(content: content.unsafeBitCast(to: TupleToolbarContent<(repeat each Content)>.self), inputs: inputs)
    }

    public var _mosToolbarItems: [_MOSToolbarItem] { _mosTuplaToolbar._mosToolbarItems }
}

@available(macOS 26.0, *)
extension TupleContent: CustomizableToolbarContent where repeat each Content: CustomizableToolbarContent {}

@available(macOS 26.0, *)
extension TupleContent: Commands where repeat each Content: Commands {
    var _mosTuplaCommands: TupleCommandContent<(repeat each Content)> { TupleCommandContent((repeat each content)) }

    nonisolated public static func _makeCommands(content: _GraphValue<TupleContent<repeat each Content>>,
                                                 inputs: _CommandsInputs) -> _CommandsOutputs {
        TupleCommandContent<(repeat each Content)>._makeCommands(content: content.unsafeBitCast(to: TupleCommandContent<(repeat each Content)>.self), inputs: inputs)
    }

    public func _resolve(into resolved: inout _ResolvedCommands) {
        _mosTuplaCommands._resolve(into: &resolved)
    }
}

@available(macOS 26.0, *)
extension TupleContent: AccessibilityRotorContent where repeat each Content: AccessibilityRotorContent {
    var _mosTuplaRotor: AccessibilityTupleRotorContent<(repeat each Content)> {
        AccessibilityTupleRotorContent((repeat each content))
    }

    nonisolated public static func _entryCount(inputs: _AccessibilityRotorEntryInputs) -> Int? {
        AccessibilityTupleRotorContent<(repeat each Content)>._entryCount(inputs: inputs)
    }

    nonisolated public static func _makeEntries(content: _GraphValue<TupleContent<repeat each Content>>,
                                                inputs: _AccessibilityRotorEntryInputs) -> _AccessibilityRotorEntryOutputs {
        AccessibilityTupleRotorContent<(repeat each Content)>._makeEntries(content: content.unsafeBitCast(to: AccessibilityTupleRotorContent<(repeat each Content)>.self),
                                                                            inputs: inputs)
    }
}

// MARK: - _TaskModifier2 e _TaskValueModifier2
// Os modificadores do .task do SDK do macOS 26.4 em diante (com nome e executor), que o código inlinable dos apps monta
// direto. Repassam para o _TaskModifier e o _TaskValueModifier: o nome e o executor não mudam onde a tarefa roda no mOS.

// No SDK os dois são do macOS 26.4. Aqui ficam no 26.0, o alvo do módulo: a disponibilidade não entra no nome mangled,
// e o mOS informa uma versão abaixo da 26.4 ao #available.

/// A ação @isolated(any) guardada para virar a @Sendable do _TaskModifier (ela roda no isolamento em que foi criada).
struct _MOSAcaoIsolada: @unchecked Sendable {
    let acao: @isolated(any) () async -> Void
}

@available(macOS 26.0, *)
nonisolated public struct _TaskModifier2: ViewModifier {
    let _prioridade: TaskPriority
    let _acao: _MOSAcaoIsolada

    @usableFromInline
    nonisolated internal init(name: String, executorPreference taskExecutor: (any TaskExecutor)?, priority: TaskPriority,
                              action: sending @escaping @isolated(any) () async -> Void) {
        _prioridade = priority
        _acao = _MOSAcaoIsolada(acao: action)
    }

    var _mosAux: _TaskModifier {
        let a = _acao
        return _TaskModifier(priority: _prioridade, action: { await a.acao() })
    }

    public static func _makeView(modifier: _GraphValue<_TaskModifier2>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _TaskModifier._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public static func _makeViewList(modifier: _GraphValue<_TaskModifier2>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _TaskModifier._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public static func _viewListCount(inputs: _ViewListCountInputs,
                                      body: (_ViewListCountInputs) -> Int?) -> Int? {
        _TaskModifier._viewListCount(inputs: inputs, body: body)
    }

    public typealias Body = Never
}

@available(macOS 26.0, *)
nonisolated public struct _TaskValueModifier2<Value>: ViewModifier where Value: Equatable {
    let _id: Value
    let _prioridade: TaskPriority
    let _acao: _MOSAcaoIsolada

    @usableFromInline
    nonisolated internal init(id: Value, name: String, executorPreference taskExecutor: (any TaskExecutor)?,
                              priority: TaskPriority, action: sending @escaping @isolated(any) () async -> Void) {
        _id = id
        _prioridade = priority
        _acao = _MOSAcaoIsolada(acao: action)
    }

    var _mosAux: _TaskValueModifier<Value> {
        let a = _acao
        return _TaskValueModifier(value: _id, priority: _prioridade, action: { await a.acao() })
    }

    public static func _makeView(modifier: _GraphValue<_TaskValueModifier2<Value>>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _TaskValueModifier<Value>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public static func _makeViewList(modifier: _GraphValue<_TaskValueModifier2<Value>>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _TaskValueModifier<Value>._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public static func _viewListCount(inputs: _ViewListCountInputs,
                                      body: (_ViewListCountInputs) -> Int?) -> Int? {
        _TaskValueModifier<Value>._viewListCount(inputs: inputs, body: body)
    }

    public typealias Body = Never
}

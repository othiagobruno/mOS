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

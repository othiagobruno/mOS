// mOS — lote 43 do SwiftUI: o EmptyView como conteúdo de toolbar e como comandos, como no SwiftUI do SDK (as
// conformidades ficam no módulo do SwiftUI, porque os protocolos são dele). Nos dois casos não há nada a mostrar: a
// toolbar não ganha itens e o menu não ganha comandos.
public import Foundation

@available(macOS 11.0, *)
extension EmptyView: ToolbarContent {
    public static func _makeToolbar(content: _GraphValue<EmptyView>, inputs: _ToolbarInputs) -> _ToolbarOutputs {
        _ToolbarOutputs()
    }

    public var _mosToolbarItems: [_MOSToolbarItem] { [] }
}

@available(macOS 11.0, *)
extension EmptyView: CustomizableToolbarContent {}

@available(macOS 11.0, *)
extension EmptyView: Commands {
    public static func _makeCommands(content: _GraphValue<EmptyView>, inputs: _CommandsInputs) -> _CommandsOutputs {
        _CommandsOutputs()
    }

    nonisolated public func _resolve(into: inout _ResolvedCommands) {}
}

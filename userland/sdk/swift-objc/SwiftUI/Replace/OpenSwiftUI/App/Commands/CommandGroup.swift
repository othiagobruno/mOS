// mOS — cópia do CommandGroup.swift do OpenSwiftUI (MIT) com CommandGroup e CommandGroupPlacement públicos, como
// na Apple (os apps ligam em CommandGroup.init(replacing:addition:), CommandGroupPlacement.newItem...). O upstream não
// tem barra de menus de comandos (CommandOperation e _ResolvedCommands são WIP), então o _makeCommands do mOS não
// gera itens: os comandos do app não aparecem no menu (stub honesto) e o resto da cena funciona.
//
//  CommandGroup.swift
//  OpenSwiftUI
//
//  Audited for 6.5.4
//  Status: Complete
//  ID: B3A3F592E699B55425F5A5625DAFF2C0 (SwiftUI)

import Foundation
import OpenAttributeGraphShims
import OpenSwiftUICore

// MARK: - CommandGroup

@available(OpenSwiftUI_v2_0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
public struct CommandGroup<Content>: Commands where Content: View {
    var change: CommandOperation

    public init(
        after placement: CommandGroupPlacement,
        @ViewBuilder addition: () -> Content
    ) {
        change = CommandOperation(
            mutation: .append,
            placement: placement,
            content: addition()
        )
    }

    public init(
        before placement: CommandGroupPlacement,
        @ViewBuilder addition: () -> Content
    ) {
        change = CommandOperation(
            mutation: .prepend,
            placement: placement,
            content: addition()
        )
    }

    public init(
        replacing placement: CommandGroupPlacement,
        @ViewBuilder addition: () -> Content
    ) {
        change = CommandOperation(
            mutation: .replace,
            placement: placement,
            content: addition()
        )
    }

    /// mOS: `some Commands`, como no SDK (o nome `CommandGroup.body.getter : some` é o que os apps importam). O
    /// grafo usa o _makeCommands abaixo, nunca o corpo.
    public var body: some Commands { EmptyCommands() }

    public func _resolve(
        into resolved: inout _ResolvedCommands
    ) {
        // mOS: sem barra de menus de comandos (o resolver do upstream é WIP)
    }

    nonisolated public static func _makeCommands(
        content: _GraphValue<Self>,
        inputs: _CommandsInputs
    ) -> _CommandsOutputs {
        // mOS: nenhum item de menu (o upstream não monta a barra de menus de comandos)
        _CommandsOutputs()
    }

    private struct MakeList: Rule {
        @Attribute var commandGroup: CommandGroup

        var value: CommandsList {
            CommandsList(
                items: [
                    .init(
                        value: .operation(commandGroup.change),
                        version: DisplayList.Version(forUpdate: ())
                    ),
                ]
            )
        }
    }
}

@available(*, unavailable)
extension CommandGroup: Sendable {}

// MARK: - CommandGroupPlacement

@available(OpenSwiftUI_v2_0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
public struct CommandGroupPlacement {
    let name: Text
    let id: UUID

    init(_ text: String) {
        let name = Text(verbatim: text)
        name.assertUnstyled()
        self.name = name
        self.id = UUID()
    }

    private static let _appInfo = CommandGroupPlacement("App Info")
    public static var appInfo: CommandGroupPlacement { _appInfo }
    private static let _appSettings = CommandGroupPlacement("App Settings")
    public static var appSettings: CommandGroupPlacement { _appSettings }
    private static let _systemServices = CommandGroupPlacement("System Services")
    public static var systemServices: CommandGroupPlacement { _systemServices }
    private static let _appVisibility = CommandGroupPlacement("App Visibility")
    public static var appVisibility: CommandGroupPlacement { _appVisibility }
    private static let _appTermination = CommandGroupPlacement("App Termination")
    public static var appTermination: CommandGroupPlacement { _appTermination }
    private static let _newItem = CommandGroupPlacement("New Item")
    public static var newItem: CommandGroupPlacement { _newItem }
    private static let _saveItem = CommandGroupPlacement("Save Item")
    public static var saveItem: CommandGroupPlacement { _saveItem }
    private static let _importExport = CommandGroupPlacement("Import/Export Item")
    public static var importExport: CommandGroupPlacement { _importExport }
    private static let _printItem = CommandGroupPlacement("Print Item")
    public static var printItem: CommandGroupPlacement { _printItem }
    private static let _undoRedo = CommandGroupPlacement("Undo/Redo")
    public static var undoRedo: CommandGroupPlacement { _undoRedo }
    private static let _pasteboard = CommandGroupPlacement("Pasteboard")
    public static var pasteboard: CommandGroupPlacement { _pasteboard }
    private static let _textEditing = CommandGroupPlacement("Text Editing")
    public static var textEditing: CommandGroupPlacement { _textEditing }
    private static let _textFormatting = CommandGroupPlacement("Text Formatting")
    public static var textFormatting: CommandGroupPlacement { _textFormatting }
    private static let _toolbar = CommandGroupPlacement("Toolbar")
    public static var toolbar: CommandGroupPlacement { _toolbar }
    private static let _sidebar = CommandGroupPlacement("Sidebar")
    public static var sidebar: CommandGroupPlacement { _sidebar }
    private static let _windowSize = CommandGroupPlacement("Window Size")
    public static var windowSize: CommandGroupPlacement { _windowSize }
    private static let _windowList = CommandGroupPlacement("Window List")
    public static var windowList: CommandGroupPlacement { _windowList }
    private static let _windowArrangement = CommandGroupPlacement("Window Arrangement")
    public static var windowArrangement: CommandGroupPlacement { _windowArrangement }
    private static let _help = CommandGroupPlacement("Help")
    public static var help: CommandGroupPlacement { _help }

    @available(iOS, unavailable)
    private static let _appShortcuts = CommandGroupPlacement("App Shortcuts")
    public static var appShortcuts: CommandGroupPlacement { _appShortcuts }

    @available(iOS, unavailable)
    private static let _singleWindowList = CommandGroupPlacement("Singleton Window List")
    public static var singleWindowList: CommandGroupPlacement { _singleWindowList }
}

// MARK: - CommandGroupPlacementBox

struct CommandGroupPlacementBox: Hashable {
    var placement: CommandGroupPlacement

    func hash(into hasher: inout Hasher) {
        hasher.combine(placement.id)
    }

    static func == (lhs: CommandGroupPlacementBox, rhs: CommandGroupPlacementBox) -> Bool {
        lhs.placement.id == rhs.placement.id
    }
}

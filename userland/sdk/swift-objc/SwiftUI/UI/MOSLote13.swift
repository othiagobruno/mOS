// mOS — lote 13 do SwiftUI: modificadores públicos de View do x86_64-apple-macos.swiftinterface do SDK que o SwiftUI
// do mOS ainda não exportava. As assinaturas (rótulos, padrões, @isolated(any), sending) são as do SDK, para o nome
// mangled bater com o da Apple.
//  - Variantes que só acrescentam um parâmetro a um modificador que o mOS já tem repassam para ele: task com nome e
//    executor (o executor e o nome não mudam onde a tarefa roda no mOS), onLongPressGesture/onTapGesture com
//    inputKinds (o mOS só tem mouse e trackpad, que entram em .all), onPasteCommand com identificadores em String
//    (viram UTType), fileImporter/fileMover com onCancellation e scrollTransition (a view fica na fase .identity:
//    o mOS ainda não calcula a fase pela posição na rolagem).
//  - Os que, no Mac da Apple, só servem a outra plataforma ou a uma barra que o mOS não desenha devolvem a view como
//    veio: teclado virtual, ditado, barra de abas minimizável, barras de ferramentas do iOS, tipo de conteúdo para o
//    preenchimento automático.
public import Foundation
public import UniformTypeIdentifiers
public import AppKit
public import OpenSwiftUICore

@available(macOS 10.15, *)
extension View {
    // MARK: tarefas

    nonisolated public func task(name: String? = nil, executorPreference taskExecutor: any TaskExecutor,
                                 priority: TaskPriority = .userInitiated, file: String = #fileID, line: Int = #line,
                                 @_inheritActorContext action: sending @escaping @isolated(any) () async -> Void) -> some View {
        task(priority: priority, action)
    }

    nonisolated public func task<T>(id: T, name: String? = nil, executorPreference taskExecutor: any TaskExecutor,
                                    priority: TaskPriority = .userInitiated, file: String = #fileID, line: Int = #line,
                                    @_inheritActorContext _ action: sending @escaping @isolated(any) () async -> Void) -> some View
    where T: Equatable {
        task(id: id, priority: priority, action)
    }

    // MARK: gestos

    nonisolated public func onLongPressGesture(minimumDuration: Double = 0.5, maximumDistance: CGFloat = 10,
                                               inputKinds: GestureInputKinds = .all, perform action: @escaping () -> Void,
                                               onPressingChanged: ((Bool) -> Void)? = nil) -> some View {
        onLongPressGesture(minimumDuration: minimumDuration, maximumDistance: maximumDistance, perform: action,
                           onPressingChanged: onPressingChanged)
    }

    nonisolated public func onTapGesture(count: Int = 1, coordinateSpace: some CoordinateSpaceProtocol = .local,
                                         inputKinds: GestureInputKinds = .all,
                                         perform action: @escaping (CGPoint) -> Void) -> some View {
        onTapGesture(count: count, coordinateSpace: coordinateSpace, perform: action)
    }

    // MARK: colar e arquivos

    nonisolated public func onPasteCommand(of supportedTypes: [String],
                                           perform payloadAction: @escaping ([NSItemProvider]) -> Void) -> some View {
        onPasteCommand(of: supportedTypes.compactMap { UTType($0) }, perform: payloadAction)
    }

    nonisolated public func onPasteCommand<Payload>(of supportedTypes: [String],
                                                    validator: @escaping ([NSItemProvider]) -> Payload?,
                                                    perform payloadAction: @escaping (Payload) -> Void) -> some View {
        onPasteCommand(of: supportedTypes.compactMap { UTType($0) }, validator: validator, perform: payloadAction)
    }

    nonisolated public func fileMover(isPresented: Binding<Bool>, file: URL?,
                                      onCompletion: @escaping (Result<URL, any Error>) -> Void,
                                      onCancellation: @escaping () -> Void) -> some View {
        fileMover(isPresented: isPresented, file: file, onCompletion: onCompletion)
    }

    nonisolated public func fileMover<C>(isPresented: Binding<Bool>, files: C,
                                         onCompletion: @escaping (Result<[URL], any Error>) -> Void,
                                         onCancellation: @escaping () -> Void) -> some View
    where C: Collection, C.Element == URL {
        fileMover(isPresented: isPresented, files: files, onCompletion: onCompletion)
    }

    // MARK: rolagem

    nonisolated public func scrollTransition(_ configuration: ScrollTransitionConfiguration = .interactive, axis: Axis? = nil,
                                             transition: @escaping @Sendable (EmptyVisualEffect, ScrollTransitionPhase) -> some VisualEffect) -> some View {
        visualEffect { efeito, _ in transition(efeito, .identity) }
    }

    nonisolated public func scrollTransition(topLeading: ScrollTransitionConfiguration,
                                             bottomTrailing: ScrollTransitionConfiguration, axis: Axis? = nil,
                                             transition: @escaping @Sendable (EmptyVisualEffect, ScrollTransitionPhase) -> some VisualEffect) -> some View {
        visualEffect { efeito, _ in transition(efeito, .identity) }
    }

    /// Sem teclado virtual no Mac: nada a esconder ao rolar.
    nonisolated public func scrollDismissesKeyboard(_ mode: ScrollDismissesKeyboardMode) -> some View { self }

    nonisolated public func scrollInputBehavior(_ behavior: ScrollInputBehavior, for input: ScrollInputKind) -> some View { self }

    // MARK: busca

    nonisolated public func searchSuggestions(_ visibility: Visibility,
                                              for placements: SearchSuggestionsPlacement.Set) -> some View { self }
    nonisolated public func searchSelection(_ selection: Binding<TextSelection?>) -> some View { self }
    @available(macOS, unavailable)
    nonisolated public func searchDictationBehavior(_ dictationBehavior: TextInputDictationBehavior) -> some View { self }
    nonisolated public func searchPresentationToolbarBehavior(_ behavior: SearchPresentationToolbarBehavior) -> some View { self }

    // MARK: texto

    nonisolated public func textSelectionAffinity(_ affinity: TextSelectionAffinity) -> some View { self }
    nonisolated public func textInputFormattingControlVisibility(_ visibility: Visibility,
                                                                 for placement: TextInputFormattingControlPlacement.Set) -> some View { self }
    /// O tipo de conteúdo só alimenta o preenchimento automático, que o mOS não tem.
    nonisolated public func textContentType(_ textContentType: NSTextContentType?) -> some View { self }

    // MARK: barras, abas e janelas

    nonisolated public func toolbarBackground<S>(_ style: S, for bars: ToolbarPlacement...) -> some View where S: ShapeStyle { self }
    nonisolated public func toolbarForegroundStyle<S>(_ style: S, for bars: ToolbarPlacement...) -> some View where S: ShapeStyle { self }
    nonisolated public func toolbarVisibility(_ visibility: Visibility, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbarTitleAlignment(_ alignment: ToolbarTitleAlignment) -> some View { self }
    @available(macOS 27.1, *)
    nonisolated public func toolbarVerticalCompressionBehavior(_ behavior: ToolbarVerticalCompressionBehavior) -> some View { self }
    nonisolated public func toolbarMinimizationBehavior(_ behavior: ToolbarMinimizationBehavior, for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbarMinimizationSafeAreaAdjustment(_ adjustment: ToolbarMinimizationSafeAreaAdjustment,
                                                                  for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func toolbarMinimizationRestoration(_ restoration: ToolbarMinimizationRestoration,
                                                           for bars: ToolbarPlacement...) -> some View { self }
    nonisolated public func tabBarMinimizeBehavior(_ behavior: TabBarMinimizeBehavior) -> some View { self }
    nonisolated public func tabViewCustomization(_ customization: Binding<TabViewCustomization>?) -> some View { self }
    nonisolated public func windowDismissBehavior(_ behavior: WindowInteractionBehavior) -> some View { self }
    nonisolated public func windowMinimizeBehavior(_ behavior: WindowInteractionBehavior) -> some View { self }
    nonisolated public func windowResizeBehavior(_ behavior: WindowInteractionBehavior) -> some View { self }
    nonisolated public func windowFullScreenBehavior(_ behavior: WindowInteractionBehavior) -> some View { self }

    // MARK: apresentação e diálogos

    nonisolated public func presentationBackgroundInteraction(_ interaction: PresentationBackgroundInteraction) -> some View { self }
    @available(macOS 27.0, *)
    nonisolated public func presentationPlacement(_ placement: PresentationPlacement) -> some View { self }
    nonisolated public func fileDialogBrowserOptions(_ options: FileDialogBrowserOptions) -> some View { self }
    nonisolated public func dropPreviewsFormation(_ formation: DragDropPreviewsFormation) -> some View { self }

    // MARK: listas

    nonisolated public func listItemTint(_ tint: ListItemTint?) -> some View { self }
}

@available(macOS 13.0, *)
extension SearchSuggestionsPlacement {
    /// Conjunto de posições das sugestões de busca (menu e conteúdo), como no SDK.
    public struct Set: OptionSet, Sendable {
        public typealias Element = SearchSuggestionsPlacement.Set
        public var rawValue: Int
        public static var menu: SearchSuggestionsPlacement.Set { .init(rawValue: 1 << 0) }
        public static var content: SearchSuggestionsPlacement.Set { .init(rawValue: 1 << 1) }
        public init(rawValue: Int) { self.rawValue = rawValue }
    }
}

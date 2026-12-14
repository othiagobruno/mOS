// mOS: modificadores de View da fatia 1 da ABI do SwiftUI. As assinaturas seguem o swiftinterface do MacOSX.sdk
// (os nomes mangled têm de bater com os que um app compilado com o SDK real importa); os corpos são do mOS.
// Os modificadores que não têm efeito no mOS (plataformas que não são o macOS, recursos que a janela do mOS não tem)
// devolvem a própria view; os que têm uma variante já implementada repassam para ela.
public import Foundation
public import OpenSwiftUICore
public import CoreGraphics
public import UniformTypeIdentifiers
public import CoreTransferable
public import AppKit

@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    nonisolated public func accessibilityLinkedGroup<ID>(id: ID, in namespace: Namespace.ID) -> some View where ID : Swift.Hashable {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, watchOS 26.0, visionOS 26.0, *)
    @available(tvOS, unavailable)
    nonisolated public func sliderThumbVisibility(_ visibility: Visibility) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func scenePadding(_ edges: Edge.Set = .all) -> some View {
        padding(edges)
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting::actions:)`instead.")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    nonisolated public func actionSheet<T>(item: Binding<T?>, content: (T) -> ActionSheet) -> some View where T : Swift.Identifiable {
        alert(item: item) { content($0)._mosAlerta }
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting::actions:)`instead.")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "use `confirmationDialog(title:isPresented:titleVisibility:presenting:actions:)`instead.")
    nonisolated public func actionSheet(isPresented: Binding<Swift.Bool>, content: () -> ActionSheet) -> some View {
        alert(isPresented: isPresented) { content()._mosAlerta }
    }
}
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension View {
    nonisolated public func accessibilityLabel<V>(@ViewBuilder content: (_ label: PlaceholderContentView<Self>) -> V) -> some View where V : View {
        self
    }
}
@available(iOS 17.0, macOS 13.0, tvOS 17.0, watchOS 10.0, *)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dialogIcon(_ icon: Image?) -> some View {
        self
    }
}
@available(macOS 15.4, *)
@available(iOS, unavailable)
@available(macCatalyst, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dialogPreventsAppTermination(_ prevents: Swift.Bool?) -> some View {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, visionOS 2.4, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func writingToolsBehavior(_ behavior: WritingToolsBehavior) -> some View {
        self
    }
}
@available(watchOS 6.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, renamed: "listItemTint(_:)")
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func listRowPlatterColor(_ color: Color?) -> some View {
        self
    }
}
@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @usableFromInline
    nonisolated internal func staticAllowsWindowActivationEvents() -> some View {
        self
    }
}
extension View {
    @available(visionOS 1.0, *)
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func preferredSurroundingsEffect(_ effect: SurroundingsEffect?) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
extension View {
    nonisolated public func invalidatableContent(_ invalidatable: Swift.Bool = true) -> some View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func toolbarItemHidden(_ hidden: Swift.Bool = true) -> some View {
        self
    }
}
@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func listRowHoverEffectDisabled(_ disabled: Swift.Bool = true) -> some View {
        self
    }
}
@available(iOS 16.0, macOS 26.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func findNavigator(isPresented: Binding<Swift.Bool>) -> some View {
        self
    }
}
@available(iOS 16.0, macOS 26.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func findDisabled(_ isDisabled: Swift.Bool = true) -> some View {
        self
    }
}
@available(iOS 16.0, macOS 26.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func replaceDisabled(_ isDisabled: Swift.Bool = true) -> some View {
        self
    }
}
extension View {
    @available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
    @_Concurrency.MainActor @preconcurrency public func _onEnvironmentChange<Value>(_ keyPath: Swift.KeyPath<EnvironmentValues, Value>, perform action: @escaping (_ newValue: Value) -> Swift.Void) -> some View where Value : Swift.Equatable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.4, *)
    @available(watchOS, unavailable)
    nonisolated public func searchScopes<V, S>(_ scope: Binding<V>, @ViewBuilder scopes: () -> S) -> some View where V : Swift.Hashable, S : View {
        self
    }
}
extension View {
    @available(iOS 16.4, macOS 13.3, tvOS 16.4, *)
    @available(watchOS, unavailable)
    nonisolated public func searchScopes<V, S>(_ scope: Binding<V>, activation: SearchScopeActivation, @ViewBuilder _ scopes: () -> S) -> some View where V : Swift.Hashable, S : View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func pointerVisibility(_ visibility: Visibility) -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    nonisolated public func onOpenURL(perform action: @escaping (Foundation.URL) -> ()) -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func handlesExternalEvents(preferring: Swift.Set<Swift.String>, allowing: Swift.Set<Swift.String>) -> some View {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func touchBar<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(macOS 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func windowResizeAnchor(_ anchor: UnitPoint?) -> some View {
        self
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, renamed: "statusBarHidden(_:)")
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Has no effect on visionOS")
    nonisolated public func statusBar(hidden: Swift.Bool) -> some View {
        self
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, renamed: "_statusBarHidden(_:)")
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, renamed: "_statusBarHidden(_:)")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Has no effect on visionOS")
    nonisolated public func _statusBar(hidden: Swift.Bool) -> some View {
        self
    }
}
@available(macOS 11.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func presentedWindowStyle<S>(_ style: S) -> some View where S : WindowStyle {
        self
    }
}
extension View {
    @available(macOS 13.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func exportableToServices<T>(_ payload: @autoclosure @escaping () -> [T]) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(macOS 13.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func exportableToServices<T>(_ payload: @autoclosure @escaping () -> [T], onEdit: @escaping ([T]) -> Swift.Bool) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(macOS 13.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func importableFromServices<T>(for payloadType: T.Type = T.self, action: @escaping ([T]) -> Swift.Bool) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
@available(macOS 12.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func exportsItemProviders(_ contentTypes: [UniformTypeIdentifiers.UTType], onExport: @escaping () -> [Foundation.NSItemProvider]) -> some View {
        self
    }
}
@available(macOS 12.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func importsItemProviders(_ contentTypes: [UniformTypeIdentifiers.UTType], onImport: @escaping ([Foundation.NSItemProvider]) -> Swift.Bool) -> some View {
        self
    }
}
@available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension View {
    nonisolated public func onInteractiveResizeChange(_ action: @escaping (_ isResizing: Swift.Bool) -> Swift.Void) -> some View {
        self
    }
}
extension View {
    @available(iOS 26.0, visionOS 26.0, watchOS 26.0, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    nonisolated public func listSectionIndexVisibility(_ visibility: Visibility) -> some View {
        self
    }
}
extension View {
    @available(iOS 17.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func defaultFocus<V>(_ binding: FocusState<V>.Binding, _ value: V, priority: DefaultFocusEvaluationPriority = .automatic) -> some View where V : Swift.Hashable {
        self
    }
}
@available(macOS 15.4, *)
@available(iOS, unavailable)
@available(macCatalyst, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func presentationPreventsAppTermination(_ prevents: Swift.Bool?) -> some View {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    nonisolated public func onScrollTargetVisibilityChange<ID>(idType: ID.Type, threshold: Swift.Double = 0.5, _ action: @escaping ([ID]) -> Swift.Void) -> some View where ID : Swift.Hashable {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    nonisolated public func onScrollVisibilityChange(threshold: Swift.Double = 0.5, _ action: @escaping (Swift.Bool) -> Swift.Void) -> some View {
        self
    }
}
@available(watchOS 6.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _listLinkedGroup(_ isLinked: Swift.Bool) -> some View {
        self
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable(text: Binding<Swift.String>, isPresented: Binding<Swift.Bool>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil) -> some View {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
    nonisolated public func writingToolsAffordanceVisibility(_ visibility: Visibility) -> some View {
        self
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    nonisolated public func navigationBarItems<L, T>(leading: L, trailing: T) -> some View where L : View, T : View {
        self
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    nonisolated public func navigationBarItems<L>(leading: L) -> some View where L : View {
        self
    }
}
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use toolbar(_:) with navigationBarLeading or navigationBarTrailing placement")
    nonisolated public func navigationBarItems<T>(trailing: T) -> some View where T : View {
        self
    }
}
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension View {
    nonisolated public func typeSelectEquivalent(_ text: Text?) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 13.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func listSectionSeparatorTint(_ color: Color?, edges: VerticalEdge.Set = .all) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogDefaultDirectory(_ defaultDirectory: Foundation.URL?) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogCustomizationID(_ id: Swift.String) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogMessage(_ message: Text?) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogMessage(_ messageKey: LocalizedStringKey) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func fileDialogMessage<S>(_ message: S) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func fileDialogConfirmationLabel<S>(_ label: S) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogConfirmationLabel(_ label: Text?) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogConfirmationLabel(_ labelKey: LocalizedStringKey) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileExporterFilenameLabel(_ label: Text?) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileExporterFilenameLabel(_ labelKey: LocalizedStringKey) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func fileExporterFilenameLabel<S>(_ label: S) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogURLEnabled(_ predicate: Foundation.Predicate<Foundation.URL>) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileDialogImportsUnresolvedAliases(_ imports: Swift.Bool) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
extension View {
    nonisolated public func dialogSuppressionToggle(_ titleKey: LocalizedStringKey, isSuppressed: Binding<Swift.Bool>) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
extension View {
    @_disfavoredOverload nonisolated public func dialogSuppressionToggle<S>(_ title: S, isSuppressed: Binding<Swift.Bool>) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
extension View {
    nonisolated public func dialogSuppressionToggle(_ label: Text, isSuppressed: Binding<Swift.Bool>) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
extension View {
    nonisolated public func dialogSuppressionToggle(isSuppressed: Binding<Swift.Bool>) -> some View {
        self
    }
}
@available(watchOS 6.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_disfavoredOverload nonisolated public func digitalCrownRotation<V>(_ binding: Binding<V>) -> some View where V : Swift.BinaryFloatingPoint {
        self
    }
}
@available(iOS 14.0, tvOS 14.0, watchOS 7.0, *)
@available(macOS, unavailable)
extension View {
    nonisolated public func fullScreenCover<Item, Content>(item: Binding<Item?>, onDismiss: (() -> Swift.Void)? = nil, @ViewBuilder content: @escaping (Item) -> Content) -> some View where Item : Swift.Identifiable, Content : View {
        sheet(item: item, onDismiss: onDismiss, content: content)
    }
}
@available(iOS 14.0, tvOS 14.0, watchOS 7.0, *)
@available(macOS, unavailable)
extension View {
    @available(*, deprecated, renamed: "fullScreenCover(item:onDismiss:content:)")
    @_Concurrency.MainActor @preconcurrency public func _cover<Item, Content>(item: Binding<Item?>, onDismiss: (() -> Swift.Void)? = nil, @ViewBuilder content: @escaping (Item) -> Content) -> some View where Item : Swift.Identifiable, Content : View {
        sheet(item: item, onDismiss: onDismiss, content: content)
    }
}
@available(iOS 14.0, tvOS 14.0, watchOS 7.0, *)
@available(macOS, unavailable)
extension View {
    nonisolated public func fullScreenCover<Content>(isPresented: Binding<Swift.Bool>, onDismiss: (() -> Swift.Void)? = nil, @ViewBuilder content: @escaping () -> Content) -> some View where Content : View {
        sheet(isPresented: isPresented, onDismiss: onDismiss, content: content)
    }
}
@available(iOS 14.0, tvOS 14.0, watchOS 7.0, *)
@available(macOS, unavailable)
extension View {
    @available(*, deprecated, renamed: "fullScreenCover(isPresented:onDismiss:content:)")
    @_Concurrency.MainActor @preconcurrency public func _cover<Content>(isPresented: Binding<Swift.Bool>, onDismiss: (() -> Swift.Void)? = nil, @ViewBuilder content: @escaping () -> Content) -> some View where Content : View {
        sheet(isPresented: isPresented, onDismiss: onDismiss, content: content)
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func submitScope(_ isBlocking: Swift.Bool = true) -> some View {
        self
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(.hidden)")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, message: "Use toolbar(.hidden)")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, message: "Use toolbar(.hidden)")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use toolbar(.hidden)")
    nonisolated public func navigationBarHidden(_ hidden: Swift.Bool) -> some View {
        self
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    nonisolated public func navigationBarTitle(_ title: Text) -> some View {
        navigationTitle(title)
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    nonisolated public func navigationBarTitle(_ titleKey: LocalizedStringKey) -> some View {
        navigationTitle(titleKey)
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(macOS, unavailable)
    @available(tvOS, introduced: 13.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(watchOS, introduced: 6.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, renamed: "navigationTitle(_:)")
    @_disfavoredOverload nonisolated public func navigationBarTitle<S>(_ title: S) -> some View where S : Swift.StringProtocol {
        navigationTitle(title)
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    nonisolated public func navigationBarTitle(_ title: Text, displayMode: NavigationBarItem.TitleDisplayMode) -> some View {
        self
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 13.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    nonisolated public func navigationBarTitle(_ titleKey: LocalizedStringKey, displayMode: NavigationBarItem.TitleDisplayMode) -> some View {
        self
    }
}
@available(iOS 13.0, macOS 13.0, tvOS 13.0, watchOS 6.0, *)
extension View {
    @available(iOS, introduced: 14.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use navigationTitle(_:) with navigationBarTitleDisplayMode(_:)")
    @_disfavoredOverload nonisolated public func navigationBarTitle<S>(_ title: S, displayMode: NavigationBarItem.TitleDisplayMode) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func textInputSuggestions<S>(@ViewBuilder _ suggestions: () -> S) -> some View where S : View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func textInputSuggestions<Data, ID, Content>(_ data: Data, id: Swift.KeyPath<Data.Element, ID>, @ViewBuilder content: @escaping (Data.Element) -> Content) -> some View where Data : Swift.RandomAccessCollection, ID : Swift.Hashable, Content : View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func textInputSuggestions<Data, Content>(_ data: Data, @ViewBuilder content: @escaping (Data.Element) -> Content) -> some View where Data : Swift.RandomAccessCollection, Content : View, Data.Element : Swift.Identifiable {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func onModifierKeysChanged(mask: EventModifiers = .all, initial: Swift.Bool = true, _ action: @escaping (_ old: EventModifiers, _ new: EventModifiers) -> Swift.Void) -> some View {
        self
    }
}
@available(tvOS 16.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func onLongTouchGesture(minimumDuration: Swift.Double = 0.5, perform action: @escaping () -> Swift.Void, onTouchingChanged: ((Swift.Bool) -> Swift.Void)? = nil) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func persistentSystemOverlays(_ visibility: Visibility) -> some View {
        self
    }
}
@available(iOS 13.0, macOS 10.15, tvOS 13.0, watchOS 6.0, *)
extension View {
    nonisolated public func itemProvider(_ action: Swift.Optional<() -> Foundation.NSItemProvider?>) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _alert<A, T>(_ titleKey: LocalizedStringKey, item data: Binding<T?>, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    @usableFromInline
    nonisolated internal func _alert<A, T>(_ titleResource: Foundation.LocalizedStringResource, item data: Binding<T?>, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _alert<S, A, T>(_ title: S, item data: Binding<T?>, @ViewBuilder actions: (T) -> A) -> some View where S : Swift.StringProtocol, A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _alert<A, T>(_ title: Text, item data: Binding<T?>, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _alert<A, M, T>(_ titleKey: LocalizedStringKey, item data: Binding<T?>, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    @usableFromInline
    nonisolated internal func _alert<A, M, T>(_ titleResource: Foundation.LocalizedStringResource, item data: Binding<T?>, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _alert<S, A, M, T>(_ title: S, item data: Binding<T?>, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where S : Swift.StringProtocol, A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(anyAppleOS 27.0, *)
    nonisolated public func alert<E, A>(error: Binding<E?>, @ViewBuilder actions: () -> A) -> some View where E : Swift.Error, A : View {
        let mostra = Binding(get: { error.wrappedValue != nil }, set: { if !$0 { error.wrappedValue = nil } })
                return alert(Text(error.wrappedValue.map { _mosTextoDoErro($0) } ?? ""), isPresented: mostra, actions: actions)
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(anyAppleOS 27.0, *)
    nonisolated public func alert<E, A, M>(error: Binding<E?>, @ViewBuilder actions: (E) -> A, @ViewBuilder message: (E) -> M) -> some View where E : Swift.Error, A : View, M : View {
        let mostra = Binding(get: { error.wrappedValue != nil }, set: { if !$0 { error.wrappedValue = nil } })
                return alert(Text(error.wrappedValue.map { _mosTextoDoErro($0) } ?? ""), isPresented: mostra, presenting: error.wrappedValue, actions: actions, message: message)
    }
}
extension View {
    @available(iOS 27.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func pasteDestination<T>(for payloadType: T.Type = T.self, action: @escaping ([T]) -> Swift.Void, validator: @escaping ([T]) -> [T] = { $0 }) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 27.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func cuttable<T>(for payloadType: T.Type = T.self, action: @escaping () -> [T]) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 27.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func copyable<T>(_ payload: @autoclosure @escaping () -> [T]) -> some View where T : CoreTransferable.Transferable {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(macOS 11.0, iOS 27.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func onPasteCommand(of supportedContentTypes: [UniformTypeIdentifiers.UTType], perform payloadAction: @escaping ([Foundation.NSItemProvider]) -> Swift.Void) -> some View {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(macOS 11.0, iOS 27.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func onPasteCommand<Payload>(of supportedContentTypes: [UniformTypeIdentifiers.UTType], validator: @escaping ([Foundation.NSItemProvider]) -> Payload?, perform payloadAction: @escaping (Payload) -> Swift.Void) -> some View {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS 27.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func onCopyCommand(perform payloadAction: (() -> [Foundation.NSItemProvider])?) -> some View {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS 27.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func onCutCommand(perform payloadAction: (() -> [Foundation.NSItemProvider])?) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func searchSuggestions<S>(@ViewBuilder _ suggestions: () -> S) -> some View where S : View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func inspector<V>(isPresented: Binding<Swift.Bool>, @ViewBuilder content: () -> V) -> some View where V : View {
        let painel = content()
                return HStack(spacing: 0) {
                    self.frame(maxWidth: .infinity, maxHeight: .infinity)
                    if isPresented.wrappedValue {
                        Divider()
                        painel.frame(width: 270).frame(maxHeight: .infinity)
                    }
                }
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func inspectorColumnWidth(min: CoreFoundation.CGFloat? = nil, ideal: CoreFoundation.CGFloat, max: CoreFoundation.CGFloat? = nil) -> some View {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func inspectorColumnWidth(_ width: CoreFoundation.CGFloat) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C, T>(text: Binding<Swift.String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, T : View, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C>(text: Binding<Swift.String>, editableTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C, T>(text: Binding<Swift.String>, tokens: Binding<C>, isPresented: Binding<Swift.Bool>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, T : View, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C>(text: Binding<Swift.String>, editableTokens: Binding<C>, isPresented: Binding<Swift.Bool>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C, T>(text: Binding<Swift.String>, tokens: Binding<C>, suggestedTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : Swift.MutableCollection, C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, T : View, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchable<C, T>(text: Binding<Swift.String>, tokens: Binding<C>, suggestedTokens: Binding<C>, isPresented: Binding<Swift.Bool>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, T : View, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
extension View {
    @available(iOS, unavailable, introduced: 16.0, message: "ABI Only")
    @available(macOS, unavailable, introduced: 13.0, message: "ABI Only")
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @usableFromInline
    @_Concurrency.MainActor @preconcurrency internal func searchable<C, T, D, V>(text: Binding<Swift.String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V) -> some View where C : Swift.RandomAccessCollection, C : Swift.RangeReplaceableCollection, T : View, D : Swift.Hashable, V : View, C.Element : Swift.Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
}
@available(iOS 13.0, macOS 10.15, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @available(iOS 18.0, macOS 15.0, visionOS 2.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @usableFromInline
    nonisolated internal func popover<Item, Content>(item: Binding<Item?>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), @ViewBuilder content: @escaping (Item) -> Content) -> some View where Item : Swift.Identifiable, Content : View {
        self
    }
}
@available(iOS 13.0, macOS 10.15, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @available(iOS 18.0, macOS 15.0, visionOS 2.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @usableFromInline
    nonisolated internal func popover<Content>(isPresented: Binding<Swift.Bool>, attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), @ViewBuilder content: @escaping () -> Content) -> some View where Content : View {
        self
    }
}
extension View {
    @available(iOS 18.1, macOS 15.1, visionOS 2.1, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @usableFromInline
    nonisolated internal func popoverCore<Item, Content>(item: Binding<Item?>, attachmentAnchor: PopoverAttachmentAnchor, arrowEdges: Edge.Set?, @ViewBuilder content: @escaping (Item) -> Content) -> some View where Item : Swift.Identifiable, Content : View {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    @_Concurrency.MainActor @preconcurrency public func backgroundExtensionEffect() -> some View {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    @_Concurrency.MainActor @preconcurrency public func backgroundExtensionEffect(isEnabled: Swift.Bool) -> some View {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, *)
    @available(visionOS, unavailable)
    nonisolated public func scrollEdgeEffectHidden(_ hidden: Swift.Bool = true, for edges: Edge.Set = .all) -> some View {
        self
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
    nonisolated public func scrollIndicatorsFlash(trigger value: some Equatable) -> some View {
        self
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
    nonisolated public func scrollIndicatorsFlash(onAppear: Swift.Bool) -> some View {
        self
    }
}
extension View {
    @available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, *)
    nonisolated public func scrollClipDisabled(_ disabled: Swift.Bool = true) -> some View {
        self
    }
}
@available(macOS 13.0, tvOS 15.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func focusSection() -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    nonisolated public func listItemTint(_ tint: Color?) -> some View {
        self
    }
}
@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func immersiveEnvironmentPicker<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func documentLaunchTitle(_ title: Text) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func documentLaunchTitle(_ titleKey: LocalizedStringKey) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func documentLaunchTitle(_ titleResource: Foundation.LocalizedStringResource) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func documentLaunchTitle<S>(_ title: S) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func documentLaunchSubtitle(_ subtitle: Text) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func documentLaunchSubtitle(_ subtitleKey: LocalizedStringKey) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func documentLaunchSubtitle(_ subtitleResource: Foundation.LocalizedStringResource) -> some View {
        self
    }
}
@available(iOS 27.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func documentLaunchSubtitle<S>(_ subtitle: S) -> some View where S : Swift.StringProtocol {
        self
    }
}
@available(macOS 10.15, tvOS 13.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func onPlayPauseCommand(perform action: (() -> Swift.Void)?) -> some View {
        self
    }
}
@available(macOS 10.15, tvOS 13.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(tvOS 14.3, *)
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func pageCommand<V>(value: Binding<V>, in bounds: Swift.ClosedRange<V>, step: V = 1) -> some View where V : Swift.BinaryInteger {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _texturedSegmentedControlStyle() -> some View {
        self
    }
}
extension View {
    @available(iOS 18.1, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func documentBrowserContextMenu(@ViewBuilder _ menu: @escaping ([Foundation.URL]?) -> some View) -> some View {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    nonisolated public func onScrollGeometryChange<T>(for type: T.Type, of transform: @escaping (ScrollGeometry) -> T, action: @escaping (_ oldValue: T, _ newValue: T) -> Swift.Void) -> some View where T : Swift.Equatable {
        self
    }
}
extension View {
    @available(iOS 26.0, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func tabViewBottomAccessory<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
extension View {
    @available(iOS 26.1, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func tabViewBottomAccessory<Content>(isEnabled: Swift.Bool, @ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func textInputCompletion(_ completion: Swift.String) -> some View {
        self
    }
}
@available(iOS 18.0, macOS 15.0, tvOS 27.0, visionOS 2.0, *)
@available(watchOS, unavailable)
extension View {
    nonisolated public func tabViewSidebarHeader<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(iOS 18.0, macOS 15.0, tvOS 27.0, visionOS 2.0, *)
@available(watchOS, unavailable)
extension View {
    nonisolated public func tabViewSidebarFooter<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(iOS 18.0, macOS 15.0, visionOS 2.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func tabViewSidebarBottomBar<Content>(@ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
extension View {
    @available(anyAppleOS 27.0, *)
    nonisolated public func asyncImageURLSession(_ urlSession: Foundation.URLSession) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func searchCompletion(_ completion: Swift.String) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func searchCompletion<T>(_ token: T) -> some View where T : Swift.Identifiable {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    nonisolated public func matchedTransitionSource(id: some Hashable, in namespace: Namespace.ID) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotorEntry<ID>(id: ID, in namespace: Namespace.ID) -> some View where ID : Swift.Hashable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel>(_ rotorLabel: Text, entries: [EntryModel], entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where EntryModel : Swift.Identifiable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel, ID>(_ rotorLabel: Text, entries: [EntryModel], entryID: Swift.KeyPath<EntryModel, ID>, entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where ID : Swift.Hashable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel>(_ systemRotor: AccessibilitySystemRotor, entries: [EntryModel], entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where EntryModel : Swift.Identifiable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel, ID>(_ systemRotor: AccessibilitySystemRotor, entries: [EntryModel], entryID: Swift.KeyPath<EntryModel, ID>, entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where ID : Swift.Hashable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor(_ label: Text, textRanges: [Swift.Range<Swift.String.Index>]) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor(_ systemRotor: AccessibilitySystemRotor, textRanges: [Swift.Range<Swift.String.Index>]) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel>(_ rotorLabelKey: LocalizedStringKey, entries: [EntryModel], entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where EntryModel : Swift.Identifiable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @_disfavoredOverload nonisolated public func accessibilityRotor<L, EntryModel>(_ rotorLabel: L, entries: [EntryModel], entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where L : Swift.StringProtocol, EntryModel : Swift.Identifiable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor<EntryModel, ID>(_ rotorLabelKey: LocalizedStringKey, entries: [EntryModel], entryID: Swift.KeyPath<EntryModel, ID>, entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where ID : Swift.Hashable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @_disfavoredOverload nonisolated public func accessibilityRotor<L, EntryModel, ID>(_ rotorLabel: L, entries: [EntryModel], entryID: Swift.KeyPath<EntryModel, ID>, entryLabel: Swift.KeyPath<EntryModel, Swift.String>) -> some View where L : Swift.StringProtocol, ID : Swift.Hashable {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityRotor(_ labelKey: LocalizedStringKey, textRanges: [Swift.Range<Swift.String.Index>]) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @_disfavoredOverload nonisolated public func accessibilityRotor<L>(_ label: L, textRanges: [Swift.Range<Swift.String.Index>]) -> some View where L : Swift.StringProtocol {
        self
    }
}
@available(iOS 27.0, macOS 27.0, watchOS 27.0, visionOS 27.0, *)
@available(tvOS, unavailable)
extension View {
    nonisolated public func swipeActionsContainer() -> some View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dismissalConfirmationDialog<A>(_ titleKey: LocalizedStringKey, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A) -> some View where A : View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func dismissalConfirmationDialog<S, A>(_ title: S, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A) -> some View where S : Swift.StringProtocol, A : View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dismissalConfirmationDialog<A>(_ title: Text, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A) -> some View where A : View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dismissalConfirmationDialog<A, M>(_ titleKey: LocalizedStringKey, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A, @ViewBuilder message: () -> M) -> some View where A : View, M : View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func dismissalConfirmationDialog<S, A, M>(_ title: S, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A, @ViewBuilder message: () -> M) -> some View where S : Swift.StringProtocol, A : View, M : View {
        self
    }
}
@available(iOS 27.0, macOS 15.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func dismissalConfirmationDialog<A, M>(_ title: Text, shouldPresent: Swift.Bool, @ViewBuilder actions: () -> A, @ViewBuilder message: () -> M) -> some View where A : View, M : View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, tvOS 16.0, *)
    nonisolated public func navigationDocument<D>(_ document: D) -> some View where D : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    @available(tvOS, unavailable)
    nonisolated public func navigationDocument<D>(_ document: D, preview: SharePreview<Swift.Never, Swift.Never>) -> some View where D : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    @available(tvOS, unavailable)
    nonisolated public func navigationDocument<D, I>(_ document: D, preview: SharePreview<Swift.Never, I>) -> some View where D : CoreTransferable.Transferable, I : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    @available(tvOS, unavailable)
    nonisolated public func navigationDocument<D, I>(_ document: D, preview: SharePreview<I, Swift.Never>) -> some View where D : CoreTransferable.Transferable, I : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    @available(tvOS, unavailable)
    nonisolated public func navigationDocument<D, I1, I2>(_ document: D, preview: SharePreview<I1, I2>) -> some View where D : CoreTransferable.Transferable, I1 : CoreTransferable.Transferable, I2 : CoreTransferable.Transferable {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, tvOS 16.0, *)
    nonisolated public func navigationDocument(_ url: Foundation.URL) -> some View {
        self
    }
}
extension View {
    @available(visionOS 1.0, *)
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func upperLimbVisibility(_ preferredVisibility: Visibility) -> some View {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    nonisolated public func safeAreaBar(edge: VerticalEdge, alignment: HorizontalAlignment = .center, spacing: CoreFoundation.CGFloat? = nil, @ViewBuilder content: () -> some View) -> some View {
        safeAreaInset(edge: edge, alignment: alignment, spacing: spacing, content: content)
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    nonisolated public func safeAreaBar(edge: HorizontalEdge, alignment: VerticalAlignment = .center, spacing: CoreFoundation.CGFloat? = nil, @ViewBuilder content: () -> some View) -> some View {
        safeAreaInset(edge: edge, alignment: alignment, spacing: spacing, content: content)
    }
}
@available(iOS 13.0, macOS 10.15, watchOS 6.0, tvOS 14.0, *)
extension View {
    @available(iOS, unavailable)
    @available(tvOS, deprecated: 100000.0, renamed: "onLongPressGesture(minimumDuration:perform:onPressingChanged:)")
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    @_disfavoredOverload nonisolated public func onLongPressGesture(minimumDuration: Swift.Double = 0.5, pressing: ((Swift.Bool) -> Swift.Void)? = nil, perform action: @escaping () -> Swift.Void) -> some View {
        onLongPressGesture(minimumDuration: minimumDuration, maximumDistance: 10, pressing: pressing, perform: action)
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func confirmationDialog<A>(_ title: Text, isPresented: Binding<Swift.Bool>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: () -> A) -> some View where A : View {
        confirmationDialog(title, isPresented: isPresented, titleVisibility: titleVisibility, actions: actions) { EmptyView() }
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func confirmationDialog<A, T>(_ titleKey: LocalizedStringKey, isPresented: Binding<Swift.Bool>, titleVisibility: Visibility = .automatic, presenting data: T?, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        confirmationDialog(Text(titleKey), isPresented: isPresented, titleVisibility: titleVisibility, presenting: data, actions: actions) { _ in EmptyView() }
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @_disfavoredOverload nonisolated public func confirmationDialog<S, A, T>(_ title: S, isPresented: Binding<Swift.Bool>, titleVisibility: Visibility = .automatic, presenting data: T?, @ViewBuilder actions: (T) -> A) -> some View where S : Swift.StringProtocol, A : View {
        confirmationDialog(Text(title), isPresented: isPresented, titleVisibility: titleVisibility, presenting: data, actions: actions) { _ in EmptyView() }
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func confirmationDialog<A, T>(_ title: Text, isPresented: Binding<Swift.Bool>, titleVisibility: Visibility = .automatic, presenting data: T?, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        confirmationDialog(title, isPresented: isPresented, titleVisibility: titleVisibility, presenting: data, actions: actions) { _ in EmptyView() }
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, T>(_ titleKey: LocalizedStringKey, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, T>(_ titleResource: Foundation.LocalizedStringResource, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<S, A, T>(_ title: S, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A) -> some View where S : Swift.StringProtocol, A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, T>(_ title: Text, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A) -> some View where A : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, M, T>(_ titleKey: LocalizedStringKey, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, M, T>(_ titleResource: Foundation.LocalizedStringResource, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<S, A, M, T>(_ title: S, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where S : Swift.StringProtocol, A : View, M : View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    @usableFromInline
    nonisolated internal func _confirmationDialog<A, M, T>(_ title: Text, item data: Binding<T?>, titleVisibility: Visibility = .automatic, @ViewBuilder actions: (T) -> A, @ViewBuilder message: (T) -> M) -> some View where A : View, M : View {
        self
    }
}
@available(watchOS 6.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func defaultWheelPickerItemHeight(_ height: CoreFoundation.CGFloat) -> some View {
        self
    }
}
@available(macOS 11.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func presentedWindowToolbarStyle<S>(_ style: S) -> some View where S : WindowToolbarStyle {
        self
    }
}
@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func navigationTitle<V>(@ViewBuilder _ title: () -> V) -> some View where V : View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    nonisolated public func assistiveAccessNavigationIcon(_ icon: Image) -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, tvOS 14.0, watchOS 7.0, *)
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    nonisolated public func assistiveAccessNavigationIcon(systemImage: Swift.String) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func defersSystemGestures(on edges: Edge.Set) -> some View {
        self
    }
}
@available(watchOS 9.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func digitalCrownAccessory<Content>(@ViewBuilder content: @escaping () -> Content) -> some View where Content : View {
        self
    }
}
@available(watchOS 9.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func digitalCrownAccessory(_ visibility: Visibility) -> some View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func toolbarTitleMenu<C>(@ViewBuilder content: () -> C) -> some View where C : View {
        self
    }
}
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, introduced: 6.0, deprecated: 11.0, message: "Please switch to a NavigationStack .navigationDestination")
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _navigationDestination<Content>(isPresented: Binding<Swift.Bool>, @ViewBuilder content: () -> Content) -> some View where Content : View {
        self
    }
}
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, introduced: 6.0, deprecated: 11.0, message: "Please switch to a NavigationStack .navigationDestination")
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _navigationDestination<Item, Content>(item: Binding<Item?>, @ViewBuilder content: @escaping (Item) -> Content) -> some View where Item : Swift.Identifiable, Content : View {
        self
    }
}
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, introduced: 6.0, deprecated: 11.0, message: "Please switch to a NavigationStack .navigationDestination")
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _navigationDestination(isPresented: Binding<Swift.Bool>, storyboardName: Swift.String) -> some View {
        self
    }
}
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, introduced: 6.0, deprecated: 11.0, message: "Please switch to a NavigationStack .navigationDestination")
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    @_Concurrency.MainActor @preconcurrency public func _navigationDestination<Item>(item: Binding<Item?>, storyboardName: Swift.String) -> some View where Item : Swift.Identifiable {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func touchBarItemPrincipal(_ principal: Swift.Bool = true) -> some View {
        self
    }
}
@available(macOS 10.15, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public func touchBarCustomizationLabel(_ label: Text) -> some View {
        self
    }
}
@available(iOS 15.0, macOS 12.0, tvOS 15.0, watchOS 8.0, *)
extension View {
    nonisolated public func accessibilityChartDescriptor<R>(_ representable: R) -> some View where R : AXChartDescriptorRepresentable {
        self
    }
}
extension View {
    @available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    nonisolated public func searchToolbarBehavior(_ behavior: SearchToolbarBehavior) -> some View {
        self
    }
}
@available(macOS 15.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func modifierKeyAlternate<V>(_ modifiers: EventModifiers, @ViewBuilder _ alternate: () -> V) -> some View where V : View {
        self
    }
}
@available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension View {
    nonisolated public func accessibilityDefaultFocus<Value>(_ binding: AccessibilityFocusState<Value>.Binding, _ value: Value) -> some View where Value : Swift.Hashable {
        self
    }
}
@available(macOS 15.0, visionOS 2.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func pointerStyle(_ style: PointerStyle?) -> some View {
        self
    }
}
@available(iOS 26.0, visionOS 26.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func listSectionMargins(_ edges: Edge.Set = .all, _ length: CoreFoundation.CGFloat?) -> some View {
        self
    }
}
@available(iOS 16.4, macOS 13.3, tvOS 16.4, watchOS 9.4, *)
extension View {
    nonisolated public func presentationCompactAdaptation(_ adaptation: PresentationAdaptation) -> some View {
        self
    }
}
@available(iOS 16.4, macOS 13.3, tvOS 16.4, watchOS 9.4, *)
extension View {
    nonisolated public func presentationCompactAdaptation(horizontal horizontalAdaptation: PresentationAdaptation, vertical verticalAdaptation: PresentationAdaptation) -> some View {
        self
    }
}
@available(iOS 16.4, macOS 13.3, tvOS 16.4, watchOS 9.4, *)
extension View {
    nonisolated public func presentationCornerRadius(_ cornerRadius: CoreFoundation.CGFloat?) -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileMover(isPresented: Binding<Swift.Bool>, file: Foundation.URL?, onCompletion: @escaping (_ result: Swift.Result<Foundation.URL, any Swift.Error>) -> Swift.Void) -> some View {
        self
    }
}
@available(iOS 14.0, macOS 11.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileMover<C>(isPresented: Binding<Swift.Bool>, files: C, onCompletion: @escaping (_ result: Swift.Result<[Foundation.URL], any Swift.Error>) -> Swift.Void) -> some View where C : Swift.Collection, C.Element == Foundation.URL {
        self
    }
}
extension View {
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    nonisolated public func scrollPosition(_ position: Binding<ScrollPosition>, anchor: UnitPoint? = nil) -> some View {
        self
    }
}
extension View {
    @available(visionOS 2.0, *)
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(watchOS, unavailable)
    @available(tvOS, unavailable)
    nonisolated public func supportedVolumeViewpoints(_ viewpoints: SquareAzimuth.Set) -> some View {
        self
    }
}
@available(iOS, introduced: 14.0, deprecated: 100000.0, message: "Conform your document type to WritableDocument or Transferable instead.")
@available(macOS, introduced: 11.0, deprecated: 100000.0, message: "Conform your document type to WritableDocument or Transferable instead.")
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Conform your document type to WritableDocument or Transferable instead.")
extension View {
    nonisolated public func fileExporter<C>(isPresented: Binding<Swift.Bool>, documents: C, contentType: UniformTypeIdentifiers.UTType, onCompletion: @escaping (_ result: Swift.Result<[Foundation.URL], any Swift.Error>) -> Swift.Void) -> some View where C : Swift.Collection, C.Element : FileDocument {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func fileExporter<C, T>(isPresented: Binding<Swift.Bool>, items: C, contentTypes: [UniformTypeIdentifiers.UTType] = [], onCompletion: @escaping (Swift.Result<[Foundation.URL], any Swift.Error>) -> Swift.Void, onCancellation: @escaping () -> Swift.Void = { }) -> some View where C : Swift.Collection, T : CoreTransferable.Transferable, T == C.Element {
        self
    }
}
@available(iOS 17.0, macOS 14.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @available(iOS, introduced: 17.0, deprecated: 100000.0, message: "Conform your type to WritableDocument or Transferable instead.")
    @available(macOS, introduced: 14.0, deprecated: 100000.0, message: "Conform your type to WritableDocument or Transferable instead.")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Conform your type to WritableDocument or Transferable instead.")
    nonisolated public func fileExporter<C>(isPresented: Binding<Swift.Bool>, documents: C, contentTypes: [UniformTypeIdentifiers.UTType] = [], onCompletion: @escaping (Swift.Result<[Foundation.URL], any Swift.Error>) -> Swift.Void, onCancellation: @escaping () -> Swift.Void = {}) -> some View where C : Swift.Collection, C.Element : FileDocument {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func interactionActivityTrackingTag(_ tag: Swift.String) -> some View {
        self
    }
}
@available(iOS 16.4, macOS 13.3, tvOS 16.4, watchOS 9.4, *)
extension View {
    nonisolated public func presentationBackground<S>(_ style: S) -> some View where S : ShapeStyle {
        self
    }
}
@available(iOS 16.4, macOS 13.3, tvOS 16.4, watchOS 9.4, *)
extension View {
    nonisolated public func presentationBackground<V>(alignment: Alignment = .center, @ViewBuilder content: () -> V) -> some View where V : View {
        self
    }
}
extension View {
    @available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
    nonisolated public func renameAction(_ isFocused: FocusState<Swift.Bool>.Binding) -> some View {
        self
    }
}
@available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension View {
    nonisolated public func labelReservedIconWidth(_ value: CoreFoundation.CGFloat) -> some View {
        self
    }
}
@available(iOS 26.0, macOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension View {
    nonisolated public func labelIconToTitleSpacing(_ value: CoreFoundation.CGFloat) -> some View {
        self
    }
}
extension View {
    @available(iOS 27.0, visionOS 27.0, *)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    nonisolated public func toolbarOverflowMenu<C>(@ViewBuilder content: () -> C) -> some View where C : View {
        self
    }
}
@available(iOS 18.0, *)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
@available(visionOS, unavailable)
extension View {
    nonisolated public func defaultAdaptableTabBarPlacement(_ defaultPlacement: AdaptableTabBarPlacement = .automatic) -> some View {
        self
    }
}
@available(anyAppleOS 27.0, *)
extension View {
    nonisolated public func defaultTabBarPlacement(_ defaultPlacement: AdaptableTabBarPlacement) -> some View {
        self
    }
}
@available(iOS 27.0, macOS 26.0, visionOS 27.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func dragContainerSelection<ItemID>(_ selection: @autoclosure @escaping () -> Swift.Array<ItemID>, containerNamespace: Namespace.ID? = nil) -> some View where ItemID : Swift.Hashable, ItemID : Swift.Sendable {
        self
    }
}
@available(iOS 27.0, macOS 26.0, visionOS 27.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    @_disfavoredOverload nonisolated public func dragContainer<ItemID, Item, Data>(for itemType: Item.Type = Item.self, itemID: Swift.KeyPath<Item, ItemID>, in namespace: Namespace.ID? = nil, _ payload: @escaping (_ draggedItemID: ItemID) -> Data) -> some View where ItemID : Swift.Hashable, ItemID : Swift.Sendable, Item : CoreTransferable.Transferable, Item == Data.Element, Data : Swift.Collection {
        self
    }
}
@available(iOS 27.0, macOS 26.0, visionOS 27.0, *)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension View {
    nonisolated public func dragContainer<Item, Data>(for itemType: Item.Type = Item.self, in namespace: Namespace.ID? = nil, _ payload: @escaping (_ draggedItemIDs: Swift.Array<Item.ID>) -> Data) -> some View where Item : CoreTransferable.Transferable, Item : Swift.Identifiable, Item == Data.Element, Data : Swift.Collection, Item.ID : Swift.Sendable {
        self
    }
}

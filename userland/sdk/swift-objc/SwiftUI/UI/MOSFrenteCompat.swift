// mOS — compatibilidade do SwiftUI.framework, com as assinaturas do SwiftUI.swiftinterface do SDK (macOS 26):
//  - TableColumn com linhas NSObject ordenadas por SortDescriptor;
//  - a parte Core Data: o ambiente `managedObjectContext` (em Core/MOSFrenteCompatCore.swift), os property wrappers
//    `FetchRequest` e `SectionedFetchRequest` e as coleções `FetchedResults` e `SectionedFetchResults`.
// O upstream OpenSwiftUI não tem nada disso.
//
// Core Data: cada wrapper guarda uma referência (`_MOSBuscaCoreData`), que é observável (Observation). A caixa do
// grafo passa a ela o contexto do ambiente a cada atualização. A busca roda no contexto na primeira leitura e é
// refeita quando o contexto avisa mudança (NSManagedObjectContextObjectsDidChange ou DidSave, que o CoreData do mOS
// posta) ou quando o app troca o predicado ou a ordenação pela configuração. A view que leu os resultados é
// redesenhada nesses momentos, como no macOS. `animation:` e `transaction:` são guardados e não animam: a troca de
// resultados entra sem transição. Essa parte fica dentro de `#if canImport(CoreData)`: no build completo o SwiftUI
// pode compilar antes do overlay do CoreData.
public import Foundation
public import OpenSwiftUICore
@_spi(Private) import OpenSwiftUICore
import MOSBridge

// MARK: - TableColumn com linhas NSObject (SortDescriptor)
//
// As formas do SDK em que a linha é um NSObject e a ordenação é um SortDescriptor da linha: uma por tipo de valor
// (Bool, números, Date, UUID, String e os opcionais), com título LocalizedStringKey, StringProtocol ou Text. A
// ordenação é pela chave KVC do key path, como o SortDescriptor do macOS faz com NSObject (ver _mosSortDescriptorKVC).
// Gerado de x86_64-apple-macos.swiftinterface (extension TableColumn where RowValue: NSObject,
// Sort == SortDescriptor<RowValue>, Label == Text); as formas @export(implementation) do SDK ficam no app.

/// O SortDescriptor de uma coluna: o do NSSortDescriptor com a chave KVC do key path (a forma pública do Foundation
/// do mOS; as formas tipadas por key path dele são internas). Um key path sem chave KVC ordena pelo próprio objeto.
@available(macOS 12.0, *)
func _mosSortDescriptorKVC<R: NSObject, V>(_ k: KeyPath<R, V>) -> SortDescriptor<R> {
    let chave = k._kvcKeyPathString ?? "self"
    return SortDescriptor(NSSortDescriptor(key: chave, ascending: true), comparing: R.self)!
}

/// A de String: a mesma, pela chave KVC (o compare: do NSString); o String.StandardComparator do SDK não muda a
/// ordem aqui, porque o SortDescriptor vindo de NSSortDescriptor compara pelo compare: do valor.
@available(macOS 12.0, *)
func _mosSortDescriptor<R: NSObject, V>(_ k: KeyPath<R, V>, _ c: String.StandardComparator) -> SortDescriptor<R> {
    var d = _mosSortDescriptorKVC(k)
    d.order = c.order
    return d
}

@available(macOS 12.0, *)
extension TableColumn where RowValue: NSObject, Sort == SortDescriptor<RowValue>, Label == Text {
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Bool>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Bool>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Bool>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Bool?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Bool?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Bool?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Double>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Double>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Double>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Double?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Double?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Double?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Float>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Float>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Float>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Float?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Float?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Float?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int8>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int8>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int8>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int8?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int8?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int8?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int16>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int16>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int16>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int16?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int16?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int16?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int32>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int32>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int32>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int32?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int32?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int32?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int64>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int64>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int64>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int64?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int64?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int64?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Int?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Int?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Int?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt8>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt8>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt8>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt8?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt8?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt8?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt16>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt16>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt16>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt16?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt16?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt16?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt32>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt32>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt32>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt32?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt32?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt32?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt64>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt64>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt64>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt64?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt64?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt64?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UInt?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UInt?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UInt?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Date>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Date>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Date>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, Date?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, Date?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, Date?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UUID>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UUID>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UUID>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, UUID?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, UUID?>, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptorKVC(value), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, UUID?>, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptorKVC(value), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String?>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, String?>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) where S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, String?>, comparator: String.StandardComparator = .localizedStandard, @ViewBuilder content: @escaping (RowValue) -> Content) {
        self.init(label: text, comparator: _mosSortDescriptor(value, comparator), content: content)
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard) where Content == Text {
        self.init(label: Text(titleKey), comparator: _mosSortDescriptor(value, comparator), content: { Text(verbatim: $0[keyPath: value]) })
    }
    @_disfavoredOverload nonisolated public init<S>(_ title: S, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard) where Content == Text, S : StringProtocol {
        self.init(label: Text(title), comparator: _mosSortDescriptor(value, comparator), content: { Text(verbatim: $0[keyPath: value]) })
    }
    @available(iOS 16.6, macOS 13.5, *)
    nonisolated public init(_ text: Text, value: KeyPath<RowValue, String>, comparator: String.StandardComparator = .localizedStandard) where Content == Text {
        self.init(label: text, comparator: _mosSortDescriptor(value, comparator), content: { Text(verbatim: $0[keyPath: value]) })
    }

}

#if canImport(CoreData)
public import CoreData
import Observation
import OpenAttributeGraphShims

// MARK: - managedObjectContext
//
// O `EnvironmentValues.managedObjectContext` e o contexto padrão ficam em Core/MOSFrenteCompatCore.swift: o
// EnvironmentValues é do módulo Core, e um membro declarado neste módulo ganharia o contexto de extensão (AAE) no nome
// mangled, que a Apple não tem.

// MARK: - a busca observável

/// O estado de um FetchRequest ou SectionedFetchRequest: o pedido, o contexto do ambiente e o último resultado.
final class _MOSBuscaCoreData<Result: NSFetchRequestResult>: Observation.Observable {
    private let registrar = ObservationRegistrar()
    let pedido: NSFetchRequest<Result>
    let animacao: Animation?
    private(set) var contexto: NSManagedObjectContext?
    private var cache: [Result]?
    private var avisos: [NSObjectProtocol] = []

    init(pedido: NSFetchRequest<Result>, animacao: Animation?) {
        self.pedido = pedido
        self.animacao = animacao
    }

    deinit { for a in avisos { NotificationCenter.default.removeObserver(a) } }

    /// Troca o contexto (vindo do ambiente). Devolve true se mudou.
    func usar(_ c: NSManagedObjectContext) -> Bool {
        if contexto === c { return false }
        for a in avisos { NotificationCenter.default.removeObserver(a) }
        contexto = c
        // NSManagedObjectContextObjectsDidChangeNotification e NSManagedObjectContextDidSaveNotification
        let nomes = ["NSObjectsChangedInManagingContextNotification", "NSManagingContextDidSaveChangesNotification"]
        avisos = nomes.map { nome in
            NotificationCenter.default.addObserver(forName: Notification.Name(rawValue: nome), object: c, queue: nil) {
                [weak self] _ in self?.invalidar()
            }
        }
        invalidar()
        return true
    }

    func invalidar() {
        registrar.withMutation(of: self, keyPath: \.resultados) { cache = nil }
    }

    var resultados: [Result] {
        registrar.access(self, keyPath: \.resultados)
        if let cache { return cache }
        let c = contexto ?? _MOSContextoCoreData.padrao
        let lista = (try? c.__fetch(unsafeDowncast(pedido, to: NSFetchRequest<NSFetchRequestResult>.self))) ?? nil
        let r = (lista as? [Any] ?? []).compactMap { $0 as? Result }
        cache = r
        return r
    }

    var nsSortDescriptors: [NSSortDescriptor] {
        get { (pedido.sortDescriptors as? [NSSortDescriptor]) ?? [] }
        set { pedido.sortDescriptors = newValue as NSArray as? [NSSortDescriptor]; invalidar() }
    }

    var nsPredicate: NSPredicate? {
        get { pedido.predicate }
        set { pedido.predicate = newValue; invalidar() }
    }
}

/// O nome da entidade de uma subclasse de NSManagedObject: o nome da classe, sem o módulo (o padrão do Xcode).
func _mosNomeDaEntidade(_ t: AnyClass) -> String {
    let n = String(reflecting: t)
    if let ponto = n.lastIndex(of: ".") { return String(n[n.index(after: ponto)...]) }
    return n
}

func _mosPedido<R: NSFetchRequestResult>(_ entidade: String, _ ordem: [NSSortDescriptor], _ predicado: NSPredicate?)
    -> NSFetchRequest<R> {
    let p = NSFetchRequest<R>(entityName: entidade)
    p.sortDescriptors = ordem
    p.predicate = predicado
    return p
}

/// O NSSortDescriptor de um SortDescriptor Swift (a chave KVC do key path e o sentido).
@available(macOS 12.0, *)
func _mosNSSort<C>(_ d: SortDescriptor<C>) -> NSSortDescriptor? {
    guard let k = d.keyPath?._kvcKeyPathString else { return nil }
    return NSSortDescriptor(key: k, ascending: d.order == .forward)
}

@available(macOS 12.0, *)
func _mosSortDescriptors<C: NSObject>(_ ns: [NSSortDescriptor], _ t: C.Type) -> [SortDescriptor<C>] {
    ns.compactMap { SortDescriptor($0, comparing: t) }
}

/// Caixa do grafo: a cada atualização, passa o contexto do ambiente para a busca.
private struct _MOSBuscaCoreDataBox<Result: NSFetchRequestResult, P: DynamicProperty>: DynamicPropertyBox {
    @Attribute var environment: EnvironmentValues
    let busca: (P) -> _MOSBuscaCoreData<Result>

    typealias Property = P

    mutating func update(property: inout P, phase _: ViewPhase) -> Bool {
        busca(property).usar(environment.managedObjectContext)
    }
}

// MARK: - FetchedResults

@available(macOS 10.15, *)
public struct FetchedResults<Result>: RandomAccessCollection where Result: NSFetchRequestResult {
    let busca: _MOSBuscaCoreData<Result>
    let lista: [Result]

    init(_ busca: _MOSBuscaCoreData<Result>) {
        self.busca = busca
        lista = busca.resultados
    }

    @available(macOS 12.0, *)
    public var nsSortDescriptors: [NSSortDescriptor] {
        get { busca.nsSortDescriptors }
        nonmutating set { busca.nsSortDescriptors = newValue }
    }

    @available(macOS 12.0, *)
    public var nsPredicate: NSPredicate? {
        get { busca.nsPredicate }
        nonmutating set { busca.nsPredicate = newValue }
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { lista.count }
    public subscript(position: Int) -> Result { lista[position] }

    public typealias Element = Result
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<FetchedResults<Result>>
    public typealias SubSequence = Slice<FetchedResults<Result>>
}

@available(macOS 12.0, *)
extension FetchedResults where Result: NSManagedObject {
    public var sortDescriptors: [SortDescriptor<Result>] {
        get { _mosSortDescriptors(busca.nsSortDescriptors, Result.self) }
        nonmutating set { busca.nsSortDescriptors = newValue.compactMap(_mosNSSort) }
    }
}

// MARK: - FetchRequest

@available(macOS 10.15, *)
@propertyWrapper
public struct FetchRequest<Result> where Result: NSFetchRequestResult {
    let busca: _MOSBuscaCoreData<Result>

    init(_pedido: NSFetchRequest<Result>, animation: Animation?) {
        busca = _MOSBuscaCoreData(pedido: _pedido, animacao: animation)
    }

    public var wrappedValue: FetchedResults<Result> { FetchedResults(busca) }

    @available(macOS 12.0, *)
    public struct Configuration {
        public var nsSortDescriptors: [NSSortDescriptor]
        public var nsPredicate: NSPredicate?
    }

    @available(macOS 12.0, *)
    public var projectedValue: Binding<FetchRequest<Result>.Configuration> {
        let b = busca
        return Binding(get: { Configuration(nsSortDescriptors: b.nsSortDescriptors, nsPredicate: b.nsPredicate) },
                       set: { c in
                           b.pedido.sortDescriptors = c.nsSortDescriptors
                           b.pedido.predicate = c.nsPredicate
                           b.invalidar()
                       })
    }
}

@available(macOS 10.15, *)
extension FetchRequest: DynamicProperty {
    public mutating func update() {}

    @available(macOS 12.0, *)
    public static var _propertyBehaviors: UInt32 { 0 }

    public static func _makeProperty<V>(in buffer: inout _DynamicPropertyBuffer, container: _GraphValue<V>,
                                        fieldOffset: Int, inputs: inout _GraphInputs) {
        buffer.append(_MOSBuscaCoreDataBox<Result, FetchRequest<Result>>(environment: inputs.environment, busca: { $0.busca }),
                      fieldOffset: fieldOffset)
    }
}

@available(macOS 10.15, *)
extension FetchRequest {
    public init(entity: NSEntityDescription, sortDescriptors: [NSSortDescriptor], predicate: NSPredicate? = nil,
                animation: Animation? = nil) {
        let nome = entity.name.map { $0 as String } ?? ""
        self.init(_pedido: _mosPedido(nome, sortDescriptors, predicate), animation: animation)
    }

    public init(fetchRequest: NSFetchRequest<Result>, animation: Animation? = nil) {
        self.init(_pedido: fetchRequest, animation: animation)
    }

    public init(fetchRequest: NSFetchRequest<Result>, transaction: Transaction) {
        self.init(_pedido: fetchRequest, animation: transaction.animation)
    }
}

@available(macOS 10.15, *)
extension FetchRequest where Result: NSManagedObject {
    public init(sortDescriptors: [NSSortDescriptor], predicate: NSPredicate? = nil, animation: Animation? = nil) {
        self.init(_pedido: _mosPedido(_mosNomeDaEntidade(Result.self), sortDescriptors, predicate), animation: animation)
    }
}

@available(macOS 12.0, *)
extension FetchRequest where Result: NSManagedObject {
    @_disfavoredOverload
    public init(sortDescriptors: [SortDescriptor<Result>], predicate: NSPredicate? = nil, animation: Animation? = nil) {
        self.init(sortDescriptors: sortDescriptors.compactMap(_mosNSSort), predicate: predicate, animation: animation)
    }
}

@available(macOS 12.0, *)
extension FetchRequest.Configuration where Result: NSManagedObject {
    public var sortDescriptors: [SortDescriptor<Result>] {
        get { _mosSortDescriptors(nsSortDescriptors, Result.self) }
        set { nsSortDescriptors = newValue.compactMap(_mosNSSort) }
    }
}

// MARK: - SectionedFetchResults

@available(macOS 12.0, *)
public struct SectionedFetchResults<SectionIdentifier, Result>: RandomAccessCollection
    where SectionIdentifier: Hashable, Result: NSFetchRequestResult {

    public struct Section: Identifiable, RandomAccessCollection {
        let itens: [Result]
        public let id: SectionIdentifier

        public var startIndex: Int { 0 }
        public var endIndex: Int { itens.count }
        public subscript(position: Int) -> Result { itens[position] }

        public typealias Element = Result
        public typealias Index = Int
        public typealias Indices = Range<Int>
        public typealias Iterator = IndexingIterator<Section>
        public typealias SubSequence = Slice<Section>
        public typealias ID = SectionIdentifier
    }

    let busca: _MOSBuscaCoreData<Result>
    let chave: _MOSChaveDeSecao<SectionIdentifier, Result>
    let secoes: [Section]

    init(_ busca: _MOSBuscaCoreData<Result>, _ chave: _MOSChaveDeSecao<SectionIdentifier, Result>) {
        self.busca = busca
        self.chave = chave
        // as seções seguem a ordem dos resultados: um item novo abre seção quando o identificador muda (no macOS a
        // ordenação do pedido deve começar pelo identificador da seção, e o agrupamento é o mesmo)
        var out: [Section] = []
        var atual: [Result] = []
        var id: SectionIdentifier?
        for r in busca.resultados {
            let s = r[keyPath: chave.caminho]
            if let i = id, i != s {
                out.append(Section(itens: atual, id: i))
                atual = []
            }
            id = s
            atual.append(r)
        }
        if let i = id { out.append(Section(itens: atual, id: i)) }
        secoes = out
    }

    public var nsSortDescriptors: [NSSortDescriptor] {
        get { busca.nsSortDescriptors }
        nonmutating set { busca.nsSortDescriptors = newValue }
    }

    public var nsPredicate: NSPredicate? {
        get { busca.nsPredicate }
        nonmutating set { busca.nsPredicate = newValue }
    }

    public var sectionIdentifier: KeyPath<Result, SectionIdentifier> {
        get { chave.caminho }
        nonmutating set { chave.caminho = newValue; busca.invalidar() }
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { secoes.count }
    public subscript(position: Int) -> SectionedFetchResults<SectionIdentifier, Result>.Section { secoes[position] }

    public typealias Element = Section
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<SectionedFetchResults<SectionIdentifier, Result>>
    public typealias SubSequence = Slice<SectionedFetchResults<SectionIdentifier, Result>>
}

/// O identificador de seção de um SectionedFetchRequest (trocável pela configuração).
final class _MOSChaveDeSecao<SectionIdentifier, Result> {
    var caminho: KeyPath<Result, SectionIdentifier>
    init(_ c: KeyPath<Result, SectionIdentifier>) { caminho = c }
}

@available(macOS 12.0, *)
extension SectionedFetchResults where Result: NSManagedObject {
    public var sortDescriptors: [SortDescriptor<Result>] {
        get { _mosSortDescriptors(busca.nsSortDescriptors, Result.self) }
        nonmutating set { busca.nsSortDescriptors = newValue.compactMap(_mosNSSort) }
    }
}

// MARK: - SectionedFetchRequest

@available(macOS 12.0, *)
@propertyWrapper
public struct SectionedFetchRequest<SectionIdentifier, Result>
    where SectionIdentifier: Hashable, Result: NSFetchRequestResult {
    let busca: _MOSBuscaCoreData<Result>
    let chave: _MOSChaveDeSecao<SectionIdentifier, Result>

    init(_pedido: NSFetchRequest<Result>, secao: KeyPath<Result, SectionIdentifier>, animation: Animation?) {
        busca = _MOSBuscaCoreData(pedido: _pedido, animacao: animation)
        chave = _MOSChaveDeSecao(secao)
    }

    public var wrappedValue: SectionedFetchResults<SectionIdentifier, Result> { SectionedFetchResults(busca, chave) }

    public struct Configuration {
        public var sectionIdentifier: KeyPath<Result, SectionIdentifier>
        public var nsSortDescriptors: [NSSortDescriptor]
        public var nsPredicate: NSPredicate?
    }

    public var projectedValue: Binding<SectionedFetchRequest<SectionIdentifier, Result>.Configuration> {
        let b = busca, k = chave
        return Binding(get: { Configuration(sectionIdentifier: k.caminho, nsSortDescriptors: b.nsSortDescriptors,
                                            nsPredicate: b.nsPredicate) },
                       set: { c in
                           k.caminho = c.sectionIdentifier
                           b.pedido.sortDescriptors = c.nsSortDescriptors
                           b.pedido.predicate = c.nsPredicate
                           b.invalidar()
                       })
    }
}

@available(macOS 12.0, *)
extension SectionedFetchRequest: DynamicProperty {
    public func update() {}

    public static var _propertyBehaviors: UInt32 { 0 }

    public static func _makeProperty<V>(in buffer: inout _DynamicPropertyBuffer, container: _GraphValue<V>,
                                        fieldOffset: Int, inputs: inout _GraphInputs) {
        buffer.append(_MOSBuscaCoreDataBox<Result, SectionedFetchRequest<SectionIdentifier, Result>>(
                          environment: inputs.environment, busca: { $0.busca }),
                      fieldOffset: fieldOffset)
    }
}

@available(macOS 12.0, *)
extension SectionedFetchRequest {
    public init(entity: NSEntityDescription, sectionIdentifier: KeyPath<Result, SectionIdentifier>,
                sortDescriptors: [NSSortDescriptor], predicate: NSPredicate? = nil, animation: Animation? = nil) {
        let nome = entity.name.map { $0 as String } ?? ""
        self.init(_pedido: _mosPedido(nome, sortDescriptors, predicate), secao: sectionIdentifier, animation: animation)
    }

    public init(fetchRequest: NSFetchRequest<Result>, sectionIdentifier: KeyPath<Result, SectionIdentifier>,
                animation: Animation? = nil) {
        self.init(_pedido: fetchRequest, secao: sectionIdentifier, animation: animation)
    }

    public init(fetchRequest: NSFetchRequest<Result>, sectionIdentifier: KeyPath<Result, SectionIdentifier>,
                transaction: Transaction) {
        self.init(_pedido: fetchRequest, secao: sectionIdentifier, animation: transaction.animation)
    }
}

@available(macOS 12.0, *)
extension SectionedFetchRequest where Result: NSManagedObject {
    public init(sectionIdentifier: KeyPath<Result, SectionIdentifier>, sortDescriptors: [NSSortDescriptor],
                predicate: NSPredicate? = nil, animation: Animation? = nil) {
        self.init(_pedido: _mosPedido(_mosNomeDaEntidade(Result.self), sortDescriptors, predicate),
                  secao: sectionIdentifier, animation: animation)
    }

    @_disfavoredOverload
    public init(sectionIdentifier: KeyPath<Result, SectionIdentifier>, sortDescriptors: [SortDescriptor<Result>],
                predicate: NSPredicate? = nil, animation: Animation? = nil) {
        self.init(sectionIdentifier: sectionIdentifier, sortDescriptors: sortDescriptors.compactMap(_mosNSSort),
                  predicate: predicate, animation: animation)
    }
}

@available(macOS 12.0, *)
extension SectionedFetchRequest.Configuration where Result: NSManagedObject {
    public var sortDescriptors: [SortDescriptor<Result>] {
        get { _mosSortDescriptors(nsSortDescriptors, Result.self) }
        set { nsSortDescriptors = newValue.compactMap(_mosNSSort) }
    }
}
#endif

// MARK: - Documentos: DocumentGroup, ReferenceFileDocument, NewDocumentAction/Button, RenameAction
//
// A cena de documentos do macOS sobre a cena de janela do mOS. O mOS abre uma janela por app (UI/MOSApp.swift), então
// o DocumentGroup abre essa janela com um documento novo, guardado em memória (FileDocument por valor, num @State;
// ReferenceFileDocument por referência, num @StateObject), e entrega ao editor a configuração do documento. A ação
// newDocument do ambiente troca o documento da janela por um novo do mesmo tipo (no macOS seria uma janela nova).
// Fica de fora, por limite do mOS e não desta camada: abrir e salvar pelo menu Arquivo (os comandos não entram no
// menu) e escolher arquivo pelo painel (o NSOpenPanel do mOS responde Cancelar). Por isso `DocumentGroup(viewing:)`
// abre a janela sem documento, com uma mensagem, e o `fileURL` é sempre nil. As formas do macOS 27 (protocolos
// Document/ReadableDocument e URLDocumentConfiguration na cena) e as telas de abertura do iOS
// (DocumentLaunchView/DocumentGroupLaunchScene, indisponíveis no macOS) não estão aqui.

#if OPENSWIFTUI_OPENCOMBINE
public import OpenCombine
#else
public import Combine
#endif
public import UniformTypeIdentifiers
public import AppKit
public import Observation

/// Um documento guardado por referência (uma classe observável), salvo a partir de um instantâneo.
@available(macOS 11.0, *)
@preconcurrency public protocol ReferenceFileDocument: ObservableObject, Sendable {
    associatedtype Snapshot
    static var readableContentTypes: [UTType] { get }
    static var writableContentTypes: [UTType] { get }
    init(configuration: Self.ReadConfiguration) throws
    typealias ReadConfiguration = FileDocumentReadConfiguration
    func snapshot(contentType: UTType) throws -> Self.Snapshot
    func fileWrapper(snapshot: Self.Snapshot, configuration: Self.WriteConfiguration) throws -> FileWrapper
    typealias WriteConfiguration = FileDocumentWriteConfiguration
}

@available(macOS 11.0, *)
extension ReferenceFileDocument {
    public static var writableContentTypes: [UTType] { readableContentTypes }
}

/// O documento por referência aberto numa cena de documento.
@available(macOS 11.0, *)
@MainActor @preconcurrency public struct ReferenceFileDocumentConfiguration<Document> where Document: ReferenceFileDocument {
    @ObservedObject public var document: Document
    public var fileURL: URL?
    public var isEditable: Bool

    init(document: Document, fileURL: URL?, isEditable: Bool) {
        self.document = document
        self.fileURL = fileURL
        self.isEditable = isEditable
    }
}

@available(macOS 15.0, *)
extension FileDocumentConfiguration {
    /// A origem do documento novo. Os documentos do mOS nascem do `newDocument` da cena: sem origem.
    public var creationSource: DocumentCreationSource? { nil }
}

/// O que o editor sabe do documento da cena: se dá para editar e a URL.
@available(macOS 15.0, *)
public struct DocumentConfiguration {
    let _editavel: Bool
    let _url: URL?
    public var isEditable: Bool { _editavel }
    public var fileURL: URL? { _url }
}

/// A ação de criar um documento novo na cena de documentos.
@available(macOS 13.0, *)
@preconcurrency @MainActor public struct NewDocumentAction {
    /// Recebe o documento novo (nil: o da própria cena). Devolve se a cena aceitou.
    var _criar: (@MainActor (Any?) -> Void)?

    @preconcurrency @MainActor public func callAsFunction<D>(_ newDocument: @autoclosure @escaping @Sendable () -> D)
        where D: FileDocument {
        _criar?(newDocument())
    }

    @preconcurrency @MainActor public func callAsFunction<D>(_ newDocument: @escaping @Sendable () -> D)
        where D: ReferenceFileDocument {
        _criar?(newDocument())
    }

    @available(macOS 15.0, *)
    @preconcurrency @MainActor public func callAsFunction(contentType: UTType) {
        _criar?(nil)
    }
}

@available(macOS 13.0, *)
extension NewDocumentAction: Sendable {}

/// Renomeia o documento ou o item em foco (o "Renomear…" do menu do título).
@available(macOS 13.0, *)
public struct RenameAction {
    var _acao: () -> Void
    public func callAsFunction() { _acao() }
}

private struct _MOSNovoDocumentoKey: EnvironmentKey {
    static var defaultValue: NewDocumentAction { NewDocumentAction(_criar: nil) }
}
private struct _MOSConfigDocumentoKey: EnvironmentKey {
    static var defaultValue: DocumentConfiguration? { nil }
}
private struct _MOSRenomearKey: EnvironmentKey {
    static var defaultValue: RenameAction? { nil }
}

@available(macOS 13.0, *)
extension EnvironmentValues {
    public var newDocument: NewDocumentAction { self[_MOSNovoDocumentoKey.self] }
    var _mosNewDocument: NewDocumentAction {
        get { self[_MOSNovoDocumentoKey.self] }
        set { self[_MOSNovoDocumentoKey.self] = newValue }
    }
    public var rename: RenameAction? { self[_MOSRenomearKey.self] }
    var _mosRename: RenameAction? {
        get { self[_MOSRenomearKey.self] }
        set { self[_MOSRenomearKey.self] = newValue }
    }
}

@available(macOS 15.0, *)
extension EnvironmentValues {
    public var documentConfiguration: DocumentConfiguration? { self[_MOSConfigDocumentoKey.self] }
    var _mosDocumentConfiguration: DocumentConfiguration? {
        get { self[_MOSConfigDocumentoKey.self] }
        set { self[_MOSConfigDocumentoKey.self] = newValue }
    }
}

@available(macOS 13.0, *)
extension View {
    /// A ação de renomear dada ao ambiente das views de dentro (o `rename` do ambiente). A forma com FocusState
    /// já existe em Abi/MOSAbiFatia1.swift.
    nonisolated public func renameAction(_ action: @escaping () -> Void) -> some View {
        environment(\._mosRename, RenameAction(_acao: action))
    }
}

// MARK: hospedeiros do documento

private struct _MOSDocumentoValor<D: FileDocument, C: View>: View {
    @State var documento: D
    let novo: @Sendable () -> D
    let editor: (FileDocumentConfiguration<D>) -> C

    var body: some View {
        editor(FileDocumentConfiguration(document: $documento, fileURL: nil, isEditable: true))
            .environment(\._mosDocumentConfiguration, DocumentConfiguration(_editavel: true, _url: nil))
            .environment(\._mosNewDocument, NewDocumentAction(_criar: { d in
                documento = (d as? D) ?? novo()
            }))
    }
}

private struct _MOSDocumentoReferencia<D: ReferenceFileDocument, C: View>: View {
    @StateObject var documento: D
    @State var trocado: D?
    let novo: @Sendable () -> D
    let editor: (ReferenceFileDocumentConfiguration<D>) -> C

    var body: some View {
        editor(ReferenceFileDocumentConfiguration(document: trocado ?? documento, fileURL: nil, isEditable: true))
            .environment(\._mosDocumentConfiguration, DocumentConfiguration(_editavel: true, _url: nil))
            .environment(\._mosNewDocument, NewDocumentAction(_criar: { d in
                trocado = (d as? D) ?? novo()
            }))
    }
}

private struct _MOSSemDocumento: View {
    var body: some View {
        Text("Nenhum documento aberto.")
            .foregroundStyle(.secondary)
            .frame(minWidth: 320, maxWidth: .infinity, minHeight: 200, maxHeight: .infinity)
    }
}

/// A cena de um app de documentos.
@available(macOS 11.0, *)
nonisolated public struct DocumentGroup<Document, Content>: Scene where Content: View {
    var _conteudo: AnyView

    public var body: some Scene {
        WindowSceneList(
            configuration: WindowSceneConfiguration(
                attributes: WindowGroupConfigurationAttributes(),
                mainContent: _conteudo,
                title: nil,
                presentationDataType: nil,
                decoder: nil
            ),
            id: nil,
            contentType: Content.self
        )
    }
}

@available(macOS 11.0, *)
extension DocumentGroup where Document: FileDocument {
    @preconcurrency nonisolated public init(newDocument: @autoclosure @escaping @Sendable () -> Document,
                                            @ViewBuilder editor: @escaping (FileDocumentConfiguration<Document>) -> Content) {
        let novo = newDocument
        _conteudo = AnyView(_MOSDocumentoValor(documento: novo(), novo: novo, editor: editor))
    }

    nonisolated public init(viewing documentType: Document.Type,
                            @ViewBuilder viewer: @escaping (FileDocumentConfiguration<Document>) -> Content) {
        _conteudo = AnyView(_MOSSemDocumento())
    }
}

@available(macOS 11.0, *)
extension DocumentGroup where Document: ReferenceFileDocument {
    @preconcurrency nonisolated public init(newDocument: @escaping @Sendable () -> Document,
                                            @ViewBuilder editor: @escaping (ReferenceFileDocumentConfiguration<Document>) -> Content) {
        _conteudo = AnyView(_MOSDocumentoReferencia(documento: newDocument(), novo: newDocument, editor: editor))
    }

    nonisolated public init(viewing documentType: Document.Type,
                            @ViewBuilder viewer: @escaping (ReferenceFileDocumentConfiguration<Document>) -> Content) {
        _conteudo = AnyView(_MOSSemDocumento())
    }
}

// MARK: NewDocumentButton

/// O rótulo padrão do botão de documento novo.
@available(macOS 15.0, *)
@MainActor @preconcurrency public struct DefaultNewDocumentButtonLabel: View {
    @MainActor @preconcurrency public var body: some View {
        Label("Novo documento", systemImage: "doc.badge.plus")
    }
}

/// Um botão que cria um documento novo na cena de documentos.
@available(macOS 15.0, *)
nonisolated public struct NewDocumentButton<Label>: View where Label: View {
    var _rotulo: Label
    /// Prepara o documento (nil: o da cena) antes de criá-lo.
    var _preparar: @Sendable () async throws -> Any?

    @Environment(\.newDocument) private var _novo

    public var body: some View {
        let preparar = _preparar
        let novo = _novo
        return Button {
            Task { @MainActor in
                guard let d = try? await preparar() else { novo._criar?(nil); return }
                novo._criar?(d)
            }
        } label: { _rotulo }
    }
}

@available(macOS 15.0, *)
extension NewDocumentButton where Label == Text {
    static func _texto(_ t: Text?) -> Text { t ?? Text("Novo documento") }

    nonisolated public init(_ label: Text? = nil, contentType: UTType? = nil) {
        self.init(_rotulo: Self._texto(label), _preparar: { nil })
    }
    nonisolated public init(_ title: LocalizedStringKey, contentType: UTType? = nil) {
        self.init(_rotulo: Text(title), _preparar: { nil })
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, contentType: UTType? = nil) {
        self.init(_rotulo: Text(title), _preparar: { nil })
    }

    nonisolated public init<D>(_ label: Text? = nil, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: FileDocument {
        nonisolated(unsafe) let p = prepareDocument
        self.init(_rotulo: Self._texto(label), _preparar: { try await p() })
    }
    nonisolated public init<D>(_ title: LocalizedStringKey, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: FileDocument {
        self.init(Text(title), for: documentType, contentType: contentType, prepareDocument: prepareDocument)
    }
    @_disfavoredOverload
    nonisolated public init<D>(_ title: some StringProtocol, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: FileDocument {
        self.init(Text(title), for: documentType, contentType: contentType, prepareDocument: prepareDocument)
    }

    nonisolated public init<D>(_ label: Text? = nil, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: ReferenceFileDocument {
        nonisolated(unsafe) let p = prepareDocument
        self.init(_rotulo: Self._texto(label), _preparar: { try await p() })
    }
    nonisolated public init<D>(_ title: LocalizedStringKey, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: ReferenceFileDocument {
        self.init(Text(title), for: documentType, contentType: contentType, prepareDocument: prepareDocument)
    }
    @_disfavoredOverload
    nonisolated public init<D>(_ title: some StringProtocol, for documentType: D.Type = D.self, contentType: UTType? = nil,
                               prepareDocument: @escaping () async throws -> D? = { nil }) where D: ReferenceFileDocument {
        self.init(Text(title), for: documentType, contentType: contentType, prepareDocument: prepareDocument)
    }

    /// Com URL preparada: o mOS não abre documento de arquivo na cena (ver o topo), cria o da cena.
    nonisolated public init(_ label: Text? = nil, contentType: UTType,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        nonisolated(unsafe) let p = prepareDocumentURL
        self.init(_rotulo: Self._texto(label), _preparar: { _ = try await p(); return nil })
    }
    nonisolated public init(_ title: LocalizedStringKey, contentType: UTType,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(Text(title), contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }
    @_disfavoredOverload
    nonisolated public init(_ title: some StringProtocol, contentType: UTType,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(Text(title), contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }

    // com a origem do documento (macOS 26): a origem não muda o documento criado no mOS
    nonisolated public init(_ label: Text? = nil, contentType: UTType? = nil, source: DocumentCreationSource) {
        self.init(label, contentType: contentType)
    }
    nonisolated public init(_ title: LocalizedStringKey, contentType: UTType? = nil, source: DocumentCreationSource) {
        self.init(Text(title), contentType: contentType)
    }
    @_disfavoredOverload
    nonisolated public init(_ title: some StringProtocol, contentType: UTType? = nil, source: DocumentCreationSource) {
        self.init(Text(title), contentType: contentType)
    }
    @_disfavoredOverload
    nonisolated public init(_ title: LocalizedStringResource, contentType: UTType? = nil, source: DocumentCreationSource) {
        self.init(Text(title), contentType: contentType)
    }
    nonisolated public init(_ label: Text? = nil, contentType: UTType, source: DocumentCreationSource,
                            _ prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(label, contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }
    nonisolated public init(_ title: LocalizedStringKey, contentType: UTType, source: DocumentCreationSource,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(Text(title), contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }
    @_disfavoredOverload
    nonisolated public init(_ title: some StringProtocol, contentType: UTType, source: DocumentCreationSource,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(Text(title), contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }
    @_disfavoredOverload
    nonisolated public init(_ title: LocalizedStringResource, contentType: UTType, source: DocumentCreationSource,
                            prepareDocumentURL: @escaping () async throws -> URL? = { nil }) {
        self.init(Text(title), contentType: contentType, prepareDocumentURL: prepareDocumentURL)
    }
}

// MARK: URLDocumentConfiguration (macOS 27)

/// A URL e a data de modificação do documento de arquivo de uma cena de documentos.
@available(macOS 27.0, *)
@MainActor final public class URLDocumentConfiguration: Observation.Observable {
    private let _registro = ObservationRegistrar()
    private var _url: URL?
    private var _data: Date?
    private let _origem: DocumentCreationSource?

    init(fileURL: URL?, creationSource: DocumentCreationSource? = nil) {
        _url = fileURL
        _origem = creationSource
    }

    @MainActor final public var fileURL: URL? {
        get { _registro.access(self, keyPath: \.fileURL); return _url }
        set { _registro.withMutation(of: self, keyPath: \.fileURL) { _url = newValue } }
    }
    @MainActor final public var lastContentModificationDate: Date? {
        get { _registro.access(self, keyPath: \.lastContentModificationDate); return _data }
        set { _registro.withMutation(of: self, keyPath: \.lastContentModificationDate) { _data = newValue } }
    }
    @MainActor final public var creationSource: DocumentCreationSource? { _origem }
    // makeFileCoordinator() fica de fora: o NSFileCoordinator existe no runtime (libsystem/foundation_more.c), mas
    // ainda não no módulo Foundation do Swift do mOS.
}

@available(macOS 27.0, *)
extension URLDocumentConfiguration: CustomStringConvertible {
    nonisolated final public var description: String {
        MainActor.assumeIsolated { "URLDocumentConfiguration(\(fileURL?.path ?? "sem URL"))" }
    }
}

@available(macOS 27.0, *)
extension URLDocumentConfiguration: Hashable {
    nonisolated final public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
}

@available(macOS 27.0, *)
extension URLDocumentConfiguration: Equatable {
    nonisolated public static func == (lhs: URLDocumentConfiguration, rhs: URLDocumentConfiguration) -> Bool { lhs === rhs }
}

@available(macOS 27.0, *)
extension URLDocumentConfiguration: @unchecked Sendable {}

// MARK: - Telas de abertura de documentos (DocumentLaunchView, DocumentGroupLaunchScene)
//
// No SDK são do iOS (macOS indisponível), mas o SwiftUI do macOS exporta os nomes. Aqui são uma tela de verdade:
// o fundo (a view ou o estilo dado), os acessórios de fundo e de frente com a geometria da tela e, no meio, o título
// e as ações (por padrão o botão de documento novo). `onDocumentOpen` fica guardado e não é chamado: escolher um
// documento existente pede o painel de abrir, que no mOS ainda responde Cancelar (ver os documentos acima).

/// A geometria da tela de abertura, para posicionar os acessórios.
@available(macOS 15.0, *)
public struct DocumentLaunchGeometryProxy {
    public var frame: CGRect
    public var titleViewFrame: CGRect
}

struct _MOSTelaDeAbertura: View {
    var titulo: Text?
    var acoes: AnyView
    var fundo: AnyView
    var acessorioFundo: ((DocumentLaunchGeometryProxy) -> AnyView)?
    var acessorioFrente: ((DocumentLaunchGeometryProxy) -> AnyView)?

    var body: some View {
        GeometryReader { g in
            let quadro = CGRect(origin: .zero, size: g.size)
            let tituloQuadro = CGRect(x: 0, y: g.size.height * 0.3, width: g.size.width, height: 44)
            let proxy = DocumentLaunchGeometryProxy(frame: quadro, titleViewFrame: tituloQuadro)
            ZStack {
                fundo
                if let acessorioFundo { acessorioFundo(proxy) }
                VStack(spacing: 16) {
                    if let titulo { titulo.font(.largeTitle).bold() }
                    acoes
                }
                if let acessorioFrente { acessorioFrente(proxy) }
            }
            .frame(width: g.size.width, height: g.size.height)
        }
        .frame(minWidth: 400, minHeight: 300)
    }
}

/// As ações padrão da tela de abertura: o botão de documento novo.
@available(macOS 15.0, *)
nonisolated public struct DefaultDocumentGroupLaunchActions: View {
    nonisolated public init() {}
    public var body: some View { NewDocumentButton() }
}

/// A tela de abertura de um app de documentos, como view.
@available(macOS 15.0, *)
nonisolated public struct DocumentLaunchView<Actions, DocumentView>: View where Actions: View, DocumentView: View {
    var _tela: _MOSTelaDeAbertura
    var _aoAbrir: (URL) -> DocumentView
    var _tipos: [UTType]
    public var body: some View { _tela }
}

/// A tela de abertura de um app de documentos, como cena (a janela do app mostra a tela).
@available(macOS 15.0, *)
nonisolated public struct DocumentGroupLaunchScene<Actions>: Scene where Actions: View {
    var _vista: _MOSTelaDeAbertura
    public var body: some Scene {
        WindowSceneList(
            configuration: WindowSceneConfiguration(
                attributes: WindowGroupConfigurationAttributes(),
                mainContent: AnyView(_vista),
                title: nil,
                presentationDataType: nil,
                decoder: nil
            ),
            id: nil,
            contentType: Actions.self
        )
    }
}

// gerado de x86_64-apple-macos.swiftinterface (DocumentLaunchView)
@available(macOS 15.0, *)
extension DocumentLaunchView {
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder background: () -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: Text? = nil, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: Text? = nil, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: Text? = nil, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init<B>(_ title: Text? = nil, for contentTypes: [UTType], backgroundStyle: B, @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) where B : ShapeStyle {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: LocalizedStringKey, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
    nonisolated public init(_ title: Text? = nil, for contentTypes: [UTType], @ViewBuilder _ actions: () -> Actions, @ViewBuilder onDocumentOpen: @escaping (URL) -> DocumentView) {
        self.init(_tela: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Color.clear), acessorioFundo: nil, acessorioFrente: nil), _aoAbrir: onDocumentOpen, _tipos: contentTypes)
    }
}

@available(macOS 15.0, *)
extension DocumentGroupLaunchScene {
    nonisolated public init(_ title: LocalizedStringKey, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init(_ title: LocalizedStringKey, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    nonisolated public init(_ title: LocalizedStringKey, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init(_ title: LocalizedStringKey, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil))
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    @_disfavoredOverload nonisolated public init(_ title: some StringProtocol, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil))
    }
    nonisolated public init(_ title: Text? = nil, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init(_ title: Text? = nil, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    nonisolated public init(_ title: Text? = nil, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init(_ title: Text? = nil, @ViewBuilder _ actions: () -> Actions, @ViewBuilder background: () -> some View) {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(background()), acessorioFundo: nil, acessorioFrente: nil))
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init<B>(_ title: LocalizedStringKey, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil))
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    @_disfavoredOverload nonisolated public init<B>(_ title: some StringProtocol, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: Text(title), acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil))
    }
    nonisolated public init<B>(_ title: Text? = nil, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init<B>(_ title: Text? = nil, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder backgroundAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: { AnyView(backgroundAccessoryView($0)) }, acessorioFrente: nil))
    }
    nonisolated public init<B>(_ title: Text? = nil, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }, @ViewBuilder overlayAccessoryView: @escaping (DocumentLaunchGeometryProxy) -> some View) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: { AnyView(overlayAccessoryView($0)) }))
    }
    nonisolated public init<B>(_ title: Text? = nil, backgroundStyle: B = BackgroundStyle(), @ViewBuilder _ actions: () -> Actions = { DefaultDocumentGroupLaunchActions() }) where B : ShapeStyle {
        self.init(_vista: _MOSTelaDeAbertura(titulo: title, acoes: AnyView(actions()), fundo: AnyView(Rectangle().fill(backgroundStyle)), acessorioFundo: nil, acessorioFrente: nil))
    }
}

// MARK: - AttributedTextSelection
//
// A seleção num TextEditor de AttributedString (macOS 26): um ponto de inserção (com os atributos de digitação) ou um
// conjunto de faixas, sobre os índices do AttributedString do Foundation. As operações de edição seguem a
// documentação: substituir a seleção põe o texto novo no lugar das faixas e deixa o ponto de inserção no fim dele;
// os atributos da seleção são os dos trechos dentro das faixas (ou os de digitação, no ponto de inserção).

@available(macOS 26.0, *)
public struct AttributedTextSelection: Equatable, Sendable {
    @frozen public enum Indices: Equatable, Sendable {
        case insertionPoint(AttributedString.Index)
        case ranges(RangeSet<AttributedString.Index>)
        public static func == (a: AttributedTextSelection.Indices, b: AttributedTextSelection.Indices) -> Bool {
            switch (a, b) {
            case let (.insertionPoint(x), .insertionPoint(y)): return x == y
            case let (.ranges(x), .ranges(y)): return x == y
            default: return false
            }
        }
    }

    var _indices: Indices?
    var _digitacao: AttributeContainer?
    init(_indices: Indices?, _digitacao: AttributeContainer?) { self._indices = _indices; self._digitacao = _digitacao }

    public static func == (a: AttributedTextSelection, b: AttributedTextSelection) -> Bool {
        a._indices == b._indices && a._digitacao == b._digitacao
    }
}

@available(macOS 26.0, *)
extension AttributedTextSelection {
    /// Sem seleção: o ponto de inserção no fim do texto.
    public init() { self.init(_indices: nil, _digitacao: nil) }
    public init(insertionPoint: AttributedString.Index, typingAttributes: AttributeContainer? = nil) {
        self.init(_indices: .insertionPoint(insertionPoint), _digitacao: typingAttributes)
    }
    public init(ranges: RangeSet<AttributedString.Index>) { self.init(_indices: .ranges(ranges), _digitacao: nil) }
    public init(range: Range<AttributedString.Index>) { self.init(ranges: RangeSet(range)) }

    public func indices(in text: AttributedString) -> AttributedTextSelection.Indices {
        switch _indices {
        case nil: return .insertionPoint(text.endIndex)
        case let .insertionPoint(i)?: return .insertionPoint(min(max(i, text.startIndex), text.endIndex))
        case let .ranges(r)?:
            return r.isEmpty ? .insertionPoint(text.endIndex) : .ranges(r)
        }
    }

    /// A seleção cola no texto de antes (o padrão do macOS para o ponto de inserção).
    public func affinity(in text: AttributedString) -> TextSelectionAffinity { .upstream }

    /// Os atributos com que o próximo caractere digitado entra: os dados, ou os do caractere antes do ponto.
    public func typingAttributes(in text: AttributedString) -> AttributeContainer {
        if let _digitacao { return _digitacao }
        let i: AttributedString.Index
        switch indices(in: text) {
        case let .insertionPoint(p): i = p
        case let .ranges(r): i = r.ranges.first?.lowerBound ?? text.endIndex
        }
        guard !text.characters.isEmpty else { return AttributeContainer() }
        let antes = i > text.startIndex ? text.index(beforeCharacter: i) : text.startIndex
        return text[antes ..< text.index(afterCharacter: antes)].runs.first?.attributes ?? AttributeContainer()
    }

    public func attributes(in text: AttributedString) -> AttributedTextSelection.Attributes<AttributedString> {
        var lista: [AttributeContainer] = []
        switch indices(in: text) {
        case .insertionPoint: lista = [typingAttributes(in: text)]
        case let .ranges(r):
            for faixa in r.ranges { for run in text[faixa].runs { lista.append(run.attributes) } }
        }
        return Attributes(_lista: lista)
    }

    /// Os atributos dos trechos da seleção, um contêiner por trecho.
    public struct Attributes<Text>: Sequence {
        let _lista: [AttributeContainer]
        public typealias Element = AttributeContainer

        public func makeIterator() -> some IteratorProtocol<AttributeContainer> { _lista.makeIterator() }

        public subscript<K>(type: KeyPath<AttributeDynamicLookup, K>) -> some Sequence<Optional<K.Value>>
            where K: AttributedStringKey, K.Value: Sendable {
            _lista.map { $0[K.self] }
        }
        public subscript<K>(type: K.Type) -> some Sequence<Optional<K.Value>>
            where K: AttributedStringKey, K.Value: Sendable {
            _lista.map { $0[K.self] }
        }
    }
}

@available(macOS 26.0, *)
extension AttributedString {
    /// Troca o texto da seleção pelos caracteres dados; a seleção vira o ponto de inserção depois deles.
    public mutating func replaceSelection(_ selection: inout AttributedTextSelection,
                                          withCharacters newContent: some Collection<Character>) {
        let novo = AttributedString(String(newContent), attributes: selection.typingAttributes(in: self))
        replaceSelection(&selection, with: novo)
    }

    /// Troca o texto da seleção pelo texto dado; a seleção vira o ponto de inserção depois dele.
    public mutating func replaceSelection(_ selection: inout AttributedTextSelection, with newContent: AttributedString) {
        switch selection.indices(in: self) {
        case let .insertionPoint(i):
            let deslocamento = characters.distance(from: startIndex, to: i)
            insert(newContent, at: i)
            let fim = characters.index(startIndex, offsetBy: deslocamento + newContent.characters.count)
            selection = AttributedTextSelection(insertionPoint: fim)
        case let .ranges(r):
            let faixas = r.ranges
            guard let primeira = faixas.first else { return }
            let deslocamento = characters.distance(from: startIndex, to: primeira.lowerBound)
            for faixa in faixas.reversed().dropLast() { removeSubrange(faixa) }
            replaceSubrange(primeira, with: newContent)
            let fim = characters.index(startIndex, offsetBy: deslocamento + newContent.characters.count)
            selection = AttributedTextSelection(insertionPoint: fim)
        }
    }

    /// Muda os atributos dos trechos da seleção (ou os de digitação, no ponto de inserção).
    public mutating func transformAttributes<E>(in selection: inout AttributedTextSelection,
                                                body: (inout AttributeContainer) throws(E) -> Void) throws(E) where E: Error {
        switch selection.indices(in: self) {
        case .insertionPoint:
            var c = selection.typingAttributes(in: self)
            try body(&c)
            selection._digitacao = c
        case let .ranges(r):
            for faixa in r.ranges {
                for run in self[faixa].runs {
                    var c = run.attributes
                    try body(&c)
                    self[run.range].setAttributes(c)
                }
            }
        }
    }

    /// Edita o texto e leva a seleção junto, pelo rastreamento de índices do AttributedString (Foundation): o ponto de
    /// inserção é rastreado como uma faixa vazia. Se o corpo troca o texto inteiro e o rastreio se perde, a seleção vira
    /// o ponto de inserção no fim.
    public mutating func transform<E>(updating selection: inout AttributedTextSelection,
                                      body: (inout AttributedString) throws(E) -> Void) throws(E) where E: Error {
        let ponto: Bool
        let faixas: [Range<AttributedString.Index>]
        switch selection.indices(in: self) {
        case let .insertionPoint(i): ponto = true; faixas = [i ..< i]
        case let .ranges(r): ponto = false; faixas = r.ranges.isEmpty ? [endIndex ..< endIndex] : Array(r.ranges)
        }
        guard let novas = try transform(updating: faixas, body: body) else {
            selection = AttributedTextSelection(insertionPoint: endIndex, typingAttributes: selection._digitacao)
            return
        }
        if ponto {
            selection = AttributedTextSelection(insertionPoint: novas[0].lowerBound, typingAttributes: selection._digitacao)
        } else {
            var rs = RangeSet<AttributedString.Index>()
            for f in novas where !f.isEmpty { rs.insert(contentsOf: f) }
            selection = rs.isEmpty ? AttributedTextSelection(insertionPoint: novas[0].lowerBound) : AttributedTextSelection(ranges: rs)
        }
    }
}

// MARK: - AlertScene
//
// O alerta como cena (macOS 15): aparece sozinho, sem janela de app por trás, quando `isPresented` vira verdadeiro.
// O mOS só abre a janela da primeira cena (UI/MOSApp.swift) e não monta cenas soltas: a cena guarda o título, o
// estado e as ações e não aparece. As formas com `item:` são @export(implementation) no SDK e chamam os inits
// `_item:` abaixo, que existem para o código do app que foi compilado contra o SDK.

@available(macOS 15.0, *)
nonisolated public struct AlertScene<Actions, Message>: Scene where Actions: View, Message: View {
    var _titulo: Text
    var _apresentado: Binding<Bool>
    var _acoes: Actions?
    var _mensagem: Message?

    public var body: some Scene { _EmptyScene() }
}

@available(macOS 15.0, *)
extension AlertScene {
    nonisolated public init(_ titleKey: LocalizedStringKey, isPresented: Binding<Bool>,
                            @ViewBuilder actions: () -> Actions) where Message == EmptyView {
        self.init(_titulo: Text(titleKey), _apresentado: isPresented, _acoes: actions(), _mensagem: nil)
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, isPresented: Binding<Bool>,
                               @ViewBuilder actions: () -> Actions) where Message == EmptyView, S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: isPresented, _acoes: actions(), _mensagem: nil)
    }
    nonisolated public init(_ title: Text, isPresented: Binding<Bool>,
                            @ViewBuilder actions: () -> Actions) where Message == EmptyView {
        self.init(_titulo: title, _apresentado: isPresented, _acoes: actions(), _mensagem: nil)
    }

    nonisolated public init(_ titleKey: LocalizedStringKey, isPresented: Binding<Bool>,
                            @ViewBuilder actions: () -> Actions, @ViewBuilder message: () -> Message) {
        self.init(_titulo: Text(titleKey), _apresentado: isPresented, _acoes: actions(), _mensagem: message())
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, isPresented: Binding<Bool>,
                               @ViewBuilder actions: () -> Actions, @ViewBuilder message: () -> Message) where S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: isPresented, _acoes: actions(), _mensagem: message())
    }
    nonisolated public init(_ title: Text, isPresented: Binding<Bool>,
                            @ViewBuilder actions: () -> Actions, @ViewBuilder message: () -> Message) {
        self.init(_titulo: title, _apresentado: isPresented, _acoes: actions(), _mensagem: message())
    }

    nonisolated public init<T>(_ titleKey: LocalizedStringKey, isPresented: Binding<Bool>, presenting data: T?,
                               @ViewBuilder actions: (T) -> Actions) where Message == EmptyView {
        self.init(_titulo: Text(titleKey), _apresentado: isPresented, _acoes: data.map(actions), _mensagem: nil)
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, isPresented: Binding<Bool>, presenting data: T?,
                                  @ViewBuilder actions: (T) -> Actions) where Message == EmptyView, S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: isPresented, _acoes: data.map(actions), _mensagem: nil)
    }
    nonisolated public init<T>(_ title: Text, isPresented: Binding<Bool>, presenting data: T?,
                               @ViewBuilder actions: (T) -> Actions) where Message == EmptyView {
        self.init(_titulo: title, _apresentado: isPresented, _acoes: data.map(actions), _mensagem: nil)
    }

    nonisolated public init<T>(_ titleKey: LocalizedStringKey, isPresented: Binding<Bool>, presenting data: T?,
                               @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) {
        self.init(_titulo: Text(titleKey), _apresentado: isPresented, _acoes: data.map(actions), _mensagem: data.map(message))
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, isPresented: Binding<Bool>, presenting data: T?,
                                  @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) where S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: isPresented, _acoes: data.map(actions), _mensagem: data.map(message))
    }
    nonisolated public init<T>(_ title: Text, isPresented: Binding<Bool>, presenting data: T?,
                               @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) {
        self.init(_titulo: title, _apresentado: isPresented, _acoes: data.map(actions), _mensagem: data.map(message))
    }

    // as formas `_item:` (chamadas pelos inits `item:` do SDK, que ficam no app)
    static func _mosApresentado<T>(_ b: Binding<T?>) -> Binding<Bool> {
        Binding(get: { b.wrappedValue != nil }, set: { if !$0 { b.wrappedValue = nil } })
    }
    @usableFromInline
    nonisolated init<T>(_ titleKey: LocalizedStringKey, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions) where Message == EmptyView {
        self.init(_titulo: Text(titleKey), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions), _mensagem: nil)
    }
    @usableFromInline
    nonisolated init<T>(_ titleResource: LocalizedStringResource, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions) where Message == EmptyView {
        self.init(_titulo: Text(titleResource), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions), _mensagem: nil)
    }
    @usableFromInline
    nonisolated init<S, T>(_ title: S, _item data: Binding<T?>,
                           @ViewBuilder actions: (T) -> Actions) where Message == EmptyView, S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions), _mensagem: nil)
    }
    @usableFromInline
    nonisolated init<T>(_ title: Text, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions) where Message == EmptyView {
        self.init(_titulo: title, _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions), _mensagem: nil)
    }
    @usableFromInline
    nonisolated init<T>(_ titleKey: LocalizedStringKey, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) {
        self.init(_titulo: Text(titleKey), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions),
                  _mensagem: data.wrappedValue.map(message))
    }
    @usableFromInline
    nonisolated init<T>(_ titleResource: LocalizedStringResource, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) {
        self.init(_titulo: Text(titleResource), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions),
                  _mensagem: data.wrappedValue.map(message))
    }
    @usableFromInline
    nonisolated init<S, T>(_ title: S, _item data: Binding<T?>,
                           @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) where S: StringProtocol {
        self.init(_titulo: Text(title), _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions),
                  _mensagem: data.wrappedValue.map(message))
    }
    @usableFromInline
    nonisolated init<T>(_ title: Text, _item data: Binding<T?>,
                        @ViewBuilder actions: (T) -> Actions, @ViewBuilder message: (T) -> Message) {
        self.init(_titulo: title, _apresentado: Self._mosApresentado(data), _acoes: data.wrappedValue.map(actions),
                  _mensagem: data.wrappedValue.map(message))
    }
}

// MARK: - AccessibilityRotorEntry
//
// Uma entrada de rotor de acessibilidade (o protocolo está em UI/MOSFrenteRotor.swift). O mOS não tem leitor de tela
// com rotor: a entrada guarda o rótulo, o id, a faixa de texto e a ação de preparo, e conta como uma entrada.

@available(macOS 12.0, *)
public struct AccessibilityRotorEntry<ID> where ID: Hashable {
    var _rotulo: Text?
    var _id: ID?
    var _faixa: Range<String.Index>?
    var _preparar: () -> Void

    init(_rotulo: Text?, _id: ID?, _faixa: Range<String.Index>?, _preparar: @escaping () -> Void) {
        self._rotulo = _rotulo; self._id = _id; self._faixa = _faixa; self._preparar = _preparar
    }

    public init(_ label: Text, id: ID, textRange: Range<String.Index>? = nil, prepare: @escaping () -> Void = {}) {
        self.init(_rotulo: label, _id: id, _faixa: textRange, _preparar: prepare)
    }
    public init(_ label: Text, id: ID, in namespace: Namespace.ID, textRange: Range<String.Index>? = nil,
                prepare: @escaping () -> Void = {}) {
        self.init(_rotulo: label, _id: id, _faixa: textRange, _preparar: prepare)
    }
    public init(_ label: Text? = nil, textRange: Range<String.Index>, prepare: @escaping () -> Void = {}) where ID == Never {
        self.init(_rotulo: label, _id: nil, _faixa: textRange, _preparar: prepare)
    }
    public init(_ labelKey: LocalizedStringKey, id: ID, textRange: Range<String.Index>? = nil,
                prepare: @escaping () -> Void = {}) {
        self.init(_rotulo: Text(labelKey), _id: id, _faixa: textRange, _preparar: prepare)
    }
    @_disfavoredOverload
    public init<L>(_ label: L, id: ID, textRange: Range<String.Index>? = nil,
                   prepare: @escaping () -> Void = {}) where L: StringProtocol {
        self.init(_rotulo: Text(label), _id: id, _faixa: textRange, _preparar: prepare)
    }
    public init(_ labelKey: LocalizedStringKey, id: ID, in namespace: Namespace.ID, textRange: Range<String.Index>? = nil,
                prepare: @escaping () -> Void = {}) {
        self.init(_rotulo: Text(labelKey), _id: id, _faixa: textRange, _preparar: prepare)
    }
    @_disfavoredOverload
    public init<L>(_ label: L, _ id: ID, in namespace: Namespace.ID, textRange: Range<String.Index>? = nil,
                   prepare: @escaping () -> Void = {}) where L: StringProtocol {
        self.init(_rotulo: Text(label), _id: id, _faixa: textRange, _preparar: prepare)
    }
    public init(_ labelKey: LocalizedStringKey, textRange: Range<String.Index>, prepare: @escaping () -> Void = {})
        where ID == Never {
        self.init(_rotulo: Text(labelKey), _id: nil, _faixa: textRange, _preparar: prepare)
    }
    @_disfavoredOverload
    public init<L>(_ label: L, textRange: Range<String.Index>, prepare: @escaping () -> Void = {})
        where ID == Never, L: StringProtocol {
        self.init(_rotulo: Text(label), _id: nil, _faixa: textRange, _preparar: prepare)
    }
}

@available(macOS 12.0, *)
extension AccessibilityRotorEntry: AccessibilityRotorContent {
    @MainActor @preconcurrency public var body: Never { return fatalError("AccessibilityRotorEntry não tem corpo") }
    nonisolated public static func _makeEntries(content: _GraphValue<AccessibilityRotorEntry<ID>>,
                                                inputs: _AccessibilityRotorEntryInputs) -> _AccessibilityRotorEntryOutputs {
        _AccessibilityRotorEntryOutputs()
    }
    nonisolated public static func _entryCount(inputs: _AccessibilityRotorEntryInputs) -> Int? { 1 }
}

// MARK: - searchable com tokens, escopos e sugestões
//
// As formas do SDK que o mOS ainda não tinha. O campo de busca do mOS (UI/MOSLote1.swift) não desenha tokens nem a
// barra de escopos nem a lista de sugestões: estas formas ligam o texto (e o isPresented) ao campo e ignoram o resto.
// As internas são @usableFromInline porque o código inline do SDK, compilado no app, as chama.

@available(macOS 13.0, *)
extension View {
    @_disfavoredOverload nonisolated public func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    @_disfavoredOverload nonisolated public func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @_disfavoredOverload nonisolated public func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, suggestedTokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : MutableCollection, C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    @_disfavoredOverload nonisolated public func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, suggestedTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : MutableCollection, C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @_disfavoredOverload nonisolated public func searchable<C>(text: Binding<String>, editableTokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: some StringProtocol, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    @_disfavoredOverload nonisolated public func searchable<C>(text: Binding<String>, editableTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: some StringProtocol, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C, T>(text: Binding<String>, tokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C, T>(text: Binding<String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C, T>(text: Binding<String>, tokens: Binding<C>, suggestedTokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C, T>(text: Binding<String>, tokens: Binding<C>, suggestedTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T) -> some View where C : MutableCollection, C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C>(text: Binding<String>, editableTokens: Binding<C>, isPresented: Binding<Bool>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, C.Element : Identifiable {
        searchable(text: text, isPresented: isPresented, placement: placement, prompt: Text(prompt))
    }
    nonisolated public func searchable<C>(text: Binding<String>, editableTokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (Binding<C.Element>) -> some View) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @MainActor @preconcurrency internal func searchable<C, T, D, V1, V2>(text: Binding<String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V1, @ViewBuilder suggestions: () -> V2) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, D : Hashable, V1 : View, V2 : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @MainActor @preconcurrency internal func searchable<C, T, D, V1, V2>(text: Binding<String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V1, @ViewBuilder suggestions: () -> V2) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, D : Hashable, V1 : View, V2 : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
    @usableFromInline @MainActor @preconcurrency internal func searchable<C, T, D, V>(text: Binding<String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, D : Hashable, V : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @MainActor @preconcurrency internal func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: LocalizedStringKey, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder suggestions: () -> S) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @MainActor @preconcurrency internal func searchable<C, T, S>(text: Binding<String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: Text? = nil, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder suggestions: () -> S) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, S : View, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: prompt)
    }
    @usableFromInline @_disfavoredOverload @MainActor @preconcurrency internal func searchable<C, T, D, V, S>(text: Binding<String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, D : Hashable, V : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @_disfavoredOverload @MainActor @preconcurrency internal func searchable<C, T, D, V1, V2, S>(text: Binding<String>, tokens: Binding<C>, scope: Binding<D>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder scopes: () -> V1, @ViewBuilder suggestions: () -> V2) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, D : Hashable, V1 : View, V2 : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
    @usableFromInline @_disfavoredOverload @MainActor @preconcurrency internal func searchable<C, T, V, S>(text: Binding<String>, tokens: Binding<C>, placement: SearchFieldPlacement = .automatic, prompt: S, @ViewBuilder token: @escaping (C.Element) -> T, @ViewBuilder suggestions: () -> V) -> some View where C : RandomAccessCollection, C : RangeReplaceableCollection, T : View, V : View, S : StringProtocol, C.Element : Identifiable {
        searchable(text: text, placement: placement, prompt: Text(prompt))
    }
}

// MARK: - Rolagem do macOS 10.15: _ScrollView, _ScrollViewConfig, _ScrollableLayout, _PagingView
//
// A API de rolagem anterior ao ScrollView público, com as assinaturas do SwiftUI.swiftinterface do SDK. O mOS monta
// tudo sobre o ScrollView do mOS (MOSContainers.swift):
//  - `_ScrollView.Main` é um ScrollView com os eixos e os indicadores da configuração; o conteúdo vem do provedor;
//  - `_ScrollViewRoot` mostra o `Main` (o macOS põe ali também os indicadores próprios; o ScrollView do mOS já os tem);
//  - `_ScrollableLayout` posiciona os itens que o layout pede no retângulo visível do viewport. A medida de um item
//    (`_ScrollableLayoutProxy.size(of:in:)`) é o tamanho proposto: o mOS não mede o filho antes de posicionar;
//  - `_ScrollViewProxy` guarda a configuração e o deslocamento pedido. O `setContentOffset` atualiza o deslocamento
//    ligado (`ContentOffset.binding`) e chama o completion com `true`; o deslocamento visível do ScrollView do mOS não
//    é movido por ele;
//  - `_ScrollViewBoundsModifier` recebe o retângulo do viewport da rolagem que o contém (nil fora de uma rolagem).

public import CoreGraphics

/// O que vai dentro de um `_ScrollView`: o conteúdo rolável e a raiz que envolve a rolagem.
@available(macOS 10.15, *)
public protocol _ScrollableContentProvider {
    associatedtype ScrollableContent: View
    var scrollableContent: ScrollableContent { get }
    associatedtype Root: View
    func root(scrollView: _ScrollView<Self>.Main) -> Root
    func decelerationTarget(contentOffset: CGPoint, originalContentOffset: CGPoint, velocity: _Velocity<CGSize>,
                            size: CGSize) -> CGPoint?
}

@available(macOS 10.15, *)
extension _ScrollableContentProvider {
    /// Sem alvo próprio: a rolagem para onde a inércia levar.
    public func decelerationTarget(contentOffset: CGPoint, originalContentOffset: CGPoint, velocity: _Velocity<CGSize>,
                                   size: CGSize) -> CGPoint? { nil }

    public func root(scrollView: _ScrollView<Self>.Main) -> _ScrollViewRoot<Self> { _ScrollViewRoot(main: scrollView) }
}

/// Em que direções a rolagem aceita o gesto e com que máscara.
@available(macOS 10.15, *)
public protocol _ScrollViewGestureProvider {
    func scrollableDirections(proxy: _ScrollViewProxy) -> _EventDirections
    func gestureMask(proxy: _ScrollViewProxy) -> GestureMask
}

@available(macOS 10.15, *)
extension _ScrollViewGestureProvider {
    /// As direções em que o conteúdo passa do viewport, mais as que a configuração manda quicar sempre.
    public func defaultScrollableDirections(proxy: _ScrollViewProxy) -> _EventDirections {
        guard proxy.config.isScrollEnabled else { return [] }
        var d: _EventDirections = []
        if proxy.contentSize.width > proxy.pageSize.width || proxy.config.alwaysBounceHorizontal { d.formUnion(.horizontal) }
        if proxy.contentSize.height > proxy.pageSize.height || proxy.config.alwaysBounceVertical { d.formUnion(.vertical) }
        return d
    }

    public func defaultGestureMask(proxy: _ScrollViewProxy) -> GestureMask {
        proxy.config.isScrollEnabled ? .all : .subviews
    }

    public func scrollableDirections(proxy: _ScrollViewProxy) -> _EventDirections { defaultScrollableDirections(proxy: proxy) }
    public func gestureMask(proxy: _ScrollViewProxy) -> GestureMask { defaultGestureMask(proxy: proxy) }
}

private struct _MOSGestosRolagemPadrao: _ScrollViewGestureProvider {}

@available(macOS 10.15, *)
public struct _ScrollViewConfig {
    /// As taxas de desaceleração da inércia por milissegundo (as mesmas grandezas da rolagem do macOS e do iOS).
    public static let decelerationRateNormal: Double = 0.998
    public static let decelerationRateFast: Double = 0.99

    public enum ContentOffset {
        case initially(CGPoint)
        case binding(Binding<CGPoint>)
    }

    public var contentOffset: ContentOffset
    public var contentInsets: EdgeInsets
    public var decelerationRate: Double
    public var alwaysBounceVertical: Bool
    public var alwaysBounceHorizontal: Bool
    public var gestureProvider: any _ScrollViewGestureProvider
    public var stopDraggingImmediately: Bool
    public var isScrollEnabled: Bool
    public var showsHorizontalIndicator: Bool
    public var showsVerticalIndicator: Bool
    public var indicatorInsets: EdgeInsets

    public init() {
        contentOffset = .initially(.zero)
        contentInsets = EdgeInsets()
        decelerationRate = _ScrollViewConfig.decelerationRateNormal
        alwaysBounceVertical = false
        alwaysBounceHorizontal = false
        gestureProvider = _MOSGestosRolagemPadrao()
        stopDraggingImmediately = true
        isScrollEnabled = true
        showsHorizontalIndicator = true
        showsVerticalIndicator = true
        indicatorInsets = EdgeInsets()
    }
}

/// O estado de uma rolagem que o `_ScrollViewProxy` lê e muda. Uma referência: duas cópias do proxy são a mesma
/// rolagem (o `==`).
final class _MOSEstadoRolagem {
    var config: _ScrollViewConfig
    var offset: CGPoint
    var contentSize: CGSize = .zero
    var pageSize: CGSize = .zero

    init(config: _ScrollViewConfig) {
        self.config = config
        switch config.contentOffset {
        case .initially(let p): offset = p
        case .binding(let b): offset = b.wrappedValue
        }
    }
}

@available(macOS 10.15, *)
public struct _ScrollViewProxy: Equatable {
    let estado: _MOSEstadoRolagem

    public var config: _ScrollViewConfig { estado.config }

    public var contentOffset: CGPoint {
        get { estado.offset }
        nonmutating set { setContentOffset(newValue, animated: false) }
    }

    public var minContentOffset: CGPoint {
        CGPoint(x: -estado.config.contentInsets.leading, y: -estado.config.contentInsets.top)
    }

    public var maxContentOffset: CGPoint {
        let i = estado.config.contentInsets
        return CGPoint(x: max(minContentOffset.x, estado.contentSize.width + i.trailing - estado.pageSize.width),
                       y: max(minContentOffset.y, estado.contentSize.height + i.bottom - estado.pageSize.height))
    }

    public var contentSize: CGSize { estado.contentSize }
    public var pageSize: CGSize { estado.pageSize }
    public var visibleRect: CGRect { CGRect(origin: estado.offset, size: estado.pageSize) }
    // a rolagem do mOS não informa arrasto nem inércia a quem está fora dela
    public var isDragging: Bool { false }
    public var isDecelerating: Bool { false }
    public var isScrolling: Bool { false }
    public var isScrollingHorizontally: Bool { false }
    public var isScrollingVertically: Bool { false }

    public func setContentOffset(_ newOffset: CGPoint, animated: Bool, completion: ((Bool) -> Void)? = nil) {
        let lo = minContentOffset, hi = maxContentOffset
        let p = CGPoint(x: min(max(newOffset.x, lo.x), hi.x), y: min(max(newOffset.y, lo.y), hi.y))
        estado.offset = p
        if case .binding(let b) = estado.config.contentOffset { b.wrappedValue = p }
        completion?(true)
    }

    public func scrollRectToVisible(_ rect: CGRect, animated: Bool, completion: ((Bool) -> Void)? = nil) {
        var p = estado.offset
        let v = visibleRect
        if rect.minX < v.minX { p.x = rect.minX } else if rect.maxX > v.maxX { p.x = rect.maxX - v.width }
        if rect.minY < v.minY { p.y = rect.minY } else if rect.maxY > v.maxY { p.y = rect.maxY - v.height }
        setContentOffset(p, animated: animated, completion: completion)
    }

    /// O deslocamento uma página adiante (ou atrás) em cada direção pedida, preso aos limites.
    public func contentOffsetOfNextPage(_ directions: _EventDirections) -> CGPoint {
        var p = estado.offset
        let w = estado.pageSize.width, h = estado.pageSize.height
        if directions.contains(.right) { p.x += w }
        if directions.contains(.left) { p.x -= w }
        if directions.contains(.down) { p.y += h }
        if directions.contains(.up) { p.y -= h }
        let lo = minContentOffset, hi = maxContentOffset
        return CGPoint(x: min(max(p.x, lo.x), hi.x), y: min(max(p.y, lo.y), hi.y))
    }

    public static func == (lhs: _ScrollViewProxy, rhs: _ScrollViewProxy) -> Bool { lhs.estado === rhs.estado }
}

/// A rolagem mais próxima (proxy), publicada como preferência por quem está dentro dela.
@available(macOS 10.15, *)
public struct _ContainedScrollViewKey: PreferenceKey {
    public typealias Value = _ScrollViewProxy?
    public static var defaultValue: _ScrollViewProxy? { nil }
    public static func reduce(value: inout _ScrollViewProxy?, nextValue: () -> _ScrollViewProxy?) {
        if value == nil { value = nextValue() }
    }
}

/// O viewport da rolagem que contém a view (no espaço global) e o seu tamanho; nil fora de uma rolagem.
private struct _MOSViewportRolagemKey: EnvironmentKey {
    static var defaultValue: CGRect? { nil }
}

extension EnvironmentValues {
    fileprivate var _mosViewportRolagem: CGRect? {
        get { self[_MOSViewportRolagemKey.self] }
        set { self[_MOSViewportRolagemKey.self] = newValue }
    }
}

@available(macOS 10.15, *)
public struct _ScrollView<Provider>: View where Provider: _ScrollableContentProvider {
    public var contentProvider: Provider
    public var config: _ScrollViewConfig

    public init(contentProvider: Provider, config: _ScrollViewConfig = _ScrollViewConfig()) {
        self.contentProvider = contentProvider
        self.config = config
    }

    public var body: some View {
        contentProvider.root(scrollView: Main(provider: contentProvider, config: config))
    }

    /// A rolagem em si: o ScrollView do mOS com o conteúdo do provedor.
    public struct Main: View, PrimitiveView, UnaryView {
        var provider: Provider
        var config: _ScrollViewConfig

        public typealias Body = Never

        var _mosCorpo: AnyView { AnyView(_MOSRolagemMain(provider: provider, config: config)) }

        public static func _makeView(view: _GraphValue<Main>, inputs: _ViewInputs) -> _ViewOutputs {
            AnyView._makeView(view: view[\._mosCorpo], inputs: inputs)
        }
    }
}

private struct _MOSRolagemMain<Provider: _ScrollableContentProvider>: View {
    var provider: Provider
    var config: _ScrollViewConfig
    @State private var estado: _MOSEstadoRolagem?

    var body: some View {
        let e = estado ?? _MOSEstadoRolagem(config: config)
        e.config = config
        // os eixos: o vertical sempre (como o _ScrollView do macOS, que rola o que passar da altura); o horizontal quando
        // a configuração manda quicar nele
        var eixos: Axis.Set = config.alwaysBounceVertical || !config.alwaysBounceHorizontal ? .vertical : []
        if config.alwaysBounceHorizontal { eixos.insert(.horizontal) }
        if !config.isScrollEnabled { eixos = [] }
        return GeometryReader { g in
            ScrollView(eixos, showsIndicators: config.showsVerticalIndicator || config.showsHorizontalIndicator) {
                provider.scrollableContent
                    .padding(config.contentInsets)
                    .environment(\._mosViewportRolagem, g.frame(in: .global))
            }
            .preference(key: _ContainedScrollViewKey.self, value: _ScrollViewProxy(estado: e))
            .onAppear {
                e.pageSize = g.size
                if estado == nil { estado = e }
            }
        }
    }
}

@available(macOS 10.15, *)
public struct _ScrollViewRoot<P>: View where P: _ScrollableContentProvider {
    var main: _ScrollView<P>.Main

    init(main: _ScrollView<P>.Main) { self.main = main }

    public var body: some View { main }
}

// MARK: _scrollable e o provedor que alinha o conteúdo

@available(macOS 10.15, *)
public struct _AligningContentProvider<Content>: _ScrollableContentProvider where Content: View {
    public var content: Content
    public var horizontal: TextAlignment?
    public var vertical: _VAlignment?

    public init(content: Content, horizontal: TextAlignment? = nil, vertical: _VAlignment? = nil) {
        self.content = content
        self.horizontal = horizontal
        self.vertical = vertical
    }

    public var scrollableContent: ModifiedContent<Content, AligningContentProviderLayout> {
        content.modifier(AligningContentProviderLayout(horizontal: horizontal, vertical: vertical))
    }

    /// Estica o conteúdo ao viewport no eixo pedido e o alinha nele (nil: o conteúdo fica no tamanho próprio).
    /// É `UnaryLayout`, como no macOS. O `_makeView` próprio segue pelo viewport do ambiente; `sizeThatFits` e
    /// `placement` fazem o mesmo com a proposta, para quem calcula o layout direto.
    public struct AligningContentProviderLayout: ViewModifier, PrimitiveViewModifier, UnaryLayout, Animatable {
        var horizontal: TextAlignment?
        var vertical: _VAlignment?

        public typealias AnimatableData = EmptyAnimatableData
        public typealias Body = Never

        var _mosAlinhar: _MOSAlinharNaRolagem { _MOSAlinharNaRolagem(horizontal: horizontal, vertical: vertical) }

        public static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                     body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
            _MOSAlinharNaRolagem._makeView(modifier: modifier[\._mosAlinhar], inputs: inputs, body: body)
        }

        package typealias PlacementContextType = PlacementContext

        package static func makeViewImpl(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                         body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
            _makeView(modifier: modifier, inputs: inputs, body: body)
        }

        /// O tamanho do filho; num eixo com alinhamento, pelo menos o proposto.
        package func sizeThatFits(in proposedSize: _ProposedSize, context: SizeAndSpacingContext,
                                  child: LayoutProxy) -> CGSize {
            var s = child.size(in: proposedSize)
            if horizontal != nil, let w = proposedSize.width { s.width = max(s.width, w) }
            if vertical != nil, let h = proposedSize.height { s.height = max(s.height, h) }
            return s
        }

        /// O filho no próprio tamanho, alinhado na área (ao centro no eixo sem alinhamento).
        package func placement(of child: LayoutProxy, in context: PlacementContext) -> _Placement {
            let x: CGFloat = switch horizontal { case .leading: 0; case .trailing: 1; default: 0.5 }
            let y: CGFloat = switch vertical { case .top: 0; case .bottom: 1; default: 0.5 }
            let area = context.size
            let proposta = _ProposedSize(width: horizontal != nil ? nil : area.width,
                                         height: vertical != nil ? nil : area.height)
            return _Placement(proposedSize: proposta, aligning: UnitPoint(x: x, y: y), in: area)
        }
    }

    public typealias Root = _ScrollViewRoot<_AligningContentProvider<Content>>
}

struct _MOSAlinharNaRolagem: ViewModifier {
    var horizontal: TextAlignment?
    var vertical: _VAlignment?
    @Environment(\._mosViewportRolagem) private var viewport

    func body(content: Content) -> some View {
        let h: HorizontalAlignment = switch horizontal { case .leading: .leading; case .trailing: .trailing; default: .center }
        let v: VerticalAlignment = switch vertical { case .top: .top; case .bottom: .bottom; default: .center }
        return content.frame(minWidth: horizontal != nil ? viewport?.width : nil,
                             minHeight: vertical != nil ? viewport?.height : nil,
                             alignment: Alignment(horizontal: h, vertical: v))
    }
}

@available(macOS 10.15, *)
extension View {
    /// O conteúdo numa rolagem vertical, alinhado no viewport (a forma do macOS 10.15 anterior ao ScrollView).
    @MainActor @preconcurrency
    public func _scrollable(stretchChildrenToMaxHeight: Bool = false, horizontal: TextAlignment? = .center,
                            vertical: _VAlignment? = .center) -> _ScrollView<_AligningContentProvider<Self>> {
        var c = _ScrollViewConfig()
        c.alwaysBounceVertical = true
        return _ScrollView(contentProvider: _AligningContentProvider(content: self, horizontal: horizontal,
                                                                     vertical: stretchChildrenToMaxHeight ? .top : vertical),
                           config: c)
    }
}

// MARK: _ScrollableLayout

/// Um item que o `_ScrollableLayout` põe na rolagem: a identidade (o índice dos dados), o tamanho proposto e onde o
/// ponto de ancoragem dele fica no conteúdo.
@available(macOS 10.15, *)
public struct _ScrollableLayoutItem: Equatable {
    public var id: AnyHashable
    var _tamanho: CGSize
    var _ancora: UnitPoint
    var _posicao: CGPoint

    public var proposedSize: CGSize { _tamanho }
    public var anchor: UnitPoint { _ancora }
    public var anchorPosition: CGPoint { _posicao }

    public init(id: AnyHashable, proposedSize: CGSize, anchoring anchor: UnitPoint = .topLeading, at position: CGPoint) {
        self.id = id
        _tamanho = proposedSize
        _ancora = anchor
        _posicao = position
    }

    public static func == (a: _ScrollableLayoutItem, b: _ScrollableLayoutItem) -> Bool {
        a.id == b.id && a._tamanho == b._tamanho && a._ancora == b._ancora && a._posicao == b._posicao
    }

    /// O centro do item no conteúdo (o `position` do mOS).
    var _centro: CGPoint {
        CGPoint(x: _posicao.x - _ancora.x * _tamanho.width + _tamanho.width / 2,
                y: _posicao.y - _ancora.y * _tamanho.height + _tamanho.height / 2)
    }
}

/// O que o layout recebe para posicionar os itens: o viewport, a quantidade e as identidades dos dados.
@available(macOS 10.15, *)
public struct _ScrollableLayoutProxy: RandomAccessCollection {
    public let size: CGSize
    public let visibleRect: CGRect
    public let count: Int
    public var visibleItems: [_ScrollableLayoutItem] = []
    public var contentSize: CGSize = .zero
    public var validRect: CGRect = .null
    let ids: [AnyHashable]
    var medidas: [AnyHashable: CGSize] = [:]

    init(size: CGSize, visibleRect: CGRect, ids: [AnyHashable]) {
        self.size = size
        self.visibleRect = visibleRect
        self.ids = ids
        count = ids.count
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public subscript(index: Int) -> AnyHashable { ids[index] }

    /// O tamanho do item no tamanho proposto. O mOS não mede o filho antes de posicionar: a resposta é o tamanho
    /// proposto (ou o guardado de uma pergunta anterior).
    public mutating func size(of identifier: AnyHashable, in size: CGSize, validatingContent: Bool = true) -> CGSize {
        if let s = medidas[identifier] { return s }
        medidas[identifier] = size
        return size
    }

    public mutating func size(at index: Int, in size: CGSize, validatingContent: Bool = true) -> CGSize {
        self.size(of: ids[index], in: size, validatingContent: validatingContent)
    }

    public mutating func removeSize(of identifier: AnyHashable) { medidas[identifier] = nil }
    public mutating func removeAllSizes() { medidas.removeAll() }

    public typealias Element = AnyHashable
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Iterator = IndexingIterator<_ScrollableLayoutProxy>
    public typealias SubSequence = Slice<_ScrollableLayoutProxy>
}

/// Um layout de rolagem feito pelo app: põe em `proxy.visibleItems` os itens do retângulo visível e diz o tamanho do
/// conteúdo.
@available(macOS 10.15, *)
public protocol _ScrollableLayout: Animatable {
    associatedtype StateType = Void
    static func initialState() -> StateType
    func update(state: inout StateType, proxy: inout _ScrollableLayoutProxy)
    associatedtype ItemModifier: ViewModifier = EmptyModifier
    func modifier(for item: _ScrollableLayoutItem, layout: _ScrollLayout, state: StateType) -> ItemModifier
    func decelerationTarget(contentOffset: CGPoint, originalContentOffset: CGPoint, velocity: _Velocity<CGSize>,
                            size: CGSize) -> CGPoint?
}

@available(macOS 10.15, *)
extension _ScrollableLayout where StateType == () {
    public static func initialState() -> StateType { () }
}

@available(macOS 10.15, *)
extension _ScrollableLayout where ItemModifier == EmptyModifier {
    public func modifier(for item: _ScrollableLayoutItem, layout: _ScrollLayout, state: StateType) -> ItemModifier {
        EmptyModifier()
    }
}

@available(macOS 10.15, *)
extension _ScrollableLayout {
    public func decelerationTarget(contentOffset: CGPoint, originalContentOffset: CGPoint, velocity: _Velocity<CGSize>,
                                   size: CGSize) -> CGPoint? { nil }

    public subscript<T>(data: T) -> _ScrollView<_ScrollableLayoutView<T, Self>>
        where T: RandomAccessCollection, T.Element: View, T.Index: Hashable {
        _ScrollView(contentProvider: _ScrollableLayoutView(data: data, layout: self))
    }
}

@available(macOS 10.15, *)
extension _ScrollableLayout where Self: RandomAccessCollection, Self.Element: View, Self.Index: Hashable {
    public subscript() -> _ScrollView<_ScrollableLayoutView<Self, Self>> {
        _ScrollView(contentProvider: _ScrollableLayoutView(data: self, layout: self))
    }
}

/// Os dados postos na rolagem pelo layout.
@available(macOS 10.15, *)
public struct _ScrollableLayoutView<Data, Layout>: View, PrimitiveView, UnaryView
    where Data: RandomAccessCollection, Layout: _ScrollableLayout, Data.Element: View, Data.Index: Hashable {
    var data: Data
    var layout: Layout

    init(data: Data, layout: Layout) {
        self.data = data
        self.layout = layout
    }

    public typealias Body = Never

    var _mosCorpo: AnyView { AnyView(_MOSLayoutRolavel(data: data, layout: layout)) }

    public static func _makeView(view: _GraphValue<_ScrollableLayoutView<Data, Layout>>, inputs: _ViewInputs) -> _ViewOutputs {
        AnyView._makeView(view: view[\._mosCorpo], inputs: inputs)
    }
}

@available(macOS 10.15, *)
extension _ScrollableLayoutView: _ScrollableContentProvider {
    public var scrollableContent: _ScrollableLayoutView<Data, Layout> { self }

    public func decelerationTarget(contentOffset: CGPoint, originalContentOffset: CGPoint, velocity: _Velocity<CGSize>,
                                   size: CGSize) -> CGPoint? {
        layout.decelerationTarget(contentOffset: contentOffset, originalContentOffset: originalContentOffset,
                                  velocity: velocity, size: size)
    }

    public typealias Root = _ScrollViewRoot<_ScrollableLayoutView<Data, Layout>>
    public typealias ScrollableContent = _ScrollableLayoutView<Data, Layout>
}

/// O corpo do `_ScrollableLayoutView`: roda o `update` do layout com o viewport da rolagem e põe cada item visível no
/// tamanho e na posição pedidos, num quadro do tamanho do conteúdo. O estado do layout começa do `initialState` a cada
/// atualização.
private struct _MOSLayoutRolavel<Data, Layout>: View
    where Data: RandomAccessCollection, Layout: _ScrollableLayout, Data.Element: View, Data.Index: Hashable {
    var data: Data
    var layout: Layout
    @Environment(\._mosViewportRolagem) private var viewport

    var body: some View {
        let tamanho = viewport?.size ?? CGSize(width: 0, height: 0)
        let indices = Array(data.indices)
        var mapa: [AnyHashable: Data.Index] = [:]
        for i in indices { mapa[AnyHashable(i)] = i }
        var proxy = _ScrollableLayoutProxy(size: tamanho, visibleRect: CGRect(origin: .zero, size: tamanho),
                                           ids: indices.map { AnyHashable($0) })
        var estado = Layout.initialState()
        layout.update(state: &estado, proxy: &proxy)
        let retrato = _ScrollLayout(contentOffset: .zero, size: tamanho, visibleRect: proxy.visibleRect)
        let itens = proxy.visibleItems.compactMap { item -> (_ScrollableLayoutItem, Data.Index)? in
            mapa[item.id].map { (item, $0) }
        }
        let fim = estado
        return ZStack(alignment: .topLeading) {
            ForEach(itens.indices, id: \.self) { k in
                let (item, i) = itens[k]
                data[i]
                    .modifier(layout.modifier(for: item, layout: retrato, state: fim))
                    .frame(width: item.proposedSize.width, height: item.proposedSize.height)
                    .position(item._centro)
            }
        }
        .frame(width: max(proxy.contentSize.width, 0), height: max(proxy.contentSize.height, 0), alignment: .topLeading)
    }
}

/// Preferência de host, como no macOS (protocolo SPI do núcleo: a conformidade fica marcada como SPI).
@available(macOS 10.15, *)
@_spi(Private) extension _ContainedScrollViewKey: HostPreferenceKey {}

// MARK: _PagingView

@available(macOS 10.15, *)
public struct _PagingView<Views>: View where Views: RandomAccessCollection, Views.Element: View, Views.Index: Hashable {
    public var views: Views
    public var page: Binding<Views.Index>?
    public var config: _PagingViewConfig
    public var scrollViewConfig: _ScrollViewConfig

    public init(config: _PagingViewConfig = _PagingViewConfig(), page: Binding<Views.Index>? = nil, views: Views) {
        self.views = views
        self.page = page
        self.config = config
        scrollViewConfig = _ScrollViewConfig()
    }

    public init(direction: _PagingViewConfig.Direction, page: Binding<Views.Index>? = nil, views: Views) {
        self.init(config: _PagingViewConfig(direction: direction), page: page, views: views)
    }

    /// As páginas lado a lado (ou uma sobre a outra) numa rolagem, cada uma do tamanho do viewport menos as margens (ou
    /// do `size` da configuração). A página da Binding é mostrada ao aparecer e quando a Binding muda.
    public var body: some View {
        let horizontal = config.direction == .horizontal
        let indices = Array(views.indices)
        return GeometryReader { g in
            let comprimento = config.size ?? max(0, (horizontal ? g.size.width : g.size.height) - 2 * config.margin)
            ScrollViewReader { leitor in
                ScrollView(horizontal ? .horizontal : .vertical,
                           showsIndicators: scrollViewConfig.showsHorizontalIndicator && scrollViewConfig.showsVerticalIndicator) {
                    let pilha = ForEach(indices, id: \.self) { i in
                        views[i]
                            .frame(width: horizontal ? comprimento : g.size.width,
                                   height: horizontal ? g.size.height : comprimento)
                            .id(i)
                    }
                    if horizontal {
                        HStack(spacing: config.spacing) { pilha }.padding(.horizontal, config.margin)
                    } else {
                        VStack(spacing: config.spacing) { pilha }.padding(.vertical, config.margin)
                    }
                }
                .onAppear { if let p = page?.wrappedValue { leitor.scrollTo(p, anchor: horizontal ? .leading : .top) } }
                .onChange(of: page?.wrappedValue) { p in
                    if let p { leitor.scrollTo(p, anchor: horizontal ? .leading : .top) }
                }
            }
        }
    }
}

// MARK: _ScrollViewBoundsModifier

/// Aplica ao conteúdo o modificador que a função monta com o viewport da rolagem que o contém (nil fora de uma).
@available(macOS 11.0, *)
@frozen public struct _ScrollViewBoundsModifier<Result>: ViewModifier, PrimitiveViewModifier, MultiViewModifier
    where Result: ViewModifier {
    public var transform: (CGRect?) -> Result

    @inlinable public init(transform: @escaping (CGRect?) -> Result) {
        self.transform = transform
    }

    var _mosAux: _MOSLimitesRolagem<Result> { _MOSLimitesRolagem(transform: { _, r in transform(r) }) }

    public static func _makeView(modifier: _GraphValue<_ScrollViewBoundsModifier<Result>>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSLimitesRolagem<Result>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public typealias Body = Never
}

/// Como o `_ScrollViewBoundsModifier`, com o tamanho do viewport (zero fora de uma rolagem) antes do retângulo.
@available(macOS 12.0, *)
@frozen public struct _ScrollViewBoundsModifier2<Result>: ViewModifier, PrimitiveViewModifier, MultiViewModifier
    where Result: ViewModifier {
    public var transform: (CGSize, CGRect?) -> Result

    @inlinable public init(transform: @escaping (CGSize, CGRect?) -> Result) {
        self.transform = transform
    }

    var _mosAux: _MOSLimitesRolagem<Result> { _MOSLimitesRolagem(transform: transform) }

    public static func _makeView(modifier: _GraphValue<_ScrollViewBoundsModifier2<Result>>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSLimitesRolagem<Result>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public typealias Body = Never
}

struct _MOSLimitesRolagem<Result: ViewModifier>: ViewModifier {
    var transform: (CGSize, CGRect?) -> Result
    @Environment(\._mosViewportRolagem) private var viewport

    func body(content: Content) -> some View {
        content.modifier(transform(viewport?.size ?? .zero, viewport))
    }
}

// MARK: - Estilos do iOS que apps do Mac importam (lista agrupada, picker em roda e sem borda, abas em páginas, zoom)
//
// O SwiftUI do macOS exporta esses tipos, e os apps do sistema os importam (o nm -u de 65 apps deste Mac mostra os
// witness tables). Cada um desenha com o equivalente do mOS:
//  - a lista agrupada, como a lista com recuo;
//  - o picker em roda, como o inline (as opções todas à vista);
//  - o picker sem borda, como o menu;
//  - as abas em páginas preguiçosas, como as abas do mOS;
//  - a transição em zoom, como a automática (o NavigationStack do mOS troca de tela sem animação).

/// Lista agrupada do iOS. No mOS, desenha como a lista com recuo.
@available(macOS 10.15, *)
public struct GroupedListStyle: ListStyle {
    var recuoDaSecao: EdgeInsets?
    public init() {}
    public var _mosInfo: _MOSListStyleInfo { .init(inset: true) }

    /// A mesma lista com outro recuo de seção (o mOS guarda o valor, e a List usa o recuo do estilo com recuo).
    public static func _sectionInset(_ insets: EdgeInsets) -> GroupedListStyle {
        var s = GroupedListStyle(); s.recuoDaSecao = insets; return s
    }
}

@available(macOS 10.15, *)
extension ListStyle where Self == GroupedListStyle {
    public static var grouped: GroupedListStyle { .init() }
}

/// Picker em roda do iOS. No mOS, as opções aparecem todas, como no inline.
@available(macOS 10.15, *)
public struct WheelPickerStyle: PickerStyle {
    public init() {}
    public var _mosKind: _MOSPickerKind { .inline }
}

@available(macOS 10.15, *)
extension PickerStyle where Self == WheelPickerStyle {
    public static var wheel: WheelPickerStyle { .init() }
}

/// Picker de menu sem borda. No mOS, o mesmo botão de menu.
@available(macOS 10.15, *)
public struct BorderlessMenuPickerStyle: PickerStyle {
    public init() {}
    public var _mosKind: _MOSPickerKind { .menu }
}

/// Abas em páginas montadas sob demanda. No mOS, a barra de abas de sempre; o estilo não monta views.
@available(macOS 10.15, *)
public struct LazyPageTabViewStyle: TabViewStyle {
    nonisolated public init() {}
    nonisolated public static func _makeView<SelectionValue>(value: _GraphValue<_TabViewValue<LazyPageTabViewStyle, SelectionValue>>,
                                                           inputs: _ViewInputs) -> _ViewOutputs where SelectionValue: Hashable {
        _ViewOutputs()
    }
    nonisolated public static func _makeViewList<SelectionValue>(value: _GraphValue<_TabViewValue<LazyPageTabViewStyle, SelectionValue>>,
                                                               inputs: _ViewListInputs) -> _ViewListOutputs where SelectionValue: Hashable {
        _ViewListOutputs.emptyViewList(inputs: inputs)
    }
}

@available(macOS 10.15, *)
extension TabViewStyle where Self == LazyPageTabViewStyle {
    nonisolated public static var lazyPage: LazyPageTabViewStyle { .init() }
}

/// Transição em zoom a partir de uma view de origem. O mOS troca de tela sem animação, como na automática; a origem
/// fica guardada.
@available(macOS 15.0, *)
public struct ZoomNavigationTransition: NavigationTransition {
    let origem: AnyHashable
    let espaco: Namespace.ID
    public func _outputs(for inputs: _NavigationTransitionInputs) -> _NavigationTransitionOutputs { .init() }
}

@available(macOS 15.0, *)
extension NavigationTransition where Self == ZoomNavigationTransition {
    public static func zoom<ID>(sourceID: ID, in namespace: Namespace.ID) -> ZoomNavigationTransition where ID: Hashable {
        ZoomNavigationTransition(origem: AnyHashable(sourceID), espaco: namespace)
    }
}

// MARK: ImageRenderer: as propriedades com sublinhado

/// No SDK, `_colorMode`, `_proposedSize`, `_scale` e `_isOpaque` são de uma extensão do módulo SwiftUI sobre o
/// `ImageRenderer` do SwiftUICore (`$s7SwiftUI13ImageRendererCAAE...`). Aqui a extensão também é do módulo de UI sobre a
/// classe do Core, e o nome mangled sai igual. Cada uma lê e grava a propriedade pública do mesmo nome.
extension ImageRenderer {
    public var _colorMode: ColorRenderingMode {
        get { colorMode }
        set { colorMode = newValue }
    }
    public var _proposedSize: ProposedViewSize {
        get { proposedSize }
        set { proposedSize = newValue }
    }
    public var _scale: CGFloat {
        get { scale }
        set { scale = newValue }
    }
    public var _isOpaque: Bool {
        get { isOpaque }
        set { isOpaque = newValue }
    }
}

// MARK: OpenURLOptions

/// As opções de quem pediu para abrir uma URL, entregues ao `onOpenURL(perform:)` de dois argumentos. No macOS o
/// SwiftUI entrega `nil` para as aberturas comuns (Launch Services, `NSWorkspace.open`), e é o que o mOS faz. Os campos
/// que dependem do UIKit (`uiSceneOpenURLOptions`) e do BackBoard (`originatingProcess`) não existem no macOS.
public struct OpenURLOptions {
    package var _referrerURL: URL?
    package var _sourceApplication: String?

    package init(referrerURL: URL? = nil, sourceApplication: String? = nil) {
        _referrerURL = referrerURL
        _sourceApplication = sourceApplication
    }

    /// A URL de onde veio o pedido, quando o sistema a conhece.
    public var referrerURL: URL? { _referrerURL }
    /// O bundle id do app que pediu a abertura, quando o sistema o conhece.
    public var sourceApplication: String? { _sourceApplication }
}

extension View {
    /// Como o `onOpenURL(perform:)` de um argumento, com as opções da abertura (sempre `nil` no mOS, como nas
    /// aberturas comuns do macOS).
    nonisolated public func onOpenURL(perform action: @escaping (URL, OpenURLOptions?) -> ()) -> some View {
        onOpenURL { (url: URL) in action(url, nil) }
    }
}

// MARK: InterfaceIdiom

/// O tipo de interface em que a view roda (Mac, iPhone, iPad...). Os apps comparam o `EnvironmentValues.interfaceIdiom`
/// com `.mac`, `.pad` etc. Por baixo fica o `AnyInterfaceIdiom` do Core, o tipo que o grafo usa no `StaticIf`. O
/// protocolo `package` homônimo do Core (`OpenSwiftUICore.InterfaceIdiom`) continua sendo o dos tipos concretos.
public struct InterfaceIdiom: Equatable {
    package let _base: AnyInterfaceIdiom

    package init(_ base: AnyInterfaceIdiom) { _base = base }

    public static var mac: InterfaceIdiom { InterfaceIdiom(AnyInterfaceIdiom(.mac)) }
    public static var macCatalyst: InterfaceIdiom { InterfaceIdiom(AnyInterfaceIdiom(.macCatalyst)) }
    public static var phone: InterfaceIdiom { InterfaceIdiom(AnyInterfaceIdiom(.phone)) }
    public static var pad: InterfaceIdiom { InterfaceIdiom(AnyInterfaceIdiom(.pad)) }
    public static var vision: InterfaceIdiom { InterfaceIdiom(AnyInterfaceIdiom(.vision)) }

    public static func == (lhs: InterfaceIdiom, rhs: InterfaceIdiom) -> Bool { lhs._base == rhs._base }
}

extension EnvironmentValues {
    /// O idioma da interface deste processo: `.mac`, como num app AppKit do macOS (todo processo SwiftUI do mOS é um).
    /// Não vem do `_GraphInputs.defaultInterfaceIdiom` do Core: o build troca `os(macOS)` por `false` no Core, e lá
    /// esse padrão sai `.nokit`.
    public var interfaceIdiom: InterfaceIdiom { .mac }
}

// MARK: LazyLayout_V1: a raiz e a medida da subview

/// Os tipos do layout preguiçoso estão em Core/MOSFrenteCompatCore.swift. O `sizeThatFits` da subview fica aqui, numa
/// extensão do módulo de UI, como no SDK.
extension _LazyLayout_Subview_V1 {
    public func sizeThatFits(_ proposal: ProposedViewSize) -> CGSize { _base.sizeThatFits(proposal) }
}

/// A raiz variádica que põe as views de um `_VariadicView.Tree` sob um `LazyLayout_V1`. As views passam por um `Layout`
/// comum, que chama o `sizeThatFits` e o `place` do layout preguiçoso e aplica as posições devolvidas.
public struct _LazyLayoutRoot_V1<L: LazyLayout_V1>: _VariadicView_ViewRoot {
    public var layout: L
    public init(_ layout: L) { self.layout = layout }

    public func body(children: _VariadicView.Children) -> some View {
        _MOSAdaptadorLazyLayout(lazy: layout) { children }
    }
}

/// O `Layout` que hospeda um `LazyLayout_V1`. As subviews que o `place` não posiciona ficam fora da área visível, com
/// proposta zero.
struct _MOSAdaptadorLazyLayout<L: LazyLayout_V1>: Layout {
    var lazy: L
    typealias Cache = L.Cache

    var animatableData: L.AnimatableData {
        get { lazy.animatableData }
        set { lazy.animatableData = newValue }
    }

    func makeCache(subviews: Subviews) -> L.Cache { L.initialCache }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout L.Cache) -> CGSize {
        lazy.sizeThatFits(proposedSize: proposal, subviews: _LazyLayout_Subviews_V1(subviews),
                          context: _LazyLayout_SizeAndSpacingContext_V1(), cache: cache)
    }

    func spacing(subviews: Subviews, cache: inout L.Cache) -> ViewSpacing {
        lazy.spacing(subviews: _LazyLayout_Subviews_V1(subviews), context: _LazyLayout_SizeAndSpacingContext_V1(), cache: cache)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout L.Cache) {
        let area = CGRect(origin: .zero, size: bounds.size)
        var colocadas = _LazyLayout_Placements_V1(validRect: area)
        lazy.place(subviews: _LazyLayout_Subviews_V1(subviews),
                   context: _LazyLayout_PlacementContext_V1(size: bounds.size, visibleRect: area),
                   cache: &cache, in: &colocadas)
        var feitas = Set<Int>()
        for p in colocadas.subviews where p._index >= 0 && p._index < subviews.count && !feitas.contains(p._index) {
            feitas.insert(p._index)
            subviews[subviews.startIndex + p._index].place(
                at: CGPoint(x: bounds.minX + p._position.x, y: bounds.minY + p._position.y),
                anchor: p._anchor, proposal: p._proposal)
        }
        for i in 0..<subviews.count where !feitas.contains(i) {
            subviews[subviews.startIndex + i].place(at: CGPoint(x: bounds.minX - 100_000, y: bounds.minY - 100_000),
                                                    anchor: .topLeading, proposal: .zero)
        }
    }
}

// MARK: PrintingCommands

/// Os comandos de impressão do menu Arquivo: "Configurar Página…" e "Imprimir…" (⌘P), no lugar do grupo `.printItem`.
/// Eles mandam `runPageLayout:` e `print:` pela cadeia de respostas da janela principal, como os itens do macOS. Quem
/// responde é a view ou o documento em foco.
public struct PrintingCommands: Commands {
    public init() {}

    public var body: some Commands {
        CommandGroup(replacing: .printItem) {
            Button("Configurar Página…") { _mosMandarPelaCadeia("runPageLayout:") }
                .keyboardShortcut("p", modifiers: [.command, .shift])
            Button("Imprimir…") { _mosMandarPelaCadeia("print:") }
                .keyboardShortcut("p", modifiers: .command)
        }
    }
}

/// `tryToPerform:with:` a partir do primeiro respondedor da janela principal, que sobe a cadeia de respostas até a
/// janela, como o `sendAction(_:to: nil, from:)` do AppKit. O header do mOS não expõe o `sendAction` ao Swift.
func _mosMandarPelaCadeia(_ acao: String) {
    let app = mos_send(mos_class("NSApplication"), "sharedApplication")
    guard let janela = mos_send(app, "keyWindow") ?? mos_send(app, "mainWindow") else { return }
    let inicio = mos_send(janela, "firstResponder") ?? janela
    let sel = unsafeBitCast(Selector(acao), to: UnsafeMutableRawPointer.self)
    _ = mos_send_pp(inicio, "tryToPerform:with:", sel, nil)
}

// MARK: PPTTestCase

/// Um teste de desempenho de um app, no formato do harness de testes de desempenho da Apple (`View.onTest`). O mOS não
/// tem esse harness. O `onTest` chama o tratador ao aparecer só quando o processo sobe com `MOS_PPT_TESTE=<nome do teste>`,
/// e cada etapa do teste vai para o log (`PPTTestCase: <nome> início/fim/falha`).
public struct PPTTestCase {
    /// O nome de um teste.
    public struct Name: Hashable {
        package var _valor: String
        public init(_ valor: String) { _valor = valor }
    }

    /// Como o teste de rolagem rola.
    public enum ScrollMode: Hashable {
        /// Vai e volta.
        case oscillate
    }

    package var _nome: Name
    package var _parametros: [AnyHashable: Any]
    package init(nome: Name, parametros: [AnyHashable: Any] = [:]) { _nome = nome; _parametros = parametros }

    /// Os parâmetros do teste: as variáveis de ambiente `MOS_PPT_<CHAVE>` do processo, sem o prefixo.
    public var parameters: [AnyHashable: Any] { _parametros }

    package func _registrar(_ etapa: String) {
        print("PPTTestCase: \(_nome._valor) \(etapa)")
    }

    public func startTest() { _registrar("início") }
    public func finishTest() { _registrar("fim") }
    public func failTest(reason: String?) { _registrar("falha" + (reason.map { ": \($0)" } ?? "")) }

    /// O teste de rolagem: no mOS ele marca o início e o fim, sem medir quadros.
    public func performScrollTest(_ proxy: ScrollViewProxy) { performScrollTest(proxy, scrollMode: .oscillate) }
    public func performScrollTest(_ proxy: ScrollViewProxy, scrollMode: ScrollMode) {
        startTest()
        finishTest()
    }
    public func performScrollTest(_ proxy: ScrollViewProxy, onComplete: ((PPTTestCase) -> ())?) {
        performScrollTest(proxy, scrollMode: .oscillate)
        onComplete?(self)
    }
    /// O teste de redimensionamento: no mOS ele marca o início e o fim, sem redimensionar a janela.
    public func performResizeTest(onComplete: ((PPTTestCase) -> ())?) {
        startTest()
        finishTest()
        onComplete?(self)
    }
}

/// Os tratadores registrados por `View.onTest`, pelo nome do teste. O `runTest(_:options:)` do `NSHostingView` e do
/// `NSHostingController` roda o tratador daqui.
enum _MOSPPTRegistro {
    nonisolated(unsafe) static var tratadores: [String: (PPTTestCase) -> ()] = [:]

    static func rodar(_ nome: String, _ opcoes: [AnyHashable: Any]) {
        let caso = PPTTestCase(nome: PPTTestCase.Name(nome), parametros: opcoes)
        guard let tratador = tratadores[nome] else {
            caso._registrar("sem tratador registrado por onTest")
            return
        }
        tratador(caso)
    }
}

extension NSHostingView {
    /// Roda o teste `name` registrado por `View.onTest` na hierarquia, com `options` como parâmetros do caso.
    public func runTest(_ name: String, options: [AnyHashable: Any]) { _MOSPPTRegistro.rodar(name, options) }
}

extension NSHostingController {
    /// Roda o teste `name` registrado por `View.onTest` na hierarquia, com `options` como parâmetros do caso.
    public func runTest(_ name: String, options: [AnyHashable: Any]) { _MOSPPTRegistro.rodar(name, options) }
}

/// Uma NSHostingView para imprimir: a mesma hierarquia, desenhada para a operação de impressão do AppKit.
open class PrintingHostingView<Content: View>: NSHostingView<Content> {
    public required init(rootView: Content) { super.init(rootView: rootView) }
    public required init?(coder: NSCoder) { super.init(coder: coder) }
}

extension View {
    /// Registra o tratador do teste `name`. Ver `PPTTestCase`.
    nonisolated public func onTest(_ name: PPTTestCase.Name, handler: @escaping (PPTTestCase) -> ()) -> some View {
        onAppear {
            _MOSPPTRegistro.tratadores[name._valor] = handler
            let amb = ProcessInfo.processInfo.environment
            guard amb["MOS_PPT_TESTE"] == name._valor else { return }
            var parametros: [AnyHashable: Any] = [:]
            for (k, v) in amb where k.hasPrefix("MOS_PPT_") && k != "MOS_PPT_TESTE" { parametros[String(k.dropFirst(8))] = v }
            handler(PPTTestCase(nome: name, parametros: parametros))
        }
    }
}

// MARK: PickerContent

/// O conteúdo de um `Picker` montado por um `PickerBuilder`: opções com valor (`PickerOption`), agrupadas, desligadas ou
/// com atalho de teclado. Cada conteúdo vira as views marcadas com `tag` que o `Picker` de sempre já sabe mostrar.
public protocol PickerContent {
    associatedtype _IdentifiedView: View
    /// As views das opções, cada uma com o `tag` do seu valor.
    var _identifiedView: _IdentifiedView { get }
}

/// Uma opção de um `Picker`: o valor que ela escolhe e a view que a mostra.
public struct PickerOption<Value: Hashable, Label: View>: PickerContent {
    package var _valor: Value
    package var _rotulo: Label

    public init(value: Value, @ViewBuilder content: () -> Label) {
        _valor = value
        _rotulo = content()
    }

    public var _identifiedView: some View { _rotulo.tag(_valor) }
}

/// Duas partes de um conteúdo de `Picker`, uma depois da outra. O `PickerBuilder` encadeia as opções de um bloco assim.
public struct _TuplePickerContent<First: PickerContent, Second: PickerContent>: PickerContent {
    package var _primeiro: First
    package var _segundo: Second
    package init(_ primeiro: First, _ segundo: Second) { _primeiro = primeiro; _segundo = segundo }

    public var _identifiedView: TupleView<(First._IdentifiedView, Second._IdentifiedView)> {
        TupleView((_primeiro._identifiedView, _segundo._identifiedView))
    }
}

/// Um conteúdo de `Picker` desligado ou ligado (`PickerContent.disabled(_:)`).
public struct _DisabledPickerContent<Base: PickerContent>: PickerContent {
    package var _base: Base
    package var _desligado: Bool

    public var _identifiedView: some View { _base._identifiedView.disabled(_desligado) }
}

/// Um conteúdo de `Picker` com um atalho de teclado (`PickerContent.keyboardShortcut(_:modifiers:)`).
public struct _KeyboardShortcutPickerContent<Base: PickerContent>: PickerContent {
    package var _base: Base
    package var _tecla: KeyEquivalent
    package var _modificadores: EventModifiers

    public var _identifiedView: some View { _base._identifiedView.keyboardShortcut(_tecla, modifiers: _modificadores) }
}

extension PickerContent {
    public func disabled(_ disabled: Bool) -> _DisabledPickerContent<Self> {
        _DisabledPickerContent(_base: self, _desligado: disabled)
    }

    public func keyboardShortcut(_ key: KeyEquivalent, modifiers: EventModifiers = .command) -> _KeyboardShortcutPickerContent<Self> {
        _KeyboardShortcutPickerContent(_base: self, _tecla: key, _modificadores: modifiers)
    }
}

extension ForEach: PickerContent where Content: PickerContent {
    /// Um `ForEach` de opções vira um `ForEach` das views das opções, com os mesmos dados e as mesmas identidades.
    public var _identifiedView: ForEach<Data, ID, Content._IdentifiedView> {
        ForEach<Data, ID, Content._IdentifiedView>(self) { $0._identifiedView }
    }
}

extension ForEach where Content: PickerContent {
    /// Um `ForEach` de opções de `Picker`, identificadas pelo caminho `id`.
    public init(_ data: Data, id: KeyPath<Data.Element, ID>, @PickerBuilder<ID> content: @escaping (Data.Element) -> Content) {
        self.init(data, idGenerator: .keyPath(id), content: content)
    }
}

extension ForEach where ID == Data.Element.ID, Content: PickerContent, Data.Element: Identifiable {
    /// Um `ForEach` de opções de `Picker`, identificadas pelo `id` dos elementos.
    public init(_ data: Data, @PickerBuilder<ID> content: @escaping (Data.Element) -> Content) {
        self.init(data, idGenerator: .keyPath(\.id), content: content)
    }
}

/// O construtor de resultado do conteúdo de um `Picker` com opções (`Picker(selection:content:label:)`).
@resultBuilder
public struct PickerBuilder<SelectionValue: Hashable> {
    public static func buildExpression<C: PickerContent>(_ content: C) -> C { content }
    public static func buildPartialBlock<C: PickerContent>(first: C) -> C { first }
    public static func buildPartialBlock<A: PickerContent, B: PickerContent>(accumulated: A, next: B) -> _TuplePickerContent<A, B> {
        _TuplePickerContent(accumulated, next)
    }

    /// O conteúdo montado, como a view que o `Picker` hospeda.
    public struct Content<C: PickerContent>: View {
        package var _conteudo: C
        package init(_ conteudo: C) { _conteudo = conteudo }
        public var body: some View { _conteudo._identifiedView }
    }
}

extension Picker {
    public init<C: PickerContent>(
        selection: Binding<SelectionValue>,
        @PickerBuilder<SelectionValue> content: () -> C,
        @ViewBuilder label: () -> Label
    ) where Content == PickerBuilder<SelectionValue>.Content<C> {
        let montado = PickerBuilder<SelectionValue>.Content(content())
        self.init(selection: selection, content: { montado }, label: label)
    }
}

extension Picker where Label == Text {
    public init<C: PickerContent>(
        _ titleKey: LocalizedStringKey,
        selection: Binding<SelectionValue>,
        @PickerBuilder<SelectionValue> content: () -> C
    ) where Content == PickerBuilder<SelectionValue>.Content<C> {
        let montado = PickerBuilder<SelectionValue>.Content(content())
        self.init(selection: selection, content: { montado }) { Text(titleKey) }
    }
}

// MARK: ScrollEventState

/// O estado de rolagem que um `ScrollEventStateReader` entrega ao seu conteúdo.
public struct ScrollEventState {
    package var _rolando: Bool
    package init(rolando: Bool) { _rolando = rolando }
    /// Se uma rolagem está em curso. No mOS a rolagem não publica as suas fases, e o valor é sempre `false`.
    public var isScrolling: Bool { _rolando }
}

/// Monta o conteúdo a partir do estado de rolagem (`ScrollEventState`).
public struct ScrollEventStateReader<Content: View>: View {
    package var _conteudo: (ScrollEventState) -> Content
    public init(@ViewBuilder content: @escaping (ScrollEventState) -> Content) { _conteudo = content }
    public var body: some View { _conteudo(ScrollEventState(rolando: false)) }
}

// MARK: UIViewControllerRepresentable (SwiftUI de iOSSupport)

/// Um UIViewController do UIKit dentro de uma hierarquia SwiftUI, com as assinaturas do SwiftUI de iOSSupport (Mac
/// Catalyst). A ponte é a da `UIViewRepresentable` (MOSUIKitPonte.swift): a view do controlador entra pela NSView que o
/// UIKit do mOS dá para ela (`mos_uikit_vista_hospedeira`). Sem o UIKit carregado, a view fica vazia.
@available(macOS 10.15, *)
@preconcurrency
@MainActor
public protocol UIViewControllerRepresentable: View where Body == Never {
    associatedtype UIViewControllerType: UIViewController
    func makeUIViewController(context: Context) -> UIViewControllerType
    func updateUIViewController(_ uiViewController: UIViewControllerType, context: Context)
    func _resetUIViewController(_ uiViewController: UIViewControllerType, coordinator: Coordinator, destroy: () -> Void)
    static func dismantleUIViewController(_ uiViewController: UIViewControllerType, coordinator: Coordinator)
    associatedtype Coordinator = Void
    func makeCoordinator() -> Coordinator
    func _identifiedViewTree(in uiViewController: UIViewControllerType) -> _IdentifiedViewTree
    func sizeThatFits(_ proposal: ProposedViewSize, uiViewController: UIViewControllerType, context: Context) -> CGSize?
    static func _layoutOptions(_ provider: UIViewControllerType) -> LayoutOptions
    typealias Context = UIViewControllerRepresentableContext<Self>
    typealias LayoutOptions = _PlatformViewRepresentableLayoutOptions
}

extension UIViewControllerRepresentable where Coordinator == () {
    public func makeCoordinator() -> Coordinator { () }
}

extension UIViewControllerRepresentable {
    public func _resetUIViewController(_ uiViewController: UIViewControllerType, coordinator: Coordinator, destroy: () -> Void) {
        destroy()
    }
    public static func dismantleUIViewController(_ uiViewController: UIViewControllerType, coordinator: Coordinator) {}
    public func _identifiedViewTree(in uiViewController: UIViewControllerType) -> _IdentifiedViewTree { .empty }
    public func sizeThatFits(_ proposal: ProposedViewSize, uiViewController: UIViewControllerType, context: Context) -> CGSize? {
        nil
    }
    public static func _layoutOptions(_ provider: UIViewControllerType) -> LayoutOptions { .init(rawValue: 1) }
    public var body: Never { fatalError("body de uma UIViewControllerRepresentable não existe: \(Self.self)") }

    nonisolated public static func _makeView(view: _GraphValue<Self>, inputs: _ViewInputs) -> _ViewOutputs {
        _MOSRepresentableView<_MOSUIViewControllerBridge<Self>>._makeView(view: view[\._mosBridgedVC], inputs: inputs)
    }
    nonisolated public static func _makeViewList(view: _GraphValue<Self>, inputs: _ViewListInputs) -> _ViewListOutputs {
        _MOSRepresentableView<_MOSUIViewControllerBridge<Self>>._makeViewList(view: view[\._mosBridgedVC], inputs: inputs)
    }

    nonisolated var _mosBridgedVC: _MOSRepresentableView<_MOSUIViewControllerBridge<Self>> {
        .init(bridge: _MOSUIViewControllerBridge(base: self))
    }
}

@available(macOS 10.15, *)
@preconcurrency
@MainActor
public struct UIViewControllerRepresentableContext<Representable> where Representable: UIViewControllerRepresentable {
    var values: RepresentableContextValues
    public let coordinator: Representable.Coordinator
    public var transaction: Transaction { values.transaction }
    public var environment: EnvironmentValues { values.environment }

    init(coordinator: Representable.Coordinator, transaction: Transaction, environment: EnvironmentValues) {
        values = RepresentableContextValues(preferenceBridge: nil, transaction: transaction, environmentStorage: .eager(environment))
        self.coordinator = coordinator
    }
}

/// A NSView que desenha a UIView de um controlador, pedida ao UIKit do mOS (a mesma função da `UIViewRepresentable`).
private func _mosHospedeiraDoControlador(_ controlador: UIViewController) -> NSView {
    typealias Funcao = @convention(c) (UnsafeMutableRawPointer) -> UnsafeMutableRawPointer?
    struct Cache { nonisolated(unsafe) static var funcao: Funcao? = {
        guard let p = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "mos_uikit_vista_hospedeira") else { return nil }
        return unsafeBitCast(p, to: Funcao.self)
    }() }
    if let f = Cache.funcao, let p = f(Unmanaged.passUnretained(controlador.view as AnyObject).toOpaque()) {
        return Unmanaged<NSView>.fromOpaque(p).takeUnretainedValue()
    }
    return NSView(frame: .zero)
}

struct _MOSUIViewControllerBridge<R: UIViewControllerRepresentable>: _MOSBridge {
    let base: R
    func makeCoordinator() -> R.Coordinator { base.makeCoordinator() }
    func make(_ c: R.Coordinator, _ t: Transaction, _ e: EnvironmentValues) -> R.UIViewControllerType {
        base.makeUIViewController(context: .init(coordinator: c, transaction: t, environment: e))
    }
    func update(_ p: R.UIViewControllerType, _ c: R.Coordinator, _ t: Transaction, _ e: EnvironmentValues) {
        base.updateUIViewController(p, context: .init(coordinator: c, transaction: t, environment: e))
        _mosHospedeiraDoControlador(p).needsDisplay = true
    }
    static func dismantle(_ p: R.UIViewControllerType, _ c: R.Coordinator) { R.dismantleUIViewController(p, coordinator: c) }
    func view(of p: R.UIViewControllerType) -> NSView { _mosHospedeiraDoControlador(p) }
    func sizeThatFits(_ proposal: ProposedViewSize, _ p: R.UIViewControllerType, _ c: R.Coordinator, _ e: EnvironmentValues) -> CGSize? {
        base.sizeThatFits(proposal, uiViewController: p, context: .init(coordinator: c, transaction: Transaction.current, environment: e))
    }
    func overrideSize(_ size: inout CGSize, _ proposal: _ProposedSize, _ p: R.UIViewControllerType) {}
}

// MARK: UIHostingController: opções de tamanho e áreas seguras

/// Que tamanhos o `UIHostingController` publica a partir do tamanho ideal da hierarquia SwiftUI.
public struct UIHostingControllerSizingOptions: OptionSet, Sendable {
    public let rawValue: Int
    public init(rawValue: Int) { self.rawValue = rawValue }
    /// Publica o tamanho ideal como `preferredContentSize` do controlador.
    public static var preferredContentSize: UIHostingControllerSizingOptions { .init(rawValue: 1 << 0) }
    /// Publica o tamanho ideal como tamanho intrínseco da view do controlador.
    public static var intrinsicContentSize: UIHostingControllerSizingOptions { .init(rawValue: 1 << 1) }
}

extension UIHostingController {
    /// As áreas seguras que a hierarquia respeita. O mOS não tem áreas seguras no UIKit, e o valor é ignorado.
    public var safeAreaRegions: SafeAreaRegions {
        get { .all }
        set {}
    }
}

// MARK: TextInputAutocapitalization

/// Como um campo de texto põe maiúsculas sozinho (SwiftUI de iOSSupport). O teclado do Mac não corrige, e o mOS guarda
/// o pedido sem mudar o texto digitado.
public struct TextInputAutocapitalization: Sendable {
    package var _modo: Int
    package init(_ modo: Int) { _modo = modo }
    public static var never: TextInputAutocapitalization { .init(0) }
    public static var words: TextInputAutocapitalization { .init(1) }
    public static var sentences: TextInputAutocapitalization { .init(2) }
    public static var characters: TextInputAutocapitalization { .init(3) }
}

extension View {
    nonisolated public func textInputAutocapitalization(_ autocapitalization: TextInputAutocapitalization?) -> some View { self }
}

// MARK: EditButton

/// O botão Editar/OK de uma lista (SwiftUI de iOSSupport). O `EnvironmentValues.editMode` não existe no macOS, e o botão
/// só alterna o próprio título.
public struct EditButton: View {
    @State private var _editando = false
    public init() {}
    public var body: some View {
        Button(_editando ? "OK" : "Editar") { _editando.toggle() }
    }
}

// MARK: UIApplicationDelegateAdaptor

/// O delegate de app do UIKit de um app SwiftUI de iOSSupport. Cria o delegate uma vez por processo e, se ele responde,
/// chama `application:didFinishLaunchingWithOptions:` na volta seguinte do laço principal.
@propertyWrapper
public struct UIApplicationDelegateAdaptor<DelegateType>: DynamicProperty where DelegateType: NSObject {
    package let _delegado: DelegateType

    public init(_ delegateType: DelegateType.Type = DelegateType.self) {
        if let d = _MOSUIDelegadoUnico.instancia as? DelegateType {
            _delegado = d
            return
        }
        let d = delegateType.init()
        _MOSUIDelegadoUnico.instancia = d
        _delegado = d
        let sel = Selector(("application:didFinishLaunchingWithOptions:"))
        if d.responds(to: sel) {
            let ref = Unmanaged.passUnretained(d).toOpaque()
            DispatchQueue.main.async {
                let app = mos_class("UIApplication").flatMap { mos_send($0, "sharedApplication") }
                _ = mos_send_pp(ref, "application:didFinishLaunchingWithOptions:", app, nil)
            }
        }
    }

    public var wrappedValue: DelegateType { _delegado }
}

enum _MOSUIDelegadoUnico {
    nonisolated(unsafe) static var instancia: AnyObject?
}

// MARK: compartilhar e acessibilidade do AppKit

extension View {
    /// Filtra os serviços de compartilhamento (NSSharingService) que o ShareLink e o menu de compartilhar oferecem.
    /// O mOS não tem serviços de compartilhamento do sistema: a lista que chega ao filtro é vazia, e o filtro é guardado
    /// sem mudar o desenho.
    nonisolated public func sharingServices(_ filter: @escaping ([Any], [NSSharingService]) -> [NSSharingService]) -> some View {
        _ = filter([], [])
        return self
    }

    /// O subpapel de acessibilidade do AppKit (NSAccessibilitySubrole) do elemento. O mOS não tem leitor de tela que leia
    /// subpapéis: o elemento fica marcado como acessível, como os outros atributos do AppKit desta camada.
    nonisolated public func accessibilitySubrole(_ subrole: NSAccessibilitySubrole) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityAddTraits([])
    }
}

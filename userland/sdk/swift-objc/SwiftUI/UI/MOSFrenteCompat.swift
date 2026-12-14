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

// mOS — lote 41 do SwiftUI (Core): o _detached(with:_:) do SwiftUICore do SDK (_Detachable, _DetachableProperties,
// _DetachedView, _DetachedPlaceholder, _DetachedKey, _EmptyDetached), com os nomes e o leiaute do
// x86_64-apple-macos.swiftinterface do SwiftUICore.
// O _DetachedView mostra transform(placeholder), e o placeholder mostra o conteúdo no lugar em que o transform o pôs.
// O mOS não separa o conteúdo das propriedades de detachedProperties (posição, tamanho, ambiente, transação): o
// conteúdo herda as do lugar do placeholder, como uma view comum. matches(key:) fica registrado, mas o grafo do mOS
// não filtra as preferências por ele.
// Fora: o _ImpossibleActor (um ator global), porque o Core do mOS compila sem _Concurrency.
public import Foundation

// MARK: - Protocolo e propriedades

public protocol _Detachable {
    static func matches<K>(key: K.Type) -> Bool where K: PreferenceKey
    static var detachedProperties: _DetachableProperties { get }
}

public struct _DetachableProperties: OptionSet, Sendable {
    public let rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public static let position = _DetachableProperties(rawValue: 1 << 0)
    public static let dimensions = _DetachableProperties(rawValue: 1 << 1)
    public static let environment = _DetachableProperties(rawValue: 1 << 2)
    public static let transaction = _DetachableProperties(rawValue: 1 << 3)
    public static let layout: _DetachableProperties = [.position, .dimensions]
    public static let all: _DetachableProperties = [.position, .dimensions, .environment, .transaction]

    public typealias ArrayLiteralElement = _DetachableProperties
    public typealias Element = _DetachableProperties
    public typealias RawValue = UInt32
}

extension _Detachable {
    public static var detachedProperties: _DetachableProperties { .all }
}

// MARK: - Views

@frozen nonisolated public struct _DetachedView<Detached, Content, Child>: View, PrimitiveView
where Detached: _Detachable, Content: View, Child: View {
    public var content: Content
    public var transform: (_DetachedPlaceholder<Detached>) -> Child

    @inlinable nonisolated public init(content: Content, transform: @escaping (_DetachedPlaceholder<Detached>) -> Child) {
        self.content = content
        self.transform = transform
    }

    var _mosCorpo: Child { transform(_DetachedPlaceholder(conteudo: AnyView(content))) }

    public static func _makeView(view: _GraphValue<_DetachedView<Detached, Content, Child>>,
                                 inputs: _ViewInputs) -> _ViewOutputs {
        Child._makeView(view: view[\._mosCorpo], inputs: inputs)
    }

    public static func _makeViewList(view: _GraphValue<_DetachedView<Detached, Content, Child>>,
                                     inputs: _ViewListInputs) -> _ViewListOutputs {
        Child._makeViewList(view: view[\._mosCorpo], inputs: inputs)
    }

    public typealias Body = Never
}

nonisolated public struct _DetachedPlaceholder<Detached>: View, PrimitiveView where Detached: _Detachable {
    let conteudo: AnyView

    init(conteudo: AnyView) { self.conteudo = conteudo }

    var _mosConteudo: AnyView { conteudo }

    public static func _makeView(view: _GraphValue<_DetachedPlaceholder<Detached>>, inputs: _ViewInputs) -> _ViewOutputs {
        AnyView._makeView(view: view[\._mosConteudo], inputs: inputs)
    }

    public static func _makeViewList(view: _GraphValue<_DetachedPlaceholder<Detached>>,
                                     inputs: _ViewListInputs) -> _ViewListOutputs {
        AnyView._makeViewList(view: view[\._mosConteudo], inputs: inputs)
    }

    public typealias Body = Never
}

extension View {
    @inlinable public func _detached<T, U>(with _: T.Type = T.self,
                                           _ transform: @escaping (_DetachedPlaceholder<T>) -> U) -> some View
    where T: _Detachable, U: View {
        return _DetachedView(content: self, transform: transform)
    }

    @inlinable public func _detached<T>(_ transform: @escaping (_DetachedPlaceholder<_EmptyDetached>) -> T) -> some View
    where T: View {
        return _DetachedView(content: self, transform: transform)
    }
}

// MARK: - Tipos de separação

public struct _DetachedKey<Key>: _Detachable where Key: PreferenceKey {
    public static func matches<K>(key: K.Type) -> Bool where K: PreferenceKey { K.self == Key.self }
}

public struct _EmptyDetached: _Detachable {
    public static func matches<K>(key: K.Type) -> Bool where K: PreferenceKey { false }
    public static var detachedProperties: _DetachableProperties { [] }
}

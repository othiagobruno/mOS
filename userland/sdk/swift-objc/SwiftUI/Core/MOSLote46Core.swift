// mOS — lote 46 do SwiftUI (Core): dois tipos `package` do SwiftUICore do SDK que o código inlinable dos apps usa,
// com os nomes do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - IsLeafTraitKey: o traço que marca uma view como folha (padrão true).
//  - _OnChangeValuesPack: os valores de um onChange com vários valores (um pacote de parâmetros), Equatable valor a
//    valor.
public import Foundation

@usableFromInline
package struct IsLeafTraitKey: _ViewTraitKey {
    @inlinable package static var defaultValue: Bool { true }
    @usableFromInline package typealias Value = Bool
}

@usableFromInline
package struct _OnChangeValuesPack<each V>: Equatable where repeat each V: Equatable {
    @usableFromInline package var values: (repeat each V)

    @usableFromInline package init(_ values: repeat each V) {
        self.values = (repeat each values)
    }

    @usableFromInline package static func == (lhs: _OnChangeValuesPack<repeat each V>,
                                               rhs: _OnChangeValuesPack<repeat each V>) -> Bool {
        for (a, b) in repeat (each lhs.values, each rhs.values) {
            if a != b { return false }
        }
        return true
    }
}

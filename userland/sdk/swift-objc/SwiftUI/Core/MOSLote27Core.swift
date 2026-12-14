// mOS: lote 27 do SwiftUICore. O comportamento de compartilhamento de uma janela aberta pelo OpenWindowAction e as
// chamadas assíncronas que o recebem. O mOS não compartilha janelas (SharePlay): a janela abre como numa chamada
// comum e o pedido de compartilhar não é levado adiante.
public import Foundation

@available(macOS 15.0, *)
extension OpenWindowAction {
    public struct SharingBehavior: Sendable {
        internal let tipo: Int
        public static var requested: SharingBehavior { SharingBehavior(tipo: 0) }
        public static var required: SharingBehavior { SharingBehavior(tipo: 1) }
    }

    @MainActor
    public func callAsFunction<D>(value: D, sharingBehavior: SharingBehavior) async throws
    where D: Decodable, D: Encodable, D: Hashable {
        callAsFunction(value: value)
    }

    @MainActor
    public func callAsFunction(id: String, sharingBehavior: SharingBehavior) async throws {
        callAsFunction(id: id)
    }

    @MainActor
    public func callAsFunction<D>(id: String, value: D, sharingBehavior: SharingBehavior) async throws
    where D: Decodable, D: Encodable, D: Hashable {
        callAsFunction(id: id, value: value)
    }
}

// mOS: lote 37 do SwiftUI. SpatialEventGesture: no macOS os eventos espaciais são os do ponteiro. O gesto entrega
// uma coleção com um evento `.pointer` ativo a cada movimento do arrasto com o botão apertado (o arrasto do mOS não
// entrega um valor no fim, então a fase `.ended` não aparece).
public import Foundation
public import OpenSwiftUICore

@available(macOS 15.0, *)
nonisolated public struct SpatialEventGesture: PrimitiveGesture, PubliclyPrimitiveGesture, Gesture {
    public let coordinateSpace: CoordinateSpace

    nonisolated public init(coordinateSpace: any CoordinateSpaceProtocol = .local) {
        self.coordinateSpace = coordinateSpace.coordinateSpace
    }

    public typealias Value = SpatialEventCollection

    /// O corpo interno: o arrasto sem distância mínima, com cada posição virando um evento do ponteiro.
    public var internalBody: some Gesture<SpatialEventCollection> {
        DragGesture(minimumDistance: 0, coordinateSpace: coordinateSpace).map { v in
            SpatialEventCollection(_eventos: [SpatialEventCollection.Event(
                id: SpatialEventCollection.Event.ID(_valor: 0), timestamp: v.time.timeIntervalSinceReferenceDate,
                kind: .pointer, location: v.location, phase: .active)])
        }
    }

    public static func _makeGesture(gesture: _GraphValue<SpatialEventGesture>, inputs: _GestureInputs)
        -> _GestureOutputs<SpatialEventCollection> {
        makeGesture(gesture: gesture, inputs: inputs)
    }

    public typealias Body = Never
}

@available(macOS 15.0, *)
extension SpatialEventCollection: Equatable {
    public static func == (a: SpatialEventCollection, b: SpatialEventCollection) -> Bool { a._eventos == b._eventos }
}

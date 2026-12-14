// As operações vetoriais da mola usam a origem zero. Só a posição volta ao
// referencial do chamador. Velocidade e força já são vetores de diferença.
public import Foundation

@available(macOS 14.0, *)
extension Spring {
    public func settlingDuration<V: Animatable>(fromValue: V, toValue: V, initialVelocity: V,
                                                 epsilon: Double) -> TimeInterval {
        settlingDuration(target: toValue.animatableData - fromValue.animatableData,
                         initialVelocity: initialVelocity.animatableData, epsilon: epsilon)
    }

    public func value<V: Animatable>(fromValue: V, toValue: V, initialVelocity: V, time: TimeInterval) -> V {
        var resultado = fromValue
        resultado.animatableData += value(target: toValue.animatableData - fromValue.animatableData,
                                          initialVelocity: initialVelocity.animatableData, time: time)
        return resultado
    }

    public func velocity<V: Animatable>(fromValue: V, toValue: V, initialVelocity: V, time: TimeInterval) -> V {
        var resultado = initialVelocity
        resultado.animatableData = velocity(target: toValue.animatableData - fromValue.animatableData,
                                             initialVelocity: initialVelocity.animatableData, time: time)
        return resultado
    }

    public func force<V: Animatable>(fromValue: V, toValue: V, position: V, velocity: V) -> V {
        var resultado = velocity
        resultado.animatableData = force(target: toValue.animatableData - fromValue.animatableData,
                                         position: position.animatableData - fromValue.animatableData,
                                         velocity: velocity.animatableData)
        return resultado
    }
}

// mOS — RealityFoundation, onda 7: os construtores que o módulo RealityKit usa e que o SDK não publica.
// No SDK da Apple, as extensões de RealityKit que recebem NSColor (luzes, cores de material) criam os valores do
// RealityFoundation por SPI. Aqui também: @_spi(RealityKit) public, sobre os construtores internos da onda 6, para o
// módulo RealityKit (userland/sdk/swift-objc/RealityKit) importar com @_spi(RealityKit) import RealityFoundation.
import Foundation
import CoreGraphics

extension DirectionalLightComponent {
    @_spi(RealityKit) public init(__cgColor cor: CGColor, intensity: Float, isRealWorldProxy: Bool) {
        self.init(_cor: cor, intensidade: intensity, proxy: isRealWorldProxy)
    }
}

extension SpotLightComponent {
    @_spi(RealityKit) public init(__cgColor cor: CGColor, intensity: Float, innerAngleInDegrees: Float, outerAngleInDegrees: Float, attenuationRadius: Float) {
        self.init(_cor: cor, intensidade: intensity, interno: innerAngleInDegrees, externo: outerAngleInDegrees, raio: attenuationRadius)
    }
}

extension PhysicallyBasedMaterial.BaseColor {
    @_spi(RealityKit) public init(__tint tint: CGColor, texture: PhysicallyBasedMaterial.Texture?) {
        self.init(_tint: tint, texture: texture)
    }
}

extension PhysicallyBasedMaterial.EmissiveColor {
    @_spi(RealityKit) public init(__color cor: CGColor, texture: PhysicallyBasedMaterial.Texture?) {
        self.init(_cor: cor, texture: texture)
    }
}

extension PhysicallyBasedMaterial.SheenColor {
    @_spi(RealityKit) public init(__tint tint: CGColor, texture: PhysicallyBasedMaterial.Texture?) {
        self.init(_tint: tint, texture: texture)
    }
}

extension LoadRequest {
    @_spi(RealityKit) public convenience init(__result resultado: Result<Output, any Error>) {
        self.init(_resultado: resultado)
    }
}

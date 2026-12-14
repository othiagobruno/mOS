// mOS — RealityFoundation, onda 10 (grupo B): CustomReflectable dos tipos que o RealityFoundation do macOS conforma
// (o espelho mostra as propriedades públicas, não o armazenamento interno; as coleções mostram os elementos).
import Foundation
import simd

extension AnyMeshBuffer: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["id": id, "count": count, "rate": rate, "elementType": elementType], displayStyle: .struct) }
}

extension ModelSortGroup: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["depthPass": depthPass, "planarUIPlacement": planarUIPlacement], displayStyle: .struct) }
}

extension PortalMaterial: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["triangleFillMode": triangleFillMode], displayStyle: .struct) }
}

extension WorldComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: [:], displayStyle: .struct) }
}

extension PortalComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["targetEntity": targetEntity, "clippingPlane": clippingPlane], displayStyle: .struct) }
}

extension MaterialParameters.Texture: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["resource": resource, "uvIndex": uvIndex], displayStyle: .struct) }
}

extension InputTargetComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["isEnabled": isEnabled, "allowedInputTypes": allowedInputTypes], displayStyle: .struct) }
}

extension RenderLayerComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["layers": layers], displayStyle: .struct) }
}

extension SpatialAudioComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["gain": gain, "directLevel": directLevel, "reverbLevel": reverbLevel, "directivity": directivity], displayStyle: .struct) }
}

extension ModelSortGroupComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["group": group, "order": order], displayStyle: .struct) }
}

extension PhysicallyBasedMaterial: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["baseColor": baseColor, "metallic": metallic, "roughness": roughness, "emissiveColor": emissiveColor, "emissiveIntensity": emissiveIntensity, "specular": specular, "clearcoat": clearcoat, "clearcoatRoughness": clearcoatRoughness, "opacityThreshold": opacityThreshold, "faceCulling": faceCulling, "blending": blending, "normal": normal, "ambientOcclusion": ambientOcclusion, "anisotropyLevel": anisotropyLevel, "anisotropyAngle": anisotropyAngle, "sheen": sheen, "textureCoordinateTransform": textureCoordinateTransform, "secondaryTextureCoordinateTransform": secondaryTextureCoordinateTransform, "triangleFillMode": triangleFillMode], displayStyle: .struct) }
}

extension GroundingShadowComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["castsShadow": castsShadow], displayStyle: .struct) }
}

extension ImageBasedLightComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["source": source, "inheritsRotation": inheritsRotation, "intensityExponent": intensityExponent], displayStyle: .struct) }
}

extension AnimationLibraryComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["animations": animations, "defaultKey": defaultKey], displayStyle: .struct) }
}

extension PhysicsSimulationComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["solverIterations": solverIterations, "gravity": gravity, "collisionOptions": collisionOptions], displayStyle: .struct) }
}

extension CharacterControllerComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["radius": radius, "height": height, "skinWidth": skinWidth, "slopeLimit": slopeLimit, "stepLimit": stepLimit, "upVector": upVector, "collisionFilter": collisionFilter], displayStyle: .struct) }
}

extension ImageBasedLightReceiverComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["imageBasedLight": imageBasedLight], displayStyle: .struct) }
}

extension CharacterControllerStateComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["velocity": velocity, "isOnGround": isOnGround], displayStyle: .struct) }
}

extension AudioMixGroup: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["name": name, "gain": gain, "speed": speed, "isMuted": isMuted], displayStyle: .struct) }
}

extension MeshInstanceCollection: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _itens, displayStyle: .collection) }
}

extension MeshModelCollection: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _itens, displayStyle: .collection) }
}

extension MeshPartCollection: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _itens, displayStyle: .collection) }
}

extension MeshSkeletonCollection: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _itens, displayStyle: .collection) }
}

extension AudioMixGroupsComponent: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, unlabeledChildren: _rkGrupos, displayStyle: .collection) }
}

extension CustomMaterial: CustomReflectable {
    public var customMirror: Mirror { Mirror(self, children: ["lightingModel": lightingModel, "baseColor": baseColor, "metallic": metallic, "roughness": roughness, "emissiveColor": emissiveColor, "specular": specular, "opacityThreshold": opacityThreshold as Any, "faceCulling": faceCulling, "blending": blending, "normal": normal, "ambientOcclusion": ambientOcclusion, "clearcoat": clearcoat, "clearcoatRoughness": clearcoatRoughness, "textureCoordinateTransform": textureCoordinateTransform, "secondaryTextureCoordinateTransform": secondaryTextureCoordinateTransform, "custom": custom, "triangleFillMode": triangleFillMode], displayStyle: .struct) }
}

// mOS — onda 11: as propriedades Swift que o overlay AVFoundation da Apple dá às classes de captura (os tipos de pixel
// como [OSType], os espaços de cor, as dimensões máximas de foto, as faixas de zoom), sobre o avcapture.c do
// libSystem. O que o libSystem não tem (só depois de -respondsToSelector:) responde como uma câmera de Mac comum: sem
// flash, sem RAW, sem profundidade, sem zoom óptico, espaço de cor sRGB e a resolução de foto do próprio formato.
import Foundation
import AVFoundation.Onda11
import CoreMedia
import CoreGraphics

internal func _avmosNumeros(_ a: NSArray?) -> [NSNumber] {
    guard let a = a else { return [] }
    return [AnyObject]._unconditionallyBridgeFromObjectiveC(a).compactMap { $0 as? NSNumber }
}

/// O formato de pixel BGRA de 32 bits ('BGRA'), o que o mOS entrega nas prévias.
internal let _avmosBGRA: OSType = 0x4247_5241

extension AVCaptureDevice.Format {
    public var supportedColorSpaces: [AVCaptureColorSpace] {
        guard _avmosTem(self, "supportedColorSpaces") else { return [.sRGB] }
        return _avmosNumeros(__supportedColorSpaces as NSArray).compactMap { AVCaptureColorSpace(rawValue: $0.intValue) }
    }

    public var supportedMaxPhotoDimensions: [CMVideoDimensions] {
        if _avmosTem(self, "supportedMaxPhotoDimensions") {
            return [AnyObject]._unconditionallyBridgeFromObjectiveC(__supportedMaxPhotoDimensions as NSArray).compactMap { o in
                guard let v = o as? NSValue else { return nil }
                var d = CMVideoDimensions(width: 0, height: 0)
                withUnsafeMutableBytes(of: &d) { v.getValue($0.baseAddress!, size: MemoryLayout<CMVideoDimensions>.size) }
                return d
            }
        }
        guard _avmosTem(self, "highResolutionStillImageDimensions") else { return [] }
        let d = highResolutionStillImageDimensions
        return d.width > 0 && d.height > 0 ? [d] : []
    }

    public var recommendedLensApertureStops: [Float] {
        guard _avmosTem(self, "recommendedLensApertureStops") else { return [] }
        return _avmosNumeros(__recommendedLensApertureStops as NSArray).map { $0.floatValue }
    }

    internal static func _avmosFaixa(_ o: Any?, _ min: String, _ max: String) -> (Double, Double)? {
        guard let r = o as? NSObject, _avmosTem(r, min), _avmosTem(r, max),
              let a = r.value(forKey: min._bridgeToObjectiveC()) as? NSNumber,
              let b = r.value(forKey: max._bridgeToObjectiveC()) as? NSNumber else { return nil }
        return (a.doubleValue, b.doubleValue)
    }

    public var systemRecommendedVideoZoomRange: ClosedRange<CGFloat>? {
        guard _avmosTem(self, "systemRecommendedVideoZoomRange"),
              let (a, b) = Self._avmosFaixa(__systemRecommendedVideoZoomRange, "minZoomFactor", "maxZoomFactor"), a <= b
        else { return nil }
        return CGFloat(a)...CGFloat(b)
    }

    public var systemRecommendedExposureBiasRange: ClosedRange<Float>? {
        guard _avmosTem(self, "systemRecommendedExposureBiasRange"),
              let (a, b) = Self._avmosFaixa(__systemRecommendedExposureBiasRange, "minExposureBias", "maxExposureBias"), a <= b
        else { return nil }
        return Float(a)...Float(b)
    }

    public var secondaryNativeResolutionZoomFactors: [CGFloat] {
        guard _avmosTem(self, "secondaryNativeResolutionZoomFactors") else { return [] }
        return _avmosNumeros(__secondaryNativeResolutionZoomFactors as NSArray).map { CGFloat($0.doubleValue) }
    }

    public var supportedVideoZoomRangesForDepthDataDelivery: [ClosedRange<CGFloat>] {
        guard _avmosTem(self, "supportedVideoZoomRangesForDepthDataDelivery") else { return [] }
        return [AnyObject]._unconditionallyBridgeFromObjectiveC(__supportedVideoZoomRangesForDepthDataDelivery as NSArray)
            .compactMap { o -> ClosedRange<CGFloat>? in
                guard let (a, b) = Self._avmosFaixa(o, "minZoomFactor", "maxZoomFactor"), a <= b else { return nil }
                return CGFloat(a)...CGFloat(b)
            }
    }

    public var supportedVideoZoomFactorsForDepthDataDelivery: [CGFloat] {
        guard _avmosTem(self, "supportedVideoZoomFactorsForDepthDataDelivery") else { return [] }
        return _avmosNumeros(__supportedVideoZoomFactorsForDepthDataDelivery as NSArray).map { CGFloat($0.doubleValue) }
    }
}

extension AVCaptureVideoDataOutput {
    public var availableVideoPixelFormatTypes: [OSType] {
        guard _avmosTem(self, "availableVideoCVPixelFormatTypes") else { return [_avmosBGRA] }
        return _avmosNumeros(__availableVideoCVPixelFormatTypes as NSArray).map { $0.uint32Value }
    }
}

extension AVCapturePhotoOutput {
    public var supportedFlashModes: [AVCaptureDevice.FlashMode] {
        guard _avmosTem(self, "supportedFlashModes") else { return [] }
        return _avmosNumeros(__supportedFlashModes as NSArray).compactMap { AVCaptureDevice.FlashMode(rawValue: $0.intValue) }
    }

    public var availablePhotoPixelFormatTypes: [OSType] {
        guard _avmosTem(self, "availablePhotoPixelFormatTypes") else { return [] }
        return _avmosNumeros(__availablePhotoPixelFormatTypes as NSArray).map { $0.uint32Value }
    }

    public var availableRawPhotoPixelFormatTypes: [OSType] {
        guard _avmosTem(self, "availableRawPhotoPixelFormatTypes") else { return [] }
        return _avmosNumeros(__availableRawPhotoPixelFormatTypes as NSArray).map { $0.uint32Value }
    }

    /// Sem o método: os formatos sem compressão só cabem em TIFF (public.tiff), como no macOS.
    public func supportedPhotoPixelFormatTypes(for fileType: AVFileType) -> [NSNumber] {
        if _avmosTem(self, "supportedPhotoPixelFormatTypesForFileType:") {
            return _avmosNumeros(__supportedPhotoPixelFormatTypes(forFileType: fileType) as NSArray)
        }
        guard _avmosS(fileType.rawValue) == "public.tiff" else { return [] }
        return availablePhotoPixelFormatTypes.map { NSNumber(value: $0) }
    }

    public func supportedRawPhotoPixelFormatTypes(for fileType: AVFileType) -> [NSNumber] {
        guard _avmosTem(self, "supportedRawPhotoPixelFormatTypesForFileType:") else { return [] }
        return _avmosNumeros(__supportedRawPhotoPixelFormatTypes(forFileType: fileType) as NSArray)
    }
}

extension AVCapturePhotoSettings {
    public var availablePreviewPhotoPixelFormatTypes: [OSType] {
        guard _avmosTem(self, "availablePreviewPhotoPixelFormatTypes") else { return [_avmosBGRA] }
        return _avmosNumeros(__availablePreviewPhotoPixelFormatTypes as NSArray).map { $0.uint32Value }
    }
}

extension AVCapturePhoto {
    public func cgImageRepresentation() -> Unmanaged<CGImage>? {
        guard _avmosTem(self, "CGImageRepresentation"), let img = __cgImageRepresentation() else { return nil }
        return img
    }

    /// A prévia só existe se as configurações pediram uma; sem o método no libSystem, nenhuma.
    public func previewCGImageRepresentation() -> Unmanaged<CGImage>? {
        guard _avmosTem(self, "previewCGImageRepresentation"), let img = __previewCGImageRepresentation() else { return nil }
        return img
    }
}

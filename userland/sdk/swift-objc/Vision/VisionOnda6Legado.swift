// mOS — overlay Swift do Vision: as extensões Swift das classes VN* (a API anterior ao macOS 15), sobre os métodos
// ObjC do libSystem. Os erros do libSystem saem como o NSError dele (com.apple.vis), como no macOS. Ficam de fora
// supportedComputeStageDevices/computeDevice(for:)/setComputeDevice(_:for:) do VNRequest: precisam do
// MLComputeDevice do módulo Swift do CoreML, que o mOS não tem.
@_exported import Vision
import Foundation
import CoreGraphics
import simd

/// o erro de um método ObjC que devolveu nil/NO: o NSError dele, ou um VisionError quando ele não deu nenhum
internal func _vnErroObjC(_ e: NSError?) -> any Error {
    if let e = e { return e }
    return _vnErro(nil)
}

extension VNFaceLandmarkRegion2D {
    /// os pontos normalizados na caixa do rosto
    @nonobjc public var normalizedPoints: [CGPoint] {
        let n = Int(pointCount)
        let p: UnsafePointer<CGPoint>? = __normalizedPoints
        guard let p = p, n > 0 else { return [] }
        return Array(UnsafeBufferPointer(start: p, count: n))
    }
    /// os pontos em pixels da imagem do tamanho dado
    @nonobjc public func pointsInImage(imageSize: CGSize) -> [CGPoint] {
        let n = Int(pointCount)
        let p: UnsafePointer<CGPoint>? = _vnmosPontos(naImagem: imageSize)
        guard let p = p, n > 0 else { return [] }
        return Array(UnsafeBufferPointer(start: p, count: n))
    }
    @nonobjc public var precisionEstimatesPerPoint: [Float]? {
        __precisionEstimatesPerPoint.map { _vnArray($0, as: NSNumber.self).map { $0.floatValue } }
    }
}

extension VNFaceObservation {
    /// nil quando o pedido de qualidade não rodou (no mOS, sem o modelo, ele termina com VNErrorUnsupportedRequest)
    @nonobjc public var faceCaptureQuality: Float? { __faceCaptureQuality?.floatValue }
}

extension VNRecognizedText {
    /// a caixa do trecho; o intervalo vira o NSRange em UTF-16 do boundingBoxForRange:error:
    @nonobjc public func boundingBox(for range: Range<String.Index>) throws -> VNRectangleObservation? {
        let s = _vnStr(string)
        guard range.lowerBound >= s.startIndex, range.upperBound <= s.endIndex else {
            throw VisionError.invalidArgument("O intervalo está fora do texto reconhecido.")
        }
        let inicio = s.utf16.distance(from: s.utf16.startIndex, to: range.lowerBound)
        let tamanho = s.utf16.distance(from: range.lowerBound, to: range.upperBound)
        var e: NSError? = nil
        let r = _vnmosCaixa(for: NSRange(location: inicio, length: tamanho), error: &e)
        if r == nil, let e = e { throw e }
        return r
    }
}

extension VNContour {
    @nonobjc public var normalizedPoints: [simd_float2] {
        let n = pointCount
        let p: UnsafePointer<simd_float2>? = __normalizedPoints
        guard let p = p, n > 0 else { return [] }
        return Array(UnsafeBufferPointer(start: p, count: n))
    }
}

extension VNDetectHumanBodyPoseRequest {
    @nonobjc public var supportedJointNames: [VNHumanBodyPoseObservationJointName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosArticulacoes(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanBodyPoseObservationJointName(rawValue: $0) }
        }
    }
    @nonobjc public var supportedJointsGroupNames: [VNHumanBodyPoseObservationJointsGroupName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosGrupos(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanBodyPoseObservationJointsGroupName(rawValue: $0) }
        }
    }
}

extension VNDetectHumanHandPoseRequest {
    @nonobjc public var supportedJointNames: [VNHumanHandPoseObservationJointName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosArticulacoes(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanHandPoseObservationJointName(rawValue: $0) }
        }
    }
    @nonobjc public var supportedJointsGroupNames: [VNHumanHandPoseObservationJointsGroupName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosGrupos(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanHandPoseObservationJointsGroupName(rawValue: $0) }
        }
    }
}

extension VNDetectAnimalBodyPoseRequest {
    @nonobjc public var supportedJointNames: [VNAnimalBodyPoseObservationJointName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosArticulacoes(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNAnimalBodyPoseObservationJointName(rawValue: $0) }
        }
    }
    @nonobjc public var supportedJointsGroupNames: [VNAnimalBodyPoseObservationJointsGroupName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosGrupos(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNAnimalBodyPoseObservationJointsGroupName(rawValue: $0) }
        }
    }
}

extension VNHumanBodyPose3DObservation {
    /// a posição da articulação no sistema da câmera (getCameraRelativePosition:forJointName:error:)
    @nonobjc public func cameraRelativePosition(_ jointName: VNHumanBodyPose3DObservationJointName) throws -> simd_float4x4 {
        var m = simd_float4x4(columns: (SIMD4<Float>(1, 0, 0, 0), SIMD4<Float>(0, 1, 0, 0),
                                        SIMD4<Float>(0, 0, 1, 0), SIMD4<Float>(0, 0, 0, 1)))
        var e: NSError? = nil
        guard _vnmosPosicaoNaCamera(&m, forJointName: jointName.rawValue, error: &e) else { throw _vnErroObjC(e) }
        return m
    }
}

extension VNDetectHumanBodyPose3DRequest {
    @nonobjc public var supportedJointNames: [VNHumanBodyPose3DObservationJointName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosArticulacoes(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanBodyPose3DObservationJointName(rawValue: $0) }
        }
    }
    @nonobjc public var supportedJointsGroupNames: [VNHumanBodyPose3DObservationJointsGroupName] {
        get throws {
            var e: NSError? = nil
            guard let a = _vnmosGrupos(&e) else { throw _vnErroObjC(e) }
            return _vnArray(a, as: NSString.self).map { VNHumanBodyPose3DObservationJointsGroupName(rawValue: $0) }
        }
    }
}

/// os nomes antigos (com maiúscula) das simbologias; o valor é o nome da constante, como no macOS
extension VNBarcodeSymbology {
    @inline(__always) internal static func _vn(_ sufixo: String) -> VNBarcodeSymbology {
        VNBarcodeSymbology(rawValue: _vnNS("VNBarcodeSymbology" + sufixo))
    }
    public static var Aztec: VNBarcodeSymbology { _vn("Aztec") }
    public static var Code39: VNBarcodeSymbology { _vn("Code39") }
    public static var Code39Checksum: VNBarcodeSymbology { _vn("Code39Checksum") }
    public static var Code39FullASCII: VNBarcodeSymbology { _vn("Code39FullASCII") }
    public static var Code39FullASCIIChecksum: VNBarcodeSymbology { _vn("Code39FullASCIIChecksum") }
    public static var Code93: VNBarcodeSymbology { _vn("Code93") }
    public static var Code93i: VNBarcodeSymbology { _vn("Code93i") }
    public static var Code128: VNBarcodeSymbology { _vn("Code128") }
    public static var DataMatrix: VNBarcodeSymbology { _vn("DataMatrix") }
    public static var EAN8: VNBarcodeSymbology { _vn("EAN8") }
    public static var EAN13: VNBarcodeSymbology { _vn("EAN13") }
    public static var I2of5: VNBarcodeSymbology { _vn("I2of5") }
    public static var I2of5Checksum: VNBarcodeSymbology { _vn("I2of5Checksum") }
    public static var ITF14: VNBarcodeSymbology { _vn("ITF14") }
    public static var PDF417: VNBarcodeSymbology { _vn("PDF417") }
    public static var QR: VNBarcodeSymbology { _vn("QR") }
    public static var UPCE: VNBarcodeSymbology { _vn("UPCE") }
}

// mOS — overlay Swift do CoreVideo (onda 9): os valores de anexo de imagem do macOS 27 (abertura limpa, proporção do
// pixel, matriz YCbCr, primárias, função de transferência, campos de croma, retângulos de máscara, ProRes RAW) e as
// definições de chave CVImageBufferAttachmentKeyDefinitions/CVPixelBufferAttachmentKeyDefinitions. Os textos das chaves
// e dos valores são os das constantes kCVImageBuffer*/kCVPixelBuffer* do CoreVideo (lidos do framework do macOS), e a
// forma de cada valor composto (dicionário com as subchaves, dado com floats) é a que o CoreVideo grava no CVBuffer.
import CoreGraphics
import Foundation

// ---------------------------------------------------------------------------------------------- ajudas

/// floats de 32 bits em sequência, em little-endian, como o CoreVideo guarda offsets, recorte e matriz do ProRes RAW
func _cvDadoFloats(_ v: [Float]) -> Data {
    var d = Data(capacity: v.count * 4)
    for f in v {
        var b = f.bitPattern.littleEndian
        withUnsafeBytes(of: &b) { d.append(contentsOf: $0) }
    }
    return d
}

func _cvFloatsDoDado(_ d: Data, _ n: Int) -> [Float]? {
    guard d.count == n * 4 else { return nil }
    var r: [Float] = []
    r.reserveCapacity(n)
    let bytes = [UInt8](d)
    for i in 0..<n {
        let o = i * 4
        let u = UInt32(bytes[o]) | UInt32(bytes[o + 1]) << 8 | UInt32(bytes[o + 2]) << 16 | UInt32(bytes[o + 3]) << 24
        r.append(Float(bitPattern: u))
    }
    return r
}

// ---------------------------------------------------------------------------------------------- abertura e proporção

@frozen public struct CVImageCleanAperture: Sendable, Hashable, CVAttachmentValueRepresentable {
    public var width: Float
    public var height: Float
    public var horizontalOffset: Float
    public var verticalOffset: Float
    public init(width: Float, height: Float, horizontalOffset: Float, verticalOffset: Float) {
        self.width = width
        self.height = height
        self.horizontalOffset = horizontalOffset
        self.verticalOffset = verticalOffset
    }
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVImageCleanAperture? {
        guard let w = repr["Width", as: Float.self], let h = repr["Height", as: Float.self],
              let x = repr["HorizontalOffset", as: Float.self], let y = repr["VerticalOffset", as: Float.self] else { return nil }
        return CVImageCleanAperture(width: w, height: h, horizontalOffset: x, verticalOffset: y)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["Width": width, "Height": height, "HorizontalOffset": horizontalOffset, "VerticalOffset": verticalOffset]
    }
}

extension CVImageCleanAperture: BitwiseCopyable {}

@frozen public struct CVImagePixelAspectRatio: Sendable, Hashable, CVAttachmentValueRepresentable {
    public var horizontalSpacing: Float
    public var verticalSpacing: Float
    public init(horizontalSpacing: Float, verticalSpacing: Float) {
        self.horizontalSpacing = horizontalSpacing
        self.verticalSpacing = verticalSpacing
    }
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVImagePixelAspectRatio? {
        guard let h = repr["HorizontalSpacing", as: Float.self], let v = repr["VerticalSpacing", as: Float.self] else { return nil }
        return CVImagePixelAspectRatio(horizontalSpacing: h, verticalSpacing: v)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["HorizontalSpacing": horizontalSpacing, "VerticalSpacing": verticalSpacing]
    }
}

extension CVImagePixelAspectRatio: BitwiseCopyable {}

// ---------------------------------------------------------------------------------------------- enums de texto

public enum CVImageFieldDetail: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case temporalTopFirst = "TemporalTopFirst"
    case temporalBottomFirst = "TemporalBottomFirst"
    case spatialFirstLineEarly = "SpatialFirstLineEarly"
    case spatialFirstLineLate = "SpatialFirstLineLate"
}

public enum CVImageYCbCrMatrix: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case smpte_240M_1995 = "SMPTE_240M_1995"
    case itu_R_709_2 = "ITU_R_709_2"
    case itu_R_601_4 = "ITU_R_601_4"
    case itu_R_2020 = "ITU_R_2020"
}

public enum CVImageColorPrimaries: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case itu_R_709_2 = "ITU_R_709_2"
    case ebu_3213 = "EBU_3213"
    case smpte_C = "SMPTE_C"
    case p22 = "P22"
    case dci_P3 = "DCI_P3"
    case p3_D65 = "P3_D65"
    case itu_R_2020 = "ITU_R_2020"
}

public enum CVImageTransferFunction: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case linear = "Linear"
    case sRGB = "IEC_sRGB"
    case useGamma = "UseGamma"
    case smpte_240M_1995 = "SMPTE_240M_1995"
    case smpte_ST_428_1 = "SMPTE_ST_428_1"
    case smpte_ST_2084_PQ = "SMPTE_ST_2084_PQ"
    case itu_R_709_2 = "ITU_R_709_2"
    case itu_R_2020 = "ITU_R_2020"
    case itu_R_2100_HLG = "ITU_R_2100_HLG"
}

public enum CVImageAlphaChannelMode: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case straightAlpha = "StraightAlpha"
    case premultipliedAlpha = "PremultipliedAlpha"
}

public enum CVImageLogTransferFunction: String, Sendable, Hashable, CVAttachmentValueRepresentable {
    case appleLog = "com.apple.rec2020.apple-log"
    case appleLog2 = "com.apple.apple-wide-gamut.apple-log"
}

// ---------------------------------------------------------------------------------------------- croma

public struct CVImageChromaField: Sendable, CVAttachmentValueRepresentable {
    public enum SampleLocation: String, Sendable, Hashable, CVAttachmentValueRepresentable {
        case left = "Left"
        case center = "Center"
        case topLeft = "TopLeft"
        case top = "Top"
        case bottomLeft = "BottomLeft"
        case bottom = "Bottom"
        case dv420 = "DV 4:2:0"
    }

    /// CVFieldCount 1 com a posição do campo de cima, ou 2 com as dos dois campos
    public enum FieldLocation: Sendable, CVAttachmentValueRepresentable {
        case progressive(SampleLocation)
        case interlaced(top: SampleLocation, bottom: SampleLocation)

        public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> FieldLocation? {
            guard let n = repr["CVFieldCount", as: Int.self],
                  let topo = repr["CVImageBufferChromaLocationTopField", as: SampleLocation.self] else { return nil }
            if n == 1 { return .progressive(topo) }
            guard n == 2, let baixo = repr["CVImageBufferChromaLocationBottomField", as: SampleLocation.self] else { return nil }
            return .interlaced(top: topo, bottom: baixo)
        }
        public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
            switch self {
            case .progressive(let l):
                return ["CVFieldCount": 1, "CVImageBufferChromaLocationTopField": l]
            case .interlaced(let t, let b):
                return ["CVFieldCount": 2, "CVImageBufferChromaLocationTopField": t,
                        "CVImageBufferChromaLocationBottomField": b]
            }
        }
    }

    public enum ChromaSubsampling: String, Sendable, Hashable, CVAttachmentValueRepresentable {
        case `4:2:0` = "4:2:0"
        case `4:2:2` = "4:2:2"
        case `4:1:1` = "4:1:1"
    }

    public var fieldLocation: FieldLocation
    public var subsampling: ChromaSubsampling
    public init(fieldLocation: FieldLocation, subsampling: ChromaSubsampling) {
        self.fieldLocation = fieldLocation
        self.subsampling = subsampling
    }
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVImageChromaField? {
        guard let f = FieldLocation.makeFromRawAttachmentValue(repr),
              let s = repr["CVImageBufferChromaSubsampling", as: ChromaSubsampling.self] else { return nil }
        return CVImageChromaField(fieldLocation: f, subsampling: s)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        var r = fieldLocation.rawAttachmentValueRepresentation
        r["CVImageBufferChromaSubsampling"] = subsampling
        return r
    }
}

// ---------------------------------------------------------------------------------------------- máscaras de exibição

public struct CVImageDisplayMaskRectangle: Sendable, Hashable, CVAttachmentValueRepresentable {
    public var left: UInt16
    public var top: UInt16
    public var width: UInt16
    public var height: UInt16
    public var referenceRasterWidth: UInt16
    public var referenceRasterHeight: UInt16
    public init(left: UInt16, top: UInt16, width: UInt16, height: UInt16, referenceRasterWidth: UInt16,
                referenceRasterHeight: UInt16) {
        self.left = left
        self.top = top
        self.width = width
        self.height = height
        self.referenceRasterWidth = referenceRasterWidth
        self.referenceRasterHeight = referenceRasterHeight
    }
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVImageDisplayMaskRectangle? {
        guard let rw = repr["ReferenceRasterWidth", as: UInt16.self], let rh = repr["ReferenceRasterHeight", as: UInt16.self],
              let l = repr["RectangleLeft", as: UInt16.self], let w = repr["RectangleWidth", as: UInt16.self],
              let t = repr["RectangleTop", as: UInt16.self], let h = repr["RectangleHeight", as: UInt16.self] else { return nil }
        return CVImageDisplayMaskRectangle(left: l, top: t, width: w, height: h, referenceRasterWidth: rw, referenceRasterHeight: rh)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        ["ReferenceRasterWidth": referenceRasterWidth, "ReferenceRasterHeight": referenceRasterHeight,
         "RectangleLeft": left, "RectangleWidth": width, "RectangleTop": top, "RectangleHeight": height]
    }
}

public struct CVImageStereoDisplayMaskRectangle: Sendable, Hashable, CVAttachmentValueRepresentable {
    public struct EdgePoint: Sendable, Hashable {
        public var x: UInt16
        public var y: UInt16
        public init(x: UInt16, y: UInt16) {
            self.x = x
            self.y = y
        }
    }
    public var maskRectangle: CVImageDisplayMaskRectangle
    public var leftEdgePoints: [EdgePoint]
    public var rightEdgePoints: [EdgePoint]
    public init(maskRectangle: CVImageDisplayMaskRectangle, leftEdgePoints: [EdgePoint], rightEdgePoints: [EdgePoint]) {
        self.maskRectangle = maskRectangle
        self.leftEdgePoints = leftEdgePoints
        self.rightEdgePoints = rightEdgePoints
    }

    /// os pontos vão achatados: x0, y0, x1, y1...
    static func _pontos(_ v: [UInt16]?) -> [EdgePoint]? {
        guard let v, v.count % 2 == 0 else { return nil }
        return stride(from: 0, to: v.count, by: 2).map { EdgePoint(x: v[$0], y: v[$0 + 1]) }
    }
    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVImageStereoDisplayMaskRectangle? {
        guard let m = CVImageDisplayMaskRectangle.makeFromRawAttachmentValue(repr),
              let l = _pontos(repr["LeftEdgePoints", as: [UInt16].self]),
              let r = _pontos(repr["RightEdgePoints", as: [UInt16].self]) else { return nil }
        return CVImageStereoDisplayMaskRectangle(maskRectangle: m, leftEdgePoints: l, rightEdgePoints: r)
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        var r = maskRectangle.rawAttachmentValueRepresentation
        r["LeftEdgePoints"] = leftEdgePoints.flatMap { [$0.x, $0.y] }
        r["RightEdgePoints"] = rightEdgePoints.flatMap { [$0.x, $0.y] }
        return r
    }
}

// ---------------------------------------------------------------------------------------------- definições de chave

public protocol CVImageBufferAttachmentKeyDefinitions: CVAttachmentKeyDefinitions {}

extension CVImageBufferAttachmentKeyDefinitions {
    public static var colorSpace: CVAttachmentKeyDefinition<ShouldPropagate, CGColorSpace> { .init("CGColorSpace") }
    public static var cleanAperture: CVAttachmentKeyDefinition<ShouldPropagate, CVImageCleanAperture> { .init("CVCleanAperture") }
    public static var fieldDetail: CVAttachmentKeyDefinition<ShouldPropagate, CVImageFieldDetail> { .init("CVFieldDetail") }
    public static var pixelAspectRatio: CVAttachmentKeyDefinition<ShouldPropagate, CVImagePixelAspectRatio> { .init("CVPixelAspectRatio") }
    public static var displayDimensions: CVAttachmentKeyDefinition<ShouldPropagate, CGSize> { .init("CVDisplayDimensions") }
    public static var gammaLevel: CVAttachmentKeyDefinition<ShouldPropagate, Double> { .init("CVImageBufferGammaLevel") }
    public static var iccProfile: CVAttachmentKeyDefinition<ShouldPropagate, Data> { .init("CVImageBufferICCProfile") }
    public static var yCbCrMatrix: CVAttachmentKeyDefinition<ShouldPropagate, CVImageYCbCrMatrix> { .init("CVImageBufferYCbCrMatrix") }
    public static var colorPrimaries: CVAttachmentKeyDefinition<ShouldPropagate, CVImageColorPrimaries> { .init("CVImageBufferColorPrimaries") }
    public static var transferFunction: CVAttachmentKeyDefinition<ShouldPropagate, CVImageTransferFunction> { .init("CVImageBufferTransferFunction") }
    public static var chromaField: CVAttachmentCompositeKeyDefinition<ShouldPropagate, CVImageChromaField> {
        ["CVFieldCount", "CVImageBufferChromaLocationTopField", "CVImageBufferChromaLocationBottomField",
         "CVImageBufferChromaSubsampling"]
    }
    public static var alphaChannelIsOpaque: CVAttachmentKeyDefinition<ShouldPropagate, Bool> { .init("AlphaChannelIsOpaque") }
    public static var alphaChannelMode: CVAttachmentKeyDefinition<ShouldPropagate, CVImageAlphaChannelMode> { .init("AlphaChannelMode") }
    public static var masteringDisplayColorVolume: CVAttachmentKeyDefinition<ShouldPropagate, Data> { .init("MasteringDisplayColorVolume") }
    public static var contentLightLevelInfo: CVAttachmentKeyDefinition<ShouldPropagate, Data> { .init("ContentLightLevelInfo") }
    public static var ambientViewingEnvironment: CVAttachmentKeyDefinition<ShouldPropagate, Data> { .init("AmbientViewingEnvironment") }
    public static var sceneIllumination: CVAttachmentKeyDefinition<ShouldPropagate, Int> { .init("SceneIllumination") }
    public static var regionOfInterest: CVAttachmentKeyDefinition<ShouldPropagate, CGRect> { .init("RegionOfInterest") }
    public static var logTransferFunction: CVAttachmentKeyDefinition<ShouldPropagate, CVImageLogTransferFunction> { .init("LogTransferFunction") }
    public static var displayMaskRectangle: CVAttachmentKeyDefinition<ShouldPropagate, CVImageDisplayMaskRectangle> { .init("DisplayMaskRectangle") }
    public static var leftStereoDisplayMaskRectangle: CVAttachmentKeyDefinition<ShouldPropagate, CVImageStereoDisplayMaskRectangle> {
        .init("DisplayMaskRectangleStereoLeft")
    }
    public static var rightStereoDisplayMaskRectangle: CVAttachmentKeyDefinition<ShouldPropagate, CVImageStereoDisplayMaskRectangle> {
        .init("DisplayMaskRectangleStereoRight")
    }
    public static var postDecodeProcessingSequenceMetadata: CVAttachmentKeyDefinition<ShouldPropagate, Data> {
        .init("PostDecodeProcessingSequenceMetadata")
    }
    public static var postDecodeProcessingFrameMetadata: CVAttachmentKeyDefinition<ShouldPropagate, Data> {
        .init("PostDecodeProcessingFrameMetadata")
    }
    public static var horizontalDisparityAdjustment: CVAttachmentKeyDefinitionWithDefault<ShouldPropagate, Int32> {
        .init("HorizontalDisparityAdjustment", default: 0)
    }
}

// ---------------------------------------------------------------------------------------------- RAW: padrão e offsets

public enum CVSenselArrayPattern: Int, Sendable, Hashable, CVAttachmentValueRepresentable {
    case bayerRGGB = 0
    case bayerGRBG = 1
    case bayerGBRG = 2
    case bayerBGGR = 3
}

public struct CVSenselSitingOffsets: RawRepresentable, Sendable, Hashable, CVAttachmentValueRepresentable {
    public struct Offset: Sendable, Hashable {
        public var horizontal: Float32
        public var vertical: Float32
        public init(horizontal: Float32, vertical: Float32) {
            self.horizontal = horizontal
            self.vertical = vertical
        }
        public static let zero = Offset(horizontal: 0, vertical: 0)
    }
    public var red: Offset
    public var green: Offset
    public var blue: Offset
    public var alpha: Offset
    public init(red: Offset, green: Offset, blue: Offset, alpha: Offset) {
        self.red = red
        self.green = green
        self.blue = blue
        self.alpha = alpha
    }
    public static let zero = CVSenselSitingOffsets(red: .zero, green: .zero, blue: .zero, alpha: .zero)

    /// oito floats: horizontal e vertical de vermelho, verde, azul e alfa
    public init?(rawValue: Data) {
        guard let f = _cvFloatsDoDado(rawValue, 8) else { return nil }
        self.init(red: Offset(horizontal: f[0], vertical: f[1]), green: Offset(horizontal: f[2], vertical: f[3]),
                  blue: Offset(horizontal: f[4], vertical: f[5]), alpha: Offset(horizontal: f[6], vertical: f[7]))
    }
    public var rawValue: Data {
        _cvDadoFloats([red.horizontal, red.vertical, green.horizontal, green.vertical,
                       blue.horizontal, blue.vertical, alpha.horizontal, alpha.vertical])
    }
}

// ---------------------------------------------------------------------------------------------- RAW: metadados ProRes

public struct CVProResRawMetadata: Sendable, CVAttachmentValueRepresentable {
    public var senselSitingOffsets: CVSenselSitingOffsets
    public var blackLevel: Int32
    public var whiteLevel: Int32
    public var whiteBalanceCCT: Float32?
    public var whiteBalanceRedFactor: Float32
    public var whiteBalanceBlueFactor: Float32
    public var colorMatrix: InlineArray<9, Float32>
    public var gainFactor: Float32
    public var recommendedCrop: RecommendedCrop
    public var extensions: Data?

    public init(senselSitingOffsets: CVSenselSitingOffsets = .zero, blackLevel: Int32, whiteLevel: Int32,
                whiteBalanceCCT: Float32? = nil, whiteBalanceRedFactor: Float32, whiteBalanceBlueFactor: Float32,
                colorMatrix: InlineArray<9, Float32>, gainFactor: Float32, recommendedCrop: RecommendedCrop = .zero,
                extensions: Data? = nil) {
        self.senselSitingOffsets = senselSitingOffsets
        self.blackLevel = blackLevel
        self.whiteLevel = whiteLevel
        self.whiteBalanceCCT = whiteBalanceCCT
        self.whiteBalanceRedFactor = whiteBalanceRedFactor
        self.whiteBalanceBlueFactor = whiteBalanceBlueFactor
        self.colorMatrix = colorMatrix
        self.gainFactor = gainFactor
        self.recommendedCrop = recommendedCrop
        self.extensions = extensions
    }

    public static func makeFromRawAttachmentValue(_ repr: CVAttachmentRawValue) -> CVProResRawMetadata? {
        guard let preto = repr["ProResRAW_BlackLevel", as: Int32.self],
              let branco = repr["ProResRAW_WhiteLevel", as: Int32.self],
              let vermelho = repr["ProResRAW_WhiteBalanceRedFactor", as: Float32.self],
              let azul = repr["ProResRAW_WhiteBalanceBlueFactor", as: Float32.self],
              let ganho = repr["ProResRAW_GainFactor", as: Float32.self],
              let md = repr["ProResRAW_ColorMatrix", as: Data.self], let m = _cvFloatsDoDado(md, 9) else { return nil }
        var matriz = InlineArray<9, Float32>(repeating: 0)
        for i in 0..<9 { matriz[i] = m[i] }
        return CVProResRawMetadata(
            senselSitingOffsets: repr["ProResRAW_SenselSitingOffsets", as: CVSenselSitingOffsets.self] ?? .zero,
            blackLevel: preto, whiteLevel: branco, whiteBalanceCCT: repr["ProResRAW_WhiteBalanceCCT", as: Float32.self],
            whiteBalanceRedFactor: vermelho, whiteBalanceBlueFactor: azul, colorMatrix: matriz, gainFactor: ganho,
            recommendedCrop: repr["ProResRAW_RecommendedCrop", as: RecommendedCrop.self] ?? .zero,
            extensions: repr["ProResRAW_MetadataExtension", as: Data.self])
    }
    public var rawAttachmentValueRepresentation: CVAttachmentRawValue {
        var m: [Float] = []
        for i in 0..<9 { m.append(colorMatrix[i]) }
        var r: CVAttachmentRawValue = [
            "ProResRAW_SenselSitingOffsets": senselSitingOffsets, "ProResRAW_BlackLevel": blackLevel,
            "ProResRAW_WhiteLevel": whiteLevel, "ProResRAW_WhiteBalanceRedFactor": whiteBalanceRedFactor,
            "ProResRAW_WhiteBalanceBlueFactor": whiteBalanceBlueFactor, "ProResRAW_ColorMatrix": _cvDadoFloats(m),
            "ProResRAW_GainFactor": gainFactor, "ProResRAW_RecommendedCrop": recommendedCrop,
        ]
        if let whiteBalanceCCT { r["ProResRAW_WhiteBalanceCCT"] = whiteBalanceCCT }
        if let extensions { r["ProResRAW_MetadataExtension"] = extensions }
        return r
    }

    public struct RecommendedCrop: RawRepresentable, Sendable, Hashable, CVAttachmentValueRepresentable {
        public var pixelsToDiscardAtStartOfEachRow: Float32
        public var pixelsToDiscardAtEndOfEachRow: Float32
        public var rowsOfPixelsToDiscardAtTop: Float32
        public var rowsOfPixelsToDiscardAtBottom: Float32
        public init(pixelsToDiscardAtStartOfEachRow: Float32, pixelsToDiscardAtEndOfEachRow: Float32,
                    rowsOfPixelsToDiscardAtTop: Float32, rowsOfPixelsToDiscardAtBottom: Float32) {
            self.pixelsToDiscardAtStartOfEachRow = pixelsToDiscardAtStartOfEachRow
            self.pixelsToDiscardAtEndOfEachRow = pixelsToDiscardAtEndOfEachRow
            self.rowsOfPixelsToDiscardAtTop = rowsOfPixelsToDiscardAtTop
            self.rowsOfPixelsToDiscardAtBottom = rowsOfPixelsToDiscardAtBottom
        }
        public static let zero = RecommendedCrop(pixelsToDiscardAtStartOfEachRow: 0, pixelsToDiscardAtEndOfEachRow: 0,
                                                 rowsOfPixelsToDiscardAtTop: 0, rowsOfPixelsToDiscardAtBottom: 0)
        public init?(rawValue: Data) {
            guard let f = _cvFloatsDoDado(rawValue, 4) else { return nil }
            self.init(pixelsToDiscardAtStartOfEachRow: f[0], pixelsToDiscardAtEndOfEachRow: f[1],
                      rowsOfPixelsToDiscardAtTop: f[2], rowsOfPixelsToDiscardAtBottom: f[3])
        }
        public var rawValue: Data {
            _cvDadoFloats([pixelsToDiscardAtStartOfEachRow, pixelsToDiscardAtEndOfEachRow, rowsOfPixelsToDiscardAtTop,
                           rowsOfPixelsToDiscardAtBottom])
        }
    }
}

public enum CVPixelBufferAttachmentKeyDefinitions: CVImageBufferAttachmentKeyDefinitions {
    public static let senselArrayPattern: CVAttachmentKeyDefinition<ShouldNotPropagate, CVSenselArrayPattern> =
        .init("ProResRAW_BayerPattern")
    public static let proResRawMetadata: CVAttachmentCompositeKeyDefinition<ShouldPropagate, CVProResRawMetadata> = [
        "ProResRAW_SenselSitingOffsets", "ProResRAW_BlackLevel", "ProResRAW_WhiteLevel", "ProResRAW_WhiteBalanceCCT",
        "ProResRAW_WhiteBalanceRedFactor", "ProResRAW_WhiteBalanceBlueFactor", "ProResRAW_ColorMatrix",
        "ProResRAW_GainFactor", "ProResRAW_RecommendedCrop", "ProResRAW_MetadataExtension",
    ]
}

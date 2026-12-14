// mOS — onda 11: as structs de configuração da composição de vídeo do AVFoundation (AVVideoComposition.Configuration,
// AVVideoCompositionInstruction.Configuration, AVVideoCompositionLayerInstruction.Configuration e as rampas), o
// AVSpatialVideoConfiguration e os tipos do filtro CIImage, com os nomes do SDK da Apple. Os objetos são os do
// libSystem (avvideocomp.c): os init(configuration:) criam o objeto e passam a configuração pelos setters da classe
// mutável (AVMutableVideoComposition...), que têm o mesmo layout da classe imutável, como o AVFoundation faz por
// dentro. O que o libSystem não guarda (sourceSampleDataTrackIDs, as configurações espaciais, a política de HDR)
// fica num objeto associado ao objeto ObjC.
import Foundation
import AVFoundation.Onda11
import CoreMedia
import CoreGraphics
import ObjectiveC

// ---------------------------------------------------------------- ajudantes: setter da classe mutável, objeto associado

internal final class _AVMOSCaixa<T>: NSObject {
    let valor: T
    init(_ v: T) { valor = v }
}

internal func _avmosGuardar<T>(_ o: NSObject, _ chave: UnsafeRawPointer, _ v: T?) {
    objc_setAssociatedObject(o, chave, v.map { _AVMOSCaixa($0) }, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

internal func _avmosLerGuardado<T>(_ o: NSObject, _ chave: UnsafeRawPointer, _: T.Type) -> T? {
    (objc_getAssociatedObject(o, chave) as? _AVMOSCaixa<T>)?.valor
}

internal var _avmosChaveTrackIDs: UInt8 = 0
internal var _avmosChaveEspacial: UInt8 = 0
internal var _avmosChaveHDR: UInt8 = 0
internal var _avmosChaveTrackIDsInst: UInt8 = 0

/// O IMP do seletor na classe mutável (o objeto imutável tem o mesmo layout no libSystem).
internal func _avmosIMP(_ classe: String, _ sel: String) -> IMP? {
    guard let k = classe.withCString({ objc_lookUpClass($0) }) else { return nil }
    let s = Selector(sel)
    guard class_respondsToSelector(k, s) else { return nil }
    return class_getMethodImplementation(k, s)
}

internal func _avmosSetObj(_ o: NSObject, _ classe: String, _ sel: String, _ v: AnyObject?) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, AnyObject?) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetPtr(_ o: NSObject, _ classe: String, _ sel: String, _ v: UnsafeRawPointer?) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, UnsafeRawPointer?) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetTempo(_ o: NSObject, _ classe: String, _ sel: String, _ v: CMTime) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, CMTime) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetIntervalo(_ o: NSObject, _ classe: String, _ sel: String, _ v: CMTimeRange) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, CMTimeRange) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetTamanho(_ o: NSObject, _ classe: String, _ sel: String, _ v: CGSize) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, CGSize) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetFloat(_ o: NSObject, _ classe: String, _ sel: String, _ v: Float) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, Float) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetInt32(_ o: NSObject, _ classe: String, _ sel: String, _ v: Int32) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, Int32) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), v)
}

internal func _avmosSetBool(_ o: NSObject, _ classe: String, _ sel: String, _ v: Bool) {
    guard let imp = _avmosIMP(classe, sel) else { return }
    typealias F = @convention(c) (AnyObject, Selector, ObjCBool) -> Void
    unsafeBitCast(imp, to: F.self)(o, Selector(sel), ObjCBool(v))
}

internal func _avmosNSArray(_ a: [AnyObject]) -> NSArray { a._bridgeToObjectiveC() }

internal func _avmosNS(_ s: String?) -> NSString? { s.map { $0._bridgeToObjectiveC() } }

internal func _avmosCompara(_ a: CMTime, _ b: CMTime) -> Int32 { CMTimeCompare(a, b) }

internal func _avmosIgualIntervalo(_ a: CMTimeRange, _ b: CMTimeRange) -> Bool {
    CMTimeCompare(a.start, b.start) == 0 && CMTimeCompare(a.duration, b.duration) == 0
}

internal func _avmosIgualTransformacao(_ a: CGAffineTransform, _ b: CGAffineTransform) -> Bool {
    a.a == b.a && a.b == b.b && a.c == b.c && a.d == b.d && a.tx == b.tx && a.ty == b.ty
}

internal func _avmosIgualRet(_ a: CGRect, _ b: CGRect) -> Bool {
    a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.size.width == b.size.width && a.size.height == b.size.height
}

/// A rampa em vigor no instante: a última que começa até ele (depois do fim, o valor final continua valendo).
internal func _avmosRampaEmVigor<R>(_ rampas: [R], _ t: CMTime, _ intervalo: (R) -> CMTimeRange) -> R? {
    var melhor: R? = nil
    for r in rampas where CMTimeCompare(intervalo(r).start, t) <= 0 {
        if let m = melhor, CMTimeCompare(intervalo(m).start, intervalo(r).start) > 0 { continue }
        melhor = r
    }
    return melhor
}

// ---------------------------------------------------------------- AVVideoCompositionLayerInstruction

extension AVVideoCompositionLayerInstruction {
    public struct CropRectangleRamp: Equatable, Sendable {
        public var timeRange: CMTimeRange
        public var start: CGRect
        public var end: CGRect

        public init(timeRange: CMTimeRange, start: CGRect, end: CGRect) {
            self.timeRange = timeRange
            self.start = start
            self.end = end
        }

        public static func == (a: CropRectangleRamp, b: CropRectangleRamp) -> Bool {
            _avmosIgualIntervalo(a.timeRange, b.timeRange) && _avmosIgualRet(a.start, b.start) && _avmosIgualRet(a.end, b.end)
        }
    }

    public struct OpacityRamp: Equatable, Sendable {
        public var timeRange: CMTimeRange
        public var start: Float
        public var end: Float

        public init(timeRange: CMTimeRange, start: Float, end: Float) {
            self.timeRange = timeRange
            self.start = start
            self.end = end
        }

        public static func == (a: OpacityRamp, b: OpacityRamp) -> Bool {
            _avmosIgualIntervalo(a.timeRange, b.timeRange) && a.start == b.start && a.end == b.end
        }
    }

    public struct TransformRamp: Equatable, Sendable {
        public var timeRange: CMTimeRange
        public var start: CGAffineTransform
        public var end: CGAffineTransform

        public init(timeRange: CMTimeRange, start: CGAffineTransform, end: CGAffineTransform) {
            self.timeRange = timeRange
            self.start = start
            self.end = end
        }

        public static func == (a: TransformRamp, b: TransformRamp) -> Bool {
            _avmosIgualIntervalo(a.timeRange, b.timeRange) && _avmosIgualTransformacao(a.start, b.start)
                && _avmosIgualTransformacao(a.end, b.end)
        }
    }

    public func cropRectangleRamp(at time: CMTime) -> CropRectangleRamp? {
        var a = CGRect.zero, b = CGRect.zero, r = CMTimeRange.invalid
        guard getCropRectangleRamp(for: time, startCropRectangle: &a, endCropRectangle: &b, timeRange: &r) else { return nil }
        return CropRectangleRamp(timeRange: r, start: a, end: b)
    }

    public func opacityRamp(at time: CMTime) -> OpacityRamp? {
        var a: Float = 0, b: Float = 0, r = CMTimeRange.invalid
        guard getOpacityRamp(for: time, startOpacity: &a, endOpacity: &b, timeRange: &r) else { return nil }
        return OpacityRamp(timeRange: r, start: a, end: b)
    }

    public func transformRamp(at time: CMTime) -> TransformRamp? {
        var a = CGAffineTransform(a: 1, b: 0, c: 0, d: 1, tx: 0, ty: 0), b = a, r = CMTimeRange.invalid
        guard getTransformRamp(for: time, start: &a, end: &b, timeRange: &r) else { return nil }
        return TransformRamp(timeRange: r, start: a, end: b)
    }

    public struct Configuration: Sendable {
        public var trackID: CMPersistentTrackID
        internal var _opacidade: [OpacityRamp] = []
        internal var _transformacao: [TransformRamp] = []
        internal var _recorte: [CropRectangleRamp] = []

        public init(trackID: CMPersistentTrackID = .zero) {
            self.trackID = trackID
        }

        public init(assetTrack: AVAssetTrack) {
            self.trackID = _avmosTem(assetTrack, "trackID") ? assetTrack.trackID : 0
        }

        public func cropRectangleRamp(at time: CMTime) -> CropRectangleRamp? {
            _avmosRampaEmVigor(_recorte, time) { $0.timeRange }
        }

        public func opacityRamp(at time: CMTime) -> OpacityRamp? {
            _avmosRampaEmVigor(_opacidade, time) { $0.timeRange }
        }

        public func transformRamp(at time: CMTime) -> TransformRamp? {
            _avmosRampaEmVigor(_transformacao, time) { $0.timeRange }
        }

        /// Um valor a partir do instante: uma rampa de duração zero, como o setOpacity:atTime: do ObjC.
        public mutating func setOpacity(_ opacity: Float, at time: CMTime) {
            _opacidade.append(OpacityRamp(timeRange: CMTimeRange(start: time, duration: .zero), start: opacity, end: opacity))
        }

        public mutating func addOpacityRamp(_ ramp: OpacityRamp) { _opacidade.append(ramp) }

        public mutating func setTransform(_ transform: CGAffineTransform, at time: CMTime) {
            _transformacao.append(TransformRamp(timeRange: CMTimeRange(start: time, duration: .zero), start: transform, end: transform))
        }

        public mutating func addTransformRamp(_ ramp: TransformRamp) { _transformacao.append(ramp) }

        public mutating func setCropRectangle(_ rect: CGRect, at time: CMTime) {
            _recorte.append(CropRectangleRamp(timeRange: CMTimeRange(start: time, duration: .zero), start: rect, end: rect))
        }

        public mutating func addCropRectangleRamp(_ ramp: CropRectangleRamp) { _recorte.append(ramp) }
    }

    public convenience init(configuration: Configuration) {
        self.init()
        let k = "AVMutableVideoCompositionLayerInstruction"
        _avmosSetInt32(self, k, "setTrackID:", configuration.trackID)
        for r in configuration._opacidade {
            if CMTimeCompare(r.timeRange.duration, .zero) == 0 {
                guard let imp = _avmosIMP(k, "setOpacity:atTime:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, Float, CMTime) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setOpacity:atTime:"), r.start, r.timeRange.start)
            } else {
                guard let imp = _avmosIMP(k, "setOpacityRampFromStartOpacity:toEndOpacity:timeRange:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, Float, Float, CMTimeRange) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setOpacityRampFromStartOpacity:toEndOpacity:timeRange:"),
                                               r.start, r.end, r.timeRange)
            }
        }
        for r in configuration._transformacao {
            if CMTimeCompare(r.timeRange.duration, .zero) == 0 {
                guard let imp = _avmosIMP(k, "setTransform:atTime:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, CGAffineTransform, CMTime) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setTransform:atTime:"), r.start, r.timeRange.start)
            } else {
                guard let imp = _avmosIMP(k, "setTransformRampFromStartTransform:toEndTransform:timeRange:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, CGAffineTransform, CGAffineTransform, CMTimeRange) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setTransformRampFromStartTransform:toEndTransform:timeRange:"),
                                               r.start, r.end, r.timeRange)
            }
        }
        for r in configuration._recorte {
            if CMTimeCompare(r.timeRange.duration, .zero) == 0 {
                guard let imp = _avmosIMP(k, "setCropRectangle:atTime:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, CGRect, CMTime) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setCropRectangle:atTime:"), r.start, r.timeRange.start)
            } else {
                guard let imp = _avmosIMP(k, "setCropRectangleRampFromStartCropRectangle:toEndCropRectangle:timeRange:") else { continue }
                typealias F = @convention(c) (AnyObject, Selector, CGRect, CGRect, CMTimeRange) -> Void
                unsafeBitCast(imp, to: F.self)(self, Selector("setCropRectangleRampFromStartCropRectangle:toEndCropRectangle:timeRange:"),
                                               r.start, r.end, r.timeRange)
            }
        }
    }
}

// ---------------------------------------------------------------- AVVideoCompositionInstruction

extension AVVideoCompositionInstruction {
    public struct Configuration: @unchecked Sendable {
        public var backgroundColor: CGColor?
        public var enablePostProcessing: Bool
        public var layerInstructions: [AVVideoCompositionLayerInstruction]
        public var requiredSourceSampleDataTrackIDs: [CMPersistentTrackID]
        public var timeRange: CMTimeRange

        public init(backgroundColor: CGColor? = nil, enablePostProcessing: Bool = true,
                    layerInstructions: [AVVideoCompositionLayerInstruction] = [],
                    requiredSourceSampleDataTrackIDs: [CMPersistentTrackID] = [], timeRange: CMTimeRange = .zero) {
            self.backgroundColor = backgroundColor
            self.enablePostProcessing = enablePostProcessing
            self.layerInstructions = layerInstructions
            self.requiredSourceSampleDataTrackIDs = requiredSourceSampleDataTrackIDs
            self.timeRange = timeRange
        }
    }

    public convenience init(configuration: Configuration) {
        self.init()
        let k = "AVMutableVideoCompositionInstruction"
        _avmosSetIntervalo(self, k, "setTimeRange:", configuration.timeRange)
        _avmosSetObj(self, k, "setLayerInstructions:", _avmosNSArray(configuration.layerInstructions))
        _avmosSetBool(self, k, "setEnablePostProcessing:", configuration.enablePostProcessing)
        if let c = configuration.backgroundColor {
            _avmosSetPtr(self, k, "setBackgroundColor:", UnsafeRawPointer(Unmanaged.passUnretained(c).toOpaque()))
        }
        _avmosGuardar(self, &_avmosChaveTrackIDsInst, configuration.requiredSourceSampleDataTrackIDs)
    }
}

// ---------------------------------------------------------------- AVVideoCompositionCoreAnimationTool.Configuration

extension AVVideoCompositionCoreAnimationTool {
    public struct Configuration {
        public var layers: [CALayer]
        public var containingLayer: CALayer

        public init(postProcessingAsVideoLayers layers: [CALayer], containingLayer: CALayer) {
            self.layers = layers
            self.containingLayer = containingLayer
        }

        public init(postProcessingAsVideoLayer layer: CALayer, containingLayer: CALayer) {
            self.layers = [layer]
            self.containingLayer = containingLayer
        }
    }
}

// ---------------------------------------------------------------- AVSpatialVideoConfiguration

public struct AVSpatialVideoConfiguration: Sendable {
    public var horizontalFieldOfView: UInt32?
    public var cameraSystemBaseline: UInt32?
    public var disparityAdjustment: Int32?

    public init() {}

    /// Lê as extensões espaciais da descrição de formato (as chaves do CMFormatDescription.h).
    public init(formatDescription: CMFormatDescription) {
        func numero(_ chave: String) -> NSNumber? {
            guard let v = CMFormatDescriptionGetExtension(formatDescription, chave._bridgeToObjectiveC() as CFString)
            else { return nil }
            return v as? NSNumber
        }
        horizontalFieldOfView = numero("HorizontalFieldOfView").map { $0.uint32Value }
        cameraSystemBaseline = numero("StereoCameraBaseline").map { $0.uint32Value }
        disparityAdjustment = numero("HorizontalDisparityAdjustment").map { $0.int32Value }
    }
}

extension AVSpatialVideoConfiguration {
    /// Sem nenhuma informação espacial: o vídeo comum.
    public static var nonSpatial: AVSpatialVideoConfiguration { AVSpatialVideoConfiguration() }
}

// ---------------------------------------------------------------- filtro CIImage

public struct AVCIImageFilteringParameters {
    public let sourceImage: CIImage
    public let compositionTime: CMTime
    public let renderSize: CGSize

    internal init(sourceImage: CIImage, compositionTime: CMTime, renderSize: CGSize) {
        self.sourceImage = sourceImage
        self.compositionTime = compositionTime
        self.renderSize = renderSize
    }
}

public struct AVCIImageFilteringResult {
    public let resultImage: CIImage
    public let ciContext: CIContext?

    public init(resultImage: CIImage, ciContext: CIContext? = nil) {
        self.resultImage = resultImage
        self.ciContext = ciContext
    }
}

// ---------------------------------------------------------------- AVVideoComposition

extension AVVideoComposition {
    @objc(_sourceSampleDataTrackIDs) dynamic public var sourceSampleDataTrackIDs: [CMPersistentTrackID] {
        @objc get { _avmosLerGuardado(self, &_avmosChaveTrackIDs, [CMPersistentTrackID].self) ?? [] }
    }

    public var spatialVideoConfigurations: [AVSpatialVideoConfiguration] {
        _avmosLerGuardado(self, &_avmosChaveEspacial, [AVSpatialVideoConfiguration].self) ?? []
    }

    public struct Configuration: @unchecked Sendable {
        public var animationTool: AVVideoCompositionCoreAnimationTool?
        public var colorPrimaries: String?
        public var colorTransferFunction: String?
        public var colorYCbCrMatrix: String?
        public var customVideoCompositorClass: (any AVVideoCompositing.Type)?
        public var frameDuration: CMTime
        public var instructions: [any AVVideoCompositionInstructionProtocol]
        public var spatialVideoConfigurations: [AVSpatialVideoConfiguration]
        public var perFrameHDRDisplayMetadataPolicy: AVVideoComposition.PerFrameHDRDisplayMetadataPolicy
        public var renderScale: Float
        public var renderSize: CGSize
        public var sourceSampleDataTrackIDs: [CMPersistentTrackID]
        public var sourceTrackIDForFrameTiming: CMPersistentTrackID

        public init(animationTool: AVVideoCompositionCoreAnimationTool? = nil, colorPrimaries: String? = nil,
                    colorTransferFunction: String? = nil, colorYCbCrMatrix: String? = nil,
                    customVideoCompositorClass: (any AVVideoCompositing.Type)? = nil, frameDuration: CMTime = CMTime.zero,
                    instructions: [any AVVideoCompositionInstructionProtocol] = [any AVVideoCompositionInstructionProtocol](),
                    perFrameHDRDisplayMetadataPolicy: AVVideoComposition.PerFrameHDRDisplayMetadataPolicy =
                        AVVideoComposition.PerFrameHDRDisplayMetadataPolicy(rawValue: "PerFrameHDRDisplayMetadataPolicy_Propagate"._bridgeToObjectiveC()),
                    renderScale: Float = 1.0, renderSize: CGSize = .zero,
                    sourceSampleDataTrackIDs: [CMPersistentTrackID] = [CMPersistentTrackID](),
                    sourceTrackIDForFrameTiming: Int32 = 0,
                    spatialVideoConfigurations: [AVSpatialVideoConfiguration] = []) {
            self.animationTool = animationTool
            self.colorPrimaries = colorPrimaries
            self.colorTransferFunction = colorTransferFunction
            self.colorYCbCrMatrix = colorYCbCrMatrix
            self.customVideoCompositorClass = customVideoCompositorClass
            self.frameDuration = frameDuration
            self.instructions = instructions
            self.perFrameHDRDisplayMetadataPolicy = perFrameHDRDisplayMetadataPolicy
            self.renderScale = renderScale
            self.renderSize = renderSize
            self.sourceSampleDataTrackIDs = sourceSampleDataTrackIDs
            self.sourceTrackIDForFrameTiming = sourceTrackIDForFrameTiming
            self.spatialVideoConfigurations = spatialVideoConfigurations
        }

        /// As propriedades do asset (tamanho e taxa da faixa de vídeo, uma instrução do asset inteiro), como o
        /// videoCompositionWithPropertiesOfAsset: do libSystem; com o protótipo, as instruções levam a cor de fundo e
        /// o pós-processamento dele.
        public init(for asset: AVAsset, prototypeInstruction: AVVideoCompositionInstruction? = nil) async throws {
            await _mosLoadValues(asset, ["tracks", "duration"])
            let base = AVVideoComposition(propertiesOf: asset)
            var insts = _avmosLista(base.instructions as NSArray, NSObject.self).map {
                unsafeBitCast($0, to: (any AVVideoCompositionInstructionProtocol).self)
            }
            if let p = prototypeInstruction {
                insts = insts.map { i in
                    guard let vi = i as? AVVideoCompositionInstruction else { return i }
                    let c = AVVideoCompositionInstruction.Configuration(
                        backgroundColor: p.backgroundColor, enablePostProcessing: p.enablePostProcessing,
                        layerInstructions: _avmosLista(vi.layerInstructions as NSArray, AVVideoCompositionLayerInstruction.self),
                        timeRange: vi.timeRange)
                    return AVVideoCompositionInstruction(configuration: c)
                }
            }
            self.init(animationTool: nil, colorPrimaries: _avmosS(base.colorPrimaries),
                      colorTransferFunction: _avmosS(base.colorTransferFunction), colorYCbCrMatrix: _avmosS(base.colorYCbCrMatrix),
                      customVideoCompositorClass: nil, frameDuration: base.frameDuration, instructions: insts,
                      renderScale: base.renderScale, renderSize: base.renderSize,
                      sourceTrackIDForFrameTiming: base.sourceTrackIDForFrameTiming)
        }
    }

    public convenience init(configuration: Configuration) {
        self.init()
        let k = "AVMutableVideoComposition"
        _avmosSetTamanho(self, k, "setRenderSize:", configuration.renderSize)
        _avmosSetTempo(self, k, "setFrameDuration:", configuration.frameDuration)
        _avmosSetFloat(self, k, "setRenderScale:", configuration.renderScale)
        _avmosSetInt32(self, k, "setSourceTrackIDForFrameTiming:", configuration.sourceTrackIDForFrameTiming)
        _avmosSetObj(self, k, "setInstructions:", _avmosNSArray(configuration.instructions.map { $0 as AnyObject }))
        _avmosSetObj(self, k, "setAnimationTool:", configuration.animationTool)
        _avmosSetObj(self, k, "setCustomVideoCompositorClass:", configuration.customVideoCompositorClass.map { $0 as AnyObject })
        _avmosSetObj(self, k, "setColorPrimaries:", _avmosNS(configuration.colorPrimaries))
        _avmosSetObj(self, k, "setColorTransferFunction:", _avmosNS(configuration.colorTransferFunction))
        _avmosSetObj(self, k, "setColorYCbCrMatrix:", _avmosNS(configuration.colorYCbCrMatrix))
        _avmosGuardar(self, &_avmosChaveTrackIDs, configuration.sourceSampleDataTrackIDs)
        _avmosGuardar(self, &_avmosChaveEspacial, configuration.spatialVideoConfigurations)
        _avmosGuardar(self, &_avmosChaveHDR, configuration.perFrameHDRDisplayMetadataPolicy)
    }
}

extension AVMutableVideoComposition {
    @objc(_sourceSampleDataTrackIDs) override dynamic public var sourceSampleDataTrackIDs: [CMPersistentTrackID] {
        @objc get { _avmosLerGuardado(self, &_avmosChaveTrackIDs, [CMPersistentTrackID].self) ?? [] }
        @objc set { _avmosGuardar(self, &_avmosChaveTrackIDs, newValue) }
    }
}

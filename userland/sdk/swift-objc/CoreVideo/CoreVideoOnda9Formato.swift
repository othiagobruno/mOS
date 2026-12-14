// mOS — overlay Swift do CoreVideo (onda 9): CVPixelFormatDescription (macOS 27) e o registro de formatos. A descrição
// Swift vira o dicionário de kCVPixelFormat* que o CoreVideo C entende (Name, PixelFormat, Planes, BitsPerBlock...),
// e Registry.register também registra o formato no libSystem (CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType),
// para o CVPixelBufferCreate aceitá-lo. Como no macOS, o registro Swift só lista o que foi registrado por ele.
import CoreGraphics
import Foundation

/// trava simples (o Foundation do mOS não tem NSLock no módulo do overlay)
final class _CVTrava: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit {
        pthread_mutex_destroy(m)
        m.deallocate()
    }
    func com<T>(_ f: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try f()
    }
}

// ---------------------------------------------------------------------------------------------- leitura de valores

/// número de um valor vindo de um dicionário (Int do Swift ou NSNumber do CF)
func _cvInt(_ v: Any?) -> Int? {
    if let i = v as? Int { return i }
    if let n = v as? NSNumber { return n.intValue }
    return nil
}

func _cvBool(_ v: Any?) -> Bool? {
    if let b = v as? Bool { return b }
    if let n = v as? NSNumber { return n.boolValue }
    return nil
}

/// as entradas de um NSDictionary com chave de texto
func _cvEntradas(_ d: NSDictionary) -> [String: AnyObject] {
    var r: [String: AnyObject] = [:]
    let chaves = d.allKeys
    for i in 0..<chaves.count {
        let k = chaves.object(at: i)
        if let ks = k as? String, let v = d.object(forKey: k) { r[ks] = v as AnyObject }
    }
    return r
}

/// um dicionário Swift qualquer como dicionário de texto para objeto (o valor passa pela ponte do Foundation)
func _cvObjetos(_ d: [String: any Sendable]) -> [String: AnyObject] {
    d.mapValues { $0 as AnyObject }
}

// ---------------------------------------------------------------------------------------------- descrição do formato

public struct CVPixelFormatDescription: Sendable, Equatable {
    final public class Registry: Sendable {
        public static let shared = Registry()
        private let trava = _CVTrava()
        nonisolated(unsafe) private var descricoes: [CVPixelFormatDescription] = []
        private init() {}

        public func register(_ formatDescription: CVPixelFormatDescription) {
            trava.com {
                descricoes.removeAll { $0.pixelFormatType == formatDescription.pixelFormatType }
                descricoes.append(formatDescription)
            }
            CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(
                formatDescription._dicionario as NSDictionary as CFDictionary, formatDescription.pixelFormatType.rawValue)
        }
        public var formatDescriptions: [CVPixelFormatDescription] {
            trava.com { descricoes }
        }
        public subscript(pixelFormatType: CVPixelFormatType) -> CVPixelFormatDescription? {
            trava.com { descricoes.first { $0.pixelFormatType == pixelFormatType } }
        }
    }

    public struct Dimensions: Hashable, Sendable {
        public var horizontal: Int
        public var vertical: Int
        public init(horizontal: Int, vertical: Int) {
            self.horizontal = horizontal
            self.vertical = vertical
        }
    }

    public struct Components: OptionSet, Hashable, Sendable {
        public var rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let rgb = Components(rawValue: 1)
        public static let yCbCr = Components(rawValue: 2)
        public static let grayscale = Components(rawValue: 4)
        public static let alpha = Components(rawValue: 8)
        public static let senselArray = Components(rawValue: 16)
    }

    public struct Compatibility: OptionSet, Hashable, Sendable {
        public var rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let metalTexture = Compatibility(rawValue: 1)
        public static let cgBitmapContext = Compatibility(rawValue: 2)
        public static let cgImage = Compatibility(rawValue: 4)
        public static let ioSurfaceCoreAnimation = Compatibility(rawValue: 8)
    }

    public enum ComponentRange: Hashable, Sendable {
        case video
        case full
        case wide
        var _texto: String {
            switch self {
            case .video: return "VideoRange"
            case .full: return "FullRange"
            case .wide: return "WideRange"
            }
        }
        init?(_texto: String) {
            switch _texto {
            case "VideoRange": self = .video
            case "FullRange": self = .full
            case "WideRange": self = .wide
            default: return nil
            }
        }
    }

    public struct PixelLayout: Sendable, Equatable {
        public var blockSize: CVImageSize
        public var bitsPerBlock: Int
        public var bitsPerComponent: Int?
        public var blockAlignment: Dimensions
        public var subsampling: Dimensions
        public var blackBlock: Data?
        public var fillExtendedPixels: (@Sendable (inout CVMutablePixelBuffer) -> Void)?
        public var cgBitmapInfo: CGBitmapInfo?

        public init(blockSize: CVImageSize = .init(width: 1, height: 1), bitsPerBlock: Int, bitsPerComponent: Int? = nil,
                    blockAlignment: Dimensions = .init(horizontal: 1, vertical: 1),
                    subsampling: Dimensions = .init(horizontal: 1, vertical: 1), blackBlock: Data? = nil,
                    fillExtendedPixels: (@Sendable (inout CVMutablePixelBuffer) -> Void)? = nil,
                    cgBitmapInfo: CGBitmapInfo? = nil) {
            self.blockSize = blockSize
            self.bitsPerBlock = bitsPerBlock
            self.bitsPerComponent = bitsPerComponent
            self.blockAlignment = blockAlignment
            self.subsampling = subsampling
            self.blackBlock = blackBlock
            self.fillExtendedPixels = fillExtendedPixels
            self.cgBitmapInfo = cgBitmapInfo
        }

        /// a função de preenchimento não tem igualdade: conta só se as duas têm ou as duas não têm
        public static func == (lhs: PixelLayout, rhs: PixelLayout) -> Bool {
            lhs.blockSize == rhs.blockSize && lhs.bitsPerBlock == rhs.bitsPerBlock
                && lhs.bitsPerComponent == rhs.bitsPerComponent && lhs.blockAlignment == rhs.blockAlignment
                && lhs.subsampling == rhs.subsampling && lhs.blackBlock == rhs.blackBlock
                && (lhs.fillExtendedPixels == nil) == (rhs.fillExtendedPixels == nil)
                && lhs.cgBitmapInfo?.rawValue == rhs.cgBitmapInfo?.rawValue
        }

        var _dicionario: [String: AnyObject] {
            var d: [String: AnyObject] = [
                "BlockWidth": blockSize.width as NSNumber, "BlockHeight": blockSize.height as NSNumber,
                "BitsPerBlock": bitsPerBlock as NSNumber,
                "BlockHorizontalAlignment": blockAlignment.horizontal as NSNumber,
                "BlockVerticalAlignment": blockAlignment.vertical as NSNumber,
                "HorizontalSubsampling": subsampling.horizontal as NSNumber,
                "VerticalSubsampling": subsampling.vertical as NSNumber,
            ]
            if let bitsPerComponent { d["BitsPerComponent"] = bitsPerComponent as NSNumber }
            if let blackBlock { d["BlackBlock"] = blackBlock as NSData }
            if let cgBitmapInfo { d["CGBitmapInfo"] = Int(cgBitmapInfo.rawValue) as NSNumber }
            return d
        }
        init?(_dicionario d: [String: AnyObject]) {
            guard let bits = _cvInt(d["BitsPerBlock"]) else { return nil }
            self.init(blockSize: CVImageSize(width: _cvInt(d["BlockWidth"]) ?? 1, height: _cvInt(d["BlockHeight"]) ?? 1),
                      bitsPerBlock: bits, bitsPerComponent: _cvInt(d["BitsPerComponent"]),
                      blockAlignment: Dimensions(horizontal: _cvInt(d["BlockHorizontalAlignment"]) ?? 1,
                                                 vertical: _cvInt(d["BlockVerticalAlignment"]) ?? 1),
                      subsampling: Dimensions(horizontal: _cvInt(d["HorizontalSubsampling"]) ?? 1,
                                              vertical: _cvInt(d["VerticalSubsampling"]) ?? 1),
                      blackBlock: d["BlackBlock"] as? Data,
                      cgBitmapInfo: _cvInt(d["CGBitmapInfo"]).map { CGBitmapInfo(rawValue: UInt32(truncatingIfNeeded: $0)) })
        }
    }

    public enum PlaneConfiguration: Sendable, Equatable {
        case nonPlanar(PixelLayout)
        case planar([PixelLayout])
    }

    public var pixelFormatType: CVPixelFormatType
    public var name: String
    public var components: Components
    public var componentRange: ComponentRange?
    public var planeConfiguration: PlaneConfiguration

    public init(pixelFormatType: CVPixelFormatType, name: String, components: Components,
                componentRange: ComponentRange? = nil, planeConfiguration: PlaneConfiguration) {
        self.pixelFormatType = pixelFormatType
        self.name = name
        self.components = components
        self.componentRange = componentRange
        self.planeConfiguration = planeConfiguration
    }

    /// o dicionário de kCVPixelFormat* (CVPixelFormatDescription.h)
    var _dicionario: [String: AnyObject] {
        var d: [String: AnyObject] = [
            "Name": name as NSString, "PixelFormat": Int(pixelFormatType.rawValue) as NSNumber,
            "ContainsRGB": components.contains(.rgb) as NSNumber, "ContainsYCbCr": components.contains(.yCbCr) as NSNumber,
            "ContainsGrayscale": components.contains(.grayscale) as NSNumber,
            "ContainsAlpha": components.contains(.alpha) as NSNumber,
            "ContainsSenselArray": components.contains(.senselArray) as NSNumber,
        ]
        if let componentRange { d["ComponentRange"] = componentRange._texto as NSString }
        switch planeConfiguration {
        case .nonPlanar(let l):
            d.merge(l._dicionario) { _, novo in novo }
        case .planar(let ls):
            d["Planes"] = ls.map { $0._dicionario as NSDictionary } as NSArray
        }
        return d
    }

    init?(_dicionario d: [String: AnyObject]) {
        guard let f = _cvInt(d["PixelFormat"]) else { return nil }
        var c: Components = []
        if _cvBool(d["ContainsRGB"]) == true { c.insert(.rgb) }
        if _cvBool(d["ContainsYCbCr"]) == true { c.insert(.yCbCr) }
        if _cvBool(d["ContainsGrayscale"]) == true { c.insert(.grayscale) }
        if _cvBool(d["ContainsAlpha"]) == true { c.insert(.alpha) }
        if _cvBool(d["ContainsSenselArray"]) == true { c.insert(.senselArray) }
        let config: PlaneConfiguration
        if let planos = d["Planes"] as? NSArray {
            var ls: [PixelLayout] = []
            for i in 0..<planos.count {
                guard let pd = planos.object(at: i) as? NSDictionary, let l = PixelLayout(_dicionario: _cvEntradas(pd)) else { return nil }
                ls.append(l)
            }
            config = .planar(ls)
        } else {
            guard let l = PixelLayout(_dicionario: d) else { return nil }
            config = .nonPlanar(l)
        }
        self.init(pixelFormatType: CVPixelFormatType(rawValue: OSType(truncatingIfNeeded: f)),
                  name: (d["Name"] as? String) ?? "", components: c,
                  componentRange: (d["ComponentRange"] as? String).flatMap { ComponentRange(_texto: $0) },
                  planeConfiguration: config)
    }
}

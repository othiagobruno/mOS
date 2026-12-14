// mOS — overlay Swift do CoreVideo (onda 9): os tipos de valor do macOS 26/27 (CVImageSize, CVPixelFormatType,
// CVPixelBufferPadding, CVPixelBufferPlaneProperties, CVError) e as extensões de CVTime/CVSMPTETime/CVTimeStamp, sobre a
// API C do CoreVideo do libSystem (corevideo.c, cv_onda7.c). Os nomes, os campos e a ordem dos campos dos tipos
// @frozen são os do SDK da Apple, para os nomes mangled e o layout saírem iguais aos que os apps importam.
@_exported import CoreVideo
import CoreGraphics
import Foundation

// ---------------------------------------------------------------------------------------------- CVImageSize

public struct CVImageSize: Hashable, Sendable {
    public var width: Int
    public var height: Int
    public init(width: Int, height: Int) {
        self.width = width
        self.height = height
    }
    public static let zero = CVImageSize(width: 0, height: 0)
}

extension CGSize {
    public init(_ size: CVImageSize) {
        self.init(width: CGFloat(size.width), height: CGFloat(size.height))
    }
}

extension CVImageSize {
    public init(_ size: CGSize, rounded rule: FloatingPointRoundingRule = .down) {
        self.init(width: Int(size.width.rounded(rule)), height: Int(size.height.rounded(rule)))
    }
}

public enum CVImageBufferOriginPosition: Hashable, Sendable {
    case topLeft
    case bottomLeft
}

extension CVBuffer {
    @available(*, deprecated, renamed: "CVImageBufferOriginPosition")
    public typealias OriginPosition = CVImageBufferOriginPosition
    @available(*, deprecated, renamed: "CVImageSize")
    public typealias Size = CVImageSize
    @available(*, deprecated, renamed: "CVPixelBufferPlaneProperties")
    public typealias PlaneProperties = CVPixelBufferPlaneProperties
    @available(*, deprecated, renamed: "CVPixelBufferPadding")
    public typealias Padding = CVPixelBufferPadding
}

// ---------------------------------------------------------------------------------------------- planos e bordas

@frozen public struct CVPixelBufferPlaneProperties: Hashable, Sendable {
    public var size: CVImageSize
    public var bytesPerRow: Int
    public init(size: CVImageSize, bytesPerRow: Int) {
        self.size = size
        self.bytesPerRow = bytesPerRow
    }
}

@frozen public struct CVPixelBufferPadding: Hashable, Sendable {
    public var left: Int
    public var right: Int
    public var top: Int
    public var bottom: Int
    public init(left: Int = 0, right: Int = 0, top: Int = 0, bottom: Int = 0) {
        self.left = left
        self.right = right
        self.top = top
        self.bottom = bottom
    }
    public static let zero = CVPixelBufferPadding()
}

extension CVPixelBufferPadding: BitwiseCopyable {}

// ---------------------------------------------------------------------------------------------- CVPixelFormatType

public struct CVPixelFormatType: RawRepresentable, Sendable, Hashable {
    public var rawValue: OSType
    public init(rawValue: OSType) { self.rawValue = rawValue }
    /// Se o formato tem uma variante comprimida (CVIsCompressedPixelFormatAvailable; o mOS não comprime quadros).
    public var isCompressionAvailable: Bool { CVIsCompressedPixelFormatAvailable(rawValue) }
}

// ---------------------------------------------------------------------------------------------- CVError

@frozen public struct CVError: Error, RawRepresentable, Hashable, CustomStringConvertible {
    public var rawValue: CVReturn
    /// nil para kCVReturnSuccess (0), como no macOS; qualquer outro código vira um CVError.
    public init?(rawValue: CVReturn) {
        if rawValue == kCVReturnSuccess { return nil }
        self.rawValue = rawValue
    }
    init(_codigo: CVReturn) { self.rawValue = _codigo }

    public static func check(_ status: CVReturn) throws(CVError) {
        if status != kCVReturnSuccess { throw CVError(_codigo: status) }
    }

    /// "kCVReturnInvalidArgument (-6661)"; um código fora do CVReturn.h sai como "Unknown (N)".
    public var description: String {
        "\(CVError._nome(rawValue) ?? "Unknown") (\(rawValue))"
    }
    /// O texto do NSError do domínio OSStatus, como o do macOS.
    public var errorDescription: String? {
        "The operation couldn\u{2019}t be completed. (OSStatus error \(rawValue).)"
    }

    static func _nome(_ c: CVReturn) -> String? {
        switch c {
        case -6660: return "kCVReturnError"
        case -6661: return "kCVReturnInvalidArgument"
        case -6662: return "kCVReturnAllocationFailed"
        case -6663: return "kCVReturnUnsupported"
        case -6670: return "kCVReturnInvalidDisplay"
        case -6671: return "kCVReturnDisplayLinkAlreadyRunning"
        case -6672: return "kCVReturnDisplayLinkNotRunning"
        case -6673: return "kCVReturnDisplayLinkCallbacksNotSet"
        case -6680: return "kCVReturnInvalidPixelFormat"
        case -6681: return "kCVReturnInvalidSize"
        case -6682: return "kCVReturnInvalidPixelBufferAttributes"
        case -6683: return "kCVReturnPixelBufferNotOpenGLCompatible"
        case -6684: return "kCVReturnPixelBufferNotMetalCompatible"
        case -6689: return "kCVReturnWouldExceedAllocationThreshold"
        case -6690: return "kCVReturnPoolAllocationFailed"
        case -6691: return "kCVReturnInvalidPoolAttributes"
        case -6692: return "kCVReturnRetry"
        case -6699: return "kCVReturnLast"
        default: return nil
        }
    }

    public static let internalError = CVError(_codigo: -6660)
    public static let invalidArgument = CVError(_codigo: -6661)
    public static let allocationFailed = CVError(_codigo: -6662)
    public static let unsupported = CVError(_codigo: -6663)
    public static let invalidPixelFormat = CVError(_codigo: -6680)
    public static let invalidSize = CVError(_codigo: -6681)
    public static let invalidPixelBufferAttributes = CVError(_codigo: -6682)
    public static let pixelBufferNotMetalCompatible = CVError(_codigo: -6684)
    public static let wouldExceedAllocationThreshold = CVError(_codigo: -6689)
    public static let poolAllocationFailed = CVError(_codigo: -6690)
    public static let invalidPoolAttributes = CVError(_codigo: -6691)
    public static let retry = CVError(_codigo: -6692)
}

extension CVError: BitwiseCopyable {}

// ---------------------------------------------------------------------------------------------- CVTime e afins

extension CVTime {
    public init(timeValue: Int64, timeScale: Int32) {
        precondition(timeValue == 0 || timeScale > 0)
        self.init(timeValue: timeValue, timeScale: timeScale, flags: 0)
    }
    public var flagOptions: CVTimeFlags {
        get { CVTimeFlags(rawValue: flags) }
        set { flags = newValue.rawValue }
    }
    public static var zero: CVTime { kCVZeroTime }
    public static var indefinite: CVTime { kCVIndefiniteTime }
}

extension CVSMPTETime {
    public init(subframes: Int16, subframeDivisor: Int16, counter: UInt32, type: CVSMPTETimeType,
                flags: CVSMPTETimeFlags = .valid, hours: Int16, minutes: Int16, seconds: Int16, frames: Int16) {
        self.init(subframes: subframes, subframeDivisor: subframeDivisor, counter: counter, type: type.rawValue,
                  flags: flags.rawValue, hours: hours, minutes: minutes, seconds: seconds, frames: frames)
    }
    public var typeOptions: CVSMPTETimeType {
        get { CVSMPTETimeType(rawValue: type)! }
        set { type = newValue.rawValue }
    }
    public var flagOptions: CVSMPTETimeFlags {
        get { CVSMPTETimeFlags(rawValue: flags) }
        set { flags = newValue.rawValue }
    }
}

extension CVTimeStamp {
    public init(videoTime: CVTime? = nil, hostTime: UInt64? = nil, rateScaler: Double? = nil,
                videoRefreshPeriod: Int64? = nil, smpteTime: CVSMPTETime? = nil, topField: Bool = false,
                bottomField: Bool = false) {
        self.init(version: 0, videoTimeScale: 0, videoTime: 0, hostTime: 0, rateScalar: 0, videoRefreshPeriod: 0,
                  smpteTime: CVSMPTETime(subframes: 0, subframeDivisor: 0, counter: 0, type: 0, flags: 0, hours: 0,
                                         minutes: 0, seconds: 0, frames: 0),
                  flags: 0, reserved: 0)
        var f: CVTimeStampFlags = []
        if let videoTime {
            self.videoTime = videoTime.timeValue
            self.videoTimeScale = videoTime.timeScale
            f.insert(.videoTimeValid)
        }
        if let hostTime {
            self.hostTime = hostTime
            f.insert(.hostTimeValid)
        }
        if let rateScaler {
            self.rateScalar = rateScaler
            f.insert(.rateScalarValid)
        }
        if let videoRefreshPeriod {
            self.videoRefreshPeriod = videoRefreshPeriod
            f.insert(.videoRefreshPeriodValid)
        }
        if let smpteTime {
            self.smpteTime = smpteTime
            f.insert(.smpteTimeValid)
        }
        if topField { f.insert(.topField) }
        if bottomField { f.insert(.bottomField) }
        self.flags = f.rawValue
    }
    public var flagOptions: CVTimeStampFlags {
        get { CVTimeStampFlags(rawValue: flags) }
        set { flags = newValue.rawValue }
    }
}

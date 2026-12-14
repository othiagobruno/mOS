// mOS — overlay Swift do CoreVideo (onda 9): CVPixelBufferCreationAttributes e CVPixelBufferAttributes (macOS 27), e as
// versões antigas CVBuffer.CreationAttributes/CVBuffer.Attributes (macOS 26, depreciadas), sobre o dicionário de atributos
// do CVPixelBufferCreate. As chaves e a forma dos valores (PixelFormatType número ou lista, as três compatibilidades sempre
// gravadas, IOSurfaceProperties vazio para o IOSurface sem propriedades) são as que o CoreVideo do macOS produz.
import CoreGraphics
import Foundation

// ---------------------------------------------------------------------------------------------- chaves

enum _CVChave {
    static let formato = "PixelFormatType"
    static let largura = "Width"
    static let altura = "Height"
    static let ioSurface = "IOSurfaceProperties"
    static let metal = "MetalCompatibility"
    static let bitmap = "CGBitmapContextCompatibility"
    static let cgImage = "CGImageCompatibility"
    static let coreAnimation = "IOSurfaceCoreAnimationCompatibility"
    static let alinhamentoPlano = "PlaneAlignment"
    static let alinhamentoLinha = "BytesPerRowAlignment"
    static let esquerda = "ExtendedPixelsLeft"
    static let direita = "ExtendedPixelsRight"
    static let topo = "ExtendedPixelsTop"
    static let base = "ExtendedPixelsBottom"
    static let tempoReal = "PreferRealTimeCacheModeIfEveryoneDoes"
    static let fiacao = "IOSurfaceWiringAssertion"
    static let purgavel = "IOSurfacePurgeable"
    static let descricao = "PixelFormatDescription"
    static let propagados = "PropagatedAttachments"
    static let naoPropagados = "NonPropagatedAttachments"
}

/// os dados de um conjunto de atributos de criação, comuns às duas gerações da API
struct _CVCriacao: @unchecked Sendable {
    var formato: CVPixelFormatType
    var tamanho: CVImageSize
    var ioSurface: [String: any Sendable]?     // nil: memória comum
    var compatibilidade: CVPixelFormatDescription.Compatibility
    var alinhamentoPlano: Int?
    var alinhamentoLinha: Int?
    var bordas: CVPixelBufferPadding?
    var anexos: CVAttachmentContainer<CVPixelBufferAttachmentKeyDefinitions>?
    var descricao: CVPixelFormatDescription?
    var tempoReal = false
    var fiacao = false
    var purgavel = false

    /// o dicionário de atributos, como o CoreVideo do macOS o monta a partir dos atributos de criação
    var bruto: [String: any Sendable] {
        var d: [String: any Sendable] = [
            _CVChave.formato: Int(formato.rawValue), _CVChave.largura: tamanho.width, _CVChave.altura: tamanho.height,
            _CVChave.tempoReal: tempoReal, _CVChave.fiacao: fiacao, _CVChave.purgavel: purgavel,
        ]
        _cvGravarComum(&d, ioSurface: ioSurface, compatibilidade: compatibilidade, alinhamentoPlano: alinhamentoPlano,
                       alinhamentoLinha: alinhamentoLinha, bordas: bordas)
        if let descricao { d[_CVChave.descricao] = descricao._dicionario as NSDictionary }
        if let anexos {
            d[_CVChave.propagados] = anexos.propagados as NSDictionary
            d[_CVChave.naoPropagados] = anexos.naoPropagados as NSDictionary
        }
        return d
    }

    init(formato: CVPixelFormatType, tamanho: CVImageSize, compatibilidade: CVPixelFormatDescription.Compatibility,
         alinhamentoLinha: Int?, alinhamentoPlano: Int?, bordas: CVPixelBufferPadding?) {
        self.formato = formato
        self.tamanho = tamanho
        self.ioSurface = [:]
        self.compatibilidade = compatibilidade
        self.alinhamentoLinha = alinhamentoLinha
        self.alinhamentoPlano = alinhamentoPlano
        self.bordas = bordas
    }

    /// nil sem formato, largura e altura (o mínimo para criar um buffer)
    init?(bruto d: [String: any Sendable]) {
        guard let f = _cvFormatos(d[_CVChave.formato])?.first, let w = _cvInt(d[_CVChave.largura]),
              let h = _cvInt(d[_CVChave.altura]) else { return nil }
        self.init(formato: f, tamanho: CVImageSize(width: w, height: h), compatibilidade: _cvCompatibilidade(d),
                  alinhamentoLinha: _cvInt(d[_CVChave.alinhamentoLinha]), alinhamentoPlano: _cvInt(d[_CVChave.alinhamentoPlano]),
                  bordas: _cvBordas(d))
        ioSurface = _cvIOSurface(d)
        if let dd = d[_CVChave.descricao] as? NSDictionary { descricao = CVPixelFormatDescription(_dicionario: _cvEntradas(dd)) }
        let p = (d[_CVChave.propagados] as? NSDictionary).map(_cvEntradas)
        let n = (d[_CVChave.naoPropagados] as? NSDictionary).map(_cvEntradas)
        if p != nil || n != nil { anexos = CVAttachmentContainer(_propagados: p ?? [:], _naoPropagados: n ?? [:]) }
        tempoReal = _cvBool(d[_CVChave.tempoReal]) ?? false
        fiacao = _cvBool(d[_CVChave.fiacao]) ?? false
        purgavel = _cvBool(d[_CVChave.purgavel]) ?? false
    }

    static func == (a: _CVCriacao, b: _CVCriacao) -> Bool {
        a.formato == b.formato && a.tamanho == b.tamanho && _cvMesmaSuperficie(a.ioSurface, b.ioSurface)
            && a.compatibilidade == b.compatibilidade && a.alinhamentoPlano == b.alinhamentoPlano
            && a.alinhamentoLinha == b.alinhamentoLinha && a.bordas == b.bordas && a.anexos == b.anexos
            && a.descricao == b.descricao && a.tempoReal == b.tempoReal && a.fiacao == b.fiacao && a.purgavel == b.purgavel
    }
}

func _cvMesmaSuperficie(_ a: [String: any Sendable]?, _ b: [String: any Sendable]?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case (let x?, let y?): return _cvIguais(_cvObjetos(x) as NSDictionary, _cvObjetos(y) as NSDictionary)
    default: return false
    }
}

/// PixelFormatType é um número (atributos de criação) ou uma lista de números (atributos de busca)
func _cvFormatos(_ v: Any?) -> [CVPixelFormatType]? {
    if let n = _cvInt(v) { return [CVPixelFormatType(rawValue: OSType(truncatingIfNeeded: n))] }
    if let a = v as? [Int] { return a.map { CVPixelFormatType(rawValue: OSType(truncatingIfNeeded: $0)) } }
    if let a = v as? NSArray {
        var r: [CVPixelFormatType] = []
        for i in 0..<a.count {
            guard let n = _cvInt(a.object(at: i)) else { return nil }
            r.append(CVPixelFormatType(rawValue: OSType(truncatingIfNeeded: n)))
        }
        return r
    }
    return nil
}

func _cvCompatibilidade(_ d: [String: any Sendable]) -> CVPixelFormatDescription.Compatibility {
    var c: CVPixelFormatDescription.Compatibility = []
    if _cvBool(d[_CVChave.metal]) == true { c.insert(.metalTexture) }
    if _cvBool(d[_CVChave.bitmap]) == true { c.insert(.cgBitmapContext) }
    if _cvBool(d[_CVChave.cgImage]) == true { c.insert(.cgImage) }
    if _cvBool(d[_CVChave.coreAnimation]) == true { c.insert(.ioSurfaceCoreAnimation) }
    return c
}

func _cvGravarCompatibilidade(_ d: inout [String: any Sendable], _ c: CVPixelFormatDescription.Compatibility) {
    d[_CVChave.metal] = c.contains(.metalTexture)
    d[_CVChave.bitmap] = c.contains(.cgBitmapContext)
    d[_CVChave.cgImage] = c.contains(.cgImage)
    d[_CVChave.coreAnimation] = c.contains(.ioSurfaceCoreAnimation) ? true : nil
}

func _cvBordas(_ d: [String: any Sendable]) -> CVPixelBufferPadding? {
    let l = _cvInt(d[_CVChave.esquerda]), r = _cvInt(d[_CVChave.direita])
    let t = _cvInt(d[_CVChave.topo]), b = _cvInt(d[_CVChave.base])
    if l == nil && r == nil && t == nil && b == nil { return nil }
    return CVPixelBufferPadding(left: l ?? 0, right: r ?? 0, top: t ?? 0, bottom: b ?? 0)
}

func _cvGravarBordas(_ d: inout [String: any Sendable], _ p: CVPixelBufferPadding?) {
    d[_CVChave.esquerda] = p?.left
    d[_CVChave.direita] = p?.right
    d[_CVChave.topo] = p?.top
    d[_CVChave.base] = p?.bottom
}

func _cvIOSurface(_ d: [String: any Sendable]) -> [String: any Sendable]? {
    guard let v = d[_CVChave.ioSurface] else { return nil }
    if let s = v as? [String: any Sendable] { return s }
    if let n = v as? NSDictionary { return _cvEntradas(n).mapValues { $0 as any Sendable } }
    return [:]
}

func _cvGravarComum(_ d: inout [String: any Sendable], ioSurface: [String: any Sendable]?,
                    compatibilidade: CVPixelFormatDescription.Compatibility, alinhamentoPlano: Int?, alinhamentoLinha: Int?,
                    bordas: CVPixelBufferPadding?) {
    if let ioSurface { d[_CVChave.ioSurface] = _cvObjetos(ioSurface) as NSDictionary }
    _cvGravarCompatibilidade(&d, compatibilidade)
    if let alinhamentoPlano { d[_CVChave.alinhamentoPlano] = alinhamentoPlano }
    if let alinhamentoLinha { d[_CVChave.alinhamentoLinha] = alinhamentoLinha }
    if let bordas { _cvGravarBordas(&d, bordas) }
}

/// o dicionário CF de atributos que vai para o CVPixelBufferCreate/CVPixelBufferPoolCreate
func _cvDicionarioCF(_ d: [String: any Sendable]) -> CFDictionary {
    _cvObjetos(d) as NSDictionary as CFDictionary
}

/// a resolução de vários dicionários de atributos num só (CVPixelBufferCreateResolvedAttributesDictionary)
func _cvResolver(_ ds: [[String: any Sendable]]) -> [String: any Sendable]? {
    let lista = ds.map { _cvObjetos($0) as NSDictionary } as NSArray
    var saida: CFDictionary?
    guard CVPixelBufferCreateResolvedAttributesDictionary(nil, lista as CFArray, &saida) == kCVReturnSuccess,
          let saida else { return nil }
    return _cvEntradas(saida as NSDictionary).mapValues { $0 as any Sendable }
}

// ---------------------------------------------------------------------------------------------- atributos de criação

public struct CVPixelBufferCreationAttributes: Sendable, Equatable {
    public enum Backing: Sendable, Equatable {
        case memory
        case ioSurface
        case ioSurfaceWithProperties([String: any Sendable])

        var _propriedades: [String: any Sendable]? {
            switch self {
            case .memory: return nil
            case .ioSurface: return [:]
            case .ioSurfaceWithProperties(let p): return p
            }
        }
        init(_propriedades p: [String: any Sendable]?) {
            if let p { self = p.isEmpty ? .ioSurface : .ioSurfaceWithProperties(p) } else { self = .memory }
        }
        public static func == (lhs: Backing, rhs: Backing) -> Bool {
            switch (lhs, rhs) {
            case (.memory, .memory), (.ioSurface, .ioSurface): return true
            case (.ioSurfaceWithProperties(let a), .ioSurfaceWithProperties(let b)): return _cvMesmaSuperficie(a, b)
            default: return false
            }
        }
    }

    public var pixelFormatType: CVPixelFormatType
    public var size: CVImageSize
    public var backing: Backing
    public var compatibility: CVPixelFormatDescription.Compatibility
    public var planeAlignment: Int?
    public var bytesPerRowAlignment: Int?
    public var extendedPixels: CVPixelBufferPadding?
    public var attachments: CVAttachmentContainer<CVPixelBufferAttachmentKeyDefinitions>?
    /// os atributos de origem quando vieram de um buffer ou de um dicionário
    nonisolated(unsafe) var legacyAttributes: [String: AnyObject]?
    var formatDescription: CVPixelFormatDescription?
    var preferRealTimeCacheMode = false
    var takeIOSurfaceWiringAssertion = false
    var makeIOSurfacePurgeable = false

    public init(pixelFormatType: CVPixelFormatType, size: CVImageSize, compatibility: CVPixelFormatDescription.Compatibility = [],
                bytesPerRowAlignment: Int? = nil, planeAlignment: Int? = nil, extendedPixels: CVPixelBufferPadding? = nil) {
        self.init(pixelFormatType: pixelFormatType, size: size, compatibility: compatibility,
                  bytesPerRowAlignment: bytesPerRowAlignment, planeAlignment: planeAlignment, extendedPixels: extendedPixels,
                  attachments: nil)
    }

    public init(pixelFormatType: CVPixelFormatType, size: CVImageSize, compatibility: CVPixelFormatDescription.Compatibility = [],
                bytesPerRowAlignment: Int? = nil, planeAlignment: Int? = nil, extendedPixels: CVPixelBufferPadding? = nil,
                attachments: CVAttachmentContainer<CVPixelBufferAttachmentKeyDefinitions>? = nil) {
        self.pixelFormatType = pixelFormatType
        self.size = size
        self.backing = .ioSurface
        self.compatibility = compatibility
        self.planeAlignment = planeAlignment
        self.bytesPerRowAlignment = bytesPerRowAlignment
        self.extendedPixels = extendedPixels
        self.attachments = attachments
    }

    public init?(_ attributes: CVPixelBufferAttributes) {
        guard let c = _CVCriacao(bruto: attributes.rawAttributes) else { return nil }
        self.init(_criacao: c)
        legacyAttributes = _cvObjetos(attributes.rawAttributes)
    }

    init(_criacao c: _CVCriacao) {
        self.init(pixelFormatType: c.formato, size: c.tamanho, compatibility: c.compatibilidade,
                  bytesPerRowAlignment: c.alinhamentoLinha, planeAlignment: c.alinhamentoPlano, extendedPixels: c.bordas,
                  attachments: c.anexos)
        backing = Backing(_propriedades: c.ioSurface)
        formatDescription = c.descricao
        preferRealTimeCacheMode = c.tempoReal
        takeIOSurfaceWiringAssertion = c.fiacao
        makeIOSurfacePurgeable = c.purgavel
    }

    var _criacao: _CVCriacao {
        var c = _CVCriacao(formato: pixelFormatType, tamanho: size, compatibilidade: compatibility,
                           alinhamentoLinha: bytesPerRowAlignment, alinhamentoPlano: planeAlignment, bordas: extendedPixels)
        c.ioSurface = backing._propriedades
        c.anexos = attachments
        c.descricao = formatDescription
        c.tempoReal = preferRealTimeCacheMode
        c.fiacao = takeIOSurfaceWiringAssertion
        c.purgavel = makeIOSurfacePurgeable
        return c
    }

    public static func == (a: CVPixelBufferCreationAttributes, b: CVPixelBufferCreationAttributes) -> Bool {
        a._criacao == b._criacao
    }
}

// ---------------------------------------------------------------------------------------------- atributos

@dynamicMemberLookup
public struct CVPixelBufferAttributes: @unchecked Sendable {
    var bruto: [String: any Sendable]

    public var rawAttributes: [String: any Sendable] { bruto }

    public init(rawAttributes: [String: any Sendable]) { bruto = rawAttributes }

    public init(_ attributes: CVPixelBufferCreationAttributes) { bruto = attributes._criacao.bruto }

    public init(pixelFormatTypes: [CVPixelFormatType]? = nil, size: CVImageSize? = nil,
                compatibility: CVPixelFormatDescription.Compatibility = [], bytesPerRowAlignment: Int? = nil,
                planeAlignment: Int? = nil, extendedPixels: CVPixelBufferPadding? = nil) {
        bruto = [:]
        if let pixelFormatTypes { bruto[_CVChave.formato] = pixelFormatTypes.map { Int($0.rawValue) } }
        if let size {
            bruto[_CVChave.largura] = size.width
            bruto[_CVChave.altura] = size.height
        }
        _cvGravarComum(&bruto, ioSurface: [:], compatibilidade: compatibility, alinhamentoPlano: planeAlignment,
                       alinhamentoLinha: bytesPerRowAlignment, bordas: extendedPixels)
    }

    /// nil quando os atributos não se conciliam (CVPixelBufferCreateResolvedAttributesDictionary falha)
    public init?(merging values: [CVPixelBufferAttributes]) {
        guard let r = _cvResolver(values.map(\.bruto)) else { return nil }
        bruto = r
    }

    public var pixelFormatTypes: [CVPixelFormatType]? {
        get { _cvFormatos(bruto[_CVChave.formato]) }
        set { bruto[_CVChave.formato] = newValue.map { $0.map { Int($0.rawValue) } } }
    }

    public var attachments: CVAttachmentContainer<CVPixelBufferAttachmentKeyDefinitions>? {
        get {
            let p = (bruto[_CVChave.propagados] as? NSDictionary).map(_cvEntradas)
            let n = (bruto[_CVChave.naoPropagados] as? NSDictionary).map(_cvEntradas)
            if p == nil && n == nil { return nil }
            return CVAttachmentContainer(_propagados: p ?? [:], _naoPropagados: n ?? [:])
        }
        set {
            bruto[_CVChave.propagados] = newValue.map { $0.propagados as NSDictionary }
            bruto[_CVChave.naoPropagados] = newValue.map { $0.naoPropagados as NSDictionary }
        }
    }

    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVPixelFormatType>) -> CVPixelFormatType? {
        get { pixelFormatTypes?.first }
        set { bruto[_CVChave.formato] = newValue.map { Int($0.rawValue) } }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVImageSize>) -> CVImageSize? {
        get {
            guard let w = _cvInt(bruto[_CVChave.largura]), let h = _cvInt(bruto[_CVChave.altura]) else { return nil }
            return CVImageSize(width: w, height: h)
        }
        set {
            bruto[_CVChave.largura] = newValue?.width
            bruto[_CVChave.altura] = newValue?.height
        }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVPixelBufferCreationAttributes.Backing>) -> CVPixelBufferCreationAttributes.Backing {
        get { .init(_propriedades: _cvIOSurface(bruto)) }
        set { bruto[_CVChave.ioSurface] = newValue._propriedades.map { _cvObjetos($0) as NSDictionary } }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVPixelFormatDescription.Compatibility>) -> CVPixelFormatDescription.Compatibility {
        get { _cvCompatibilidade(bruto) }
        set { _cvGravarCompatibilidade(&bruto, newValue) }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVPixelBufferPadding?>) -> CVPixelBufferPadding? {
        get { _cvBordas(bruto) }
        set { _cvGravarBordas(&bruto, newValue) }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, CVPixelFormatDescription?>) -> CVPixelFormatDescription? {
        get { (bruto[_CVChave.descricao] as? NSDictionary).flatMap { CVPixelFormatDescription(_dicionario: _cvEntradas($0)) } }
        set { bruto[_CVChave.descricao] = newValue.map { $0._dicionario as NSDictionary } }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, Int?>) -> Int? {
        get { _cvInt(bruto[Self._chaveInteira(keyPath)]) }
        set { bruto[Self._chaveInteira(keyPath)] = newValue }
    }
    public subscript(dynamicMember keyPath: WritableKeyPath<CVPixelBufferCreationAttributes, Bool>) -> Bool? {
        get { _cvBool(bruto[Self._chaveLogica(keyPath)]) }
        set { bruto[Self._chaveLogica(keyPath)] = newValue }
    }

    static func _chaveInteira(_ k: WritableKeyPath<CVPixelBufferCreationAttributes, Int?>) -> String {
        k == \CVPixelBufferCreationAttributes.planeAlignment ? _CVChave.alinhamentoPlano : _CVChave.alinhamentoLinha
    }
    static func _chaveLogica(_ k: WritableKeyPath<CVPixelBufferCreationAttributes, Bool>) -> String {
        if k == \CVPixelBufferCreationAttributes.takeIOSurfaceWiringAssertion { return _CVChave.fiacao }
        if k == \CVPixelBufferCreationAttributes.makeIOSurfacePurgeable { return _CVChave.purgavel }
        return _CVChave.tempoReal
    }
}

// ---------------------------------------------------------------------------------------------- geração antiga (macOS 26)

extension CVBuffer {
    @available(*, deprecated, renamed: "CVPixelBufferCreationAttributes")
    public struct CreationAttributes: Sendable, Equatable {
        public enum Backing: Sendable, Equatable {
            case memory
            case ioSurface
            case ioSurfaceWithProperties([String: any Sendable])

            var _novo: CVPixelBufferCreationAttributes.Backing {
                switch self {
                case .memory: return .memory
                case .ioSurface: return .ioSurface
                case .ioSurfaceWithProperties(let p): return .ioSurfaceWithProperties(p)
                }
            }
            init(_ b: CVPixelBufferCreationAttributes.Backing) {
                switch b {
                case .memory: self = .memory
                case .ioSurface: self = .ioSurface
                case .ioSurfaceWithProperties(let p): self = .ioSurfaceWithProperties(p)
                }
            }
            public static func == (lhs: Backing, rhs: Backing) -> Bool { lhs._novo == rhs._novo }
        }

        public var pixelFormatType: CVPixelFormatType
        public var size: CVImageSize
        public var backing: Backing
        public var compatibility: CVPixelFormatDescription.Compatibility
        public var planeAlignment: Int?
        public var bytesPerRowAlignment: Int?
        public var extendedPixels: CVPixelBufferPadding?
        var formatDescription: CVPixelFormatDescription?
        var preferRealTimeCacheMode = false
        var takeIOSurfaceWiringAssertion = false
        var makeIOSurfacePurgeable = false

        public init(pixelFormatType: CVPixelFormatType, size: CVImageSize, compatibility: CVPixelFormatDescription.Compatibility = [],
                    bytesPerRowAlignment: Int? = nil, planeAlignment: Int? = nil, extendedPixels: CVPixelBufferPadding? = nil) {
            self.pixelFormatType = pixelFormatType
            self.size = size
            self.backing = .ioSurface
            self.compatibility = compatibility
            self.planeAlignment = planeAlignment
            self.bytesPerRowAlignment = bytesPerRowAlignment
            self.extendedPixels = extendedPixels
        }

        public init?(_ attributes: Attributes) {
            guard let n = CVPixelBufferCreationAttributes(CVPixelBufferAttributes(rawAttributes: attributes.rawAttributes)) else {
                return nil
            }
            self.init(_novo: n)
        }

        init(_novo n: CVPixelBufferCreationAttributes) {
            self.init(pixelFormatType: n.pixelFormatType, size: n.size, compatibility: n.compatibility,
                      bytesPerRowAlignment: n.bytesPerRowAlignment, planeAlignment: n.planeAlignment,
                      extendedPixels: n.extendedPixels)
            backing = Backing(n.backing)
            formatDescription = n.formatDescription
            preferRealTimeCacheMode = n.preferRealTimeCacheMode
            takeIOSurfaceWiringAssertion = n.takeIOSurfaceWiringAssertion
            makeIOSurfacePurgeable = n.makeIOSurfacePurgeable
        }

        var _novo: CVPixelBufferCreationAttributes {
            var n = CVPixelBufferCreationAttributes(pixelFormatType: pixelFormatType, size: size, compatibility: compatibility,
                                                    bytesPerRowAlignment: bytesPerRowAlignment, planeAlignment: planeAlignment,
                                                    extendedPixels: extendedPixels)
            n.backing = backing._novo
            n.formatDescription = formatDescription
            n.preferRealTimeCacheMode = preferRealTimeCacheMode
            n.takeIOSurfaceWiringAssertion = takeIOSurfaceWiringAssertion
            n.makeIOSurfacePurgeable = makeIOSurfacePurgeable
            return n
        }

        public static func == (a: CreationAttributes, b: CreationAttributes) -> Bool { a._novo == b._novo }
    }

    @available(*, deprecated, renamed: "CVPixelBufferAttributes")
    @dynamicMemberLookup
    public struct Attributes: @unchecked Sendable {
        var novo: CVPixelBufferAttributes

        public var rawAttributes: [String: any Sendable] { novo.rawAttributes }
        public init(rawAttributes: [String: any Sendable]) { novo = CVPixelBufferAttributes(rawAttributes: rawAttributes) }
        public init(_ attributes: CreationAttributes) { novo = CVPixelBufferAttributes(attributes._novo) }
        public init(pixelFormatTypes: [CVPixelFormatType]? = nil, size: CVImageSize? = nil,
                    compatibility: CVPixelFormatDescription.Compatibility = [], bytesPerRowAlignment: Int? = nil,
                    planeAlignment: Int? = nil, extendedPixels: CVPixelBufferPadding? = nil) {
            novo = CVPixelBufferAttributes(pixelFormatTypes: pixelFormatTypes, size: size, compatibility: compatibility,
                                           bytesPerRowAlignment: bytesPerRowAlignment, planeAlignment: planeAlignment,
                                           extendedPixels: extendedPixels)
        }
        public init?(merging values: [Attributes]) {
            guard let n = CVPixelBufferAttributes(merging: values.map(\.novo)) else { return nil }
            novo = n
        }
        public var pixelFormatTypes: [CVPixelFormatType]? {
            get { novo.pixelFormatTypes }
            set { novo.pixelFormatTypes = newValue }
        }

        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CVPixelFormatType>) -> CVPixelFormatType? {
            get { novo.pixelFormatType }
            set { novo.pixelFormatType = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CVImageSize>) -> CVImageSize? {
            get { novo.size }
            set { novo.size = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CreationAttributes.Backing>) -> CreationAttributes.Backing {
            get { CreationAttributes.Backing(novo.backing) }
            set { novo.backing = newValue._novo }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CVPixelFormatDescription.Compatibility>) -> CVPixelFormatDescription.Compatibility {
            get { novo.compatibility }
            set { novo.compatibility = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CVPixelBufferPadding?>) -> CVPixelBufferPadding? {
            get { novo.extendedPixels }
            set { novo.extendedPixels = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, CVPixelFormatDescription?>) -> CVPixelFormatDescription? {
            get { novo.formatDescription }
            set { novo.formatDescription = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, Int?>) -> Int? {
            get { _cvInt(novo.bruto[Self._chaveInteira(keyPath)]) }
            set { novo.bruto[Self._chaveInteira(keyPath)] = newValue }
        }
        public subscript(dynamicMember keyPath: WritableKeyPath<CreationAttributes, Bool>) -> Bool? {
            get { _cvBool(novo.bruto[Self._chaveLogica(keyPath)]) }
            set { novo.bruto[Self._chaveLogica(keyPath)] = newValue }
        }

        static func _chaveInteira(_ k: WritableKeyPath<CreationAttributes, Int?>) -> String {
            k == \CreationAttributes.planeAlignment ? _CVChave.alinhamentoPlano : _CVChave.alinhamentoLinha
        }
        static func _chaveLogica(_ k: WritableKeyPath<CreationAttributes, Bool>) -> String {
            if k == \CreationAttributes.takeIOSurfaceWiringAssertion { return _CVChave.fiacao }
            if k == \CreationAttributes.makeIOSurfacePurgeable { return _CVChave.purgavel }
            return _CVChave.tempoReal
        }
    }
}

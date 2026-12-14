// mOS — overlay Swift do ColorSync (onda 14): a curva de ganho adaptativa ao headroom (HAGC, os metadados de mapeamento
// de tom do SMPTE ST 2094-50) num perfil ICC, como tipo Swift e como os bytes crus.
//
// Medido no ColorSync do Mac (macOS 27.2), com perfis BT.2100 PQ/HLG e sRGB linear (CICP) e sRGB:
//  - a etiqueta 'HAGC' do perfil tem o tipo 'hagc', 4 bytes reservados, o tamanho (u32 BE) e o fluxo de bits; o
//    `headroomAdaptiveGainCurveMetadata` é o fluxo de bits;
//  - o fluxo é alinhado em bytes, com os números em u16 BE:
//      byte 0: versão da aplicação nos 3 bits de cima;
//      byte 1: bit 7 = há branco de referência próprio, bit 6 = há mapeamento de tom;
//      branco de referência = nits × 5 (até 50000); headroom de base = stops × 10000 (até 60000);
//      byte do método: bit 7 = método do branco de referência (RWTMO, nada mais); senão bits 6..4 = número de curvas
//        alternativas, bits 3..2 = cromaticidades (0 BT.709, 1 Display P3, 2 BT.2020, 3 próprias, seguidas de 8 u16
//        = x/y de R, G, B e branco × 50000), bit 1 = mistura comum, bit 0 = parâmetros de curva comuns;
//      por curva: headroom × 10000; byte da mistura (bits 7..6 = maxRGB/componente/lumaA/livre; na livre os bits 5..0
//        dizem quais pesos vêm, vermelho no bit 5 até componente no bit 0, cada um × 50000, até 50000); byte dos
//        pontos (bits 7..3 = índice do último ponto, bit 2 = inclinações interpoladas); X × 1000 (até 64000); |Y| ×
//        10000 (até 60000); as tangentes, se não interpoladas, em (graus + 90) × 200 (1...35999). Com a mistura comum
//        as curvas depois da primeira não têm o byte da mistura; com os parâmetros comuns, nem o byte dos pontos nem
//        os X;
//  - o sinal do ganho não vai no fluxo: na leitura, Y é negativo quando o headroom da curva não passa o de base;
//  - um valor que arredonda para 0 num campo que não aceita 0 (branco de referência, tangente) sai como os bytes
//    01 00, como no Mac;
//  - só perfis com CICP de transferência PQ (16), HLG (18) ou linear (8) recebem a curva; o resto devolve nil; o
//    caminho pelo tipo Swift tira a etiqueta 'lumi' do perfil, o dos bytes crus não; bytes vazios devolvem nil, e um
//    valor NaN ou uma curva sem pontos não se codifica (nil).
// Código próprio; só os nomes e as assinaturas vêm do SDK.

public import Foundation

// MARK: - API

@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
extension ColorSyncProfile {
    public func adding(headroomAdaptiveGainCurveMetadata: Data,
                       options: ColorSyncProfile.HeadroomAdaptiveGainCurveOptions = .init()) -> ColorSyncProfile? {
        guard !headroomAdaptiveGainCurveMetadata.isEmpty else { return nil }
        return _csComEtiqueta([UInt8](headroomAdaptiveGainCurveMetadata), tirarLumi: false)
    }

    public func adding(headroomAdaptiveGainCurve: ColorSyncProfile.HeadroomAdaptiveGainCurve) -> ColorSyncProfile? {
        guard let bytes = _CSFluxoHAGC.codificar(headroomAdaptiveGainCurve) else { return nil }
        return _csComEtiqueta(bytes, tirarLumi: true)
    }

    public var headroomAdaptiveGainCurveMetadata: Data? {
        guard let tag = _csEtiqueta(self, "HAGC"), tag.count >= 12,
              tag[0] == 0x68, tag[1] == 0x61, tag[2] == 0x67, tag[3] == 0x63 else { return nil }
        let n = Int(tag[8]) << 24 | Int(tag[9]) << 16 | Int(tag[10]) << 8 | Int(tag[11])
        guard n > 0, tag.count - 12 >= n else { return nil }
        return Data(tag[12 ..< 12 + n])
    }

    public var headroomAdaptiveGainCurve: ColorSyncProfile.HeadroomAdaptiveGainCurve? {
        guard let d = headroomAdaptiveGainCurveMetadata else { return nil }
        return _CSFluxoHAGC.decodificar([UInt8](d))
    }

    /// CICP com transferência PQ (16), HLG (18) ou linear (8)
    private var _csEhHDR: Bool {
        guard let c = _csEtiqueta(self, "cicp"), c.count >= 12, c[0] == 0x63, c[1] == 0x69, c[2] == 0x63, c[3] == 0x70
        else { return false }
        return c[9] == 16 || c[9] == 18 || c[9] == 8
    }

    private func _csComEtiqueta(_ fluxo: [UInt8], tirarLumi: Bool) -> ColorSyncProfile? {
        guard _csEhHDR, let m = ColorSyncProfileCreateMutableCopy(self) else { return nil }
        let n = fluxo.count
        var tag: [UInt8] = [0x68, 0x61, 0x67, 0x63, 0, 0, 0, 0,
                            UInt8(truncatingIfNeeded: n >> 24), UInt8(truncatingIfNeeded: n >> 16),
                            UInt8(truncatingIfNeeded: n >> 8), UInt8(truncatingIfNeeded: n)]
        tag += fluxo
        guard let dados = tag.withUnsafeBufferPointer({ CFDataCreate(nil, $0.baseAddress, $0.count) }) else { return nil }
        ColorSyncProfileSetTag(m, _csAssinatura("HAGC"), dados)
        if tirarLumi { ColorSyncProfileRemoveTag(m, _csAssinatura("lumi")) }
        return unsafeBitCast(m, to: ColorSyncProfile.self)
    }
}

private func _csAssinatura(_ s: String) -> CFString {
    CFStringCreateWithCString(nil, s, CFStringBuiltInEncodings.ASCII.rawValue)
}

private func _csEtiqueta(_ p: ColorSyncProfile, _ sig: String) -> [UInt8]? {
    guard let d = ColorSyncProfileCopyTag(p, _csAssinatura(sig)) else { return nil }
    let n = CFDataGetLength(d)
    guard n > 0, let b = CFDataGetBytePtr(d) else { return [] }
    return [UInt8](UnsafeBufferPointer(start: b, count: n))
}

// MARK: - Tipos

@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
extension ColorSyncProfile {
    public struct HeadroomAdaptiveGainCurveOptions {
        public init() {}
    }
}

@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
extension ColorSyncProfile {
    public struct HeadroomAdaptiveGainCurve {
        public var applicationVersion: UInt8
        public var colorVolumeTransform: ColorSyncProfile.HeadroomAdaptiveGainCurve.ColorVolumeTransform?

        public init(applicationVersion: UInt8 = 0,
                    colorVolumeTransform: ColorSyncProfile.HeadroomAdaptiveGainCurve.ColorVolumeTransform? = nil) throws {
            // a única versão do ST 2094-50 que o ColorSync aceita é a 0
            guard applicationVersion == 0 else { throw Error.unsupportedApplicationVersion(applicationVersion) }
            self.applicationVersion = applicationVersion
            self.colorVolumeTransform = colorVolumeTransform
        }

        public struct ColorVolumeTransform {
            public var customHDRReferenceWhite: Float?
            public var adaptiveToneMapping: ToneMapping?

            public init(customHDRReferenceWhite: Float? = nil, adaptiveToneMapping: ToneMapping? = nil) throws {
                if let w = customHDRReferenceWhite, w <= 0 { throw Error.invalidHDRReferenceWhite(w) }
                self.customHDRReferenceWhite = customHDRReferenceWhite
                self.adaptiveToneMapping = adaptiveToneMapping
            }

            public struct ToneMapping {
                public var baselineHeadroomStops: Float
                public var method: Method

                public init(baselineHeadroomStops: Float, method: Method = .referenceWhiteBased) throws {
                    guard baselineHeadroomStops >= 0 else { throw Error.negativeBaselineHeadroom(baselineHeadroomStops) }
                    self.baselineHeadroomStops = baselineHeadroomStops
                    self.method = method
                }

                public enum Method {
                    case referenceWhiteBased
                    case adaptiveGainCurveMapping(AdaptiveGainCurve)

                    public enum Chromaticities {
                        case bt709
                        case displayP3
                        case bt2020
                        case custom(red: [2 of Float], green: [2 of Float], blue: [2 of Float], white: [2 of Float])
                    }

                    public struct AdaptiveGainCurve {
                        public var chromaticities: Chromaticities
                        public var alternateCurves: [AlternateCurve]

                        public init(chromaticities: Chromaticities = .bt709, alternateCurves: [AlternateCurve]) throws {
                            guard alternateCurves.count <= 4 else {
                                throw Error.tooManyAlternateCurves(count: alternateCurves.count, limit: 4)
                            }
                            if case .custom(let r, let g, let b, let w) = chromaticities {
                                for par in [r, g, b, w] {
                                    let x = par[0], y = par[1]
                                    guard x >= 0, x <= 1, y >= 0, y <= 1, x + y <= 1 else {
                                        throw Error.invalidCustomChromaticities
                                    }
                                }
                            }
                            self.chromaticities = chromaticities
                            self.alternateCurves = alternateCurves
                        }
                    }

                    public struct AlternateCurve {
                        public var headroomStops: Float
                        public var componentMix: ComponentMix

                        public init(headroomStops: Float = 0.0, componentMix: ComponentMix,
                                    controlPoints: ControlPoints) throws {
                            guard headroomStops >= 0 else { throw Error.negativeHeadroomStops(headroomStops) }
                            if case .freeStyle(let r, let g, let b, let mx, let mn, let c) = componentMix,
                               r == 0, g == 0, b == 0, mx == 0, mn == 0, c == 0 {
                                throw Error.zeroFreeStyleWeights
                            }
                            self.headroomStops = headroomStops
                            self.componentMix = componentMix
                            self.controlPoints = controlPoints
                        }

                        public enum ComponentMix {
                            case maxRGB
                            case perComponent
                            case lumaA
                            case freeStyle(red: Float = 0.0, green: Float = 0.0, blue: Float = 0.0, maxRGB: Float = 0.0,
                                           minRGB: Float = 0.0, component: Float = 0.0)
                        }

                        public var controlPoints: ControlPoints

                        public struct ControlPoints {
                            public var x: [Float]
                            public var y: [Float]
                            public var slopes: Slopes

                            public init(x: [Float], y: [Float], slopes: Slopes = .interpolate) throws {
                                guard x.count == y.count else {
                                    throw Error.mismatchedControlPointArrays(x: x.count, y: y.count)
                                }
                                guard x.count <= 32 else { throw Error.tooManyControlPoints(count: x.count, limit: 32) }
                                if case .tangent(let t) = slopes, t.count != x.count {
                                    throw Error.mismatchedTangentCount(got: t.count, expected: x.count)
                                }
                                self.x = x
                                self.y = y
                                self.slopes = slopes
                            }

                            public enum Slopes {
                                case interpolate
                                case tangent([Float])
                            }
                        }
                    }
                }
            }
        }
    }
}

@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
extension ColorSyncProfile.HeadroomAdaptiveGainCurve {
    public enum Error: Swift.Error {
        case unsupportedApplicationVersion(UInt8)
        case invalidHDRReferenceWhite(Float)
        case negativeBaselineHeadroom(Float)
        case tooManyAlternateCurves(count: Int, limit: Int)
        case invalidCustomChromaticities
        case negativeHeadroomStops(Float)
        case zeroFreeStyleWeights
        case mismatchedControlPointArrays(x: Int, y: Int)
        case tooManyControlPoints(count: Int, limit: Int)
        case mismatchedTangentCount(got: Int, expected: Int)
    }
}

// MARK: - Fluxo de bits

@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
private enum _CSFluxoHAGC {
    typealias H = ColorSyncProfile.HeadroomAdaptiveGainCurve
    typealias M = H.ColorVolumeTransform.ToneMapping.Method

    struct Erro: Swift.Error {}

    // ------------------------------------------------------------ escrita
    struct Escritor {
        var b: [UInt8] = []
        mutating func u8(_ v: UInt8) { b.append(v) }
        mutating func u16(_ v: Int) { b.append(UInt8(truncatingIfNeeded: v >> 8)); b.append(UInt8(truncatingIfNeeded: v)) }
        /// valor × escala arredondado, entre `minimo` e `maximo`; 0 num campo que não aceita 0 sai 01 00, como no Mac
        mutating func q(_ v: Float, _ escala: Double, max maximo: Int, semZero: Bool = false) throws {
            guard !v.isNaN else { throw Erro() }
            var k = (Double(v) * escala).rounded()
            if k < 0 { k = 0 }
            if k > Double(maximo) { k = Double(maximo) }
            let n = Int(k)
            if semZero && n == 0 { b.append(0x01); b.append(0x00) } else { u16(n) }
        }
    }

    static func codificar(_ h: H) -> [UInt8]? {
        var e = Escritor()
        do {
            e.u8(h.applicationVersion << 5)
            let cvt = h.colorVolumeTransform
            let crw = cvt?.customHDRReferenceWhite
            let tm = cvt?.adaptiveToneMapping
            e.u8((crw != nil ? 0x80 : 0) | (tm != nil ? 0x40 : 0))
            if let crw { try e.q(crw, 5, max: 50000, semZero: true) }
            if let tm {
                try e.q(tm.baselineHeadroomStops, 10000, max: 60000)
                switch tm.method {
                case .referenceWhiteBased:
                    e.u8(0x80)
                case .adaptiveGainCurveMapping(let g):
                    let n = g.alternateCurves.count
                    var cod: UInt8 = 0
                    switch g.chromaticities {
                    case .bt709: cod = 0
                    case .displayP3: cod = 1
                    case .bt2020: cod = 2
                    case .custom: cod = 3
                    }
                    e.u8(UInt8(n & 7) << 4 | cod << 2)
                    if case .custom(let r, let gr, let b, let w) = g.chromaticities {
                        for par in [r, gr, b, w] {
                            try e.q(par[0], 50000, max: 50000)
                            try e.q(par[1], 50000, max: 50000)
                        }
                    }
                    for a in g.alternateCurves { try curva(a, &e) }
                }
            }
        } catch {
            return nil
        }
        return e.b
    }

    static func curva(_ a: M.AlternateCurve, _ e: inout Escritor) throws {
        try e.q(a.headroomStops, 10000, max: 60000)
        switch a.componentMix {
        case .maxRGB: e.u8(0x00)
        case .perComponent: e.u8(0x40)
        case .lumaA: e.u8(0x80)
        case .freeStyle(let r, let g, let b, let mx, let mn, let c):
            let pesos = [r, g, b, mx, mn, c]
            var bits: UInt8 = 0
            for (i, p) in pesos.enumerated() where p != 0 { bits |= 1 << UInt8(5 - i) }
            e.u8(0xC0 | bits)
            for p in pesos where p != 0 { try e.q(p, 50000, max: 50000) }
        }
        let pts = a.controlPoints
        let n = pts.x.count
        guard n >= 1, n <= 32, pts.y.count == n else { throw Erro() }
        var interp = true
        if case .tangent = pts.slopes { interp = false }
        e.u8(UInt8(n - 1) << 3 | (interp ? 0x04 : 0))
        for x in pts.x { try e.q(x, 1000, max: 64000) }
        for y in pts.y {
            guard !y.isNaN else { throw Erro() }
            try e.q(abs(y), 10000, max: 60000)
        }
        if case .tangent(let t) = pts.slopes {
            for s in t {
                guard !s.isNaN else { throw Erro() }
                let graus = atan(Double(s)) * 180 / Double.pi
                try e.q(Float(graus + 90), 200, max: 35999, semZero: true)
            }
        }
    }

    // ------------------------------------------------------------ leitura
    struct Leitor {
        let b: [UInt8]
        var i = 0
        mutating func u8() throws -> UInt8 {
            guard i < b.count else { throw Erro() }
            defer { i += 1 }
            return b[i]
        }
        mutating func u16() throws -> Int {
            guard i + 1 < b.count else { throw Erro() }
            defer { i += 2 }
            return Int(b[i]) << 8 | Int(b[i + 1])
        }
        mutating func f(_ escala: Float) throws -> Float { Float(try u16()) / escala }
    }

    struct Comum {
        var mistura: M.AlternateCurve.ComponentMix = .maxRGB
        var n = 0
        var interp = true
        var x: [Float] = []
    }

    static func decodificar(_ bytes: [UInt8]) -> H? {
        var l = Leitor(b: bytes)
        do {
            let versao = try l.u8() >> 5
            let flags = try l.u8()
            var cvt: H.ColorVolumeTransform?
            if flags & 0xC0 != 0 {
                var crw: Float?
                var tm: H.ColorVolumeTransform.ToneMapping?
                if flags & 0x80 != 0 { crw = try l.f(5) }
                if flags & 0x40 != 0 {
                    let base = try l.f(10000)
                    let met = try l.u8()
                    if met & 0x80 != 0 {
                        tm = try .init(baselineHeadroomStops: base, method: .referenceWhiteBased)
                    } else {
                        let n = Int(met >> 4) & 7
                        let cromat: M.Chromaticities
                        switch (met >> 2) & 3 {
                        case 1: cromat = .displayP3
                        case 2: cromat = .bt2020
                        case 3:
                            var v: [Float] = []
                            for _ in 0..<8 { v.append(try l.f(50000)) }
                            cromat = .custom(red: [v[0], v[1]], green: [v[2], v[3]], blue: [v[4], v[5]], white: [v[6], v[7]])
                        default: cromat = .bt709
                        }
                        let misturaComum = met & 0x02 != 0, curvaComum = met & 0x01 != 0
                        var comum = Comum()
                        var curvas: [M.AlternateCurve] = []
                        for k in 0..<n {
                            curvas.append(try curvaLida(&l, base: base, primeira: k == 0, misturaComum: misturaComum,
                                                        curvaComum: curvaComum, comum: &comum))
                        }
                        // montado sem as validações do init (os valores lidos já respeitam os limites do fluxo)
                        var g = try M.AdaptiveGainCurve(alternateCurves: [])
                        g.chromaticities = cromat
                        g.alternateCurves = curvas
                        tm = try .init(baselineHeadroomStops: base, method: .adaptiveGainCurveMapping(g))
                    }
                }
                var t = try H.ColorVolumeTransform()
                t.customHDRReferenceWhite = crw
                t.adaptiveToneMapping = tm
                cvt = t
            }
            var h = try H()
            h.applicationVersion = versao
            h.colorVolumeTransform = cvt
            return h
        } catch {
            return nil
        }
    }

    static func curvaLida(_ l: inout Leitor, base: Float, primeira: Bool, misturaComum: Bool, curvaComum: Bool,
                          comum: inout Comum) throws -> M.AlternateCurve {
        let hs = try l.f(10000)
        if primeira || !misturaComum {
            let m = try l.u8()
            switch m >> 6 {
            case 1: comum.mistura = .perComponent
            case 2: comum.mistura = .lumaA
            case 3:
                var p = [Float](repeating: 0, count: 6)
                for i in 0..<6 where m & (1 << UInt8(5 - i)) != 0 { p[i] = try l.f(50000) }
                comum.mistura = .freeStyle(red: p[0], green: p[1], blue: p[2], maxRGB: p[3], minRGB: p[4], component: p[5])
            default: comum.mistura = .maxRGB
            }
        }
        if primeira || !curvaComum {
            let pb = try l.u8()
            comum.n = Int(pb >> 3) + 1
            comum.interp = pb & 0x04 != 0
            comum.x = []
            for _ in 0..<comum.n { comum.x.append(try l.f(1000)) }
        }
        // o sinal do ganho vem da relação entre o headroom da curva e o de base
        let sinal: Float = hs > base ? 1 : -1
        var y: [Float] = []
        for _ in 0..<comum.n { y.append(sinal * (try l.f(10000))) }
        var inclinacoes: M.AlternateCurve.ControlPoints.Slopes = .interpolate
        if !comum.interp {
            var t: [Float] = []
            for _ in 0..<comum.n {
                let graus = Float(try l.u16()) / 200 - 90
                t.append(tan(graus * Float.pi / 180))
            }
            inclinacoes = .tangent(t)
        }
        var pts = try M.AlternateCurve.ControlPoints(x: [], y: [])
        pts.x = comum.x
        pts.y = y
        pts.slopes = inclinacoes
        var c = try M.AlternateCurve(componentMix: .maxRGB, controlPoints: pts)
        c.headroomStops = hs
        c.componentMix = comum.mistura
        return c
    }
}

// mOS — onda 11: o núcleo do vImage.PixelBuffer (a API Swift moderna do vImage, macOS 13+). O buffer guarda os
// vImage_Buffer de cada plano e, quando foi ele quem alocou, o dono da memória. As operações dos formatos rodam num
// motor genérico em Swift (leitura dos componentes para Float, a conta, gravação com arredondamento e saturação),
// com as convenções do vImage do libSystem (userland/libsystem/accelerate_vimage*.c): núcleo de convolução sem
// espelhamento e centrado em (largura/2, altura/2), erosão = mínimo de (fonte − núcleo), dilatação = máximo de
// (fonte + núcleo), meio-float IEEE 754 binary16 com arredondamento para o par mais próximo.

import CoreGraphics
import Darwin

// MARK: - memória

/// Dona da memória que o próprio PixelBuffer alocou: libera quando a última cópia do buffer some.
/// `pais`: buffers de origem que precisam continuar vivos (planos emprestados); `malloc`: os blocos vieram do libSystem.
internal final class _vImgMemoria {
    internal let blocos: [UnsafeMutableRawPointer]
    internal let pais: [AnyObject]
    internal let malloc: Bool
    internal init(_ blocos: [UnsafeMutableRawPointer], pais: [AnyObject] = [], malloc: Bool = false) {
        self.blocos = blocos; self.pais = pais; self.malloc = malloc
    }
    deinit { for b in blocos { if malloc { Darwin.free(b) } else { b.deallocate() } } }
}

/// Aloca um vImage_Buffer com as linhas alinhadas em 64 bytes (como o vImageBuffer_Init).
internal func _vImgAlocar(largura: Int, altura: Int, bytesPorPixel: Int) -> (vImage_Buffer, UnsafeMutableRawPointer) {
    precondition(largura > 0 && altura > 0, "vImage.PixelBuffer: largura e altura precisam ser maiores que zero.")
    let linha = (largura * bytesPorPixel + 63) / 64 * 64
    let p = UnsafeMutableRawPointer.allocate(byteCount: max(linha * altura, 1), alignment: 64)
    p.initializeMemory(as: UInt8.self, repeating: 0, count: max(linha * altura, 1))
    return (vImage_Buffer(data: p, height: vImagePixelCount(altura), width: vImagePixelCount(largura), rowBytes: linha), p)
}

// MARK: - descrição dos formatos

/// Tipo de componente de um formato de pixel.
internal enum _vImgComp { case u8, u16, f16, f32
    internal var bytes: Int { switch self { case .u8: return 1; case .u16, .f16: return 2; case .f32: return 4 } }
    /// valor que corresponde a 1.0 na escala normalizada
    internal var escala: Float { switch self { case .u8: return 255; case .u16: return 65535; case .f16, .f32: return 1 } }
}

/// Componente e número de canais por plano; `planos` > 1 nos formatos de vários planos.
internal struct _vImgInfo { let comp: _vImgComp; let canais: Int; let planos: Int
    var bytesPorPixel: Int { comp.bytes * canais }
}

internal func _vImgInfoDe<F>(_ f: F.Type) -> _vImgInfo? {
    switch ObjectIdentifier(f) {
    case ObjectIdentifier(vImage.Planar8.self): return _vImgInfo(comp: .u8, canais: 1, planos: 1)
    case ObjectIdentifier(vImage.Interleaved8x2.self): return _vImgInfo(comp: .u8, canais: 2, planos: 1)
    case ObjectIdentifier(vImage.Interleaved8x3.self): return _vImgInfo(comp: .u8, canais: 3, planos: 1)
    case ObjectIdentifier(vImage.Interleaved8x4.self): return _vImgInfo(comp: .u8, canais: 4, planos: 1)
    case ObjectIdentifier(vImage.Planar16F.self): return _vImgInfo(comp: .f16, canais: 1, planos: 1)
    case ObjectIdentifier(vImage.Interleaved16Fx2.self): return _vImgInfo(comp: .f16, canais: 2, planos: 1)
    case ObjectIdentifier(vImage.Interleaved16Fx4.self): return _vImgInfo(comp: .f16, canais: 4, planos: 1)
    case ObjectIdentifier(vImage.PlanarF.self): return _vImgInfo(comp: .f32, canais: 1, planos: 1)
    case ObjectIdentifier(vImage.InterleavedFx2.self): return _vImgInfo(comp: .f32, canais: 2, planos: 1)
    case ObjectIdentifier(vImage.InterleavedFx3.self): return _vImgInfo(comp: .f32, canais: 3, planos: 1)
    case ObjectIdentifier(vImage.InterleavedFx4.self): return _vImgInfo(comp: .f32, canais: 4, planos: 1)
    case ObjectIdentifier(vImage.Planar16U.self): return _vImgInfo(comp: .u16, canais: 1, planos: 1)
    case ObjectIdentifier(vImage.Interleaved16Ux2.self): return _vImgInfo(comp: .u16, canais: 2, planos: 1)
    case ObjectIdentifier(vImage.Interleaved16Ux4.self): return _vImgInfo(comp: .u16, canais: 4, planos: 1)
    case ObjectIdentifier(vImage.Planar8x2.self): return _vImgInfo(comp: .u8, canais: 1, planos: 2)
    case ObjectIdentifier(vImage.Planar8x3.self): return _vImgInfo(comp: .u8, canais: 1, planos: 3)
    case ObjectIdentifier(vImage.Planar8x4.self): return _vImgInfo(comp: .u8, canais: 1, planos: 4)
    case ObjectIdentifier(vImage.PlanarFx2.self): return _vImgInfo(comp: .f32, canais: 1, planos: 2)
    case ObjectIdentifier(vImage.PlanarFx3.self): return _vImgInfo(comp: .f32, canais: 1, planos: 3)
    case ObjectIdentifier(vImage.PlanarFx4.self): return _vImgInfo(comp: .f32, canais: 1, planos: 4)
    default: return nil
    }
}

internal func _vImgInfoObrig<F>(_ f: F.Type) -> _vImgInfo {
    guard let i = _vImgInfoDe(f) else { preconditionFailure("vImage.PixelBuffer: formato de pixel sem suporte: \(f)") }
    return i
}

// MARK: - meio-float (binary16)

@inline(__always) internal func _vImgH2F(_ h: UInt16) -> Float {
    let s = UInt32(h & 0x8000) << 16
    let e = Int32((h >> 10) & 0x1f)
    var m = UInt32(h & 0x3ff)
    if e == 0 {
        if m == 0 { return Float(bitPattern: s) }
        var e2: Int32 = -14
        while m & 0x400 == 0 { m <<= 1; e2 -= 1 }
        m &= 0x3ff
        return Float(bitPattern: s | UInt32(e2 + 127) << 23 | m << 13)
    }
    if e == 31 { return Float(bitPattern: s | 0x7f80_0000 | m << 13) }
    return Float(bitPattern: s | UInt32(e - 15 + 127) << 23 | m << 13)
}

@inline(__always) internal func _vImgF2H(_ f: Float) -> UInt16 {
    let b = f.bitPattern
    let s = UInt16((b >> 16) & 0x8000)
    if b & 0x7fff_ffff > 0x7f80_0000 { return s | 0x7e00 }
    let e = Int((b >> 23) & 0xff) - 127 + 15
    var m = b & 0x7f_ffff
    if e >= 31 { return s | 0x7c00 }
    if e <= 0 {
        if e < -10 { return s }
        m |= 0x80_0000
        let sh = UInt32(14 - e)
        var r = m >> sh
        let resto = m & ((1 << sh) - 1), meio = UInt32(1) << (sh - 1)
        if resto > meio || (resto == meio && r & 1 == 1) { r += 1 }
        return s | UInt16(r)
    }
    var r = UInt32(e) << 10 | (m >> 13)
    let resto = m & 0x1fff
    if resto > 0x1000 || (resto == 0x1000 && r & 1 == 1) { r += 1 }
    return s | UInt16(truncatingIfNeeded: r)
}

// MARK: - imagem de trabalho

/// Imagem em Float, componentes entrelaçados, linha a linha.
internal struct _vImgImg {
    var l: Int, a: Int, c: Int
    var d: [Float]
    init(l: Int, a: Int, c: Int, valor: Float = 0) { self.l = l; self.a = a; self.c = c; d = [Float](repeating: valor, count: l * a * c) }
    @inline(__always) func v(_ x: Int, _ y: Int, _ k: Int) -> Float { d[(y * l + x) * c + k] }
    @inline(__always) mutating func p(_ x: Int, _ y: Int, _ k: Int, _ v: Float) { d[(y * l + x) * c + k] = v }
}

/// Lê um vImage_Buffer. `norm`: divide pela escala do componente (0...1 para inteiros).
internal func _vImgLer(_ vb: vImage_Buffer, _ k: _vImgComp, _ c: Int, norm: Bool = false) -> _vImgImg {
    let l = Int(vb.width), a = Int(vb.height)
    var img = _vImgImg(l: l, a: a, c: c)
    guard let base = vb.data, l > 0, a > 0 else { return img }
    let esc = norm ? 1 / k.escala : 1
    img.d.withUnsafeMutableBufferPointer { o in
        for y in 0..<a {
            let linha = base + y * vb.rowBytes
            let n = l * c, off = y * n
            switch k {
            case .u8: let p = linha.assumingMemoryBound(to: UInt8.self); for i in 0..<n { o[off + i] = Float(p[i]) * esc }
            case .u16: let p = linha.assumingMemoryBound(to: UInt16.self); for i in 0..<n { o[off + i] = Float(p[i]) * esc }
            case .f16: let p = linha.assumingMemoryBound(to: UInt16.self); for i in 0..<n { o[off + i] = _vImgH2F(p[i]) }
            case .f32: let p = linha.assumingMemoryBound(to: Float.self); for i in 0..<n { o[off + i] = p[i] }
            }
        }
    }
    return img
}

/// Grava num vImage_Buffer com arredondamento e saturação nos inteiros. `norm`: multiplica pela escala.
internal func _vImgGravar(_ img: _vImgImg, _ vb: vImage_Buffer, _ k: _vImgComp, norm: Bool = false) {
    let l = min(Int(vb.width), img.l), a = min(Int(vb.height), img.a), c = img.c
    guard let base = vb.data, l > 0, a > 0 else { return }
    let esc = norm ? k.escala : 1
    img.d.withUnsafeBufferPointer { s in
        for y in 0..<a {
            let linha = base + y * vb.rowBytes
            let off = y * img.l * c, n = l * c
            switch k {
            case .u8:
                let p = linha.assumingMemoryBound(to: UInt8.self)
                for i in 0..<n { let v = (s[off + i] * esc).rounded(); p[i] = v.isNaN ? 0 : UInt8(min(max(v, 0), 255)) }
            case .u16:
                let p = linha.assumingMemoryBound(to: UInt16.self)
                for i in 0..<n { let v = (s[off + i] * esc).rounded(); p[i] = v.isNaN ? 0 : UInt16(min(max(v, 0), 65535)) }
            case .f16: let p = linha.assumingMemoryBound(to: UInt16.self); for i in 0..<n { p[i] = _vImgF2H(s[off + i]) }
            case .f32: let p = linha.assumingMemoryBound(to: Float.self); for i in 0..<n { p[i] = s[off + i] }
            }
        }
    }
}

// MARK: - acesso pelo PixelBuffer

extension vImage.PixelBuffer {
    /// Os vImage_Buffer de todos os planos.
    internal var _planosVB: [vImage_Buffer] { _vbs }

    /// Lê o buffer inteiro como imagem de trabalho (vários planos viram canais).
    internal func _ler(norm: Bool = false) -> _vImgImg {
        let inf = _vImgInfoObrig(Format.self)
        if inf.planos == 1 { return _vImgLer(_vbs[0], inf.comp, inf.canais, norm: norm) }
        var r = _vImgImg(l: width, a: height, c: inf.planos)
        for (pi, vb) in _vbs.enumerated() {
            let p = _vImgLer(vb, inf.comp, 1, norm: norm)
            for i in 0..<(r.l * r.a) { r.d[i * r.c + pi] = p.d[i] }
        }
        return r
    }

    /// Grava a imagem de trabalho no buffer (canais viram planos nos formatos de vários planos).
    internal func _gravar(_ img: _vImgImg, norm: Bool = false) {
        let inf = _vImgInfoObrig(Format.self)
        if inf.planos == 1 { _vImgGravar(img, _vbs[0], inf.comp, norm: norm); return }
        for (pi, vb) in _vbs.enumerated() {
            var p = _vImgImg(l: img.l, a: img.a, c: 1)
            for i in 0..<(img.l * img.a) { p.d[i] = img.d[i * img.c + pi] }
            _vImgGravar(p, vb, inf.comp, norm: norm)
        }
    }

    internal var _info: _vImgInfo { _vImgInfoObrig(Format.self) }

    internal init(_vbs: [vImage_Buffer], memoria: _vImgMemoria?) {
        self._vbs = _vbs
        self._memoria = memoria
    }

    /// Aloca um buffer novo do formato com o tamanho dado.
    internal init(_alocando l: Int, _ a: Int) {
        let inf = _vImgInfoObrig(Format.self)
        var vbs: [vImage_Buffer] = [], blocos: [UnsafeMutableRawPointer] = []
        for _ in 0..<inf.planos {
            let (vb, p) = _vImgAlocar(largura: l, altura: a, bytesPorPixel: inf.bytesPorPixel)
            vbs.append(vb); blocos.append(p)
        }
        self.init(_vbs: vbs, memoria: _vImgMemoria(blocos))
    }
}

// MARK: - conversões de cor de fundo e de pixel

/// Valores de um pixel em tupla/escalar para [Float] (unidades cruas do componente).
internal func _vImgPixel<T>(_ v: T) -> [Float] {
    switch v {
    case let x as UInt8: return [Float(x)]
    case let x as Float: return [x]
    case let x as (UInt8, UInt8): return [Float(x.0), Float(x.1)]
    case let x as (UInt8, UInt8, UInt8, UInt8): return [Float(x.0), Float(x.1), Float(x.2), Float(x.3)]
    case let x as (Float, Float): return [x.0, x.1]
    case let x as (Float, Float, Float, Float): return [x.0, x.1, x.2, x.3]
    case let x as (UInt16, UInt16): return [Float(x.0), Float(x.1)]
    case let x as (UInt16, UInt16, UInt16, UInt16): return [Float(x.0), Float(x.1), Float(x.2), Float(x.3)]
    case let x as UInt16: return [Float(x)]
    default: return []
    }
}

/// Fundo em unidades cruas do formato; meio-float (Pixel_16F*) é decodificado.
internal func _vImgFundo<T>(_ v: T?, _ k: _vImgComp, _ c: Int) -> [Float] {
    guard let v = v else { return [Float](repeating: 0, count: c) }
    var r = _vImgPixel(v)
    if k == .f16 { r = r.map { _vImgH2F(UInt16($0)) } }
    if r.count < c { r += [Float](repeating: r.last ?? 0, count: c - r.count) }
    return Array(r.prefix(c))
}

// MARK: - operações do motor

/// Modo de borda do motor.
internal enum _vImgBorda { case copiar, truncar, estender, fundo([Float]) }

extension vImage.EdgeMode {
    internal func _borda(_ k: _vImgComp, _ c: Int) -> _vImgBorda {
        switch self {
        case .copyInPlace: return .copiar
        case .truncateKernel: return .truncar
        case .extend: return .estender
        case .fill(let bg): return .fundo(_vImgFundo(bg, k, c))
        }
    }
}

internal enum _vImgMotor {
    /// Correlação com núcleo kl×ka (centro em kl/2, ka/2); resultado = soma/divisor + viés.
    static func convolver(_ s: _vImgImg, nucleo: [Float], kl: Int, ka: Int, divisor: Float = 1, vies: [Float] = [],
                          borda: _vImgBorda, canais: Int? = nil) -> _vImgImg {
        var o = s
        let cx = kl / 2, cy = ka / 2
        let nc = canais ?? s.c
        let total = nucleo.reduce(0, +)
        for y in 0..<s.a {
            for x in 0..<s.l {
                let dentro = x - cx >= 0 && y - cy >= 0 && x - cx + kl <= s.l && y - cy + ka <= s.a
                if !dentro, case .copiar = borda { continue }
                for k in 0..<nc {
                    var soma: Float = 0, peso: Float = 0
                    for j in 0..<ka {
                        for i in 0..<kl {
                            let w = nucleo[j * kl + i]
                            var sx = x + i - cx, sy = y + j - cy
                            let fora = sx < 0 || sy < 0 || sx >= s.l || sy >= s.a
                            if fora {
                                switch borda {
                                case .truncar: continue
                                case .fundo(let bg): soma += w * (k < bg.count ? bg[k] : 0); peso += w; continue
                                default: sx = min(max(sx, 0), s.l - 1); sy = min(max(sy, 0), s.a - 1)
                                }
                            }
                            soma += w * s.v(sx, sy, k); peso += w
                        }
                    }
                    if case .truncar = borda, !dentro, peso != 0, total != 0 { soma *= total / peso }
                    o.p(x, y, k, soma / divisor + (k < vies.count ? vies[k] : (vies.first ?? 0)))
                }
            }
        }
        return o
    }

    /// Convolução separável: horizontal e depois vertical.
    static func separavel(_ s: _vImgImg, h: [Float], v: [Float], vies: Float, borda: _vImgBorda) -> _vImgImg {
        let t = convolver(s, nucleo: h, kl: h.count, ka: 1, borda: borda)
        return convolver(t, nucleo: v, kl: 1, ka: v.count, vies: [vies], borda: borda)
    }

    /// Núcleo tenda de tamanho n (pesos 1, 2, ..., pico, ..., 2, 1).
    static func tenda(_ n: Int) -> [Float] {
        let m = n / 2
        return (0..<n).map { Float(m + 1 - abs($0 - m)) }
    }

    /// Erosão (mínimo de fonte − núcleo), dilatação (máximo de fonte + núcleo), mínimo e máximo na janela.
    static func morfologia(_ s: _vImgImg, nucleo: [Float]?, kl: Int, ka: Int, minimo: Bool, canais: Int? = nil) -> _vImgImg {
        var o = s
        let nc = canais ?? s.c
        for y in 0..<s.a {
            for x in 0..<s.l {
                for k in 0..<nc {
                    var melhor: Float = minimo ? .infinity : -.infinity
                    for j in 0..<ka {
                        for i in 0..<kl {
                            let sx = min(max(x + i - kl / 2, 0), s.l - 1), sy = min(max(y + j - ka / 2, 0), s.a - 1)
                            var v = s.v(sx, sy, k)
                            if let n = nucleo { v = minimo ? v - n[j * kl + i] : v + n[j * kl + i] }
                            melhor = minimo ? min(melhor, v) : max(melhor, v)
                        }
                    }
                    o.p(x, y, k, melhor)
                }
            }
        }
        return o
    }

    /// Amostragem num ponto real (vizinho mais próximo ou bilinear); fora da imagem devolve o fundo.
    static func amostrar(_ s: _vImgImg, _ fx: Float, _ fy: Float, _ k: Int, fundo: [Float], linear: Bool) -> Float {
        if !linear {
            let x = Int((fx).rounded(.down)), y = Int((fy).rounded(.down))
            if x < 0 || y < 0 || x >= s.l || y >= s.a { return k < fundo.count ? fundo[k] : 0 }
            return s.v(x, y, k)
        }
        let gx = fx - 0.5, gy = fy - 0.5
        let x0 = Int(gx.rounded(.down)), y0 = Int(gy.rounded(.down))
        let ax = gx - Float(x0), ay = gy - Float(y0)
        func px(_ x: Int, _ y: Int) -> Float {
            if x < 0 || y < 0 || x >= s.l || y >= s.a { return k < fundo.count ? fundo[k] : 0 }
            return s.v(x, y, k)
        }
        if fx < -0.5 || fy < -0.5 || fx > Float(s.l) + 0.5 || fy > Float(s.a) + 0.5 { return k < fundo.count ? fundo[k] : 0 }
        let a = px(x0, y0) * (1 - ax) + px(x0 + 1, y0) * ax
        let b = px(x0, y0 + 1) * (1 - ax) + px(x0 + 1, y0 + 1) * ax
        return a * (1 - ay) + b * ay
    }

    /// Mapeamento inverso: para cada pixel do destino, `origem` devolve o ponto da fonte (centros de pixel).
    static func remapear(_ s: _vImgImg, l: Int, a: Int, fundo: [Float], linear: Bool,
                         origem: (Float, Float) -> (Float, Float)) -> _vImgImg {
        var o = _vImgImg(l: l, a: a, c: s.c)
        for y in 0..<a {
            for x in 0..<l {
                let (sx, sy) = origem(Float(x) + 0.5, Float(y) + 0.5)
                for k in 0..<s.c { o.p(x, y, k, amostrar(s, sx, sy, k, fundo: fundo, linear: linear)) }
            }
        }
        return o
    }

    /// Transformação afim (destino = T · fonte), como o vImageAffineWarp.
    static func afim(_ s: _vImgImg, _ t: CGAffineTransform, l: Int, a: Int, fundo: [Float]) -> _vImgImg {
        let det = t.a * t.d - t.b * t.c
        guard det != 0 else { return _vImgImg(l: l, a: a, c: s.c) }
        let ia = t.d / det, ib = -t.b / det, ic = -t.c / det, id = t.a / det
        let itx = -(t.tx * ia + t.ty * ic), ity = -(t.tx * ib + t.ty * id)
        return remapear(s, l: l, a: a, fundo: fundo, linear: true) { x, y in
            let X = CGFloat(x), Y = CGFloat(y)
            return (Float(X * ia + Y * ic + itx), Float(X * ib + Y * id + ity))
        }
    }

    /// Rotação em torno do centro (ângulo em radianos, sentido anti-horário como o vImageRotate).
    static func rotacionar(_ s: _vImgImg, angulo: Float, l: Int, a: Int, fundo: [Float]) -> _vImgImg {
        let c = cos(angulo), sn = sin(angulo)
        let scx = Float(s.l) / 2, scy = Float(s.a) / 2, dcx = Float(l) / 2, dcy = Float(a) / 2
        return remapear(s, l: l, a: a, fundo: fundo, linear: true) { x, y in
            let dx = x - dcx, dy = y - dcy
            return (c * dx - sn * dy + scx, sn * dx + c * dy + scy)
        }
    }

    /// Rotação exata de múltiplos de 90° (quartos no sentido horário).
    static func rotacionar90(_ s: _vImgImg, quartos: Int, l: Int, a: Int, fundo: [Float]) -> _vImgImg {
        var o = _vImgImg(l: l, a: a, c: s.c)
        let q = ((quartos % 4) + 4) % 4
        let rl = q % 2 == 0 ? s.l : s.a, ra = q % 2 == 0 ? s.a : s.l
        let ox = (l - rl) / 2, oy = (a - ra) / 2
        for y in 0..<a {
            for x in 0..<l {
                let rx = x - ox, ry = y - oy
                var sx = -1, sy = -1
                if rx >= 0 && ry >= 0 && rx < rl && ry < ra {
                    switch q {
                    case 0: sx = rx; sy = ry
                    case 1: sx = ry; sy = s.a - 1 - rx
                    case 2: sx = s.l - 1 - rx; sy = s.a - 1 - ry
                    default: sx = s.l - 1 - ry; sy = rx
                    }
                }
                for k in 0..<s.c {
                    o.p(x, y, k, sx >= 0 ? s.v(sx, sy, k) : (k < fundo.count ? fundo[k] : 0))
                }
            }
        }
        return o
    }

    /// Cisalhamento: horizontal desloca x por translate + slope·y; vertical desloca y por translate + slope·x.
    static func cisalhar(_ s: _vImgImg, horizontal: Bool, translado: Float, inclinacao: Float, l: Int, a: Int,
                         fundo: [Float]) -> _vImgImg {
        remapear(s, l: l, a: a, fundo: fundo, linear: true) { x, y in
            horizontal ? (x - translado - inclinacao * y, y) : (x, y - translado - inclinacao * x)
        }
    }

    /// Escala por área (cada pixel do destino é a média da região correspondente da fonte; na ampliação, bilinear).
    static func escalar(_ s: _vImgImg, l: Int, a: Int) -> _vImgImg {
        let fx = Float(s.l) / Float(l), fy = Float(s.a) / Float(a)
        if fx <= 1 && fy <= 1 {
            return remapear(s, l: l, a: a, fundo: [], linear: true) { x, y in
                (min(max(x * fx, 0.5), Float(s.l) - 0.5), min(max(y * fy, 0.5), Float(s.a) - 0.5))
            }
        }
        var o = _vImgImg(l: l, a: a, c: s.c)
        for y in 0..<a {
            let y0 = Float(y) * fy, y1 = Float(y + 1) * fy
            for x in 0..<l {
                let x0 = Float(x) * fx, x1 = Float(x + 1) * fx
                for k in 0..<s.c {
                    var soma: Float = 0, area: Float = 0
                    var yy = Int(y0)
                    while Float(yy) < y1 && yy < s.a {
                        let wy = min(Float(yy + 1), y1) - max(Float(yy), y0)
                        var xx = Int(x0)
                        while Float(xx) < x1 && xx < s.l {
                            let wx = min(Float(xx + 1), x1) - max(Float(xx), x0)
                            soma += s.v(xx, yy, k) * wx * wy; area += wx * wy
                            xx += 1
                        }
                        yy += 1
                    }
                    o.p(x, y, k, area > 0 ? soma / area : 0)
                }
            }
        }
        return o
    }

    /// Espelhamento: eixo vertical troca esquerda/direita; eixo horizontal troca cima/baixo.
    static func refletir(_ s: _vImgImg, horizontalmente: Bool) -> _vImgImg {
        var o = s
        for y in 0..<s.a {
            for x in 0..<s.l {
                let sx = horizontalmente ? s.l - 1 - x : x, sy = horizontalmente ? y : s.a - 1 - y
                for k in 0..<s.c { o.p(x, y, k, s.v(sx, sy, k)) }
            }
        }
        return o
    }

    /// Histograma de um canal com `n` faixas entre `lo` e `hi`.
    static func histograma(_ s: _vImgImg, canal: Int, n: Int, lo: Float, hi: Float) -> [vImagePixelCount] {
        var h = [vImagePixelCount](repeating: 0, count: n)
        let esc = hi > lo ? Float(n) / (hi - lo) : 0
        for i in 0..<(s.l * s.a) {
            let v = s.d[i * s.c + canal]
            var b = Int(((v - lo) * esc).rounded(.down))
            b = min(max(b, 0), n - 1)
            h[b] += 1
        }
        return h
    }

    /// Mapeamento de histograma: leva a distribuição acumulada da fonte para a do alvo.
    static func especificar(_ s: inout _vImgImg, canal: Int, alvo: [vImagePixelCount], n: Int, lo: Float, hi: Float) {
        let h = histograma(s, canal: canal, n: n, lo: lo, hi: hi)
        let tot = Float(max(h.reduce(0, +), 1)), totA = Float(max(alvo.reduce(0, +), 1))
        var acF = [Float](repeating: 0, count: n), acA = [Float](repeating: 0, count: n)
        var a: Float = 0
        for i in 0..<n { a += Float(h[i]); acF[i] = a / tot }
        a = 0
        for i in 0..<n { a += Float(i < alvo.count ? alvo[i] : 0); acA[i] = a / totA }
        var mapa = [Int](repeating: 0, count: n)
        var j = 0
        for i in 0..<n {
            while j < n - 1 && acA[j] < acF[i] { j += 1 }
            mapa[i] = j
        }
        let larg = (hi - lo) / Float(n)
        for i in 0..<(s.l * s.a) {
            let v = s.d[i * s.c + canal]
            let b = min(max(Int(((v - lo) / larg).rounded(.down)), 0), n - 1)
            let nv = n == 256 && lo == 0 && hi == 256 ? Float(mapa[b]) : lo + (Float(mapa[b]) + 0.5) * larg
            s.d[i * s.c + canal] = nv
        }
    }

    /// Equalização: alvo uniforme.
    static func equalizar(_ s: inout _vImgImg, canal: Int, n: Int, lo: Float, hi: Float) {
        let tot = vImagePixelCount(s.l * s.a)
        let alvo = [vImagePixelCount](repeating: max(tot / vImagePixelCount(n), 1), count: n)
        especificar(&s, canal: canal, alvo: alvo, n: n, lo: lo, hi: hi)
    }

    /// Esticamento de contraste: leva [mínimo, máximo] do canal para [lo, hi].
    static func esticar(_ s: inout _vImgImg, canal: Int, lo: Float, hi: Float) {
        var mn = Float.infinity, mx = -Float.infinity
        for i in 0..<(s.l * s.a) { let v = s.d[i * s.c + canal]; mn = min(mn, v); mx = max(mx, v) }
        guard mx > mn else { return }
        for i in 0..<(s.l * s.a) {
            let v = s.d[i * s.c + canal]
            s.d[i * s.c + canal] = lo + (v - mn) * (hi - lo) / (mx - mn)
        }
    }

    /// Preenchimento por inundação a partir da semente, com 4 (edges) ou 8 vizinhos.
    static func inundar(_ s: inout _vImgImg, x: Int, y: Int, cor: [Float], oito: Bool) {
        guard x >= 0, y >= 0, x < s.l, y < s.a else { return }
        let alvo = (0..<s.c).map { s.v(x, y, $0) }
        if alvo == Array(cor.prefix(s.c)) { return }
        var pilha = [(x, y)]
        var visto = [Bool](repeating: false, count: s.l * s.a)
        while let (px, py) = pilha.popLast() {
            if px < 0 || py < 0 || px >= s.l || py >= s.a || visto[py * s.l + px] { continue }
            visto[py * s.l + px] = true
            if (0..<s.c).map({ s.v(px, py, $0) }) != alvo { continue }
            for k in 0..<s.c { s.p(px, py, k, k < cor.count ? cor[k] : 0) }
            pilha += [(px + 1, py), (px - 1, py), (px, py + 1), (px, py - 1)]
            if oito { pilha += [(px + 1, py + 1), (px - 1, py - 1), (px - 1, py + 1), (px + 1, py - 1)] }
        }
    }

    /// Polinômio por partes: o segmento i vale para valores entre boundaries[i] e boundaries[i+1].
    static func polinomio(_ v: Float, segmentos: [[Float]], limites: [Float]) -> Float {
        guard !segmentos.isEmpty else { return v }
        var i = 0
        while i < segmentos.count - 1 && i + 1 < limites.count && v >= limites[i + 1] { i += 1 }
        let x = limites.isEmpty ? v : min(max(v, limites.first!), limites.last!)
        var r: Float = 0
        for c in segmentos[i].reversed() { r = r * x + c }
        return r
    }

    /// Curva de gama do enum vImage.Gamma aplicada a um valor normalizado.
    static func gama(_ g: vImage.Gamma, _ v: Float) -> Float {
        func pot(_ e: Float) -> Float { v < 0 ? -pow(-v, e) : pow(v, e) }
        switch g {
        case .fullPrecision(let e), .halfPrecision(let e): return pot(e)
        case .fiveOverNineHalfPrecision: return pot(5.0 / 9.0)
        case .nineOverFiveHalfPrecision: return pot(9.0 / 5.0)
        case .fiveOverElevenHalfPrecision: return pot(5.0 / 11.0)
        case .elevenOverFiveHalfPrecision: return pot(11.0 / 5.0)
        case .elevenOverNineHalfPrecision: return pot(11.0 / 9.0)
        case .nineOverElevenHalfPrecision: return pot(9.0 / 11.0)
        case .sRGBForwardHalfPrecision:
            let a = abs(v); let r = a <= 0.0031308 ? 12.92 * a : 1.055 * pow(a, 1 / 2.4) - 0.055; return v < 0 ? -r : r
        case .sRGBReverseHalfPrecision:
            let a = abs(v); let r = a <= 0.04045 ? a / 12.92 : pow((a + 0.055) / 1.055, 2.4); return v < 0 ? -r : r
        case .bt709ForwardHalfPrecision:
            let a = abs(v); let r = a < 0.018 ? 4.5 * a : 1.099 * pow(a, 0.45) - 0.099; return v < 0 ? -r : r
        case .bt709ReverseHalfPrecision:
            let a = abs(v); let r = a < 0.081 ? a / 4.5 : pow((a + 0.099) / 1.099, 1 / 0.45); return v < 0 ? -r : r
        }
    }
}

// MARK: - ajudas usadas pelas extensões por formato

extension vImage.PixelBuffer {
    /// Confere tamanhos iguais (como as precondições do vImage).
    internal func _mesmoTamanho<G>(_ outro: vImage.PixelBuffer<G>) {
        precondition(size == outro.size, "Source and destination buffer must be the same size.")
    }

    /// Lê, aplica `f` à imagem e grava no destino (que pode ser de outro formato).
    internal func _aplicar<G>(_ destino: vImage.PixelBuffer<G>, norm: Bool = false, _ f: (inout _vImgImg) -> Void) {
        var img = _ler(norm: norm)
        f(&img)
        destino._gravar(img, norm: norm)
    }

    /// Aplica uma função a cada componente (canais em `canais`, ou todos).
    internal func _porComponente<G>(_ destino: vImage.PixelBuffer<G>, norm: Bool = false, canais: [Int]? = nil,
                                    _ f: (Float, Int) -> Float) {
        _mesmoTamanho(destino)
        _aplicar(destino, norm: norm) { img in
            let cs = canais ?? Array(0..<img.c)
            for i in 0..<(img.l * img.a) { for k in cs { img.d[i * img.c + k] = f(img.d[i * img.c + k], k) } }
        }
    }

    /// Converte para outro formato (valores normalizados; troca de canais: os que faltam valem 1 no alfa).
    internal func _converter<G>(_ destino: vImage.PixelBuffer<G>, mapa: [Int]? = nil, cru: Bool = false) {
        _mesmoTamanho(destino)
        let s = _ler(norm: !cru)
        let ci = _vImgInfoObrig(G.self)
        let dc = ci.planos > 1 ? ci.planos : ci.canais
        var o = _vImgImg(l: s.l, a: s.a, c: dc, valor: 1)
        for i in 0..<(s.l * s.a) {
            for k in 0..<dc {
                let sk = mapa.map { k < $0.count ? $0[k] : -1 } ?? k
                if sk >= 0 && sk < s.c { o.d[i * dc + k] = s.d[i * s.c + sk] }
            }
        }
        destino._gravar(o, norm: !cru)
    }

    /// Geometria comum: recebe a imagem crua e devolve a do tamanho do destino.
    internal func _geometria<G>(_ destino: vImage.PixelBuffer<G>, _ f: (_vImgImg, Int, Int) -> _vImgImg) {
        let s = _ler()
        destino._gravar(f(s, destino.width, destino.height))
    }
}

/// Converte a cor de fundo opcional (usa a nula do formato quando não há).
internal func _vImgFundoDe<F, T>(_ fmt: F.Type, _ bg: T?) -> [Float] {
    let inf = _vImgInfoObrig(fmt)
    return _vImgFundo(bg, inf.comp, inf.canais)
}

/// Número de quartos de volta (sentido horário) de uma rotação exata, ou o ângulo em radianos.
internal func _vImgRotacao(_ r: vImage.Rotation) -> (quartos: Int?, angulo: Float) {
    switch r {
    case .clockwise0Degrees, .counterClockwise0Degrees: return (0, 0)
    case .clockwise90Degrees, .counterClockwise270Degrees: return (1, 0)
    case .clockwise180Degrees, .counterClockwise180Degrees: return (2, 0)
    case .clockwise270Degrees, .counterClockwise90Degrees: return (3, 0)
    case .angleInRadians(let a): return (nil, a)
    case .angleInDegrees(let g): return (nil, g * .pi / 180)
    }
}

extension vImage.PixelBuffer {
    /// Rotação de qualquer formato pelo motor.
    internal func _rodar<T>(_ r: vImage.Rotation, fundo: T?, destino: vImage.PixelBuffer<Format>) {
        let bg = _vImgFundoDe(Format.self, fundo)
        let (q, ang) = _vImgRotacao(r)
        _geometria(destino) { s, l, a in
            if let q = q { return _vImgMotor.rotacionar90(s, quartos: q, l: l, a: a, fundo: bg) }
            return _vImgMotor.rotacionar(s, angulo: ang, l: l, a: a, fundo: bg)
        }
    }

    internal func _afim<T>(_ t: CGAffineTransform, fundo: T?, destino: vImage.PixelBuffer<Format>) {
        let bg = _vImgFundoDe(Format.self, fundo)
        _geometria(destino) { s, l, a in _vImgMotor.afim(s, t, l: l, a: a, fundo: bg) }
    }

    internal func _cisalhar<T>(_ d: vImage.ShearDirection, translado: Float, inclinacao: Float, fundo: T?,
                               destino: vImage.PixelBuffer<Format>) {
        let bg = _vImgFundoDe(Format.self, fundo)
        _geometria(destino) { s, l, a in
            _vImgMotor.cisalhar(s, horizontal: d == .horizontal, translado: translado, inclinacao: inclinacao, l: l, a: a, fundo: bg)
        }
    }

    internal func _perspectiva<T>(_ t: vImage_PerpsectiveTransform, linear: Bool, fundo: T, destino: vImage.PixelBuffer<Format>) {
        let bg = _vImgFundoDe(Format.self, Optional(fundo))
        // inversa da homografia [a b 0; c d 0; tx ty 1] com a coluna projetiva (vx, vy, v)
        let m: [Double] = [Double(t.a), Double(t.b), Double(t.vx), Double(t.c), Double(t.d), Double(t.vy),
                           Double(t.tx), Double(t.ty), Double(t.v)]
        let det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6])
        guard det != 0 else { return }
        let inv: [Double] = [
            (m[4] * m[8] - m[5] * m[7]) / det, (m[2] * m[7] - m[1] * m[8]) / det, (m[1] * m[5] - m[2] * m[4]) / det,
            (m[5] * m[6] - m[3] * m[8]) / det, (m[0] * m[8] - m[2] * m[6]) / det, (m[2] * m[3] - m[0] * m[5]) / det,
            (m[3] * m[7] - m[4] * m[6]) / det, (m[1] * m[6] - m[0] * m[7]) / det, (m[0] * m[4] - m[1] * m[3]) / det]
        let s = _ler()
        destino._gravar(_vImgMotor.remapear(s, l: destino.width, a: destino.height, fundo: bg, linear: linear) { x, y in
            let X = Double(x), Y = Double(y)
            let w = X * inv[2] + Y * inv[5] + inv[8]
            guard w != 0 else { return (-1, -1) }
            return (Float((X * inv[0] + Y * inv[3] + inv[6]) / w), Float((X * inv[1] + Y * inv[4] + inv[7]) / w))
        })
    }

    internal func _refletir(_ eixo: vImage.ReflectionAxis, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _geometria(destino) { s, _, _ in _vImgMotor.refletir(s, horizontalmente: eixo == .vertical) }
    }

    internal func _escalar(destino: vImage.PixelBuffer<Format>) {
        _geometria(destino) { s, l, a in _vImgMotor.escalar(s, l: l, a: a) }
    }

    /// Convolução com núcleo Float (resultado + viés).
    internal func _convolverF<T>(_ n: vImage.ConvolutionKernel2D<Float>, vies: Float?, borda: vImage.EdgeMode<T>,
                                 destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        let inf = _info
        _aplicar(destino) { img in
            img = _vImgMotor.convolver(img, nucleo: n.values, kl: Int(n.width), ka: Int(n.height), vies: [vies ?? 0],
                                       borda: borda._borda(inf.comp, img.c))
        }
    }

    /// Convolução com núcleo Int16 e divisor inteiro (o divisor nulo vale a soma do núcleo, ou 1).
    internal func _convolverI<T>(_ n: vImage.ConvolutionKernel2D<Int16>, divisor: Int32?, vies: [Int32], borda: vImage.EdgeMode<T>,
                                 destino: vImage.PixelBuffer<Format>, canal: Int? = nil) {
        _mesmoTamanho(destino)
        let inf = _info
        let soma = n.values.reduce(Int32(0)) { $0 + Int32($1) }
        let div = Float(divisor ?? (soma == 0 ? 1 : soma))
        _aplicar(destino) { img in
            img = _vImgMotor.convolver(img, nucleo: n.values.map(Float.init), kl: Int(n.width), ka: Int(n.height), divisor: div,
                                       vies: vies.map(Float.init), borda: borda._borda(inf.comp, img.c))
        }
    }

    internal func _morfologia<U>(_ op: vImage.MorphologyOperation<U>, destino: vImage.PixelBuffer<Format>, nucleoF: (U) -> Float) {
        _mesmoTamanho(destino)
        _aplicar(destino) { img in
            switch op {
            case .maximize(let k): img = _vImgMotor.morfologia(img, nucleo: nil, kl: k.width, ka: k.height, minimo: false)
            case .minimize(let k): img = _vImgMotor.morfologia(img, nucleo: nil, kl: k.width, ka: k.height, minimo: true)
            case .dilate(let e): img = _vImgMotor.morfologia(img, nucleo: e.values.map(nucleoF), kl: Int(e.width), ka: Int(e.height), minimo: false)
            case .erode(let e): img = _vImgMotor.morfologia(img, nucleo: e.values.map(nucleoF), kl: Int(e.width), ka: Int(e.height), minimo: true)
            }
        }
    }

    /// Histograma de todos os canais (faixas de 0 a 256 nos inteiros de 8 bits).
    internal func _histogramas(n: Int, lo: Float, hi: Float) -> [[vImagePixelCount]] {
        let s = _ler()
        return (0..<s.c).map { _vImgMotor.histograma(s, canal: $0, n: n, lo: lo, hi: hi) }
    }

    /// Faixa de valores de um buffer Float (para os histogramas com binCount).
    internal func _faixa() -> (Float, Float) {
        let s = _ler()
        var mn = Float.infinity, mx = -Float.infinity
        for v in s.d where v.isFinite { mn = min(mn, v); mx = max(mx, v) }
        if !(mn < mx) { return (mn.isFinite ? mn : 0, (mn.isFinite ? mn : 0) + 1) }
        return (mn, mx.nextUp)
    }

    /// Pré-multiplica (ou desfaz) pelo canal alfa `ia`, nos canais de cor.
    internal func _premultiplicar(alfa ia: Int, desfazer: Bool, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _aplicar(destino, norm: true) { img in
            for i in 0..<(img.l * img.a) {
                let a = img.d[i * img.c + ia]
                for k in 0..<img.c where k != ia {
                    let v = img.d[i * img.c + k]
                    img.d[i * img.c + k] = desfazer ? (a == 0 ? 0 : min(v / a, 1)) : v * a
                }
            }
        }
    }

    /// Pré-multiplica um buffer de um canal por outro buffer de alfa.
    internal func _premultiplicarPlanar(alfa: vImage.PixelBuffer<Format>, desfazer: Bool) {
        _mesmoTamanho(alfa)
        let a = alfa._ler(norm: true)
        _aplicar(self, norm: true) { img in
            for i in 0..<img.d.count {
                let av = a.d[i]
                img.d[i] = desfazer ? (av == 0 ? 0 : min(img.d[i] / av, 1)) : img.d[i] * av
            }
        }
    }

    /// Composição alfa (topo sobre este buffer) nos modos do vImage.
    internal func _compor<C>(_ modo: vImage.CompositeMode<C>, topo: vImage.PixelBuffer<Format>, alfa ia: Int,
                             destino: vImage.PixelBuffer<Format>, constante: (C) -> Float) {
        _mesmoTamanho(topo); _mesmoTamanho(destino)
        let fundo = _ler(norm: true), t = topo._ler(norm: true)
        var o = fundo
        for i in 0..<(o.l * o.a) {
            let at = t.d[i * o.c + ia], ab = fundo.d[i * o.c + ia]
            switch modo {
            case .nonpremultiplied:
                let ar = at + ab * (1 - at)
                for k in 0..<o.c where k != ia {
                    let v = t.d[i * o.c + k] * at + fundo.d[i * o.c + k] * ab * (1 - at)
                    o.d[i * o.c + k] = ar == 0 ? 0 : v / ar
                }
                o.d[i * o.c + ia] = ar
            case .premultiplied:
                for k in 0..<o.c { o.d[i * o.c + k] = t.d[i * o.c + k] + fundo.d[i * o.c + k] * (1 - at) }
            case .nonpremultipliedToPremultiplied:
                for k in 0..<o.c where k != ia { o.d[i * o.c + k] = t.d[i * o.c + k] * at + fundo.d[i * o.c + k] * (1 - at) }
                o.d[i * o.c + ia] = at + ab * (1 - at)
            case .premultipliedWithConstantAlpha(let c):
                let ca = constante(c)
                for k in 0..<o.c {
                    let tt = t.d[i * o.c + k] * ca
                    let aa = at * ca
                    o.d[i * o.c + k] = tt + fundo.d[i * o.c + k] * (1 - aa)
                }
            }
        }
        destino._gravar(o, norm: true)
    }
}

/// Vira uma tupla homogênea de N elementos em Array (Pixel_8888, Pixel_FFFF, mapas de permutação...).
internal func _vImgTupla<T, E>(_ t: T, _ e: E.Type) -> [E] {
    Mirror(reflecting: t).children.compactMap { $0.value as? E }
}

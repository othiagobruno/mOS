// mOS — onda 11: as ajudas das operações do vImage.PixelBuffer que não cabem no motor genérico (planos, tabelas,
// matrizes, canais, alfa, chamadas às funções vImage do libSystem passadas aos auxiliares internos, CGImage,
// conversores, tabelas multidimensionais, homografia do vImage_PerpsectiveTransform).

import CoreGraphics
import Darwin

// MARK: - erros

@inline(__always) internal func _vImgChecar(_ e: vImage_Error) throws {
    if e != 0 { throw vImage.Error(vImageError: e) }
}

/// Ordinal de um caso de enum sem valores associados (para ==, hash e hashValue).
internal func _vImgOrdinal<T>(_ v: T) -> String { String(describing: v) }

// MARK: - acesso aos dados

extension vImage.PixelBuffer where Format: StaticPixelFormat {
    /// Vista de uma região (sem cópia), recortada aos limites do buffer.
    internal func _recorte(_ r: CGRect) -> vImage.PixelBuffer<Format> {
        let x = max(0, min(Int(r.origin.x.rounded(.down)), width)), y = max(0, min(Int(r.origin.y.rounded(.down)), height))
        let l = max(0, min(Int(r.size.width.rounded(.down)), width - x)), a = max(0, min(Int(r.size.height.rounded(.down)), height - y))
        precondition(l > 0 && a > 0, "vImage.PixelBuffer: região de interesse fora do buffer.")
        let vb = _vbs[0]
        let dado = vb.data! + y * vb.rowBytes + x * (Format.bitCountPerPixel / 8)
        return vImage.PixelBuffer<Format>(_vbs: [vImage_Buffer(data: dado, height: vImagePixelCount(a), width: vImagePixelCount(l),
                                                                 rowBytes: vb.rowBytes)], memoria: _memoria)
    }

    /// Componentes linha a linha, sem o preenchimento do fim de cada linha.
    internal func _matriz() -> [Format.ComponentType] {
        let n = width * Format.channelCount
        var r: [Format.ComponentType] = []
        r.reserveCapacity(n * height)
        let vb = _vbs[0]
        for y in 0..<height {
            let p = (vb.data! + y * vb.rowBytes).assumingMemoryBound(to: Format.ComponentType.self)
            r.append(contentsOf: UnsafeBufferPointer(start: p, count: n))
        }
        return r
    }

    /// Copia valores compactos (sem preenchimento) para dentro do buffer.
    internal func _preencher<U: AccelerateBuffer>(_ v: U) where U.Element == Format.ComponentType {
        let n = width * Format.channelCount
        v.withUnsafeBufferPointer { o in
            precondition(o.count >= n * height, "vImage.PixelBuffer: poucos valores para o tamanho dado.")
            let vb = _vbs[0]
            for y in 0..<height {
                let p = (vb.data! + y * vb.rowBytes).assumingMemoryBound(to: Format.ComponentType.self)
                for i in 0..<n { p[i] = o[y * n + i] }
            }
        }
    }

    /// Preenche todos os componentes com o mesmo valor.
    internal func _preencherEscalar(_ v: Float) {
        var img = _ler()
        for i in 0..<img.d.count { img.d[i] = v }
        _gravar(img)
    }

    /// Junta planos de um canal neste buffer entrelaçado.
    internal func _juntar<P>(_ planos: [vImage.PixelBuffer<P>]) {
        precondition(planos.count == Format.channelCount, "vImage.PixelBuffer: número de planos diferente dos canais.")
        var img = _vImgImg(l: width, a: height, c: planos.count)
        for (k, pb) in planos.enumerated() {
            _mesmoTamanho(pb)
            let p = pb._ler(norm: true)
            for i in 0..<(img.l * img.a) { img.d[i * img.c + k] = p.d[i] }
        }
        _gravar(img, norm: true)
    }

    /// Espalha os canais deste buffer em planos dados.
    internal func _espalhar<P>(_ planos: [vImage.PixelBuffer<P>]) {
        precondition(planos.count == Format.channelCount, "vImage.PixelBuffer: número de planos diferente dos canais.")
        let s = _ler(norm: true)
        for (k, pb) in planos.enumerated() {
            _mesmoTamanho(pb)
            var p = _vImgImg(l: s.l, a: s.a, c: 1)
            for i in 0..<(s.l * s.a) { p.d[i] = s.d[i * s.c + k] }
            pb._gravar(p, norm: true)
        }
    }

    /// Planos novos, um por canal.
    internal func _separar<P: StaticPixelFormat>() -> [vImage.PixelBuffer<P>] {
        let planos = (0..<Format.channelCount).map { _ in vImage.PixelBuffer<P>(_alocando: width, height) }
        _espalhar(planos)
        return planos
    }
}

extension vImage.PixelBuffer where Format == vImage.DynamicPixelFormat {
    /// Os dados como valores de `U`, `channelCount` por pixel, sem o preenchimento das linhas.
    internal func _matrizDinamica<U>(of: U.Type, channelCount: Int) -> [U] {
        let vb = _vbs[0]
        let n = Int(vb.width) * channelCount
        precondition(n * MemoryLayout<U>.stride <= vb.rowBytes, "vImage.PixelBuffer: o tipo pedido não cabe na linha.")
        var r: [U] = []
        r.reserveCapacity(n * Int(vb.height))
        for y in 0..<Int(vb.height) {
            let p = (vb.data! + y * vb.rowBytes).bindMemory(to: U.self, capacity: n)
            r.append(contentsOf: UnsafeBufferPointer(start: p, count: n))
        }
        return r
    }
}

// MARK: - tabelas, matrizes, canais

extension vImage.PixelBuffer {
    /// Consulta de tabela pelo valor de cada pixel (inteiros pelo valor; Float de 0...1 nas entradas).
    internal func _tabela<G>(_ t: [[Float]], destino: vImage.PixelBuffer<G>) {
        _mesmoTamanho(destino)
        guard !t.isEmpty else { return }
        let s = _ler()
        let inf = _info
        let ci = _vImgInfoObrig(G.self)
        let dc = ci.planos > 1 ? ci.planos : ci.canais
        var o = _vImgImg(l: s.l, a: s.a, c: dc)
        let n = t.count
        for i in 0..<(s.l * s.a) {
            let v = s.d[i * s.c]
            let idx: Int
            if inf.comp == .f32 || inf.comp == .f16 { idx = Int((min(max(v, 0), 1) * Float(n - 1)).rounded()) }
            else { idx = min(max(Int(v), 0), n - 1) }
            let e = t[idx]
            for k in 0..<dc { o.d[i * dc + k] = k < e.count ? e[e.count > dc ? e.count - dc + k : k] : 0 }
        }
        destino._gravar(o)
    }

    /// Tabelas por canal (nil = identidade).
    internal func _tabelasPorCanal(_ t: [[Pixel_8]?], destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _aplicar(destino) { img in
            for i in 0..<(img.l * img.a) {
                for k in 0..<min(img.c, t.count) {
                    guard let tab = t[k], !tab.isEmpty else { continue }
                    let v = min(max(Int(img.d[i * img.c + k]), 0), tab.count - 1)
                    img.d[i * img.c + k] = Float(tab[v])
                }
            }
        }
    }

    /// destino[i] = (Σj (fonte[j] + pre[j]) · m[j·cs + i] + pos[i]) / divisor.
    internal func _multiplicar<G>(_ m: [Float], ce: Int, cs: Int, divisor: Float, pre: [Float], pos: [Float], destino: vImage.PixelBuffer<G>) {
        _mesmoTamanho(destino)
        precondition(m.count >= ce * cs, "vImage.PixelBuffer: a matriz precisa de \(ce * cs) elementos.")
        let s = _ler()
        var o = _vImgImg(l: s.l, a: s.a, c: cs)
        let div = divisor == 0 ? 1 : divisor
        for p in 0..<(s.l * s.a) {
            for i in 0..<cs {
                var soma: Float = 0
                for j in 0..<min(ce, s.c) { soma += (s.d[p * s.c + j] + (j < pre.count ? pre[j] : 0)) * m[j * cs + i] }
                o.d[p * cs + i] = (soma + (i < pos.count ? pos[i] : (pos.first ?? 0))) / div
            }
        }
        destino._gravar(o)
    }

    /// Sobrescreve canais com valores constantes.
    internal func _sobrescrever(_ canais: [UInt8], valores: [Float], destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        var bg = valores
        if _info.comp == .f16 { bg = bg.map { _vImgH2F(UInt16($0)) } }
        _aplicar(destino) { img in
            for i in 0..<(img.l * img.a) {
                for c in canais where Int(c) < img.c { img.d[i * img.c + Int(c)] = Int(c) < bg.count ? bg[Int(c)] : bg.last ?? 0 }
            }
        }
    }

    /// Sobrescreve canais com os valores de um plano.
    internal func _sobrescreverComPlano<P>(_ canais: [UInt8], plano: vImage.PixelBuffer<P>, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(plano); _mesmoTamanho(destino)
        let p = plano._ler(norm: true)
        _aplicar(destino, norm: true) { img in
            for i in 0..<(img.l * img.a) { for c in canais where Int(c) < img.c { img.d[i * img.c + Int(c)] = p.d[i] } }
        }
    }

    /// Copia os canais dados de outro buffer do mesmo formato.
    internal func _sobrescreverComBuffer(_ canais: [UInt8], outro: vImage.PixelBuffer<Format>, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(outro); _mesmoTamanho(destino)
        let p = outro._ler()
        _aplicar(destino) { img in
            for i in 0..<(img.l * img.a) { for c in canais where Int(c) < img.c { img.d[i * img.c + Int(c)] = p.d[i * img.c + Int(c)] } }
        }
    }

    /// Achata o alfa sobre uma cor de fundo, deixando três canais de cor.
    internal func _achatar<G>(alfa ia: Int, fundo: [Float], preMultiplicado: Bool, destino: vImage.PixelBuffer<G>) {
        _mesmoTamanho(destino)
        let s = _ler(norm: true)
        let esc = 1 / _info.comp.escala
        let bg = fundo.map { $0 * esc }
        let cor = (0..<s.c).filter { $0 != ia }
        var o = _vImgImg(l: s.l, a: s.a, c: cor.count)
        for i in 0..<(s.l * s.a) {
            let a = s.d[i * s.c + ia]
            for (k, c) in cor.enumerated() {
                let v = s.d[i * s.c + c], b = c < bg.count ? bg[c] : 0
                o.d[i * o.c + k] = preMultiplicado ? v + b * (1 - a) : v * a + b * (1 - a)
            }
        }
        destino._gravar(o, norm: true)
    }

    /// Mesclas de camadas pré-multiplicadas (RGBA, alfa no canal 3).
    internal func _mesclar(_ modo: vImage.BlendMode, topo: vImage.PixelBuffer<Format>, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(topo); _mesmoTamanho(destino)
        let b = _ler(norm: true), t = topo._ler(norm: true)
        var o = b
        for i in 0..<(o.l * o.a) {
            let at = t.d[i * o.c + 3], ab = b.d[i * o.c + 3]
            for k in 0..<3 {
                let tc = t.d[i * o.c + k], bc = b.d[i * o.c + k]
                let r: Float
                switch modo {
                case .multiply: r = tc * bc + tc * (1 - ab) + bc * (1 - at)
                case .screen: r = tc + bc - tc * bc
                case .darken: r = min(tc * ab, bc * at) + tc * (1 - ab) + bc * (1 - at)
                case .lighten: r = max(tc * ab, bc * at) + tc * (1 - ab) + bc * (1 - at)
                }
                o.d[i * o.c + k] = min(max(r, 0), 1)
            }
            o.d[i * o.c + 3] = at + ab - at * ab
        }
        destino._gravar(o, norm: true)
    }

    /// destino = A + (B − A) · t.
    internal func _interpolar(_ b: vImage.PixelBuffer<Format>, t: Float, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(b); _mesmoTamanho(destino)
        let bb = b._ler()
        _aplicar(destino) { img in for i in 0..<img.d.count { img.d[i] += (bb.d[i] - img.d[i]) * t } }
    }

    /// YpCbCr 4:2:0 (luma + croma entrelaçado) para ARGB8888, pelo libSystem.
    internal func _deYpCbCr(luma: vImage.PixelBuffer<vImage.Planar8>, croma: vImage.PixelBuffer<vImage.Interleaved8x2>, info: vImage_YpCbCrToARGB) {
        var y = luma._vbs[0], c = croma._vbs[0], d = _vbs[0], inf = info
        let mapa: [UInt8] = [0, 1, 2, 3]
        _ = vImageConvert_420Yp8_CbCr8ToARGB8888(&y, &c, &d, &inf, mapa, 255, vImage_Flags(kvImageNoFlags))
    }
}

/// Gama por partes do vImagePiecewiseGamma: abaixo do limite, escala·v + viés; acima, (escala·v + pré)^γ + pós.
internal func _vImgGamaPorPartes(_ v: Float, _ lin: (scale: Float, bias: Float),
                                 _ ex: (scale: Float, preBias: Float, gamma: Float, postBias: Float), _ limite: Float) -> Float {
    if abs(v) < limite { return lin.scale * v + lin.bias }
    let base = ex.scale * abs(v) + ex.preBias
    let r = (base < 0 ? 0 : pow(base, ex.gamma)) + ex.postBias
    return v < 0 ? -r : r
}

// MARK: - convolução, morfologia, histogramas, inundação

extension vImage.PixelBuffer {
    /// Uma convolução por canal, cada uma com seu núcleo, divisor e viés.
    internal func _convolverI4<T>(_ ns: [vImage.ConvolutionKernel2D<Int16>], divisores: [Int32]?, vieses: [Int32], borda: vImage.EdgeMode<T>,
                                  destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        let inf = _info
        let s = _ler()
        var o = s
        for (k, n) in ns.enumerated() where k < s.c {
            let soma = n.values.reduce(Int32(0)) { $0 + Int32($1) }
            let div = Float(divisores?[k] ?? (soma == 0 ? 1 : soma))
            let r = _vImgMotor.convolver(s, nucleo: n.values.map(Float.init), kl: Int(n.width), ka: Int(n.height), divisor: div,
                                         vies: [Float](repeating: Float(vieses[k]), count: s.c), borda: borda._borda(inf.comp, s.c))
            for i in 0..<(s.l * s.a) { o.d[i * s.c + k] = r.d[i * s.c + k] }
        }
        destino._gravar(o)
    }

    internal func _separavel<T>(_ h: [Float], _ v: [Float], vies: Float, borda: vImage.EdgeMode<T>, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        let inf = _info
        _aplicar(destino) { img in img = _vImgMotor.separavel(img, h: h, v: v, vies: vies, borda: borda._borda(inf.comp, img.c)) }
    }

    /// Média em caixa ou em tenda (núcleo ímpar).
    internal func _caixa<T>(_ tam: vImage.Size, tenda: Bool, borda: vImage.EdgeMode<T>, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        precondition(tam.width % 2 == 1 && tam.height % 2 == 1, "vImage.PixelBuffer: o núcleo precisa ter lados ímpares.")
        let inf = _info
        let hx = tenda ? _vImgMotor.tenda(tam.width) : [Float](repeating: 1, count: tam.width)
        let hy = tenda ? _vImgMotor.tenda(tam.height) : [Float](repeating: 1, count: tam.height)
        var n: [Float] = []
        for y in hy { for x in hx { n.append(x * y) } }
        let total = n.reduce(0, +)
        _aplicar(destino) { img in
            img = _vImgMotor.convolver(img, nucleo: n, kl: tam.width, ka: tam.height, divisor: total, borda: borda._borda(inf.comp, img.c))
        }
    }

    internal func _especificar(_ h: [[vImagePixelCount]], n: Int, lo: Float, hi: Float, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _aplicar(destino) { img in
            for k in 0..<min(img.c, h.count) { _vImgMotor.especificar(&img, canal: k, alvo: h[k], n: n, lo: lo, hi: hi) }
        }
    }

    internal func _equalizar(n: Int, lo: Float, hi: Float, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _aplicar(destino) { img in for k in 0..<img.c { _vImgMotor.equalizar(&img, canal: k, n: n, lo: lo, hi: hi) } }
    }

    internal func _esticar(lo: Float, hi: Float, destino: vImage.PixelBuffer<Format>) {
        _mesmoTamanho(destino)
        _aplicar(destino) { img in for k in 0..<img.c { _vImgMotor.esticar(&img, canal: k, lo: lo, hi: hi) } }
    }

    internal func _inundar(_ semente: CGPoint, cor: [Float], oito: Bool) {
        var img = _ler()
        _vImgMotor.inundar(&img, x: Int(semente.x), y: Int(semente.y), cor: cor, oito: oito)
        _gravar(img)
    }
}

// MARK: - auxiliares internos que recebem a função vImage do libSystem

extension vImage.PixelBuffer where Format: StaticPixelFormat {
    internal func _polinomioC<T>(_ segs: [[Float]], _ lim: [Float], _ destino: vImage.PixelBuffer<T>,
                                 _ f: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutablePointer<UnsafePointer<Float>?>,
                                       UnsafePointer<Float>, UInt32, UInt32, vImage_Flags) -> vImage_Error, _ mult: Int) {
        guard let ordem = segs.first?.count, ordem > 0 else { return }
        var s = _vbs[0], d = destino._vbs[0]
        s.width *= vImagePixelCount(mult); d.width *= vImagePixelCount(mult)
        let plano = segs.flatMap { $0 }
        let log2 = UInt32(segs.count.trailingZeroBitCount)
        plano.withUnsafeBufferPointer { pp in
            var ptrs: [UnsafePointer<Float>?] = (0..<segs.count).map { pp.baseAddress! + $0 * ordem }
            _ = f(&s, &d, &ptrs, lim, UInt32(ordem - 1), log2, vImage_Flags(kvImageNoFlags))
        }
    }

    internal func _rotacaoC<T, BG>(_ r: vImage.Rotation, _ destino: vImage.PixelBuffer<T>, _ bg: BG,
                                   _ f: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, Float, BG, vImage_Flags) -> vImage_Error,
                                   _ f90: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UInt8, BG, vImage_Flags) -> vImage_Error) {
        var s = _vbs[0], d = destino._vbs[0]
        let (q, ang) = _vImgRotacao(r)
        // o vImage conta os quartos de volta no sentido anti-horário
        if let q = q { _ = f90(&s, &d, UInt8((4 - q) % 4), bg, vImage_Flags(kvImageBackgroundColorFill)) }
        else { _ = f(&s, &d, nil, ang, bg, vImage_Flags(kvImageBackgroundColorFill)) }
    }

    internal func _cisalhamentoC<T, BG, N: BinaryFloatingPoint>(_ dir: vImage.ShearDirection, _ tr: N, _ sl: N, _ filtro: ResamplingFilter,
        _ destino: vImage.PixelBuffer<T>, _ bg: BG,
        _ v: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, vImagePixelCount, vImagePixelCount, N, N, ResamplingFilter, BG, vImage_Flags) -> vImage_Error,
        _ h: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, vImagePixelCount, vImagePixelCount, N, N, ResamplingFilter, BG, vImage_Flags) -> vImage_Error) {
        var s = _vbs[0], d = destino._vbs[0]
        let fn = dir == .horizontal ? h : v
        _ = fn(&s, &d, 0, 0, tr, sl, filtro, bg, vImage_Flags(kvImageBackgroundColorFill))
    }

    internal func _convolucaoC<T, K, BD, BG>(_ n: vImage.ConvolutionKernel2D<K>, _ div: BD, _ vies: BD?, _ bg: BG, _ flags: vImage_Flags,
        _ destino: vImage.PixelBuffer<T>,
        _ f: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, vImagePixelCount, vImagePixelCount, UnsafePointer<K>?, UInt32, UInt32, BD, BG, vImage_Flags) -> vImage_Error,
        _ fb: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, vImagePixelCount, vImagePixelCount, UnsafePointer<K>?, UInt32, UInt32, BD, BD, BG, vImage_Flags) -> vImage_Error) {
        var s = _vbs[0], d = destino._vbs[0]
        n.values.withUnsafeBufferPointer { k in
            if let b = vies { _ = fb(&s, &d, nil, 0, 0, k.baseAddress, UInt32(n.height), UInt32(n.width), div, b, bg, flags) }
            else { _ = f(&s, &d, nil, 0, 0, k.baseAddress, UInt32(n.height), UInt32(n.width), div, bg, flags) }
        }
    }

    internal func _morfologiaC<T, U>(_ op: vImage.MorphologyOperation<U>, _ destino: vImage.PixelBuffer<T>,
        _ ero: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, vImagePixelCount, vImagePixelCount, UnsafePointer<U>, vImagePixelCount, vImagePixelCount, vImage_Flags) -> vImage_Error,
        _ dil: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, vImagePixelCount, vImagePixelCount, UnsafePointer<U>, vImagePixelCount, vImagePixelCount, vImage_Flags) -> vImage_Error,
        _ mn: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, vImagePixelCount, vImagePixelCount, vImagePixelCount, vImagePixelCount, vImage_Flags) -> vImage_Error,
        _ mx: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, vImagePixelCount, vImagePixelCount, vImagePixelCount, vImagePixelCount, vImage_Flags) -> vImage_Error) {
        var s = _vbs[0], d = destino._vbs[0]
        let fl = vImage_Flags(kvImageNoFlags)
        switch op {
        case .maximize(let k): _ = mx(&s, &d, nil, 0, 0, vImagePixelCount(k.height), vImagePixelCount(k.width), fl)
        case .minimize(let k): _ = mn(&s, &d, nil, 0, 0, vImagePixelCount(k.height), vImagePixelCount(k.width), fl)
        case .dilate(let e): e.values.withUnsafeBufferPointer { _ = dil(&s, &d, 0, 0, $0.baseAddress!, e.height, e.width, fl) }
        case .erode(let e): e.values.withUnsafeBufferPointer { _ = ero(&s, &d, 0, 0, $0.baseAddress!, e.height, e.width, fl) }
        }
    }
}

extension vImage.PixelBuffer where Format: StaticPixelFormat {
    internal func _afimC<BG>(_ t: CGAffineTransform, _ destino: vImage.PixelBuffer<Format>, _ bg: BG,
                             _ f: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, UnsafePointer<vImage_CGAffineTransform>, BG, vImage_Flags) -> vImage_Error) {
        var s = _vbs[0], d = destino._vbs[0]
        var m = vImage_CGAffineTransform(a: Double(t.a), b: Double(t.b), c: Double(t.c), d: Double(t.d), tx: Double(t.tx), ty: Double(t.ty))
        _ = f(&s, &d, nil, &m, bg, vImage_Flags(kvImageBackgroundColorFill))
    }

    internal func _afimDC<BG>(_ t: CGAffineTransform, _ destino: vImage.PixelBuffer<Format>, _ bg: BG,
                              _ f: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, UnsafeMutableRawPointer?, UnsafePointer<vImage_AffineTransform_Double>, BG, vImage_Flags) -> vImage_Error) {
        _afimC(t, destino, bg, f)
    }
}

/// Convolução Float sobre ponteiros de vImage_Buffer (as variantes ARGBFFFF/PlanarF que o libSystem não exporta).
internal func _vImgConvolverPonteiro(_ src: UnsafePointer<vImage_Buffer>, _ dest: UnsafePointer<vImage_Buffer>, _ ox: vImagePixelCount, _ oy: vImagePixelCount,
                                     _ kernel: UnsafePointer<Float>?, _ kh: UInt32, _ kw: UInt32, _ vies: Float, _ fundo: [Float],
                                     _ flags: vImage_Flags, canais: Int) -> vImage_Error {
    guard let kernel = kernel else { return vImage_Error(kvImageNullPointerArgument) }
    guard kh % 2 == 1, kw % 2 == 1 else { return vImage_Error(kvImageInvalidKernelSize) }
    let s = src.pointee, d = dest.pointee
    guard Int(ox) + Int(d.width) <= Int(s.width) else { return vImage_Error(kvImageInvalidOffset_X) }
    guard Int(oy) + Int(d.height) <= Int(s.height) else { return vImage_Error(kvImageInvalidOffset_Y) }
    if flags & vImage_Flags(kvImageGetTempBufferSize) != 0 { return 0 }
    let img = _vImgLer(s, .f32, canais)
    let borda: _vImgBorda
    if flags & vImage_Flags(kvImageCopyInPlace) != 0 { borda = .copiar }
    else if flags & vImage_Flags(kvImageTruncateKernel) != 0 { borda = .truncar }
    else if flags & vImage_Flags(kvImageBackgroundColorFill) != 0 { borda = .fundo(fundo) }
    else if flags & vImage_Flags(kvImageEdgeExtend) != 0 { borda = .estender }
    else { return vImage_Error(kvImageInvalidEdgeStyle) }
    let n = Array(UnsafeBufferPointer(start: kernel, count: Int(kh * kw)))
    let r = _vImgMotor.convolver(img, nucleo: n, kl: Int(kw), ka: Int(kh), vies: [vies], borda: borda)
    var o = _vImgImg(l: Int(d.width), a: Int(d.height), c: canais)
    for y in 0..<o.a { for x in 0..<o.l { for k in 0..<canais { o.p(x, y, k, r.v(x + Int(ox), y + Int(oy), k)) } } }
    _vImgGravar(o, d, .f32)
    return 0
}

// MARK: - CGImage

/// Formato de um CGImage (o espaço de cor é o da imagem).
internal func _vImgFormatoDe(_ img: CGImage) -> vImage_CGImageFormat? {
    let bpc = Int(CGImageGetBitsPerComponent(img)), bpp = Int(CGImageGetBitsPerPixel(img))
    guard bpc > 0, bpp > 0 else { return nil }
    return vImage_CGImageFormat(bitsPerComponent: UInt32(bpc), bitsPerPixel: UInt32(bpp),
                                colorSpace: CGImageGetColorSpace(img),
                                bitmapInfo: CGImageGetBitmapInfo(img), version: 0, decode: nil, renderingIntent: CGColorRenderingIntent(rawValue: 0)!)
}

/// Formato CG que corresponde a um formato de pixel estático (canais, bits e componente em ponto flutuante).
internal func _vImgFormatoPara<F: StaticPixelFormat>(_ f: F.Type, _ img: CGImage) throws -> vImage_CGImageFormat {
    let inf = _vImgInfoObrig(f)
    var info: UInt32 = inf.canais == 4 ? 4 : (inf.canais == 2 ? 4 : 0)   // alfa primeiro (ARGB), sem alfa
    if inf.comp == .f32 { info |= 0x100 | 0x2000 } else if inf.comp == .f16 { info |= 0x100 | 0x1000 } else if inf.comp == .u16 { info |= 0x1000 }
    let espaco = inf.canais <= 2 ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateDeviceRGB()
    return vImage_CGImageFormat(bitsPerComponent: UInt32(inf.comp.bytes * 8), bitsPerPixel: UInt32(inf.bytesPorPixel * 8),
                                colorSpace: espaco, bitmapInfo: info, version: 0, decode: nil,
                                renderingIntent: CGColorRenderingIntent(rawValue: 0)!)
}

/// Carrega um CGImage num buffer do formato pedido: o libSystem entrega 8 bits por componente (32 ou 8 bits por
/// pixel) e o resto da conversão (canais, 16 bits, meio-float, Float) é feita aqui.
internal func _vImgDeCGImage(_ img: CGImage, _ fmt: inout vImage_CGImageFormat) throws -> vImage_Buffer {
    let bpc = Int(fmt.bitsPerComponent), bpp = Int(fmt.bitsPerPixel)
    guard bpc > 0, bpp >= bpc, bpp % bpc == 0 else { throw vImage.Error.invalidImageFormat }
    let canais = bpp / bpc
    let flutuante = fmt.bitmapInfo & 0x100 != 0
    let comp: _vImgComp
    switch (bpc, flutuante) {
    case (8, false): comp = .u8
    case (16, false): comp = .u16
    case (16, true): comp = .f16
    case (32, true): comp = .f32
    default: throw vImage.Error.invalidImageFormat
    }
    var base = vImage_Buffer()
    var f32 = fmt
    f32.bitsPerComponent = 8; f32.bitsPerPixel = 32
    try _vImgChecar(vImageBuffer_InitWithCGImage(&base, &f32, nil, img, vImage_Flags(kvImageNoFlags)))
    defer { Darwin.free(base.data) }
    let s = _vImgLer(base, .u8, 4, norm: true)
    let alfaPrimeiro = [2, 4, 6].contains(Int(fmt.bitmapInfo & 31))
    let semAlfa = [0, 5, 6].contains(Int(fmt.bitmapInfo & 31))
    var o = _vImgImg(l: s.l, a: s.a, c: canais)
    for i in 0..<(s.l * s.a) {
        let px = Array(s.d[(i * 4)..<(i * 4 + 4)])
        let cor = alfaPrimeiro ? Array(px[1...3]) : Array(px[0...2]), a = alfaPrimeiro ? px[0] : px[3]
        let cinza = (cor[0] + cor[1] + cor[2]) / 3
        let saida: [Float]
        switch canais {
        case 1: saida = [cinza]
        case 2: saida = alfaPrimeiro ? [a, cinza] : [cinza, a]
        case 3: saida = cor
        default: saida = semAlfa ? cor + [1] : (alfaPrimeiro ? [a] + cor : cor + [a])
        }
        for k in 0..<canais { o.d[i * canais + k] = k < saida.count ? saida[k] : 0 }
    }
    let linha = (s.l * bpp / 8 + 63) / 64 * 64
    guard let mem = Darwin.malloc(max(linha * s.a, 1)) else { throw vImage.Error.memoryAllocationError }
    let vb = vImage_Buffer(data: mem, height: base.height, width: base.width, rowBytes: linha)
    _vImgGravar(o, vb, comp, norm: true)
    return vb
}

extension vImage.PixelBuffer where Format: StaticPixelFormat {
    /// Cria um CGImage: o libSystem monta imagens de 8 bits por componente; outros formatos passam por 8 bits aqui.
    internal func _criarCGImage(_ fmt: vImage_CGImageFormat) -> CGImage? {
        var f = fmt
        var vb = _vbs[0]
        var temp: UnsafeMutableRawPointer? = nil
        defer { temp?.deallocate() }
        let inf = _info
        if !(inf.comp == .u8 && (inf.canais == 4 || inf.canais == 1)) {
            let s = _ler(norm: true)
            let c = inf.canais == 1 ? 1 : 4
            var o = _vImgImg(l: s.l, a: s.a, c: c, valor: 1)
            for i in 0..<(s.l * s.a) {
                for k in 0..<min(c, s.c) { o.d[i * c + (c == 4 && s.c == 3 ? k + 1 : k)] = s.d[i * s.c + k] }
            }
            let (nb, p) = _vImgAlocar(largura: s.l, altura: s.a, bytesPorPixel: c)
            temp = p
            _vImgGravar(o, nb, .u8, norm: true)
            vb = nb
            f.bitsPerComponent = 8; f.bitsPerPixel = UInt32(8 * c); f.bitmapInfo &= ~UInt32(0x100 | 0x7000)
        }
        var e: vImage_Error = 0
        return vImageCreateCGImageFromBuffer(&vb, &f, nil, nil, vImage_Flags(kvImageNoFlags), &e)?.takeRetainedValue()
    }
}

// MARK: - conversor

/// Os conversores do libSystem saem do vImageConverter_CreateWithCGImageFormat: um buffer de entrada e um de saída,
/// os dois no formato do CoreGraphics.
internal func _vImgConversorInfo(_ c: vImageConverter) -> (Int, Int) { (1, 1) }

internal func _vImgTiposBuffer(_ espaco: CGColorSpace, quantos: Int) -> [vImage.BufferType?] {
    [vImage.BufferType?](repeating: .coreGraphics, count: quantos)
}

extension vImage.BufferType {
    /// Código vImageBufferTypeCode de cada tipo (os canais do espaço de cor usam os códigos de canal).
    internal var _codigo: Int {
        switch self {
        case .alpha: return Int(kvImageBufferTypeCode_Alpha)
        case .coreGraphics: return Int(kvImageBufferTypeCode_CGFormat)
        case .cmykCyan, .labL, .monochrome, .rgbRed, .xyzX: return Int(kvImageBufferTypeCode_ColorSpaceChannel1)
        case .cmykMagenta, .labA, .rgbGreen, .xyzY: return Int(kvImageBufferTypeCode_ColorSpaceChannel2)
        case .cmykYellow, .labB, .rgbBlue, .xyzZ: return Int(kvImageBufferTypeCode_ColorSpaceChannel3)
        case .cmykBlack: return Int(kvImageBufferTypeCode_ColorSpaceChannel4)
        case .YCbCr: return Int(kvImageBufferTypeCode_CVPixelBuffer_YCbCr)
        case .Cb: return Int(kvImageBufferTypeCode_Cb)
        case .Cr: return Int(kvImageBufferTypeCode_Cr)
        case .chroma: return Int(kvImageBufferTypeCode_Chroma)
        case .chunky: return Int(kvImageBufferTypeCode_Chunky)
        case .indexed: return Int(kvImageBufferTypeCode_Indexed)
        case .luminance: return Int(kvImageBufferTypeCode_Luminance)
        }
    }
}

internal func _vImgCodigoBuffer(_ t: vImage.BufferType) -> vImageBufferTypeCode { vImageBufferTypeCode(t._codigo) }

/// Tipo de buffer a partir do código e do modelo de cor (os códigos de canal dependem do modelo).
internal func _vImgBufferTypeDe(_ codigo: Int, _ modelo: CGColorSpaceModel?) -> vImage.BufferType? {
    let c1 = Int(kvImageBufferTypeCode_ColorSpaceChannel1)
    if codigo >= c1 && codigo < c1 + 4 {
        let i = codigo - c1
        // modelos do CGColorSpaceModel: 0 monocromático, 1 RGB, 2 CMYK, 3 Lab, 7 XYZ
        switch modelo?.rawValue {
        case 0: return i == 0 ? .monochrome : nil
        case 1: return [vImage.BufferType.rgbRed, .rgbGreen, .rgbBlue][safe: i]
        case 2: return [vImage.BufferType.cmykCyan, .cmykMagenta, .cmykYellow, .cmykBlack][safe: i]
        case 3: return [vImage.BufferType.labL, .labA, .labB][safe: i]
        case 7: return [vImage.BufferType.xyzX, .xyzY, .xyzZ][safe: i]
        default: return nil
        }
    }
    for t in [vImage.BufferType.alpha, .coreGraphics, .YCbCr, .Cb, .Cr, .chroma, .chunky, .indexed, .luminance] where t._codigo == codigo {
        return t
    }
    return nil
}

extension Array {
    fileprivate subscript(safe i: Int) -> Element? { i >= 0 && i < count ? self[i] : nil }
}

// MARK: - BLAS

/// Modelo de threads pedido ao BLAS (o BLAS do libSystem roda numa thread; o valor guardado é o que se lê de volta).
internal var _vBlasModelo = BLAS.ThreadingModel(rawValue: 0)

// MARK: - homografia

/// Transformação perspectiva que leva os quatro pontos de origem nos de destino (x' = (a·x + c·y + tx) / (vx·x + vy·y + v)).
internal func _vImgHomografia(_ s: vImage_PerpsectiveTransform.QuadrilateralPoints,
                              _ d: vImage_PerpsectiveTransform.QuadrilateralPoints) -> vImage_PerpsectiveTransform? {
    let ps = [s.0, s.1, s.2, s.3], pd = [d.0, d.1, d.2, d.3]
    var m = [[Double]](repeating: [Double](repeating: 0, count: 9), count: 8)
    for i in 0..<4 {
        let x = Double(ps[i].x), y = Double(ps[i].y), u = Double(pd[i].x), v = Double(pd[i].y)
        // incógnitas: a, c, tx, b, d, ty, vx, vy (v = 1)
        m[2 * i] = [x, y, 1, 0, 0, 0, -u * x, -u * y, u]
        m[2 * i + 1] = [0, 0, 0, x, y, 1, -v * x, -v * y, v]
    }
    for c in 0..<8 {
        var p = c
        for r in c..<8 where abs(m[r][c]) > abs(m[p][c]) { p = r }
        guard abs(m[p][c]) > 1e-12 else { return nil }
        m.swapAt(c, p)
        for r in 0..<8 where r != c {
            let f = m[r][c] / m[c][c]
            for k in c..<9 { m[r][k] -= f * m[c][k] }
        }
    }
    let h = (0..<8).map { Float(m[$0][8] / m[$0][$0]) }
    return vImage_PerpsectiveTransform(a: h[0], b: h[3], c: h[1], d: h[4], tx: h[2], ty: h[5], vx: h[6], vy: h[7], v: 1)
}

// MARK: - tabela multidimensional

/// Tabela de consulta N-dimensional guardada pelo próprio overlay (o libSystem não tem vImageMultidimensionalTable_Create).
internal final class _vImgTabelaMD {
    let entradas: [Int], saidas: Int, dados: [UInt16]
    init(_ e: [Int], _ s: Int, _ d: [UInt16]) { entradas = e; saidas = s; dados = d }
}

internal func _vImgMDCriar(_ entradas: [UInt8], _ saidas: Int, _ dados: [UInt16]) -> vImage_MultidimensionalTable {
    let e = entradas.map(Int.init)
    precondition(!e.isEmpty && e.allSatisfy { $0 >= 2 } && saidas > 0, "vImage.MultidimensionalLookupTable: dimensões inválidas.")
    precondition(dados.count >= e.reduce(1, *) * saidas, "vImage.MultidimensionalLookupTable: poucos dados para a tabela.")
    return vImage_MultidimensionalTable(Unmanaged.passRetained(_vImgTabelaMD(e, saidas, dados)).toOpaque())
}

internal func _vImgMDLiberar(_ t: vImage_MultidimensionalTable) {
    Unmanaged<_vImgTabelaMD>.fromOpaque(UnsafeRawPointer(t)).release()
}

/// Aplica a tabela a planos Float (0...1): interpolação multilinear (full/half) ou vizinho mais próximo (none).
internal func _vImgMDAplicar(_ t: vImage_MultidimensionalTable, _ srcs: [vImage_Buffer], _ dsts: [vImage_Buffer],
                             _ modo: vImage.MultidimensionalLookupTable.InterpolationMethod) {
    let tab = Unmanaged<_vImgTabelaMD>.fromOpaque(UnsafeRawPointer(t)).takeUnretainedValue()
    let n = tab.entradas.count
    precondition(srcs.count >= n && dsts.count >= tab.saidas, "vImage.MultidimensionalLookupTable: número de planos errado.")
    let fontes = srcs.prefix(n).map { _vImgLer($0, .f32, 1) }
    let l = fontes[0].l, a = fontes[0].a
    var saidas = (0..<tab.saidas).map { _ in _vImgImg(l: l, a: a, c: 1) }
    var passo = [Int](repeating: tab.saidas, count: n)
    for k in stride(from: n - 2, through: 0, by: -1) { passo[k] = passo[k + 1] * tab.entradas[k + 1] }
    for i in 0..<(l * a) {
        var base = [Int](repeating: 0, count: n), frac = [Float](repeating: 0, count: n)
        for k in 0..<n {
            let u = min(max(fontes[k].d[i], 0), 1) * Float(tab.entradas[k] - 1)
            if modo == .none { base[k] = Int(u.rounded()); frac[k] = 0 }
            else { base[k] = min(Int(u), tab.entradas[k] - 2); frac[k] = u - Float(base[k]) }
        }
        var acc = [Float](repeating: 0, count: tab.saidas)
        for canto in 0..<(1 << n) {
            var peso: Float = 1, off = 0
            for k in 0..<n {
                let b = (canto >> k) & 1
                if modo == .none && b == 1 { peso = 0; break }
                peso *= b == 1 ? frac[k] : 1 - frac[k]
                off += (base[k] + b) * passo[k]
            }
            if peso == 0 { continue }
            for o in 0..<tab.saidas { acc[o] += peso * Float(tab.dados[off + o]) / 65535 }
        }
        for o in 0..<tab.saidas { saidas[o].d[i] = acc[o] }
    }
    for (o, img) in saidas.enumerated() { _vImgGravar(img, dsts[o], .f32) }
}

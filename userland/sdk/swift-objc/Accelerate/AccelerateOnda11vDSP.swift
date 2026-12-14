// mOS — onda 11: o que faltava do vDSP moderno (rampas de início a fim, interpolação por índices e por tabela) e o
// conversor interno de pixels usado pelos makePixel do vImage. As contas seguem as do vDSP_vramp, vDSP_vgenp e
// vDSP_vtabi documentadas no vDSP.h.

extension vDSP {
    // MARK: rampa de `start` a `end`, inclusive

    public static func ramp(from start: Float, through end: Float, count: Int) -> [Float] {
        precondition(count > 0, "vDSP.ramp: count precisa ser maior que zero.")
        var r = [Float](repeating: 0, count: count)
        formRamp(from: start, through: end, result: &r)
        return r
    }

    public static func formRamp<V>(from start: Float, through end: Float, result: inout V)
    where V: AccelerateMutableBuffer, V.Element == Float {
        let n = result.count
        let passo = n > 1 ? (end - start) / Float(n - 1) : 0
        result.withUnsafeMutableBufferPointer { c in for i in 0..<n { c[i] = start + Float(i) * passo } }
    }

    public static func ramp(from start: Double, through end: Double, count: Int) -> [Double] {
        precondition(count > 0, "vDSP.ramp: count precisa ser maior que zero.")
        var r = [Double](repeating: 0, count: count)
        formRamp(from: start, through: end, result: &r)
        return r
    }

    public static func formRamp<V>(from start: Double, through end: Double, result: inout V)
    where V: AccelerateMutableBuffer, V.Element == Double {
        let n = result.count
        let passo = n > 1 ? (end - start) / Double(n - 1) : 0
        result.withUnsafeMutableBufferPointer { c in for i in 0..<n { c[i] = start + Double(i) * passo } }
    }

    // MARK: interpolação entre valores dados em índices crescentes (vDSP_vgenp)

    public static func linearInterpolate<T, U, V>(values: T, atIndices indices: U, result: inout V)
    where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer, T.Element == Float, U.Element == Float, V.Element == Float {
        precondition(indices.count == values.count, "vDSP.linearInterpolate: values e indices precisam ter o mesmo tamanho.")
        values.withUnsafeBufferPointer { v in
            indices.withUnsafeBufferPointer { ix in
                result.withUnsafeMutableBufferPointer { r in _vDSPGerar(v, ix, r) }
            }
        }
    }

    public static func linearInterpolate<T, U>(values: T, atIndices indices: U) -> [Float]
    where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Float, U.Element == Float {
        let maior = indices.withUnsafeBufferPointer { $0.max() ?? 0 }
        var r = [Float](repeating: 0, count: 1 + Int(max(maior, 0)))
        linearInterpolate(values: values, atIndices: indices, result: &r)
        return r
    }

    public static func linearInterpolate<T, U, V>(values: T, atIndices indices: U, result: inout V)
    where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer, T.Element == Double, U.Element == Double, V.Element == Double {
        precondition(indices.count == values.count, "vDSP.linearInterpolate: values e indices precisam ter o mesmo tamanho.")
        values.withUnsafeBufferPointer { v in
            indices.withUnsafeBufferPointer { ix in
                result.withUnsafeMutableBufferPointer { r in _vDSPGerar(v, ix, r) }
            }
        }
    }

    public static func linearInterpolate<T, U>(values: T, atIndices indices: U) -> [Double]
    where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Double, U.Element == Double {
        let maior = indices.withUnsafeBufferPointer { $0.max() ?? 0 }
        var r = [Double](repeating: 0, count: 1 + Int(max(maior, 0)))
        linearInterpolate(values: values, atIndices: indices, result: &r)
        return r
    }

    // MARK: consulta interpolada em tabela (vDSP_vtabi)

    public static func linearInterpolate<T, U, V>(lookupTable: T, withOffsets offsets: U, scale: Float = 1, baseOffset: Float = 0, result: inout V)
    where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer, T.Element == Float, U.Element == Float, V.Element == Float {
        precondition(offsets.count == result.count, "vDSP.linearInterpolate: offsets e result precisam ter o mesmo tamanho.")
        lookupTable.withUnsafeBufferPointer { t in
            offsets.withUnsafeBufferPointer { o in
                result.withUnsafeMutableBufferPointer { r in _vDSPTabela(t, o, scale, baseOffset, r) }
            }
        }
    }

    public static func linearInterpolate<T, U>(lookupTable: T, withOffsets offsets: U, scale: Float = 1, baseOffset: Float = 0) -> [Float]
    where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Float, U.Element == Float {
        var r = [Float](repeating: 0, count: offsets.count)
        linearInterpolate(lookupTable: lookupTable, withOffsets: offsets, scale: scale, baseOffset: baseOffset, result: &r)
        return r
    }

    public static func linearInterpolate<T, U, V>(lookupTable: T, withOffsets offsets: U, scale: Double = 1, baseOffset: Double = 0, result: inout V)
    where T: AccelerateBuffer, U: AccelerateBuffer, V: AccelerateMutableBuffer, T.Element == Double, U.Element == Double, V.Element == Double {
        precondition(offsets.count == result.count, "vDSP.linearInterpolate: offsets e result precisam ter o mesmo tamanho.")
        lookupTable.withUnsafeBufferPointer { t in
            offsets.withUnsafeBufferPointer { o in
                result.withUnsafeMutableBufferPointer { r in _vDSPTabela(t, o, scale, baseOffset, r) }
            }
        }
    }

    public static func linearInterpolate<T, U>(lookupTable: T, withOffsets offsets: U, scale: Double = 1, baseOffset: Double = 0) -> [Double]
    where T: AccelerateBuffer, U: AccelerateBuffer, T.Element == Double, U.Element == Double {
        var r = [Double](repeating: 0, count: offsets.count)
        linearInterpolate(lookupTable: lookupTable, withOffsets: offsets, scale: scale, baseOffset: baseOffset, result: &r)
        return r
    }
}

/// vDSP_vgenp: antes do primeiro índice vale o primeiro valor, depois do último vale o último, entre dois índices a
/// reta que os liga.
internal func _vDSPGerar<E: BinaryFloatingPoint>(_ v: UnsafeBufferPointer<E>, _ ix: UnsafeBufferPointer<E>, _ r: UnsafeMutableBufferPointer<E>) {
    let m = v.count
    guard m > 0 else { return }
    var j = 0
    for n in 0..<r.count {
        let x = E(n)
        if x <= ix[0] { r[n] = v[0]; continue }
        if x >= ix[m - 1] { r[n] = v[m - 1]; continue }
        while j + 1 < m - 1 && ix[j + 1] <= x { j += 1 }
        let d = ix[j + 1] - ix[j]
        r[n] = d == 0 ? v[j] : v[j] + (v[j + 1] - v[j]) * (x - ix[j]) / d
    }
}

/// vDSP_vtabi: q = a·escala + base; abaixo de 0 vale a primeira entrada, a partir de M−1 a última, entre elas a
/// interpolação linear das duas vizinhas.
internal func _vDSPTabela<E: BinaryFloatingPoint>(_ t: UnsafeBufferPointer<E>, _ o: UnsafeBufferPointer<E>, _ escala: E, _ base: E,
                                                 _ r: UnsafeMutableBufferPointer<E>) {
    let m = t.count
    guard m > 0 else { return }
    for i in 0..<min(o.count, r.count) {
        let q = o[i] * escala + base
        if q < 0 { r[i] = t[0]; continue }
        if q >= E(m - 1) { r[i] = t[m - 1]; continue }
        let k = Int(q)
        let f = q - E(k)
        r[i] = t[k] + (t[k + 1] - t[k]) * f
    }
}

/// Converte um pixel (escalar ou tupla) com uma função de conversão planar do vImage: os componentes viram uma
/// linha de `channelCount` elementos.
@usableFromInline
internal func convert<Src, Dest>(src: Src, dest: inout Dest,
                                 convertFunc: (UnsafePointer<vImage_Buffer>, UnsafePointer<vImage_Buffer>, vImage_Flags) -> Int,
                                 channelCount: Int) {
    var s = src
    withUnsafeMutableBytes(of: &s) { sp in
        withUnsafeMutableBytes(of: &dest) { dp in
            var a = vImage_Buffer(data: sp.baseAddress, height: 1, width: vImagePixelCount(channelCount), rowBytes: sp.count)
            var b = vImage_Buffer(data: dp.baseAddress, height: 1, width: vImagePixelCount(channelCount), rowBytes: dp.count)
            _ = convertFunc(&a, &b, vImage_Flags(kvImageNoFlags))
        }
    }
}

extension vImage.PixelBuffer where Format: StaticPixelFormat {
    /// Bytes por linha do buffer (com o preenchimento de alinhamento).
    public var bytesPerRow: Int { _vbs[0].rowBytes }
}

// mOS — Charts.framework, onda 13: o NSDecimal do C (o Decimal de um app compilado com o MacOSX.sdk) como
// Plottable. Ele plota como Double, como o Foundation.Decimal do mOS em ChartsOnda7Valores.swift. O tipo vem de
// include/Charts_mos.h, com o layout de 20 bytes do NSDecimal.h: expoente de 8 bits, comprimento da mantissa em
// palavras de 16 bits (até 8, a menos significativa primeiro) e sinal.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"

@available(macOS 13.0, iOS 16.0, *)
extension NSDecimal: Plottable {
    public typealias PrimitivePlottable = Double

    /// mantissa × 10^expoente; o NaN do NSDecimal (comprimento 0 com sinal) plota como NaN e fica fora das escalas
    public var primitivePlottable: Double {
        let n = Int(_length)
        if n == 0 { return _isNegative != 0 ? .nan : 0 }
        let palavras = [_mantissa.0, _mantissa.1, _mantissa.2, _mantissa.3, _mantissa.4, _mantissa.5, _mantissa.6, _mantissa.7]
        var m = 0.0
        for i in stride(from: min(n, 8) - 1, through: 0, by: -1) {
            m = m * 65536 + Double(palavras[i])
        }
        let v = m * _cPotencia10(Int(_exponent))
        return _isNegative != 0 ? -v : v
    }

    /// pela representação decimal mais curta do Double (a do description), sem passar por binário intermediário
    public init?(primitivePlottable: Double) {
        guard primitivePlottable.isFinite else { return nil }
        guard let d = NSDecimal._cDeTexto("\(primitivePlottable)") else { return nil }
        self = d
    }

    /// "-12.345", "1e-05", "6.02e+23" → NSDecimal compacto (sem zeros à direita na mantissa)
    fileprivate static func _cDeTexto(_ texto: String) -> NSDecimal? {
        var u = Substring(texto)
        var negativo = false
        if u.hasPrefix("-") { negativo = true; u = u.dropFirst() }
        var mantissa: UInt64 = 0
        var expoente = 0
        var ponto = false
        var expTexto = Substring("")
        for (i, c) in zip(u.indices, u) {
            if c == "." { ponto = true; continue }
            if c == "e" || c == "E" { expTexto = u[u.index(after: i)...]; break }
            guard let d = c.wholeNumberValue, c.isASCII else { return nil }
            if mantissa <= (UInt64.max - 9) / 10 {
                mantissa = mantissa * 10 + UInt64(d)
                if ponto { expoente -= 1 }
            } else if !ponto {
                expoente += 1
            }
        }
        if !expTexto.isEmpty {
            guard let e = Int(expTexto.hasPrefix("+") ? expTexto.dropFirst() : expTexto) else { return nil }
            expoente += e
        }
        if mantissa == 0 {
            return NSDecimal(_exponent: 0, _length: 0, _isNegative: 0, _isCompact: 1, _reserved: 0, _mantissa: (0, 0, 0, 0, 0, 0, 0, 0))
        }
        while mantissa % 10 == 0 && expoente < 127 { mantissa /= 10; expoente += 1 }
        while expoente < -128 && mantissa > 0 { mantissa /= 10; expoente += 1 }
        guard expoente <= 127 else { return nil }
        let w0 = UInt16(truncatingIfNeeded: mantissa), w1 = UInt16(truncatingIfNeeded: mantissa >> 16)
        let w2 = UInt16(truncatingIfNeeded: mantissa >> 32), w3 = UInt16(truncatingIfNeeded: mantissa >> 48)
        let n: UInt32 = mantissa == 0 ? 0 : (w3 != 0 ? 4 : w2 != 0 ? 3 : w1 != 0 ? 2 : 1)
        return NSDecimal(_exponent: Int32(expoente), _length: n, _isNegative: negativo ? 1 : 0, _isCompact: 1, _reserved: 0,
                         _mantissa: (w0, w1, w2, w3, 0, 0, 0, 0))
    }
}

/// 10^e em Double, por quadrados (exato até 10^22)
private func _cPotencia10(_ e: Int) -> Double {
    var base = 10.0, n = abs(e), r = 1.0
    while n > 0 {
        if n & 1 == 1 { r *= base }
        base *= base
        n >>= 1
    }
    return e < 0 ? 1 / r : r
}

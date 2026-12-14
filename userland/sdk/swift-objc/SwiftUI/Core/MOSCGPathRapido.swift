// mOS — SwiftUI.framework (variante com interop ObjC): substitui o MOSCGPathRapido.swift da variante nativa
// (OpenSwiftUIMOS/Core). Aqui o CGPath é o tipo CF do CoreGraphics do libSystem e `elements` é computado
// (MOSCGPathElements.swift, sobre CGPathApply): o PathBox lia o caminho inteiro duas ou três vezes e o regravava a
// cada move/addLine/addCurve, e montar um Path de n elementos custava O(n²) (minutos de CPU num app SwiftUI no TCG).
// Estas três operações vão direto ao objeto: CGPathIsEmpty e CGPathGetCurrentPoint são O(1) no libSystem (o ponto
// atual volta ao início do subcaminho depois de closeSubpath, como no macOS) e o acréscimo usa CGPathAdd*.
package import CoreGraphics

extension CGPath {
    /// sem elementos
    package var mosVazio: Bool { isEmpty }

    /// fim do último elemento; depois de closeSubpath, o início do subcaminho
    package var mosPontoAtual: CGPoint? { isEmpty ? nil : currentPoint }

    /// acrescenta no próprio objeto (no mOS CGPath e CGMutablePath são o mesmo objeto do libSystem)
    package func mosAcrescentar(_ novos: [CGPath.Element]) {
        let m = unsafeDowncast(self, to: CGMutablePath.self)
        for e in novos {
            switch e {
            case let .moveToPoint(p): m.move(to: p)
            case let .addLineToPoint(p): m.addLine(to: p)
            case let .addQuadCurveToPoint(c, p): m.addQuadCurve(to: p, control: c)
            case let .addCurveToPoint(c1, c2, p): m.addCurve(to: p, control1: c1, control2: c2)
            case .closeSubpath: m.closeSubpath()
            }
        }
    }
}

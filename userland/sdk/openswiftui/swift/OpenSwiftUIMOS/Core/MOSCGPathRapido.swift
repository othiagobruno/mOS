// mOS — as consultas e o acréscimo que o PathBox (Shape/Path.swift) faz no CGPath a cada move/addLine/addCurve,
// sem montar o array `elements` do caminho inteiro. Variante nativa: o CGPath do OpenCoreGraphics guarda os
// elementos num array, então tudo aqui é direto. A variante com interop ObjC tem um arquivo de mesmo nome em
// swift-objc/SwiftUI/Core, sobre as funções C do CGPath do libSystem: lá `elements` é computado (CGPathApply), e
// ler e regravar o caminho inteiro a cada acréscimo tornava a construção de um Path O(n²); os limites e a
// igualdade, que o layout e o diff do SwiftUI pedem a cada atualização, também iam pelo array.
package import OpenCoreGraphicsShims

extension CGPath {
    /// sem elementos
    package var mosVazio: Bool { elements.isEmpty }

    /// fim do último elemento; depois de closeSubpath, o início do subcaminho (o último move ou o primeiro ponto)
    package var mosPontoAtual: CGPoint? {
        let els = elements
        guard let last = els.last else { return nil }
        func end(_ e: CGPath.Element) -> CGPoint? {
            switch e {
            case let .moveToPoint(p), let .addLineToPoint(p), let .addQuadCurveToPoint(_, p), let .addCurveToPoint(_, _, p): return p
            case .closeSubpath: return nil
            }
        }
        if let p = end(last) { return p }
        for e in els.reversed() { if case let .moveToPoint(p) = e { return p } }
        return els.lazy.compactMap(end).first
    }

    /// acrescenta no próprio objeto
    package func mosAcrescentar(_ novos: [CGPath.Element]) { elements.append(contentsOf: novos) }

    /// caixa da geometria desenhada (sem os pontos de controle); .null se vazio
    package var mosLimites: CGRect { MOSPathGeometry.boundingRect(MOSPathGeometry.elements(of: self)) }

    /// mesmos elementos
    package func mosIgual(_ outro: CGPath) -> Bool { self === outro || elements == outro.elements }
}

// mOS — a interface Swift da libhvf (módulo hvf, /usr/lib/libhvf.dylib no macOS): o rasterizador das fontes HVF
// (Hierarchical Variation Fonts) com carregador próprio (CustomPartLoader), os escritores de forma e de composto (os
// mesmos dados que montam uma tabela 'hvgl'), o carregador da tabela 'hvgl'/'hvpm' na memória e a árvore de
// parâmetros (eixos, translação e rotação de cada nó, com os valores combinados depois de renderizar).
//
// O algoritmo é o mesmo de userland/libsystem/hvf_onda12.c (a API C), medido no macOS 27.2 contra a libhvf do
// sistema; está descrito no cabeçalho daquele arquivo. Código próprio; só os nomes e as assinaturas vêm do SDK.

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public let hvfLibraryVersion: (major: Int, minor: Int, patch: Int) = (1, 1, 0)

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public enum AxisExtremum: Int {
  case minimum
  case maximum
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public enum SegmentBlendType: UInt8 {
  case curve
  case corner
  case tangent
  case tangentTangent1
  case tangentTangent2
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public protocol ShapeWriter {
  var axisCount: Int { get set }
  var totalSegmentCount: Int { get set }
  var pathSizes: [UInt16] { get set }
  var blendTypes: [SegmentBlendType] { get set }
  var masterVector: [Double] { get set }
  var denseDeltaMatrix: [Double] { get set }
  func finalize() -> Bool
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public enum SegmentPoint: Int {
  case on
  case off
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public enum PointCoordinate: Int {
  case xOrParallel
  case yOrZero
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
extension ShapeWriter {
  /// Segmento = (x na curva ou fator paralelo, y na curva ou zero, x de controle, y de controle).
  public func masterOffset(segment: Int, point: SegmentPoint, coordinate: PointCoordinate) -> Int {
    4 * segment + 2 * point.rawValue + coordinate.rawValue
  }
  /// Matriz densa em ordem de coluna: 4 × totalSegmentCount linhas, colunas (eixo 0 mínimo, eixo 0 máximo, ...).
  public func denseDeltaOffset(axis: Int, extremum: AxisExtremum, segment: Int, point: SegmentPoint,
                               coordinate: PointCoordinate) -> Int {
    (2 * axis + extremum.rawValue) * 4 * totalSegmentCount + masterOffset(segment: segment, point: point, coordinate: coordinate)
  }
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public struct CompositeSubpart: Hashable {
  public var partIndex: UInt32
  public var treePartOffset: UInt16
  public var treeAxisOffset: UInt16
  public init(partIndex: UInt32, treePartOffset: UInt16, treeAxisOffset: UInt16) {
    self.partIndex = partIndex
    self.treePartOffset = treePartOffset
    self.treeAxisOffset = treeAxisOffset
  }
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public struct CompositeSubpartTranslation: Hashable {
  public var dx: Float
  public var dy: Float
  public init(dx: Float, dy: Float) {
    self.dx = dx
    self.dy = dy
  }
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public struct CompositeExtremumIndex: Hashable {
  public var row: UInt16
  public var column: UInt16
  public init(row: UInt16, column: UInt16) {
    self.row = row
    self.column = column
  }
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public protocol CompositeWriter {
  var axisCount: Int { get set }
  var subpartCount: Int { get set }
  var totalPartCount: Int { get set }
  var totalAxisCount: Int { get set }
  var maximumExtremumCount: Int { get set }
  var subparts: [CompositeSubpart] { get set }
  var extremumCSCColumnStarts: [UInt16] { get set }
  var masterCSCRowIndices: [UInt16] { get set }
  var extremumCSCRowIndices: [UInt16] { get set }
  var masterCSCAxisValues: [Float] { get set }
  var extremumCSCAxisValues: [Float] { get set }
  var masterTranslationIndices: [UInt16] { get set }
  var masterTranslations: [CompositeSubpartTranslation] { get set }
  var masterRotationIndices: [UInt16] { get set }
  var masterRotations: [Float] { get set }
  var extremumTranslationIndices: [CompositeExtremumIndex] { get set }
  var extremumTranslations: [CompositeSubpartTranslation] { get set }
  var extremumRotationIndices: [CompositeExtremumIndex] { get set }
  var extremumRotations: [Float] { get set }
  func finalize() -> Bool
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
extension CompositeWriter {
  /// A coluna de um extremo: o mínimo do eixo primeiro, depois o máximo.
  public func column(axis: Int, extremum: AxisExtremum) -> Int { 2 * axis + extremum.rawValue }
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public protocol PartGenerator {
  func makeShape(_ partIndex: Int) -> any ShapeWriter
  func makeComposite(_ partIndex: Int) -> any CompositeWriter
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public enum PartResult {
  case shape(any ShapeWriter)
  case composite(any CompositeWriter)
  case notFound
}

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public typealias CustomPartLoader = (Int, any PartGenerator) -> PartResult

// MARK: - os escritores concretos que o gerador entrega

final class _HVFEscritorForma: ShapeWriter {
  let indice: Int
  var axisCount = 0
  var totalSegmentCount = 0
  var pathSizes: [UInt16] = []
  var blendTypes: [SegmentBlendType] = []
  var masterVector: [Double] = []
  var denseDeltaMatrix: [Double] = []
  init(_ i: Int) { indice = i }
  func finalize() -> Bool {
    guard axisCount >= 0, totalSegmentCount >= 0, totalSegmentCount <= Int(UInt16.max),
          pathSizes.reduce(0, { $0 + Int($1) }) == totalSegmentCount,
          blendTypes.count == totalSegmentCount, masterVector.count == 4 * totalSegmentCount else { return false }
    let nd = 4 * totalSegmentCount * 2 * axisCount
    if denseDeltaMatrix.isEmpty && nd > 0 { denseDeltaMatrix = [Double](repeating: 0, count: nd) }
    return denseDeltaMatrix.count == nd
  }
}

final class _HVFEscritorComposto: CompositeWriter {
  let indice: Int
  var axisCount = 0
  var subpartCount = 0
  var totalPartCount = 0
  var totalAxisCount = 0
  var maximumExtremumCount = 0
  var subparts: [CompositeSubpart] = []
  var extremumCSCColumnStarts: [UInt16] = []
  var masterCSCRowIndices: [UInt16] = []
  var extremumCSCRowIndices: [UInt16] = []
  var masterCSCAxisValues: [Float] = []
  var extremumCSCAxisValues: [Float] = []
  var masterTranslationIndices: [UInt16] = []
  var masterTranslations: [CompositeSubpartTranslation] = []
  var masterRotationIndices: [UInt16] = []
  var masterRotations: [Float] = []
  var extremumTranslationIndices: [CompositeExtremumIndex] = []
  var extremumTranslations: [CompositeSubpartTranslation] = []
  var extremumRotationIndices: [CompositeExtremumIndex] = []
  var extremumRotations: [Float] = []
  init(_ i: Int) { indice = i }
  func finalize() -> Bool {
    let ncol = 2 * axisCount
    if extremumCSCColumnStarts.isEmpty { extremumCSCColumnStarts = [UInt16](repeating: 0, count: ncol + 1) }
    return _HVFComposto(self) != nil
  }
}

final class _HVFGerador: PartGenerator {
  func makeShape(_ partIndex: Int) -> any ShapeWriter { _HVFEscritorForma(partIndex) }
  func makeComposite(_ partIndex: Int) -> any CompositeWriter { _HVFEscritorComposto(partIndex) }
}

// MARK: - partes carregadas (imutáveis), as mesmas validações da API C

struct _HVFForma {
  let eixos: Int
  let caminhos: [Int]
  let tipos: [UInt8]
  let mestre: [Double]
  let delta: [Double]
  init?(_ w: any ShapeWriter) {
    let n = w.totalSegmentCount
    guard w.axisCount >= 0, n >= 0, w.pathSizes.reduce(0, { $0 + Int($1) }) == n, w.blendTypes.count == n,
          w.masterVector.count == 4 * n else { return nil }
    var d = w.denseDeltaMatrix
    let nd = 4 * n * 2 * w.axisCount
    if d.isEmpty && nd > 0 { d = [Double](repeating: 0, count: nd) }
    guard d.count == nd else { return nil }
    eixos = w.axisCount
    caminhos = w.pathSizes.map { Int($0) }
    tipos = w.blendTypes.map { $0.rawValue }
    mestre = w.masterVector
    delta = d
  }
}

struct _HVFComposto {
  let eixos: Int
  let sub: [CompositeSubpart]
  let tpartes: Int
  let teixos: Int
  let cs: [Int]
  let mri: [Int], mav: [Double]
  let eri: [Int], eav: [Double]
  let mti: [Int], mt: [CompositeSubpartTranslation]
  let mri2: [Int], mr: [Double]
  /// extremos de translação e rotação juntos, em ordem de (linha, coluna)
  let ext: [(lin: Int, col: Int, th: Double, dx: Double, dy: Double)]
  init?(_ w: any CompositeWriter) {
    let ncol = 2 * w.axisCount
    let cs = w.extremumCSCColumnStarts.map { Int($0) }
    guard w.axisCount >= 0, w.subparts.count == w.subpartCount, w.totalPartCount >= 1,
          w.totalAxisCount >= w.axisCount, cs.count == ncol + 1, cs.last == w.extremumCSCRowIndices.count,
          w.extremumCSCRowIndices.count == w.extremumCSCAxisValues.count,
          w.masterCSCRowIndices.count == w.masterCSCAxisValues.count,
          w.masterTranslationIndices.count == w.masterTranslations.count,
          w.masterRotationIndices.count == w.masterRotations.count,
          w.extremumTranslationIndices.count == w.extremumTranslations.count,
          w.extremumRotationIndices.count == w.extremumRotations.count else { return nil }
    for c in 0..<ncol where cs[c] > cs[c + 1] { return nil }
    let la = w.totalAxisCount - w.axisCount, lp = w.totalPartCount - 1
    guard w.masterCSCRowIndices.allSatisfy({ Int($0) < la }), w.extremumCSCRowIndices.allSatisfy({ Int($0) < la }),
          w.masterTranslationIndices.allSatisfy({ Int($0) < lp }), w.masterRotationIndices.allSatisfy({ Int($0) < lp }),
          w.extremumTranslationIndices.allSatisfy({ Int($0.row) < lp && Int($0.column) < ncol }),
          w.extremumRotationIndices.allSatisfy({ Int($0.row) < lp && Int($0.column) < ncol }) else { return nil }
    eixos = w.axisCount
    sub = w.subparts
    tpartes = w.totalPartCount
    teixos = w.totalAxisCount
    self.cs = cs
    mri = w.masterCSCRowIndices.map { Int($0) }
    mav = w.masterCSCAxisValues.map { Double($0) }
    eri = w.extremumCSCRowIndices.map { Int($0) }
    eav = w.extremumCSCAxisValues.map { Double($0) }
    mti = w.masterTranslationIndices.map { Int($0) }
    mt = w.masterTranslations
    mri2 = w.masterRotationIndices.map { Int($0) }
    mr = w.masterRotations.map { Double($0) }
    var e: [(lin: Int, col: Int, th: Double, dx: Double, dy: Double)] = []
    var i = 0, j = 0
    let ti = w.extremumTranslationIndices, tv = w.extremumTranslations
    let ri = w.extremumRotationIndices, rv = w.extremumRotations
    func chave(_ x: CompositeExtremumIndex) -> Int { Int(x.row) << 16 | Int(x.column) }
    while i < ti.count || j < ri.count {
      let ki = i < ti.count ? chave(ti[i]) : Int.max, kj = j < ri.count ? chave(ri[j]) : Int.max
      let k = min(ki, kj)
      var th = 0.0, dx = 0.0, dy = 0.0
      if ki == k { dx = Double(tv[i].dx); dy = Double(tv[i].dy); i += 1 }
      if kj == k { th = Double(rv[j]); j += 1 }
      e.append((lin: k >> 16, col: k & 0xffff, th: th, dx: dx, dy: dy))
    }
    ext = e
  }
}

enum _HVFParte {
  case forma(_HVFForma)
  case composto(_HVFComposto)
}

// MARK: - leitura da tabela 'hvgl' (little-endian, como no TrueType Reference Manual)

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public class HVGLPartLoader {
  let t: UnsafeRawBufferPointer
  let pm: UnsafeRawBufferPointer?
  let pio: Int
  public var tableVersion: (major: Int, minor: Int) { (3, 1) }
  let nglifos: Int
  let npartes: Int
  public var glyphCount: Int { nglifos }
  public var partCount: Int { npartes }

  /// nil se a tabela não for a 'hvgl' 3.1, não estiver alinhada a Double ou tiver o índice fora dela
  public init?(hvglTable: UnsafeRawBufferPointer, hvpmTable: UnsafeRawBufferPointer? = nil) {
    guard let b = hvglTable.baseAddress, Int(bitPattern: b) & 7 == 0, hvglTable.count >= 24 else { return nil }
    t = hvglTable
    func u16(_ o: Int) -> Int { Int(hvglTable[o]) | Int(hvglTable[o + 1]) << 8 }
    func u32(_ o: Int) -> Int { u16(o) | u16(o + 2) << 16 }
    guard u16(0) == 3, u16(2) == 1 else { return nil }
    let np = u32(8), io = u32(12), ng = u32(16)
    guard io & 7 == 0, ng <= np, io + 4 * (np + 1) <= hvglTable.count, io + u32(io + 4 * np) <= hvglTable.count else { return nil }
    pio = io
    npartes = np
    nglifos = ng
    if let m = hvpmTable, m.count > 0 {
      guard m.count >= 12, Int(m[0]) | Int(m[1]) << 8 == 1 else { return nil }
      let off = Int(m.load(fromByteOffset: 4, as: UInt32.self).littleEndian)
      guard off + 4 <= m.count else { return nil }
      let n = Int(m.loadUnaligned(fromByteOffset: off, as: UInt32.self).littleEndian)
      guard n * 12 <= m.count - off - 4 else { return nil }
      pm = m
    } else {
      pm = nil
    }
  }

  func u16(_ o: Int) -> Int { Int(t[o]) | Int(t[o + 1]) << 8 }
  func u32(_ o: Int) -> Int { u16(o) | u16(o + 2) << 16 }
  func f32(_ o: Int) -> Float { Float(bitPattern: UInt32(u32(o))) }
  func f64(_ o: Int) -> Double { Double(bitPattern: UInt64(u32(o)) | UInt64(u32(o + 4)) << 32) }

  func mapeia(_ id: Int) -> Int {
    guard let m = pm else { return id }
    func r32(_ o: Int) -> Int { Int(m.loadUnaligned(fromByteOffset: o, as: UInt32.self).littleEndian) }
    let off = r32(4), n = r32(off)
    var lo = 0, hi = n
    while lo < hi {
      let k = (lo + hi) / 2, a = r32(off + 4 + 12 * k), b = r32(off + 8 + 12 * k)
      if id < a { hi = k } else if id > b { lo = k + 1 } else { return id - a + r32(off + 12 + 12 * k) }
    }
    return id
  }

  /// carrega a parte pedida (depois do 'hvpm') no escritor que o gerador entrega
  func carrega(_ pedido: Int, _ g: any PartGenerator) -> PartResult {
    let idx = mapeia(pedido)
    guard idx >= 0, idx < npartes else { return .notFound }
    let a = u32(pio + 4 * idx), b = u32(pio + 4 * idx + 4)
    guard b >= a + 2, pio + b <= t.count else { return .notFound }
    let base = pio + a, tam = b - a
    func dentro(_ o: Int, _ n: Int) -> Bool { o >= base && o + n <= base + tam }
    if u16(base) & 1 == 0 {
      guard tam >= 8 else { return .notFound }
      let na = u16(base + 2), ncam = u16(base + 4), nseg = u16(base + 6)
      var q = base + 8
      guard dentro(q, 2 * ncam + nseg) else { return .notFound }
      var w = g.makeShape(pedido)
      w.axisCount = na
      w.totalSegmentCount = nseg
      w.pathSizes = (0..<ncam).map { UInt16(u16(q + 2 * $0)) }
      q += 2 * ncam
      var tipos: [SegmentBlendType] = []
      for k in 0..<nseg { tipos.append(SegmentBlendType(rawValue: t[q + k]) ?? .corner) }
      w.blendTypes = tipos
      q += nseg
      while q & 7 != 0 { q += 1 }
      let nm = 4 * nseg, nd = nm * 2 * na
      guard dentro(q, 8 * (nm + nd)) else { return .notFound }
      w.masterVector = (0..<nm).map { f64(q + 8 * $0) }
      w.denseDeltaMatrix = (0..<nd).map { f64(q + 8 * nm + 8 * $0) }
      return w.finalize() ? .shape(w) : .notFound
    }
    guard tam >= 36 else { return .notFound }
    let h = (0..<18).map { u16(base + 2 * $0) }
    let na = h[1], nsub = h[2], nmav = h[6], neav = h[7], nmt = h[8], nmr = h[9], net = h[10], ner = h[11]
    let osub = base + 4 * h[12], ocs = base + 4 * h[13], omad = base + 4 * h[14], oead = base + 4 * h[15]
    let otr = base + 4 * h[16], orot = base + 4 * h[17], ncol = 2 * na
    guard dentro(osub, 8 * nsub), dentro(ocs, 2 * (ncol + 1 + nmav + neav)), dentro(omad, 4 * nmav),
          dentro(oead, 4 * neav), dentro(otr, 10 * nmt + 12 * net), dentro(orot, 6 * nmr + 8 * ner) else { return .notFound }
    var w = g.makeComposite(pedido)
    w.axisCount = na
    w.subpartCount = nsub
    w.totalPartCount = h[3]
    w.totalAxisCount = h[4]
    w.maximumExtremumCount = h[5]
    w.subparts = (0..<nsub).map {
      CompositeSubpart(partIndex: UInt32(u32(osub + 8 * $0)), treePartOffset: UInt16(u16(osub + 8 * $0 + 4)),
                       treeAxisOffset: UInt16(u16(osub + 8 * $0 + 6)))
    }
    w.extremumCSCColumnStarts = (0...ncol).map { UInt16(u16(ocs + 2 * $0)) }
    let omri = ocs + 2 * (ncol + 1), oeri = omri + 2 * nmav
    w.masterCSCRowIndices = (0..<nmav).map { UInt16(u16(omri + 2 * $0)) }
    w.extremumCSCRowIndices = (0..<neav).map { UInt16(u16(oeri + 2 * $0)) }
    w.masterCSCAxisValues = (0..<nmav).map { f32(omad + 4 * $0) }
    w.extremumCSCAxisValues = (0..<neav).map { f32(oead + 4 * $0) }
    let oet = otr + 8 * nmt, oeti = oet + 8 * net, omti = oeti + 4 * net
    w.masterTranslations = (0..<nmt).map { CompositeSubpartTranslation(dx: f32(otr + 8 * $0), dy: f32(otr + 8 * $0 + 4)) }
    w.extremumTranslations = (0..<net).map { CompositeSubpartTranslation(dx: f32(oet + 8 * $0), dy: f32(oet + 8 * $0 + 4)) }
    w.extremumTranslationIndices = (0..<net).map {
      CompositeExtremumIndex(row: UInt16(u16(oeti + 4 * $0)), column: UInt16(u16(oeti + 4 * $0 + 2)))
    }
    w.masterTranslationIndices = (0..<nmt).map { UInt16(u16(omti + 2 * $0)) }
    let oer = orot + 4 * nmr, oeri2 = oer + 4 * ner, omri2 = oeri2 + 4 * ner
    w.masterRotations = (0..<nmr).map { f32(orot + 4 * $0) }
    w.extremumRotations = (0..<ner).map { f32(oer + 4 * $0) }
    w.extremumRotationIndices = (0..<ner).map {
      CompositeExtremumIndex(row: UInt16(u16(oeri2 + 4 * $0)), column: UInt16(u16(oeri2 + 4 * $0 + 2)))
    }
    w.masterRotationIndices = (0..<nmr).map { UInt16(u16(omri2 + 2 * $0)) }
    return w.finalize() ? .composite(w) : .notFound
  }

  deinit {}
}

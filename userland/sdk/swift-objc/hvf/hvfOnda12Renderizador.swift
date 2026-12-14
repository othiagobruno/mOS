// mOS — hvf: o PartRenderer (árvore de parâmetros, renderização e os valores combinados). O algoritmo é o da API C
// (userland/libsystem/hvf_onda12.c), medido no macOS 27.2 contra a libhvf do sistema: eixos lineares sem limite,
// transformação de cada linha = (mestre) ∘ M(coluna 0) ∘ M(coluna 1) ∘ ..., com M o movimento rígido do extremo
// (rotação em torno do pivô), aplicada de cima para baixo por fora do que o nó já tem; a entrada do nó (translação e
// rotação) fica por dentro. Sem `reusable`, os valores combinados viram a entrada (como a API C).

#if canImport(Darwin)
import Darwin
#endif

@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, visionOS 2.4, *)
public class PartRenderer {
  public struct Translation: Hashable {
    public var dx: Double
    public var dy: Double
    public init(dx: Double, dy: Double) {
      self.dx = dx
      self.dy = dy
    }
  }

  public enum Instruction {
    case beginPart(id: Int, name: String?)
    case beginPath
    case addPoint(PartRenderer.Point)
    case addLine(PartRenderer.Point)
    case addQuad(off: PartRenderer.Point, on: PartRenderer.Point)
    case addCubic(cp1: PartRenderer.Point, cp2: PartRenderer.Point, on: PartRenderer.Point)
    case closePath
    case endPath
    case endPart(id: Int, name: String?)
    case stop
  }

  public enum Action {
    case `continue`
    case skip
    case stop
  }

  public struct Point: Hashable {
    public var x: Double
    public var y: Double
    public init(x: Double, y: Double) {
      self.x = x
      self.y = y
    }
  }

  /// Os valores de eixo de um nó (espaço de projeto, −1…1). O índice é o número do eixo da parte.
  @_hasMissingDesignatedInitializers
  public class AxisValues: MutableCollection {
    public typealias Element = Double
    public typealias Index = Int
    var valores: [Double]
    var combinados: [Double]
    let aninhado: Bool
    init(_ n: Int, aninhado: Bool) {
      valores = [Double](repeating: 0, count: n)
      combinados = valores
      self.aninhado = aninhado
      startIndex = 0
    }
    /// true para os eixos de uma subparte (não da parte renderizada)
    public var isNested: Bool { aninhado }
    public final let startIndex: Int
    public var endIndex: Index { valores.count }
    public func index(after i: Index) -> Index { i + 1 }
    public subscript(index: Int) -> Double {
      get { valores[index] }
      set { valores[index] = newValue }
    }
    /// O valor do eixo depois de renderizar: a entrada mais o que os compostos acima somaram
    public func blendedValue(axis index: Int) -> Double { combinados[index] }
    deinit {}
  }

  /// Todos os parâmetros de um nó da árvore da parte, com as subpartes
  @_hasMissingDesignatedInitializers
  public class PartParameters {
    public final let partIndex: Int
    let eixos: AxisValues
    var entradaT = Translation(dx: 0, dy: 0)
    var entradaR = 0.0
    var combT = Translation(dx: 0, dy: 0)
    var combR = 0.0
    var filhos: [PartParameters] = []
    init(_ indice: Int, eixos n: Int, aninhado: Bool) {
      partIndex = indice
      eixos = AxisValues(n, aninhado: aninhado)
    }
    public var axisValues: PartRenderer.AxisValues { eixos }
    public var translation: PartRenderer.Translation {
      get { entradaT }
      set { entradaT = newValue }
    }
    public var rotation: Double {
      get { entradaR }
      set { entradaR = newValue }
    }
    public var blendedTranslation: PartRenderer.Translation { combT }
    public var blendedRotation: Double { combR }
    public var subparts: PartRenderer.Subparts { Subparts(filhos) }
    deinit {}
  }

  public struct Subparts: RandomAccessCollection {
    public typealias Element = PartRenderer.PartParameters
    public typealias Index = Int
    let itens: [PartParameters]
    init(_ i: [PartParameters]) {
      itens = i
      startIndex = 0
    }
    public let startIndex: Int
    public var endIndex: Index { itens.count }
    public func index(after i: Index) -> Index { i + 1 }
    public subscript(index: Int) -> PartRenderer.PartParameters { itens[index] }
  }

  let carregador: CustomPartLoader
  let reutilizavel: Bool
  var cache: [Int: _HVFParte] = [:]
  var indice = -1
  var raiz = PartParameters(-1, eixos: 0, aninhado: false)
  var valida = false
  var limites: ClosedRange<Double> = 0...0

  public init(hvglLoader: HVGLPartLoader, reusable: Bool = false) {
    carregador = { [hvglLoader] i, g in hvglLoader.carrega(i, g) }
    reutilizavel = reusable
    escolhe(0)
  }

  public init(custom: @escaping CustomPartLoader, reusable: Bool = false) {
    carregador = custom
    reutilizavel = reusable
    escolhe(0)
  }

  /// Escolher a parte refaz a árvore de parâmetros com os valores padrão (zero)
  public var partIndex: Int {
    get { indice }
    set {
      escolhe(newValue)
      escolhida = true
    }
  }
  var escolhida = false

  func escolhe(_ i: Int) {
    indice = i
    limites = 0...0
    var ok = true
    raiz = monta(i, aninhado: false, prof: 0, ok: &ok).no
    valida = ok
  }

  /// O número de eixos da parte escolhida por partIndex (0 antes da primeira escolha, como no macOS)
  public var partAxisCount: Int { escolhida && valida ? raiz.eixos.valores.count : 0 }
  public var parameters: PartRenderer.PartParameters { raiz }
  /// Depois de renderizar: o menor e o maior valor combinado de eixo na árvore (fora de −1…1 indica excesso)
  public var blendedAxisValueBounds: ClosedRange<Double> { limites }

  public func clearPartCache() { cache.removeAll() }

  func parte(_ i: Int) -> _HVFParte? {
    if let p = cache[i] { return p }
    let p: _HVFParte?
    switch carregador(i, _HVFGerador()) {
    case .shape(let w): p = _HVFForma(w).map { .forma($0) }
    case .composite(let w): p = _HVFComposto(w).map { .composto($0) }
    case .notFound: p = nil
    }
    if let p { cache[i] = p }
    return p
  }

  func monta(_ i: Int, aninhado: Bool, prof: Int, ok: inout Bool) -> (no: PartParameters, tp: Int, ta: Int) {
    guard prof <= 64, i >= 0, let p = parte(i) else {
      ok = false
      return (PartParameters(i, eixos: 0, aninhado: aninhado), 1, 0)
    }
    switch p {
    case .forma(let f):
      return (PartParameters(i, eixos: f.eixos, aninhado: aninhado), 1, f.eixos)
    case .composto(let c):
      let no = PartParameters(i, eixos: c.eixos, aninhado: aninhado)
      var sp = 1, sa = c.eixos
      for s in c.sub {
        let r = monta(Int(s.partIndex), aninhado: true, prof: prof + 1, ok: &ok)
        if Int(s.treePartOffset) + r.tp > c.tpartes - 1 || Int(s.treeAxisOffset) + r.ta > c.teixos - c.eixos { ok = false }
        no.filhos.append(r.no)
        sp += r.tp
        sa += r.ta
      }
      if sp != c.tpartes || sa != c.teixos { ok = false }
      return (no, sp, sa)
    }
  }

  // MARK: transformações rígidas
  struct Xf { var th = 0.0, x = 0.0, y = 0.0 }
  static func comp(_ a: Xf, _ b: Xf) -> Xf {
    let c = cos(a.th), s = sin(a.th)
    return Xf(th: a.th + b.th, x: c * b.x - s * b.y + a.x, y: s * b.x + c * b.y + a.y)
  }
  static func piv(_ f: Double, _ th: Double, _ dx: Double, _ dy: Double) -> Xf {
    if abs(th) < 1e-12 { return Xf(th: 0, x: f * dx, y: f * dy) }
    let s = sin(th), c = cos(th), a = s / th, b = (1 - c) / th, det = a * a + b * b
    let ux = f * (a * dx + b * dy) / det, uy = f * (-b * dx + a * dy) / det
    let ft = f * th, a2 = sin(ft) / ft, b2 = (1 - cos(ft)) / ft
    return Xf(th: ft, x: a2 * ux - b2 * uy, y: b2 * ux + a2 * uy)
  }
  static func fator(_ v: [Double], _ col: Int) -> Double {
    let a = col / 2
    let x = a < v.count ? v[a] : 0
    return col & 1 == 1 ? (x > 0 ? x : 0) : (x < 0 ? -x : 0)
  }

  // MARK: renderização
  struct Parou: Error {}

  func prepara(_ n: PartParameters) {
    n.eixos.combinados = n.eixos.valores
    n.combT = n.entradaT
    n.combR = n.entradaR
    for f in n.filhos { prepara(f) }
  }

  func fecha(_ n: PartParameters, _ lo: inout Double, _ hi: inout Double, _ tem: inout Bool) {
    for v in n.eixos.combinados {
      if !tem { lo = v; hi = v; tem = true } else { lo = Swift.min(lo, v); hi = Swift.max(hi, v) }
    }
    if !reutilizavel {
      n.eixos.valores = n.eixos.combinados
      n.entradaT = n.combT
      n.entradaR = n.combR
    }
    for f in n.filhos { fecha(f, &lo, &hi, &tem) }
  }

  func desce(_ n: PartParameters, _ c: _HVFComposto, _ A: [Double], _ X: [Xf], _ pb: Int, _ ab: Int) {
    for (k, f) in n.filhos.enumerated() where k < c.sub.count {
      let pr = pb + Int(c.sub[k].treePartOffset), ar = ab + Int(c.sub[k].treeAxisOffset)
      for j in 0..<f.eixos.combinados.count where ar + j < A.count { f.eixos.combinados[j] += A[ar + j] }
      if pr < X.count {
        let t = PartRenderer.comp(X[pr], Xf(th: f.combR, x: f.combT.dx, y: f.combT.dy))
        f.combR = t.th
        f.combT = Translation(dx: t.x, dy: t.y)
      }
      if !f.filhos.isEmpty, case .composto(let q)? = parte(f.partIndex) {
        desce(f, q, A, X, pr + 1, ar + f.eixos.combinados.count)
      }
    }
  }

  func contribui(_ n: PartParameters, _ c: _HVFComposto) {
    let v = n.eixos.combinados
    var A = [Double](repeating: 0, count: Swift.max(c.teixos - c.eixos, 0))
    var X = [Xf](repeating: Xf(), count: Swift.max(c.tpartes - 1, 0))
    for (k, r) in c.mri.enumerated() { A[r] += c.mav[k] }
    for col in 0..<(2 * c.eixos) {
      let f = PartRenderer.fator(v, col)
      if f == 0 { continue }
      for k in c.cs[col]..<c.cs[col + 1] { A[c.eri[k]] += f * c.eav[k] }
    }
    for (k, r) in c.mti.enumerated() { X[r].x = Double(c.mt[k].dx); X[r].y = Double(c.mt[k].dy) }
    for (k, r) in c.mri2.enumerated() { X[r].th = c.mr[k] }
    for e in c.ext {
      let f = PartRenderer.fator(v, e.col)
      if f != 0 { X[e.lin] = PartRenderer.comp(X[e.lin], PartRenderer.piv(f, e.th, e.dx, e.dy)) }
    }
    desce(n, c, A, X, 0, 0)
  }

  func forma(_ n: PartParameters, _ s: _HVFForma, _ t: Xf, _ ctx: (Instruction) -> Action) throws {
    var m = s.mestre
    let nv = m.count
    for a in 0..<s.eixos {
      let v = a < n.eixos.combinados.count ? n.eixos.combinados[a] : 0
      if v == 0 { continue }
      let col = v < 0 ? 2 * a : 2 * a + 1, f = abs(v), base = nv * col
      for k in 0..<nv { m[k] += f * s.delta[base + k] }
    }
    let c = cos(t.th), sn = sin(t.th)
    func xf(_ x: Double, _ y: Double) -> Point { Point(x: c * x - sn * y + t.x, y: sn * x + c * y + t.y) }
    var base = 0
    for ns in s.caminhos {
      defer { base += ns }
      if ns < 3 { continue }
      var on: [Point] = [], off: [Point] = []
      for k in 0..<ns {
        let g = 4 * (base + k), ant = 4 * (base + (k + ns - 1) % ns)
        let ax = m[ant + 2], ay = m[ant + 3], ox = m[g + 2], oy = m[g + 3]
        var x = m[g], y = m[g + 1]
        let tipo = s.tipos[base + k]
        if tipo == 0 || tipo >= 2 {
          var u: Double
          if tipo == 0 {
            u = x
          } else {
            let dx = ox - ax, dy = oy - ay, d2 = dx * dx + dy * dy
            u = d2 > 0 ? ((x - ax) * dx + (y - ay) * dy) / d2 : 0
          }
          u = Swift.min(1, Swift.max(0, u))
          x = ax + u * (ox - ax)
          y = ay + u * (oy - ay)
        }
        on.append(xf(x, y))
        off.append(xf(ox, oy))
      }
      if ctx(.beginPath) == .stop { throw Parou() }
      var a = ctx(.addPoint(on[0]))
      if a == .stop { throw Parou() }
      var abandona = a == .skip
      var k = 0
      while k < ns && !abandona {
        a = ctx(.addQuad(off: off[k], on: on[(k + 1) % ns]))
        if a == .stop { throw Parou() }
        if a == .skip { abandona = true }
        k += 1
      }
      if !abandona, ctx(.closePath) == .stop { throw Parou() }
      if ctx(.endPath) == .stop { throw Parou() }
    }
  }

  func rende(_ n: PartParameters, _ pai: Xf, _ ctx: (Instruction) -> Action, prof: Int) throws {
    if prof > 64 { throw Parou() }
    let a = ctx(.beginPart(id: n.partIndex, name: nil))
    if a == .stop { throw Parou() }
    if a != .skip {
      guard let p = parte(n.partIndex) else { throw Parou() }
      // o valor combinado do nó é a transformação inteira, com a dos nós acima
      let t = PartRenderer.comp(pai, Xf(th: n.combR, x: n.combT.dx, y: n.combT.dy))
      n.combR = t.th
      n.combT = Translation(dx: t.x, dy: t.y)
      switch p {
      case .forma(let s):
        try forma(n, s, t, ctx)
      case .composto(let c):
        contribui(n, c)
        for f in n.filhos { try rende(f, t, ctx, prof: prof + 1) }
      }
    }
    _ = ctx(.endPart(id: n.partIndex, name: nil))   // a ação de endPart não para a renderização
  }

  /// Renderiza a parte com os parâmetros atuais; false se a parte não carregou ou se o contexto pediu .stop
  public func render(to context: @escaping (PartRenderer.Instruction) -> PartRenderer.Action) -> Bool {
    guard valida else { return false }
    prepara(raiz)
    var ok = true
    do { try rende(raiz, Xf(), context, prof: 0) } catch { ok = false }
    var lo = 0.0, hi = 0.0, tem = false
    fecha(raiz, &lo, &hi, &tem)
    limites = lo...hi
    return ok
  }

  deinit {}
}

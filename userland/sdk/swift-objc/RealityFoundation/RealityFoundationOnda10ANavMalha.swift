// mOS — RealityFoundation, onda 10 (A): o gerador de malha de navegação e a busca de caminho por trás do
// NavigationMeshResource e do NavigationController. Os parâmetros do NavigationMeshResource.Configuration são os de
// um gerador por voxels (tamanho de célula, altura do personagem, subida, raio, inclinação, erro de simplificação,
// vértices por polígono), e o resultado conferido no macOS bate com esse modelo: o piso é rasterizado num campo de
// alturas, perde as bordas de queda e um raio de personagem, vira regiões, contornos e polígonos convexos com
// vértices compartilhados, e cada polígono ganha a malha de detalhe uma célula acima. Implementação própria.
// O particionamento é sempre o monótono (sem buracos por construção); watershed e layer usam o mesmo.
// A busca é A* sobre os polígonos (com as conexões fora da malha como arestas), custo = distância × custo da área,
// e o caminho sai do funil (string pulling) pelos portais.
import Foundation
import simd

// MARK: - erros (domínio e códigos conferidos no macOS)

/// o importador desta variante não faz a ponte String/Dictionary -> NSString/NSDictionary nas APIs ObjC
internal func _rkErroNS(_ dominio: String, _ codigo: Int, _ mensagem: String) -> NSError {
    let info: [String: Any] = ["NSLocalizedDescription": mensagem]
    return NSError(domain: dominio._bridgeToObjectiveC(), code: codigo, userInfo: info._bridgeToObjectiveC())
}

internal func _rkErroNav(_ codigo: Int, _ mensagem: String) -> NSError {
    _rkErroNS("com.apple.re.navmesh", codigo, mensagem)
}

// MARK: - resultado

internal struct _RKNavPoligonos {
    var vertices: [SIMD3<Float>] = []
    var poligonos: [[Int]] = []
    var detalheVertices: [SIMD3<Float>] = []
    var detalheTriangulos: [[Int]] = []
    var detalheBase: [Int] = []
}

// MARK: - gerador

internal struct _RKGeradorNav {
    // parâmetros em células
    let cs: Float, ch: Float
    let cosInclinacao: Float
    let alturaAgente: Int, subida: Int, raio: Int
    let arestaMax: Int
    let erroMax: Float
    let areaMinRegiao: Int
    let vertsPorPoligono: Int

    static let areaCaminhavel: UInt8 = 63
    static let alturaMax: Int32 = 0xffff
    static let dx = [-1, 0, 1, 0]
    static let dz = [0, 1, 0, -1]

    init(_ c: NavigationMeshResource.Configuration) {
        cs = Float(Swift.max(c.cellSize, 1e-4))
        ch = Float(Swift.max(c.cellHeight, 1e-4))
        cosInclinacao = Float(cos(Swift.min(Swift.max(c.walkableSlopeAngle, 0), 90) * .pi / 180))
        alturaAgente = Swift.max(3, Int((Float(c.characterHeight) / ch).rounded(.up)))
        subida = Swift.max(0, Int((Float(c.walkableClimb) / ch).rounded(.down)))
        raio = Swift.max(0, Int((Float(c.characterRadius) / cs).rounded(.up)))
        arestaMax = Swift.max(0, Int(Float(c.maximumEdgeLength) / cs))
        erroMax = Swift.max(0, Float(c.maximumSimplificationError) / cs)
        areaMinRegiao = Swift.max(0, c.minimumCellsPerRegion)
        vertsPorPoligono = Swift.max(3, c.maximumVerticesPerPolygon)
    }

    // campo de alturas: em cada coluna, vãos sólidos ordenados (smin, smax, área)
    struct Vao { var smin: Int32; var smax: Int32; var area: UInt8 }

    // campo compacto: só o espaço livre sobre vãos caminháveis
    struct Compacto {
        var w = 0, h = 0
        var inicio: [Int32] = []        // por coluna, índice do primeiro vão
        var quantos: [UInt8] = []
        var y: [Int32] = []
        var altura: [Int32] = []
        var area: [UInt8] = []
        var vizinho: [Int32] = []       // 4 por vão; -1 sem conexão
        var regiao: [UInt16] = []
        func con(_ i: Int, _ d: Int) -> Int { Int(vizinho[i * 4 + d]) }
    }

    func gerar(vertices: [SIMD3<Float>], triangulos: [UInt32]) throws -> _RKNavPoligonos {
        guard triangulos.count >= 3 else { throw _rkErroNav(2022, "Triangle count must be > 0") }
        guard !vertices.isEmpty, triangulos.allSatisfy({ Int($0) < vertices.count }) else {
            throw _rkErroNav(2024, "Triangle indices are out of bounds for vertex data")
        }
        var bmin = SIMD3<Float>(repeating: .infinity), bmax = SIMD3<Float>(repeating: -.infinity)
        for v in vertices { bmin = simd_min(bmin, v); bmax = simd_max(bmax, v) }
        let w = Int((bmax.x - bmin.x) / cs + 0.5)
        let h = Int((bmax.z - bmin.z) / cs + 0.5)

        // triângulos caminháveis pela inclinação (normal de (v1 - v0) × (v2 - v0); anti-horário visto de cima)
        var areas = [UInt8](repeating: 0, count: triangulos.count / 3)
        var algum = false
        for t in 0..<areas.count {
            let a = vertices[Int(triangulos[t * 3])], b = vertices[Int(triangulos[t * 3 + 1])], c = vertices[Int(triangulos[t * 3 + 2])]
            let n = simd_cross(b - a, c - a)
            let l = simd_length(n)
            if l > 0, n.y / l > cosInclinacao { areas[t] = Self.areaCaminhavel; algum = true }
        }
        guard algum else {
            throw _rkErroNav(2036, "Could not find any walkable triangles. Check walkableSlopeAngle and ensure that triangles are wound counter-clockwise.")
        }
        let semPoligonos = _rkErroNav(2037, "Region filtering produced no walkable polygons. Reduce minimumCellsPerRegion or ensure the walkable area is large enough for the given cellSize.")
        guard w > 0, h > 0 else { throw semPoligonos }
        guard w * h <= 1 << 24 else {
            throw _RKErro("NavigationMeshResource: grade de \(w)×\(h) células grande demais para o cellSize dado")
        }

        var colunas = [[Vao]](repeating: [], count: w * h)
        for t in 0..<areas.count {
            rasterizar(vertices[Int(triangulos[t * 3])], vertices[Int(triangulos[t * 3 + 1])], vertices[Int(triangulos[t * 3 + 2])],
                       area: areas[t], bmin: bmin, bmax: bmax, w: w, h: h, colunas: &colunas)
        }
        filtrarObstaculosBaixos(&colunas)
        filtrarBordas(&colunas, w: w, h: h)
        filtrarAlturaBaixa(&colunas)
        var cf = compactar(colunas, w: w, h: h)
        erodir(&cf)
        regioesMonotonas(&cf)
        if areaMinRegiao > 0 { removerRegioesPequenas(&cf) }
        let contornos = construirContornos(cf)
        var r = montarPoligonos(contornos, bmin: bmin)
        guard !r.poligonos.isEmpty else { throw semPoligonos }
        r = _RKGeradorNav.detalhe(r, ch: ch)
        return r
    }

    // MARK: rasterização

    /// corta o polígono pelo plano eixo = pos; devolve (abaixo, acima)
    static func dividir(_ p: [SIMD3<Float>], eixo: Int, pos: Float) -> ([SIMD3<Float>], [SIMD3<Float>]) {
        var a: [SIMD3<Float>] = [], b: [SIMD3<Float>] = []
        guard !p.isEmpty else { return (a, b) }
        var j = p.count - 1
        for i in 0..<p.count {
            let di = pos - p[i][eixo], dj = pos - p[j][eixo]
            if (di >= 0) != (dj >= 0) {
                let s = dj / (dj - di)
                let q = p[j] + (p[i] - p[j]) * s
                a.append(q); b.append(q)
                if di > 0 { a.append(p[i]) } else if di < 0 { b.append(p[i]) }
            } else {
                if di >= 0 { a.append(p[i]); if di != 0 { j = i; continue } }
                b.append(p[i])
            }
            j = i
        }
        return (a, b)
    }

    func rasterizar(_ v0: SIMD3<Float>, _ v1: SIMD3<Float>, _ v2: SIMD3<Float>, area: UInt8,
                    bmin: SIMD3<Float>, bmax: SIMD3<Float>, w: Int, h: Int, colunas: inout [[Vao]]) {
        let tmin = simd_min(v0, simd_min(v1, v2)), tmax = simd_max(v0, simd_max(v1, v2))
        if tmin.x > bmax.x || tmax.x < bmin.x || tmin.z > bmax.z || tmax.z < bmin.z { return }
        let by = bmax.y - bmin.y
        let z0 = Swift.max(0, Swift.min(h - 1, Int(((tmin.z - bmin.z) / cs).rounded(.down))))
        let z1 = Swift.max(0, Swift.min(h - 1, Int(((tmax.z - bmin.z) / cs).rounded(.down))))
        var resto = [v0, v1, v2]
        for z in z0...z1 {
            let cz = bmin.z + Float(z + 1) * cs
            let (linha, acima) = Self.dividir(resto, eixo: 2, pos: cz)
            resto = acima
            if linha.count < 3 { continue }
            var minX = linha[0].x, maxX = linha[0].x
            for p in linha { minX = Swift.min(minX, p.x); maxX = Swift.max(maxX, p.x) }
            let x0 = Swift.max(0, Swift.min(w - 1, Int(((minX - bmin.x) / cs).rounded(.down))))
            let x1 = Swift.max(0, Swift.min(w - 1, Int(((maxX - bmin.x) / cs).rounded(.down))))
            var linhaResto = linha
            for x in x0...x1 {
                let cx = bmin.x + Float(x + 1) * cs
                let (celula, direita) = Self.dividir(linhaResto, eixo: 0, pos: cx)
                linhaResto = direita
                if celula.count < 3 { continue }
                var ymin = celula[0].y, ymax = celula[0].y
                for p in celula { ymin = Swift.min(ymin, p.y); ymax = Swift.max(ymax, p.y) }
                ymin -= bmin.y; ymax -= bmin.y
                if ymax < 0 || ymin > by { continue }
                let smin = Int32(Swift.max(0, Swift.min(Int(Self.alturaMax), Int((ymin / ch).rounded(.down)))))
                let smax = Int32(Swift.max(Int(smin) + 1, Swift.min(Int(Self.alturaMax), Int((ymax / ch).rounded(.up)))))
                adicionarVao(&colunas[x + z * w], Vao(smin: smin, smax: smax, area: area))
            }
        }
    }

    func adicionarVao(_ col: inout [Vao], _ novo: Vao) {
        var s = novo
        var k = 0
        while k < col.count {
            let c = col[k]
            if c.smin > s.smax { break }
            if c.smax < s.smin { k += 1; continue }
            if c.smin < s.smin { s.smin = c.smin }
            if c.smax > s.smax { s.smax = c.smax }
            if abs(Int(s.smax) - Int(c.smax)) <= subida { s.area = Swift.max(s.area, c.area) }
            col.remove(at: k)
        }
        col.insert(s, at: k)
    }

    // MARK: filtros

    func filtrarObstaculosBaixos(_ colunas: inout [[Vao]]) {
        for c in colunas.indices where colunas[c].count > 1 {
            var anteriorCaminhavel = false
            var anteriorArea: UInt8 = 0
            var anteriorTopo: Int32 = 0
            for k in colunas[c].indices {
                let caminhavel = colunas[c][k].area != 0
                if !caminhavel, anteriorCaminhavel, Int(colunas[c][k].smax - anteriorTopo) <= subida {
                    colunas[c][k].area = anteriorArea
                }
                anteriorCaminhavel = caminhavel
                anteriorArea = colunas[c][k].area
                anteriorTopo = colunas[c][k].smax
            }
        }
    }

    func filtrarBordas(_ colunas: inout [[Vao]], w: Int, h: Int) {
        let original = colunas
        let maxH = Int(Self.alturaMax)
        for z in 0..<h {
            for x in 0..<w {
                let col = original[x + z * w]
                for k in col.indices where col[k].area != 0 {
                    let bot = Int(col[k].smax)
                    let top = k + 1 < col.count ? Int(col[k + 1].smin) : maxH
                    var minh = maxH
                    var asmin = bot, asmax = bot
                    for d in 0..<4 {
                        let nx = x + Self.dx[d], nz = z + Self.dz[d]
                        guard nx >= 0, nz >= 0, nx < w, nz < h else { minh = Swift.min(minh, -subida - bot); continue }
                        let ncol = original[nx + nz * w]
                        var nbot = -subida
                        var ntop = ncol.isEmpty ? maxH : Int(ncol[0].smin)
                        if Swift.min(top, ntop) - Swift.max(bot, nbot) > alturaAgente { minh = Swift.min(minh, nbot - bot) }
                        for j in ncol.indices {
                            nbot = Int(ncol[j].smax)
                            ntop = j + 1 < ncol.count ? Int(ncol[j + 1].smin) : maxH
                            if Swift.min(top, ntop) - Swift.max(bot, nbot) > alturaAgente {
                                minh = Swift.min(minh, nbot - bot)
                                if abs(nbot - bot) <= subida {
                                    asmin = Swift.min(asmin, nbot)
                                    asmax = Swift.max(asmax, nbot)
                                }
                            }
                        }
                    }
                    if minh < -subida || asmax - asmin > subida { colunas[x + z * w][k].area = 0 }
                }
            }
        }
    }

    func filtrarAlturaBaixa(_ colunas: inout [[Vao]]) {
        for c in colunas.indices {
            for k in colunas[c].indices {
                let bot = Int(colunas[c][k].smax)
                let top = k + 1 < colunas[c].count ? Int(colunas[c][k + 1].smin) : Int(Self.alturaMax)
                if top - bot <= alturaAgente { colunas[c][k].area = 0 }
            }
        }
    }

    // MARK: campo compacto

    func compactar(_ colunas: [[Vao]], w: Int, h: Int) -> Compacto {
        var cf = Compacto()
        cf.w = w; cf.h = h
        cf.inicio = [Int32](repeating: 0, count: w * h)
        cf.quantos = [UInt8](repeating: 0, count: w * h)
        for c in 0..<(w * h) {
            cf.inicio[c] = Int32(cf.y.count)
            var n = 0
            let col = colunas[c]
            for k in col.indices where col[k].area != 0 && n < 255 {
                let bot = col[k].smax
                let top = k + 1 < col.count ? col[k + 1].smin : Self.alturaMax
                cf.y.append(bot)
                cf.altura.append(Swift.max(0, Swift.min(Int32(0xffff), top - bot)))
                cf.area.append(col[k].area)
                n += 1
            }
            cf.quantos[c] = UInt8(n)
        }
        cf.vizinho = [Int32](repeating: -1, count: cf.y.count * 4)
        cf.regiao = [UInt16](repeating: 0, count: cf.y.count)
        for z in 0..<h {
            for x in 0..<w {
                let c = x + z * w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) {
                    for d in 0..<4 {
                        let nx = x + Self.dx[d], nz = z + Self.dz[d]
                        guard nx >= 0, nz >= 0, nx < w, nz < h else { continue }
                        let nc = nx + nz * w
                        for k in Int(cf.inicio[nc])..<(Int(cf.inicio[nc]) + Int(cf.quantos[nc])) {
                            let bot = Swift.max(cf.y[i], cf.y[k])
                            let top = Swift.min(cf.y[i] + cf.altura[i], cf.y[k] + cf.altura[k])
                            if Int(top - bot) >= alturaAgente, abs(Int(cf.y[k] - cf.y[i])) <= subida {
                                cf.vizinho[i * 4 + d] = Int32(k)
                                break
                            }
                        }
                    }
                }
            }
        }
        return cf
    }

    /// tira das bordas o raio do agente (distância em meias-células: 2 por passo reto, 3 na diagonal)
    func erodir(_ cf: inout Compacto) {
        let n = cf.y.count
        guard raio > 0, n > 0 else { return }
        var dist = [UInt8](repeating: 0xff, count: n)
        for i in 0..<n {
            var conectados = 0
            for d in 0..<4 { let k = cf.con(i, d); if k >= 0, cf.area[k] != 0 { conectados += 1 } }
            if cf.area[i] == 0 || conectados != 4 { dist[i] = 0 }
        }
        func relaxar(_ i: Int, _ k: Int, _ custo: Int) {
            let v = Int(dist[k]) + custo
            if v < Int(dist[i]) { dist[i] = UInt8(Swift.min(255, v)) }
        }
        for z in 0..<cf.h {
            for x in 0..<cf.w {
                let c = x + z * cf.w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) {
                    let a = cf.con(i, 0)
                    if a >= 0 { relaxar(i, a, 2); let aa = cf.con(a, 3); if aa >= 0 { relaxar(i, aa, 3) } }
                    let b = cf.con(i, 3)
                    if b >= 0 { relaxar(i, b, 2); let bb = cf.con(b, 2); if bb >= 0 { relaxar(i, bb, 3) } }
                }
            }
        }
        for z in stride(from: cf.h - 1, through: 0, by: -1) {
            for x in stride(from: cf.w - 1, through: 0, by: -1) {
                let c = x + z * cf.w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) {
                    let a = cf.con(i, 2)
                    if a >= 0 { relaxar(i, a, 2); let aa = cf.con(a, 1); if aa >= 0 { relaxar(i, aa, 3) } }
                    let b = cf.con(i, 1)
                    if b >= 0 { relaxar(i, b, 2); let bb = cf.con(b, 0); if bb >= 0 { relaxar(i, bb, 3) } }
                }
            }
        }
        let limiar = raio * 2
        for i in 0..<n where Int(dist[i]) < limiar { cf.area[i] = 0 }
    }

    // MARK: regiões (partição monótona por varredura de linhas)

    func regioesMonotonas(_ cf: inout Compacto) {
        struct Varredura { var id: UInt16 = 0; var ns = 0; var vizinha: UInt16 = 0 }
        let nula: UInt16 = 0xffff
        var proximo: UInt16 = 1
        var reg = [UInt16](repeating: 0, count: cf.y.count)
        for z in 0..<cf.h {
            var anteriores = [Int](repeating: 0, count: Int(proximo) + 1)
            var varreduras = [Varredura](repeating: Varredura(), count: 1)
            var local: UInt16 = 1
            for x in 0..<cf.w {
                let c = x + z * cf.w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) where cf.area[i] != 0 {
                    var atual: UInt16 = 0
                    let a = cf.con(i, 0)
                    if a >= 0, cf.area[a] == cf.area[i], reg[a] != 0 { atual = reg[a] }
                    if atual == 0 {
                        atual = local
                        local &+= 1
                        varreduras.append(Varredura())
                    }
                    let b = cf.con(i, 3)
                    if b >= 0, cf.area[b] == cf.area[i] {
                        let nr = reg[b]
                        if nr != 0 {
                            let s = Int(atual)
                            if varreduras[s].vizinha == 0 || varreduras[s].vizinha == nr {
                                varreduras[s].vizinha = nr
                                varreduras[s].ns += 1
                                if Int(nr) < anteriores.count { anteriores[Int(nr)] += 1 }
                            } else {
                                varreduras[s].vizinha = nula
                            }
                        }
                    }
                    reg[i] = atual
                }
            }
            for s in 1..<Int(local) {
                let v = varreduras[s].vizinha
                if v != nula, v != 0, Int(v) < anteriores.count, anteriores[Int(v)] == varreduras[s].ns {
                    varreduras[s].id = v
                } else {
                    varreduras[s].id = proximo
                    proximo &+= 1
                }
            }
            for x in 0..<cf.w {
                let c = x + z * cf.w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) where reg[i] > 0 && reg[i] < local {
                    reg[i] = varreduras[Int(reg[i])].id
                }
            }
        }
        cf.regiao = reg
    }

    func removerRegioesPequenas(_ cf: inout Compacto) {
        var contagem: [UInt16: Int] = [:]
        for r in cf.regiao where r != 0 { contagem[r, default: 0] += 1 }
        for i in cf.regiao.indices where cf.regiao[i] != 0 && contagem[cf.regiao[i], default: 0] < areaMinRegiao {
            cf.regiao[i] = 0
        }
    }

    // MARK: contornos

    struct PontoBruto { var x: Int; var y: Int; var z: Int; var r: UInt16 }
    struct Contorno { var pontos: [(x: Int, y: Int, z: Int)]; var regiao: UInt16 }

    func alturaDoCanto(_ cf: Compacto, _ i: Int, _ d: Int) -> Int {
        var h = cf.y[i]
        let dp = (d + 1) & 3
        let a = cf.con(i, d)
        if a >= 0 {
            h = Swift.max(h, cf.y[a])
            let aa = cf.con(a, dp)
            if aa >= 0 { h = Swift.max(h, cf.y[aa]) }
        }
        let b = cf.con(i, dp)
        if b >= 0 {
            h = Swift.max(h, cf.y[b])
            let bb = cf.con(b, d)
            if bb >= 0 { h = Swift.max(h, cf.y[bb]) }
        }
        return Int(h)
    }

    func construirContornos(_ cf: Compacto) -> [Contorno] {
        let n = cf.y.count
        var bordas = [UInt8](repeating: 0, count: n)
        var celula = [(Int, Int)](repeating: (0, 0), count: n)
        for z in 0..<cf.h {
            for x in 0..<cf.w {
                let c = x + z * cf.w
                for i in Int(cf.inicio[c])..<(Int(cf.inicio[c]) + Int(cf.quantos[c])) {
                    celula[i] = (x, z)
                    guard cf.regiao[i] != 0 else { continue }
                    var b: UInt8 = 0
                    for d in 0..<4 {
                        let k = cf.con(i, d)
                        let r: UInt16 = k >= 0 ? cf.regiao[k] : 0
                        if r != cf.regiao[i] { b |= 1 << UInt8(d) }
                    }
                    bordas[i] = b
                }
            }
        }
        var contornos: [Contorno] = []
        for i0 in 0..<n where bordas[i0] != 0 && cf.regiao[i0] != 0 {
            var brutos: [PontoBruto] = []
            var i = i0
            var (x, z) = celula[i0]
            var d = 0
            while bordas[i] & (1 << UInt8(d)) == 0 { d += 1 }
            let dInicio = d
            var passos = 0
            repeat {
                if bordas[i] & (1 << UInt8(d)) != 0 {
                    var px = x, pz = z
                    let py = alturaDoCanto(cf, i, d)
                    switch d {
                    case 0: pz += 1
                    case 1: px += 1; pz += 1
                    case 2: px += 1
                    default: break
                    }
                    let k = cf.con(i, d)
                    brutos.append(PontoBruto(x: px, y: py, z: pz, r: k >= 0 ? cf.regiao[k] : 0))
                    bordas[i] &= ~(1 << UInt8(d))
                    d = (d + 1) & 3
                } else {
                    let k = cf.con(i, d)
                    if k < 0 { break }
                    x += Self.dx[d]; z += Self.dz[d]
                    i = k
                    d = (d + 3) & 3
                }
                passos += 1
            } while !(i == i0 && d == dInicio) && passos < 1 << 22
            let simples = simplificar(brutos)
            if simples.count >= 3 { contornos.append(Contorno(pontos: simples, regiao: cf.regiao[i0])) }
        }
        return contornos
    }

    func simplificar(_ p: [PontoBruto]) -> [(x: Int, y: Int, z: Int)] {
        let pn = p.count
        guard pn >= 3 else { return [] }
        var s: [Int] = []     // índices nos brutos
        let temConexoes = p.contains { $0.r != 0 }
        if temConexoes {
            for i in 0..<pn where p[i].r != p[(i + 1) % pn].r { s.append(i) }
        }
        if s.isEmpty {
            var ll = 0, ur = 0
            for i in 0..<pn {
                if p[i].x < p[ll].x || (p[i].x == p[ll].x && p[i].z < p[ll].z) { ll = i }
                if p[i].x > p[ur].x || (p[i].x == p[ur].x && p[i].z > p[ur].z) { ur = i }
            }
            s = ll == ur ? [ll] : [ll, ur]
        }
        func distSeg(_ q: PontoBruto, _ a: PontoBruto, _ b: PontoBruto) -> Float {
            let px = Float(q.x - a.x), pz = Float(q.z - a.z)
            let qx = Float(b.x - a.x), qz = Float(b.z - a.z)
            let d = qx * qx + qz * qz
            var t = qx * px + qz * pz
            if d > 0 { t /= d }
            t = Swift.min(1, Swift.max(0, t))
            let ex = qx * t - px, ez = qz * t - pz
            return ex * ex + ez * ez
        }
        // pontos dos muros que se afastam mais que o erro máximo
        var i = 0
        while i < s.count {
            let ii = (i + 1) % s.count
            let ai = s[i], bi = s[ii]
            var a = p[ai], b = p[bi]
            var maxd: Float = 0, maxi = -1
            var ci: Int, inc: Int, fim: Int
            if b.x > a.x || (b.x == a.x && b.z > a.z) {
                inc = 1; ci = (ai + inc) % pn; fim = bi
            } else {
                inc = pn - 1; ci = (bi + inc) % pn; fim = ai
                swap(&a, &b)
            }
            if p[ci].r == 0 {
                while ci != fim {
                    let dd = distSeg(p[ci], a, b)
                    if dd > maxd { maxd = dd; maxi = ci }
                    ci = (ci + inc) % pn
                }
            }
            if maxi != -1, maxd > erroMax * erroMax {
                s.insert(maxi, at: i + 1)
            } else {
                i += 1
            }
        }
        // arestas de muro longas demais são partidas ao meio
        if arestaMax > 0 {
            i = 0
            while i < s.count && s.count < 4096 {
                let ii = (i + 1) % s.count
                let ai = s[i], bi = s[ii]
                let a = p[ai], b = p[bi]
                let muro = p[(ai + 1) % pn].r == 0
                if muro {
                    let ddx = b.x - a.x, ddz = b.z - a.z
                    if ddx * ddx + ddz * ddz > arestaMax * arestaMax {
                        let n = bi < ai ? bi + pn - ai : bi - ai
                        if n > 1 {
                            let ci = (b.x > a.x || (b.x == a.x && b.z > a.z)) ? (ai + n / 2) % pn : (ai + (n + 1) / 2) % pn
                            s.insert(ci, at: i + 1)
                            continue
                        }
                    }
                }
                i += 1
            }
        }
        var r: [(x: Int, y: Int, z: Int)] = []
        for k in s {
            let q = p[k]
            if let u = r.last, u.x == q.x, u.z == q.z { continue }
            r.append((q.x, q.y, q.z))
        }
        while r.count > 1, let u = r.last, u.x == r[0].x, u.z == r[0].z { r.removeLast() }
        return r
    }

    // MARK: polígonos

    static func area2(_ a: (Int, Int), _ b: (Int, Int), _ c: (Int, Int)) -> Int {
        (b.0 - a.0) * (c.1 - a.1) - (c.0 - a.0) * (b.1 - a.1)
    }

    /// triangula um polígono simples anti-horário em (x, z) por orelhas, cortando primeiro a diagonal mais curta
    static func triangular(_ pts: [(Int, Int)]) -> [(Int, Int, Int)] {
        var idx = Array(pts.indices)
        var tris: [(Int, Int, Int)] = []
        func dentro(_ p: (Int, Int), _ a: (Int, Int), _ b: (Int, Int), _ c: (Int, Int)) -> Bool {
            area2(a, b, p) >= 0 && area2(b, c, p) >= 0 && area2(c, a, p) >= 0
        }
        while idx.count > 3 {
            var melhor = -1, melhorD = Int.max
            for k in idx.indices {
                let ip = idx[(k + idx.count - 1) % idx.count], ic = idx[k], inx = idx[(k + 1) % idx.count]
                let a = pts[ip], b = pts[ic], c = pts[inx]
                guard area2(a, b, c) > 0 else { continue }
                var orelha = true
                for o in idx where o != ip && o != ic && o != inx {
                    let q = pts[o]
                    if (q == a) || (q == b) || (q == c) { continue }
                    if dentro(q, a, b, c) { orelha = false; break }
                }
                if orelha {
                    let dd = (c.0 - a.0) * (c.0 - a.0) + (c.1 - a.1) * (c.1 - a.1)
                    if dd < melhorD { melhorD = dd; melhor = k }
                }
            }
            if melhor < 0 {
                // contorno degenerado: tira um vértice colinear ou corta o primeiro canto convexo
                if let k = idx.indices.first(where: { k in
                    area2(pts[idx[(k + idx.count - 1) % idx.count]], pts[idx[k]], pts[idx[(k + 1) % idx.count]]) == 0 }) {
                    idx.remove(at: k)
                    continue
                }
                guard let k = idx.indices.first(where: { k in
                    area2(pts[idx[(k + idx.count - 1) % idx.count]], pts[idx[k]], pts[idx[(k + 1) % idx.count]]) > 0 }) else { break }
                melhor = k
            }
            let k = melhor
            tris.append((idx[(k + idx.count - 1) % idx.count], idx[k], idx[(k + 1) % idx.count]))
            idx.remove(at: k)
        }
        if idx.count == 3, area2(pts[idx[0]], pts[idx[1]], pts[idx[2]]) > 0 { tris.append((idx[0], idx[1], idx[2])) }
        return tris
    }

    func montarPoligonos(_ contornos: [Contorno], bmin: SIMD3<Float>) -> _RKNavPoligonos {
        var verts: [(x: Int, y: Int, z: Int)] = []
        var porXZ: [Int: [Int]] = [:]
        func chave(_ x: Int, _ z: Int) -> Int { (x << 24) ^ z }
        func soldar(_ v: (x: Int, y: Int, z: Int)) -> Int {
            let k = chave(v.x, v.z)
            if let l = porXZ[k] {
                for j in l where verts[j].x == v.x && verts[j].z == v.z && abs(verts[j].y - v.y) <= 2 { return j }
            }
            verts.append(v)
            porXZ[k, default: []].append(verts.count - 1)
            return verts.count - 1
        }
        var polis: [[Int]] = []
        for c in contornos {
            var pts = c.pontos
            // anti-horário em (x, z) para a triangulação
            var a2 = 0
            for i in pts.indices { let j = (i + 1) % pts.count; a2 += pts[i].x * pts[j].z - pts[j].x * pts[i].z }
            if a2 == 0 { continue }
            if a2 < 0 { pts.reverse() }
            let plano = pts.map { ($0.x, $0.z) }
            let ids = pts.map { soldar($0) }
            var locais: [[Int]] = []
            for t in Self.triangular(plano) {
                let tri = [ids[t.0], ids[t.1], ids[t.2]]
                if Set(tri).count == 3 { locais.append(tri) }
            }
            fundir(&locais, verts.map { ($0.x, $0.z) })
            polis.append(contentsOf: locais)
        }
        var r = _RKNavPoligonos()
        // vértices só dos polígonos que ficaram, na ordem do macOS (horário em (x, z) visto de cima)
        var novo = [Int](repeating: -1, count: verts.count)
        for p in polis {
            var q: [Int] = []
            for v in p.reversed() {
                if novo[v] < 0 {
                    novo[v] = r.vertices.count
                    let u = verts[v]
                    r.vertices.append(SIMD3<Float>(bmin.x + Float(u.x) * cs, bmin.y + Float(u.y) * ch, bmin.z + Float(u.z) * cs))
                }
                q.append(novo[v])
            }
            r.poligonos.append(q)
        }
        return r
    }

    /// junta triângulos vizinhos em polígonos convexos de até vertsPorPoligono vértices, pela aresta comum mais longa
    func fundir(_ polis: inout [[Int]], _ xz: [(Int, Int)]) {
        guard vertsPorPoligono > 3 else { return }
        while true {
            var melhor = (valor: -1, a: -1, b: -1, ea: -1, eb: -1)
            for a in polis.indices {
                for b in (a + 1)..<polis.count {
                    let pa = polis[a], pb = polis[b]
                    guard pa.count + pb.count - 2 <= vertsPorPoligono else { continue }
                    var ea = -1, eb = -1
                    procura: for i in pa.indices {
                        let v0 = pa[i], v1 = pa[(i + 1) % pa.count]
                        for j in pb.indices where pb[j] == v1 && pb[(j + 1) % pb.count] == v0 { ea = i; eb = j; break procura }
                    }
                    guard ea >= 0 else { continue }
                    let na = pa.count, nb = pb.count
                    // convexidade nas duas junções
                    let j1 = Self.area2(xz[pa[(ea + na - 1) % na]], xz[pa[ea]], xz[pb[(eb + 2) % nb]])
                    let j2 = Self.area2(xz[pb[(eb + nb - 1) % nb]], xz[pa[(ea + 1) % na]], xz[pa[(ea + 2) % na]])
                    guard j1 > 0, j2 > 0 else { continue }
                    let v0 = xz[pa[ea]], v1 = xz[pa[(ea + 1) % na]]
                    let valor = (v1.0 - v0.0) * (v1.0 - v0.0) + (v1.1 - v0.1) * (v1.1 - v0.1)
                    if valor > melhor.valor { melhor = (valor, a, b, ea, eb) }
                }
            }
            guard melhor.valor >= 0 else { return }
            let pa = polis[melhor.a], pb = polis[melhor.b]
            var m: [Int] = []
            for k in 0..<pa.count { m.append(pa[(melhor.ea + 1 + k) % pa.count]) }
            for k in 0..<(pb.count - 2) { m.append(pb[(melhor.eb + 2 + k) % pb.count]) }
            polis[melhor.a] = m
            polis.remove(at: melhor.b)
        }
    }

    // MARK: malha de detalhe

    /// os vértices de cada polígono uma célula acima (o detalhe fica sobre o piso) e o leque do polígono convexo
    static func detalhe(_ r0: _RKNavPoligonos, ch: Float) -> _RKNavPoligonos {
        var r = r0
        r.detalheVertices = []
        r.detalheTriangulos = []
        r.detalheBase = []
        for p in r.poligonos {
            r.detalheBase.append(r.detalheVertices.count)
            for v in p { r.detalheVertices.append(r.vertices[v] + SIMD3<Float>(0, ch, 0)) }
            var t: [Int] = []
            if p.count >= 3 {
                for k in 1..<(p.count - 1) { t += [0, k, k + 1] }
            }
            r.detalheTriangulos.append(t)
        }
        return r
    }
}

// MARK: - busca de caminho

internal struct _RKNavBusca {
    struct Ligacao { var poligono: Int; var conexao: Int; var deInicio: Bool }

    let vertices: [SIMD3<Float>]
    /// polígonos anti-horários em (x, z) (internos à busca)
    let poligonos: [[Int]]
    let vizinhos: [[(poligono: Int, a: Int, b: Int)]]
    let conexoes: [NavigationMeshResource.OffMeshConnection]
    let areas: [UInt8]
    let bandeiras: [UInt64]

    init(vertices: [SIMD3<Float>], poligonos ps: [[Int]], conexoes: [NavigationMeshResource.OffMeshConnection],
         areas: [NavigationMeshResource.Area], bandeiras: [[NavigationMeshResource.Flag]]) {
        self.vertices = vertices
        var polis: [[Int]] = []
        for p in ps {
            var a2: Float = 0
            for i in p.indices {
                let u = vertices[p[i]], v = vertices[p[(i + 1) % p.count]]
                a2 += u.x * v.z - v.x * u.z
            }
            polis.append(a2 < 0 ? p.reversed() : p)
        }
        poligonos = polis
        var arestas: [Int64: [(Int, Int, Int)]] = [:]
        for (k, p) in polis.enumerated() {
            for i in p.indices {
                let a = p[i], b = p[(i + 1) % p.count]
                let ch = Int64(Swift.min(a, b)) << 32 | Int64(Swift.max(a, b))
                arestas[ch, default: []].append((k, a, b))
            }
        }
        var viz = [[(poligono: Int, a: Int, b: Int)]](repeating: [], count: polis.count)
        for (_, l) in arestas where l.count >= 2 {
            for x in l { for y in l where y.0 != x.0 { viz[x.0].append((y.0, x.1, x.2)) } }
        }
        vizinhos = viz
        self.conexoes = conexoes
        self.areas = areas.map { $0.rawValue }
        self.bandeiras = bandeiras.map { l in l.reduce(UInt64(0)) { $1.rawValue < 64 ? $0 | (1 << UInt64($1.rawValue)) : $0 } }
    }

    func passavel(_ indice: Int, _ f: NavigationComponent.Filter?) -> Bool {
        let b = indice < bandeiras.count ? bandeiras[indice] : 1 << 15
        let incluir = f.map { $0.includeFlags.rawValue == 0 ? UInt64.max : $0.includeFlags.rawValue } ?? UInt64.max
        let ignorar = f?.ignoreFlags.rawValue ?? 0
        return b & incluir != 0 && b & ignorar == 0
    }

    func custo(_ indice: Int, _ f: NavigationComponent.Filter?) -> Float {
        let a = indice < areas.count ? areas[indice] : 0
        guard let f = f, let c = f.areaCosts[NavigationMeshResource.Area(a)] else { return 1 }
        return Swift.max(0, c)
    }

    // geometria no plano (x, z)
    static func cruz(_ o: SIMD3<Float>, _ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float {
        (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x)
    }

    func contem(_ k: Int, _ p: SIMD3<Float>) -> Bool {
        let pol = poligonos[k]
        for i in pol.indices where Self.cruz(vertices[pol[i]], vertices[pol[(i + 1) % pol.count]], p) < -1e-6 { return false }
        return true
    }

    /// altura do polígono em (x, z) pelo leque de triângulos
    func altura(_ k: Int, _ p: SIMD3<Float>) -> Float {
        let pol = poligonos[k]
        let a = vertices[pol[0]]
        for i in 1..<(pol.count - 1) {
            let b = vertices[pol[i]], c = vertices[pol[i + 1]]
            let d = Self.cruz(a, b, c)
            guard abs(d) > 1e-12 else { continue }
            let u = Self.cruz(p, b, c) / d, v = Self.cruz(a, p, c) / d, w = 1 - u - v
            if u >= -1e-4, v >= -1e-4, w >= -1e-4 { return u * a.y + v * b.y + w * c.y }
        }
        return pol.reduce(Float(0)) { $0 + vertices[$1].y } / Float(pol.count)
    }

    func pontoMaisProximo(_ k: Int, _ p: SIMD3<Float>) -> SIMD3<Float> {
        if contem(k, p) { return SIMD3<Float>(p.x, altura(k, p), p.z) }
        let pol = poligonos[k]
        var melhor = vertices[pol[0]], melhorD = Float.infinity
        for i in pol.indices {
            let a = vertices[pol[i]], b = vertices[pol[(i + 1) % pol.count]]
            let ab = b - a
            let l = simd_length_squared(ab)
            let t = l > 0 ? Swift.min(1, Swift.max(0, simd_dot(p - a, ab) / l)) : 0
            let q = a + ab * t
            let d = simd_distance_squared(q, p)
            if d < melhorD { melhorD = d; melhor = q }
        }
        return melhor
    }

    /// polígono passável mais próximo dentro da caixa de busca (meia-extensão 2 × 4 × 2, como nas ferramentas de navegação)
    func localizar(_ p: SIMD3<Float>, _ f: NavigationComponent.Filter?, extensao: SIMD3<Float> = SIMD3<Float>(2, 4, 2)) -> (Int, SIMD3<Float>)? {
        var melhor: (Int, SIMD3<Float>)? = nil
        var melhorD = Float.infinity
        for k in poligonos.indices where passavel(k, f) {
            let q = pontoMaisProximo(k, p)
            let d = q - p
            guard abs(d.x) <= extensao.x, abs(d.y) <= extensao.y, abs(d.z) <= extensao.z else { continue }
            let dd = contem(k, p) ? d.y * d.y : simd_length_squared(d)
            if dd < melhorD { melhorD = dd; melhor = (k, q) }
        }
        return melhor
    }

    enum Passo { case portal(esquerda: SIMD3<Float>, direita: SIMD3<Float>); case conexao(Int, inicio: SIMD3<Float>, fim: SIMD3<Float>) }

    /// A* sobre os polígonos; devolve os nós do caminho já esticado
    func caminho(de origem: SIMD3<Float>, para destino: SIMD3<Float>, filtro f: NavigationComponent.Filter?) -> [NavigationMeshResource.PathNode]? {
        guard let (pi, p0) = localizar(origem, f), let (pf, p1) = localizar(destino, f) else { return nil }
        let np = poligonos.count
        // ligações das conexões fora da malha: polígono de saída → (conexão, polígono de chegada)
        var saidas = [[(conexao: Int, para: Int, de: SIMD3<Float>, ate: SIMD3<Float>)]](repeating: [], count: np)
        for (c, cx) in conexoes.enumerated() where passavel(np + c, f) {
            let ext = SIMD3<Float>(Swift.max(cx.radius, 0.01), 4, Swift.max(cx.radius, 0.01))
            guard let (a, qa) = localizar(cx.startPoint, f, extensao: ext), let (b, qb) = localizar(cx.endPoint, f, extensao: ext) else { continue }
            saidas[a].append((c, b, qa, qb))
            if cx.isBidirectional { saidas[b].append((c, a, qb, qa)) }
        }
        let minCusto = Swift.max(1e-3, (f?.areaCosts.values.min()).map { Swift.min($0, 1) } ?? 1)
        var g = [Float](repeating: .infinity, count: np)
        var pos = [SIMD3<Float>](repeating: .zero, count: np)
        var veio = [(de: Int, passo: Passo?)](repeating: (-1, nil), count: np)
        var fechado = [Bool](repeating: false, count: np)
        g[pi] = 0; pos[pi] = p0
        var aberto: [(f: Float, k: Int)] = [(simd_distance(p0, p1) * minCusto, pi)]
        while !aberto.isEmpty {
            var mi = 0
            for i in aberto.indices where aberto[i].f < aberto[mi].f { mi = i }
            let atual = aberto.remove(at: mi).k
            if fechado[atual] { continue }
            fechado[atual] = true
            if atual == pf { break }
            let custoAqui = custo(atual, f)
            func relaxar(_ k: Int, _ chegada: SIMD3<Float>, _ c: Float, _ passo: Passo) {
                guard !fechado[k], passavel(k, f) else { return }
                let ng = g[atual] + c
                if ng < g[k] {
                    g[k] = ng; pos[k] = chegada; veio[k] = (atual, passo)
                    aberto.append((ng + simd_distance(chegada, p1) * minCusto, k))
                }
            }
            for v in vizinhos[atual] {
                let a = vertices[v.a], b = vertices[v.b]
                let meio = (a + b) * 0.5
                // na aresta a→b de um polígono anti-horário, quem atravessa tem b à esquerda e a à direita
                relaxar(v.poligono, meio, simd_distance(pos[atual], meio) * custoAqui, .portal(esquerda: b, direita: a))
            }
            for s in saidas[atual] {
                let c = simd_distance(pos[atual], s.de) * custoAqui + simd_distance(s.de, s.ate) * custo(np + s.conexao, f)
                relaxar(s.para, s.ate, c, .conexao(s.conexao, inicio: s.de, fim: s.ate))
            }
        }
        guard fechado[pf] else { return nil }
        var passos: [Passo] = []
        var k = pf
        while k != pi {
            guard let p = veio[k].passo else { return nil }
            passos.append(p)
            k = veio[k].de
        }
        passos.reverse()
        // funil por trechos, separados pelas conexões fora da malha
        var nos: [NavigationMeshResource.PathNode] = []
        var inicio = p0
        var portais: [(SIMD3<Float>, SIMD3<Float>)] = []
        func fecharTrecho(_ fim: SIMD3<Float>) {
            var ps = [(inicio, inicio)] + portais + [(fim, fim)]
            if ps.count < 2 { ps.append((fim, fim)) }
            for p in Self.funil(ps) {
                if let u = nos.last, simd_distance(u.position, p) < 1e-5 { continue }
                nos.append(NavigationMeshResource.PathNode(position: p))
            }
            portais = []
        }
        for p in passos {
            switch p {
            case .portal(let e, let d): portais.append((e, d))
            case .conexao(let c, let a, let b):
                fecharTrecho(a)
                let rotulo = conexoes[c].label
                if let u = nos.last, simd_distance(u.position, a) < 1e-5 { nos.removeLast() }
                nos.append(NavigationMeshResource.PathNode(position: a, category: .offMeshConnection, label: rotulo))
                nos.append(NavigationMeshResource.PathNode(position: b, category: .offMeshConnection, label: rotulo))
                inicio = b
            }
        }
        fecharTrecho(p1)
        return nos
    }

    /// funil simples (string pulling) em (x, z); portais como (esquerda, direita) olhando no sentido do caminho
    static func funil(_ portais: [(SIMD3<Float>, SIMD3<Float>)]) -> [SIMD3<Float>] {
        guard let primeiro = portais.first else { return [] }
        var r = [primeiro.0]
        var apice = primeiro.0, esq = primeiro.0, dir = primeiro.1
        var iApice = 0, iEsq = 0, iDir = 0
        var i = 1
        func cruz(_ o: SIMD3<Float>, _ a: SIMD3<Float>, _ b: SIMD3<Float>) -> Float {
            // > 0 quando b está à esquerda de o→a (x para a direita, z para cima)
            (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x)
        }
        var guarda = 0
        while i < portais.count && guarda < portais.count * portais.count + 16 {
            guarda += 1
            let (pe, pd) = portais[i]
            // aperta o lado direito
            if cruz(apice, dir, pd) >= 0 {
                if simd_distance(apice, dir) < 1e-6 || cruz(apice, esq, pd) < 0 {
                    dir = pd; iDir = i
                } else {
                    r.append(esq); apice = esq; iApice = iEsq
                    esq = apice; dir = apice; iEsq = iApice; iDir = iApice
                    i = iApice + 1
                    continue
                }
            }
            // aperta o lado esquerdo
            if cruz(apice, esq, pe) <= 0 {
                if simd_distance(apice, esq) < 1e-6 || cruz(apice, dir, pe) > 0 {
                    esq = pe; iEsq = i
                } else {
                    r.append(dir); apice = dir; iApice = iDir
                    esq = apice; dir = apice; iEsq = iApice; iDir = iApice
                    i = iApice + 1
                    continue
                }
            }
            i += 1
        }
        if let u = portais.last?.0, r.last.map({ simd_distance($0, u) > 1e-6 }) ?? true { r.append(u) }
        return r
    }
}

// mOS — teste do runtime Swift real (tools/build-libswift-real.sh) num Mach-O compilado pelo swiftc da Apple, como
// um app: cada caso usa uma dylib de /usr/lib/swift (Core, Darwin e _DarwinFoundation*, Dispatch, _Concurrency,
// simd, Runtime, Synchronization) pela ABI pública. O "teste" do sistema (userland/teste.c) o roda no autoteste e
// espera código de saída 0. Cada linha sai como "swiftrt: ok ..." ou "swiftrt: FALHA ...".
//
//   xcrun swiftc -target x86_64-apple-macos26 -O userland/tests-swiftrt/main.swift -o swiftrtteste

import Darwin
import Dispatch
import simd
import Runtime
import os

var falhas = 0
func confere(_ cond: Bool, _ nome: String) {
    if cond {
        print("swiftrt: ok \(nome)")
    } else {
        print("swiftrt: FALHA \(nome)")
        falhas += 1
    }
}

// MARK: - Core
let dic = Dictionary(uniqueKeysWithValues: (0..<200).map { ("k\($0)", $0 * $0) })
confere(dic["k17"] == 289 && dic.count == 200, "Dictionary com 200 chaves String")
let texto = "Olá, mundo — ação"
confere(texto.count == 17 && texto.uppercased() == "OLÁ, MUNDO — AÇÃO", "String Unicode: count e uppercased")
confere([5, 3, 9, 1].sorted() == [1, 3, 5, 9] && (1...10).reduce(0, +) == 55, "sort e reduce")
confere(String(describing: Optional(3)) == "Optional(3)" && "\(3.5)" == "3.5", "descrição e interpolação")

protocol Forma { var area: Double { get } }
struct Quadrado: Forma { var lado: Double; var area: Double { lado * lado } }
struct Circulo: Forma { var raio: Double; var area: Double { Double.pi * raio * raio } }
let formas: [any Forma] = [Quadrado(lado: 2), Circulo(raio: 1)]
confere(abs(formas.map(\.area).reduce(0, +) - (4 + Double.pi)) < 1e-9, "existenciais e key path")
confere((formas[0] as? Quadrado)?.lado == 2 && !(formas[1] is Quadrado), "casts dinâmicos")

enum Erro: Error { case ruim(Int) }
func lanca(_ n: Int) throws -> Int { if n > 2 { throw Erro.ruim(n) }; return n }
do { _ = try lanca(5); confere(false, "throw") } catch Erro.ruim(let n) { confere(n == 5, "throw e catch com payload") } catch { confere(false, "throw") }

final class Contador { var n = 0; deinit { contadorMorto = true } }
var contadorMorto = false
do { let c = Contador(); c.n += 1; weak let w = c; confere(w?.n == 1, "referência weak viva") }
confere(contadorMorto, "deinit ao sair do escopo")

// MARK: - Darwin (_DarwinFoundation1/2/3)
errno = 0
let fdRuim = open("/nao/existe/mesmo", O_RDONLY)
confere(fdRuim == -1 && errno == ENOENT && POSIXErrorCode(rawValue: errno) == .ENOENT, "open falho: errno e POSIXErrorCode")
confere(getpid() > 0 && sqrt(16.0) == 4 && cos(Float(0)) == 1, "getpid e math (Double e Float)")
let caminho = "/tmp/swiftrt-\(getpid()).txt"
if let f = fopen(caminho, "w") {
    fputs("linha mOS\n", f)
    fclose(f)
}
var lido = [CChar](repeating: 0, count: 64)
if let f = fopen(caminho, "r") { _ = fgets(&lido, 64, f); fclose(f) }
confere(String(cString: lido) == "linha mOS\n", "fopen, fputs e fgets em /tmp")
unlink(caminho)
var ts = timespec()
clock_gettime(CLOCK_MONOTONIC, &ts)
confere(ts.tv_sec > 0 || ts.tv_nsec > 0, "clock_gettime")
confere(Duration(timespec(tv_sec: 2, tv_nsec: 500_000_000)) == .milliseconds(2500), "Duration de timespec")
let anterior = signal(SIGUSR2, SIG_IGN)
confere(unsafeBitCast(anterior, to: Int.self) != -1, "signal com SIG_IGN")

// MARK: - Dispatch
let grupo = DispatchGroup()
let conc = DispatchQueue(label: "swiftrt.conc", attributes: .concurrent)
let trava = DispatchQueue(label: "swiftrt.trava")
var soma = 0
for i in 1...100 {
    conc.async(group: grupo) { trava.sync { soma += i } }
}
confere(grupo.wait(timeout: .now() + 10) == .success && soma == 5050, "fila concorrente, grupo e fila serial")
let sem = DispatchSemaphore(value: 0)
var depois = false
DispatchQueue.global().asyncAfter(deadline: .now() + .milliseconds(20)) { depois = true; sem.signal() }
confere(sem.wait(timeout: .now() + 5) == .success && depois, "asyncAfter e semáforo")
let abc: [UInt8] = Array("abcdef".utf8), gh: [UInt8] = Array("gh".utf8)
var juntos = abc.withUnsafeBytes { DispatchData(bytes: $0) }
gh.withUnsafeBytes { juntos.append(DispatchData(bytes: $0)) }
confere(juntos.count == 8 && juntos[7] == UInt8(ascii: "h") && Array(juntos.prefix(3)) == [97, 98, 99], "DispatchData")
var vezes = 0
DispatchQueue.concurrentPerform(iterations: 8) { _ in trava.sync { vezes += 1 } }
confere(vezes == 8, "concurrentPerform")

// MARK: - _Concurrency
actor Banco {
    var saldo = 0
    func deposita(_ v: Int) { saldo += v }
}
func calcula() async -> Int {
    let banco = Banco()
    await withTaskGroup(of: Void.self) { g in
        for i in 1...50 { g.addTask { await banco.deposita(i) } }
    }
    return await banco.saldo
}
let semTask = DispatchSemaphore(value: 0)
var resultadoTask = 0
Task.detached { resultadoTask = await calcula(); semTask.signal() }
confere(semTask.wait(timeout: .now() + 10) == .success && resultadoTask == 1275, "Task, TaskGroup e actor")
let semSleep = DispatchSemaphore(value: 0)
var dormiu = false
Task { try? await Task.sleep(for: .milliseconds(10)); dormiu = true; semSleep.signal() }
confere(semSleep.wait(timeout: .now() + 5) == .success && dormiu, "Task.sleep")

// MARK: - simd
let v = SIMD4<Float>(1, 2, 3, 4)
confere(simd_dot(v, v) == 30 && simd_length(SIMD2<Double>(3, 4)) == 5, "simd: dot e length")
let m = simd_float2x2(diagonal: SIMD2(2, 3))
confere(m * SIMD2<Float>(1, 1) == SIMD2(2, 3) && simd_inverse(m)[0][0] == 0.5, "simd: matriz")

// MARK: - Runtime (backtrace)
if let bt = try? Backtrace.capture() {
    let n = Array(bt.frames).count
    confere(n > 1, "Backtrace.capture (\(n) quadros)")
} else {
    confere(false, "Backtrace.capture")
}

// MARK: - metadados por nome mangled (o que o AttributeGraph/Compute e o Mirror fazem)
typealias TipoPorNome = @convention(c) (UnsafePointer<CChar>, Int, UnsafeRawPointer?, UnsafeRawPointer?) -> UnsafeRawPointer?
let _mosTipoPorNome = unsafeBitCast(dlsym(UnsafeMutableRawPointer(bitPattern: -2), "swift_getTypeByMangledNameInContext"), to: TipoPorNome.self)
confere(_typeByName("Si") == Int.self && _typeByName("SS") == String.self, "_typeByName de substituições padrão (Si, SS)")
confere(_typeByName("SaySiG") == [Int].self, "_typeByName de genérico (SaySiG)")
let porNome = "Si".withCString { _mosTipoPorNome($0, 2, nil, nil) }
confere(porNome == unsafeBitCast(Int.self, to: UnsafeRawPointer.self), "swift_getTypeByMangledNameInContext(\"Si\", sem contexto)")

final class Reflexo { var a = 1; var b = "x"; var c: [Double] = [] }
struct ReflexoS<T> { var v: T; var n: Int }
let espelho = Mirror(reflecting: Reflexo())
confere(espelho.children.map { $0.label ?? "" } == ["a", "b", "c"] && String(describing: Reflexo.self) == "Reflexo",
        "Mirror de classe Swift (campos e nome)")
let espelhoS = Mirror(reflecting: ReflexoS(v: "s", n: 2))
confere(espelhoS.children.map { $0.label ?? "" } == ["v", "n"] && "\(ReflexoS<String>.self)" == "ReflexoS<String>",
        "Mirror de struct genérica (campos e nome)")

// MARK: - os (Logger e os_log: o app serializa o buffer inline, como no SDK; o _os_log_impl do mOS formata)
setenv("OS_ACTIVITY_DT_MODE", "YES", 1)   // como o Xcode: o log também ecoa no stderr (sai no serial da VM)
let registro = Logger(subsystem: "com.mos.teste", category: "swiftrt")
let numero = 42, rotulo = "mOS", real = 3.5
registro.notice("swiftrt-log inteiro \(numero) texto \(rotulo, privacy: .public) real \(real) hex \(UInt(numero), format: .hex)")
os_log("swiftrt-log legado %d", log: .default, type: .default, 7)
confere(true, "Logger e os_log sem queda (o texto sai no log do sistema)")

// formatos estendidos do OSLogMessage (macOS 11+): o especificador sai constante do código inline do app
let ligado = true, erro: Int32 = 2, bytes = 4096, pequeno: UInt8 = 9
var uuidBytes: (UInt64, UInt64) = (0x0123_4567_89ab_cdef, 0xfedc_ba98_7654_3210)
withUnsafeBytes(of: &uuidBytes) { u in
    registro.notice("swiftrt-log ext \(ligado) \(erro, format: .darwinErrno) \(bytes, format: .byteCount) \(pequeno) \(u.baseAddress!, bytes: 16, format: .uuid, privacy: .public)")
}
_checkFormatStringAndBuffer("x \(numero) \(rotulo, privacy: .public)") { fmt, buf in
    confere(fmt == "x %ld %{public}s" && buf.count == 2 + 10 + 10, "OSLogMessage: formato e buffer do layout @frozen do SDK")
}

// signposts: OSSignposter com intervalo e animação, e os_signpost(.animationBegin) com formato
let postes = OSSignposter(subsystem: "com.mos.teste", category: "swiftrt")
let idPoste = postes.makeSignpostID()
let estado = postes.beginInterval("intervalo", id: idPoste, "n=\(numero)")
postes.endInterval("intervalo", estado)
os_signpost(.animationBegin, log: .default, name: "animacao", "quadro %d", 3)
confere(true, "OSSignposter e os_signpost(.animationBegin) sem queda")

// trava do os com flags e precondition
let travaOS = OSAllocatedUnfairLock(initialState: 0)
travaOS.precondition(.notOwner)
let somaOS = travaOS.withLock(flags: .adaptiveSpin) { (v: inout Int) -> Int in v += 5; return v }
confere(somaOS == 5, "OSAllocatedUnfairLock.withLock(flags:) e precondition(.notOwner)")

// workgroup: um paralelo, join/leave, e um workloop ligado a ele
if let grupo = WorkGroupParallel(name: "swiftrt") {
    let ficha = grupo.join()
    grupo.leave(token: ficha)
    let laco = DispatchWorkloop(label: "swiftrt.workloop", osWorkgroup: grupo)
    let feito = DispatchSemaphore(value: 0)
    laco.async { feito.signal() }
    confere(feito.wait(timeout: .now() + 5) == .success && !grupo.isCancelled,
            "WorkGroupParallel, join/leave e DispatchWorkloop(osWorkgroup:)")
} else {
    confere(false, "WorkGroupParallel(name:) devolveu nil")
}

print("swiftrt: \(falhas == 0 ? "APROVADO" : "\(falhas) FALHA(S)")")
exit(falhas == 0 ? 0 : 1)

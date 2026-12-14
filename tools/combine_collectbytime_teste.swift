// Teste de host do Publishers.CollectByTime (userland/sdk/swift-objc/Combine/CollectByTime.swift) sobre o OpenCombine
// preparado pelo tools/build-swift-combine.sh, com um agendador de tempo virtual. Rodar (O = <MOS_SWIFT_BUILD>/objc):
//   H=.tools/openswiftui/deps/OpenCombine-0.14.0/Sources/COpenCombineHelpers; xcrun clang++ -O2 -std=c++17 -I $H/include -c $H/COpenCombineHelpers.cpp -o h.o
//   xcrun swiftc -O -module-name Combine -I $O/combine-helpers $(find $O/combine-src -name "*.swift") userland/sdk/swift-objc/Combine/*.swift tools/combine_collectbytime_teste.swift h.o -lc++ -o cbt && ./cbt
// teste de host: Publishers.CollectByTime com um agendador de tempo virtual
struct St: SchedulerTimeIntervalConvertible, Comparable, SignedNumeric, ExpressibleByIntegerLiteral {
  var v: Int; init(_ v: Int) { self.v = v }; init(integerLiteral x: Int) { v = x }; init?<T: BinaryInteger>(exactly x: T) { v = Int(x) }
  var magnitude: Int { abs(v) }
  static func seconds(_ s: Int) -> St { St(s) }; static func seconds(_ s: Double) -> St { St(Int(s)) }
  static func milliseconds(_ s: Int) -> St { St(s) }; static func microseconds(_ s: Int) -> St { St(s) }; static func nanoseconds(_ s: Int) -> St { St(s) }
  static func + (a: St, b: St) -> St { St(a.v + b.v) }; static func - (a: St, b: St) -> St { St(a.v - b.v) }
  static func * (a: St, b: St) -> St { St(a.v * b.v) }; static func *= (a: inout St, b: St) { a = a * b }
  static func < (a: St, b: St) -> Bool { a.v < b.v } }
struct VT: Strideable, Comparable { var t: Int
  func distance(to o: VT) -> St { St(o.t - t) }; func advanced(by n: St) -> VT { VT(t: t + n.v) }
  static func < (a: VT, b: VT) -> Bool { a.t < b.t } }
final class VS: Scheduler {
  typealias SchedulerTimeType = VT; typealias SchedulerOptions = Never
  var now = VT(t: 0); var minimumTolerance: St { 0 }
  var fila: [(VT, Int, () -> Void)] = []; var seq = 0
  func schedule(options: Never?, _ a: @escaping () -> Void) { a() }
  func schedule(after d: VT, tolerance: St, options: Never?, _ a: @escaping () -> Void) { seq += 1; fila.append((d, seq, a)) }
  func schedule(after d: VT, interval: St, tolerance: St, options: Never?, _ a: @escaping () -> Void) -> Cancellable {
    var vivo = true
    func arma(_ q: VT) { schedule(after: q, tolerance: 0, options: nil) { if vivo { a(); arma(q.advanced(by: interval)) } } }
    arma(d); return AnyCancellable { vivo = false } }
  func avanca(ate t: Int) { while let i = fila.indices.filter({ fila[$0].0.t <= t }).min(by: { (fila[$0].0.t, fila[$0].1) < (fila[$1].0.t, fila[$1].1) }) {
      let (q, _, a) = fila.remove(at: i); now = q; a() }; now = VT(t: t) }
}
var ok = 0, falhas = 0
func confere(_ c: Bool, _ n: String) { if c { ok += 1 } else { falhas += 1; print("FALHA:", n) } }
do { // byTime
  let s = VS(); let p = PassthroughSubject<Int, Never>(); var got: [[Int]] = []; var fim = false
  let c = p.collect(.byTime(s, 10)).sink(receiveCompletion: { _ in fim = true }, receiveValue: { got.append($0) })
  p.send(1); p.send(2); s.avanca(ate: 10); p.send(3); s.avanca(ate: 20); s.avanca(ate: 30); p.send(4); p.send(completion: .finished)
  confere(got == [[1,2],[3],[4]], "byTime \(got)"); confere(fim, "byTime fim"); _ = c }
do { // byTimeOrCount
  let s = VS(); let p = PassthroughSubject<Int, Never>(); var got: [[Int]] = []
  let c = p.collect(.byTimeOrCount(s, 10, 2)).sink { got.append($0) }
  p.send(1); p.send(2); p.send(3); s.avanca(ate: 10); p.send(4); p.send(5); p.send(6)
  confere(got == [[1,2],[3],[4,5]], "byTimeOrCount \(got)"); _ = c }
do { // falha descarta o guardado
  enum E: Error { case x }
  let s = VS(); let p = PassthroughSubject<Int, E>(); var got: [[Int]] = []; var falhou = false
  let c = p.collect(.byTime(s, 10)).sink(receiveCompletion: { if case .failure = $0 { falhou = true } }, receiveValue: { got.append($0) })
  p.send(1); p.send(completion: .failure(.x)); confere(got.isEmpty && falhou, "falha \(got)"); _ = c }
do { // cancel para o timer
  let s = VS(); let p = PassthroughSubject<Int, Never>(); var got: [[Int]] = []
  let c = p.collect(.byTime(s, 10)).sink { got.append($0) }
  p.send(1); c.cancel(); s.avanca(ate: 50); confere(got.isEmpty, "cancel \(got)") }
do { // demanda de baixo: 1 por vez
  let s = VS(); let p = PassthroughSubject<Int, Never>(); var got: [[Int]] = []; var sub: Subscription?
  p.collect(.byTimeOrCount(s, 100, 1)).subscribe(AnySubscriber(receiveSubscription: { sub = $0; $0.request(.max(1)) },
     receiveValue: { got.append($0); return .none }, receiveCompletion: nil))
  p.send(1); p.send(2); p.send(3); confere(got == [[1]], "demanda1 \(got)"); sub?.request(.max(2)); confere(got == [[1],[2],[3]], "demanda2 \(got)") }
print("collectbytime: \(ok)/\(ok + falhas)")

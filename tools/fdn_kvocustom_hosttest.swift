// Programa do tools/fdn_kvocustom_hosttest.sh: o mesmo cenário de NSKeyValueObservingCustomization duas vezes, com o
// protocolo da Apple (`apple`: Foundation.NSKeyValueObservingCustomization, KeyPaths registrados pelo observe(_:) da
// Apple) e com o do overlay do mOS (`mos`: o protocolo e a ponte de KVOCustomization.swift, KeyPaths registrados pelo
// _mosKVCPath). As notificações saem uma por linha; o script compara as duas saídas.
import Foundation

final class Obs: NSObject {
    var log: [String] = []
    override func observeValue(forKeyPath keyPath: String?, of object: Any?, change: [NSKeyValueChangeKey: Any]?,
                               context: UnsafeMutableRawPointer?) {
        let kind = (change?[.kindKey] as? NSNumber)?.intValue ?? -1
        let new = change?[.newKey].map { "\($0)" } ?? "-"
        let prior = (change?[.notificationIsPriorKey] as? NSNumber)?.boolValue == true ? " prior" : ""
        log.append("\(keyPath ?? "?") kind=\(kind) new=\(new)\(prior)")
    }
}

// @@PESSOAS@@

/// chaves observadas: as quatro primeiras passam por KeyPath Swift (registradas); nickUpper e age só por String
let bridged = ["fullName", "quiet", "initials", "loud", "deep"]
let plain = ["nickUpper", "age"]

func run<P: NSObject>(_ p: P, register: (String) -> Void) -> [String] {
    let obs = Obs()
    for k in bridged { register(k) }
    for k in bridged + plain { p.addObserver(obs, forKeyPath: k, options: [.new, .prior], context: nil) }
    p.setValue("C", forKey: "first")
    p.setValue("D", forKey: "last")
    p.setValue(5, forKey: "quiet")
    p.setValue("x", forKey: "nick")
    p.setValue(7, forKey: "age")
    p.setValue(9, forKey: "loud")
    p.setValue(3, forKey: "base")
    p.willChangeValue(forKey: "quiet")   // manual: notifica mesmo com o automático desligado
    p.didChangeValue(forKey: "quiet")
    for k in bridged + plain { p.removeObserver(obs, forKeyPath: k) }
    return obs.log
}

let mode = CommandLine.arguments.dropFirst().first ?? "mos"
var tokens: [NSKeyValueObservation] = []
let log: [String]
if mode == "apple" {
    let p = PersonA()
    log = run(p) { k in
        switch k {
        case "fullName": tokens.append(p.observe(\.fullName) { _, _ in })
        case "quiet": tokens.append(p.observe(\.quiet) { _, _ in })
        case "initials": tokens.append(p.observe(\.initials) { _, _ in })
        case "loud": tokens.append(p.observe(\.loud) { _, _ in })
        case "deep": tokens.append(p.observe(\.deep) { _, _ in })
        default: break
        }
    }
} else {
    let p = PersonM()
    log = run(p) { k in
        switch k {
        case "fullName": _ = _mosKVCPath(\PersonM.fullName)
        case "quiet": _ = _mosKVCPath(\PersonM.quiet)
        case "initials": _ = _mosKVCPath(\PersonM.initials)
        case "loud": _ = _mosKVCPath(\PersonM.loud)
        case "deep": _ = _mosKVCPath(\PersonM.deep)
        default: break
        }
    }
}
for l in log { print(l) }

// Casos do tools/duration_hosttest.sh: cada Duration passa pelo Duration.UnitsFormatStyle/TimeFormatStyle do macOS e pelo
// núcleo do overlay (_MOSDurFmt, em userland/sdk/swift-objc/Foundation/DurationFormat.swift) sobre a ICU do host.
import Foundation

let ds: [Duration] = [.seconds(3725), .seconds(0), .milliseconds(1500), .seconds(59.6), .seconds(-3725), .seconds(90061),
                      .seconds(7200), .milliseconds(123456), .seconds(604_800 + 3600), .microseconds(1500)]
typealias U = Duration.UnitsFormatStyle
let w: [(U.UnitWidth, Int)] = [(.wide, 0), (.abbreviated, 1), (.condensedAbbreviated, 2), (.narrow, 3)]
// en_US e fr_FR têm de bater; em pt_BR e de_DE a ICU do Homebrew e a do macOS trazem dados do CLDR diferentes
// ("5 s" x "5 seg", o estreito "2 Min." x "2min", a lista "und"), então lá as diferenças só são contadas
var ok = 0, bad = 0, info = 0
var estrito = true
func cmp(_ apple: String, _ mos: String, _ what: String) {
    // a ICU põe espaço estreito/sem quebra onde o macOS também põe; compara com os espaços normalizados
    let n = { (s: String) in s.replacingOccurrences(of: "\u{202F}", with: " ").replacingOccurrences(of: "\u{00A0}", with: " ") }
    if n(apple) == n(mos) { ok += 1 }
    else if !estrito { info += 1 }
    else { bad += 1; print("DIFERE \(what): macOS \(apple.debugDescription) mOS \(mos.debugDescription)") }
}
for l in ["en_US", "fr_FR", "pt_BR", "de_DE"] {
    let loc = Locale(identifier: l)
    estrito = l == "en_US" || l == "fr_FR"
    for d in ds {
        let (s, a) = d.components
        func units(_ allowed: [Int], _ width: Int, max: Int? = nil, zero: Int = 0, vlen: Int = 1, fmin: Int = 0, fmax: Int = 0) -> String {
            _MOSDurFmt.units(seconds: s, attoseconds: a, locale: l, allowed: allowed, width: width, maxCount: max,
                             zeroLength: zero, minValueLength: vlen, fracMin: fmin, fracMax: fmax,
                             rule: .toNearestOrEven, increment: nil)
        }
        for (aw, mw) in w {
            cmp(d.formatted(.units(allowed: [.hours, .minutes, .seconds], width: aw).locale(loc)), units([2, 3, 4], mw), "\(l) \(d) hms w\(mw)")
        }
        cmp(d.formatted(.units(allowed: [.days, .hours, .minutes, .seconds, .milliseconds], width: .abbreviated, maximumUnitCount: 2).locale(loc)),
            units([1, 2, 3, 4, 5], 1, max: 2), "\(l) \(d) max2")
        cmp(d.formatted(.units(allowed: [.weeks, .days, .hours], width: .wide).locale(loc)), units([0, 1, 2], 0), "\(l) \(d) wdh")
        cmp(d.formatted(.units(allowed: [.minutes, .seconds], width: .narrow, zeroValueUnits: .show(length: 2)).locale(loc)),
            units([3, 4], 3, zero: 2), "\(l) \(d) zero2")
        cmp(d.formatted(.units(allowed: [.seconds], width: .abbreviated, fractionalPart: .show(length: 2)).locale(loc)),
            units([4], 1, fmin: 2, fmax: 2), "\(l) \(d) frac2")
        cmp(d.formatted(.units(allowed: [.hours, .minutes], width: .wide, valueLength: 2).locale(loc)), units([2, 3], 0, vlen: 2), "\(l) \(d) vlen2")
        func time(_ k: Int, _ pad: Int, _ f: Int) -> String {
            _MOSDurFmt.time(seconds: s, attoseconds: a, locale: l, kind: k, pad: pad, fraction: f, rule: .toNearestOrEven, grouping: true)
        }
        cmp(d.formatted(.time(pattern: .hourMinuteSecond).locale(loc)), time(1, 1, 0), "\(l) \(d) hms")
        cmp(d.formatted(.time(pattern: .minuteSecond).locale(loc)), time(2, 1, 0), "\(l) \(d) ms")
        cmp(d.formatted(.time(pattern: .hourMinute).locale(loc)), time(0, 1, 0), "\(l) \(d) hm")
        cmp(d.formatted(.time(pattern: .hourMinuteSecond(padHourToLength: 2, fractionalSecondsLength: 2)).locale(loc)), time(1, 2, 2), "\(l) \(d) hms2")
        cmp(d.formatted(.time(pattern: .minuteSecond(padMinuteToLength: 3, fractionalSecondsLength: 1)).locale(loc)), time(2, 3, 1), "\(l) \(d) ms3")
    }
}
// fronteiras do DiscreteFormatStyle (segundos, ao mais próximo): 10 s → antes 9.5 s - 1 as, depois 10.5 s
estrito = true
let st = (1.0, FloatingPointRoundingRule.toNearestOrEven)
let apple = Duration.UnitsFormatStyle(allowedUnits: [.seconds], width: .wide)
for d: Duration in [.seconds(10), .seconds(10.2), .milliseconds(9700)] {
    cmp("\(apple.discreteInput(after: d)!)", "\(_MOSDurFmt.after(d, st)!)", "after \(d)")
    cmp("\(apple.discreteInput(before: d)!)", "\(_MOSDurFmt.before(d, st)!)", "before \(d)")
}
print("duration: \(ok) iguais, \(bad) diferentes (mais \(info) diferenças de dados do CLDR em pt_BR/de_DE)")

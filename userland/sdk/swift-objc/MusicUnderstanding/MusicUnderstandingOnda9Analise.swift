// mOS — MusicUnderstanding (onda 9): o MusicUnderstandingSession e a análise de áudio, toda na CPU e sem modelo.
// Assinaturas do MusicUnderstanding.swiftinterface do SDK; implementação própria:
//
// - loudness: ITU-R BS.1770-4 / EBU R128. Ponderação K (pré-filtro de prateleira e passa-altas de 2ª ordem, com os
//   coeficientes calculados para a taxa do áudio), momentânea (blocos de 400 ms, a cada 100 ms), curto prazo (3 s, a
//   cada 1 s), integrada com as portas absoluta (−70 LUFS) e relativa (−10 LU), e pico de amostra em dBFS. O tempo de
//   cada TimedValue é o começo do bloco; o da integrada é zero.
// - rhythm: envelope de ataques pelo fluxo espectral (STFT de 2048 pontos, salto de 512, Hann, a ~22 kHz),
//   andamento pela autocorrelação do envelope com peso log-gaussiano em torno de 120 BPM (faixa de 40 a 240), batidas
//   por programação dinâmica (Ellis, 2007) e compassos a cada 4 batidas, na fase de maior acento.
// - key: cromagrama da mesma STFT (55 Hz a 5 kHz) em janelas de 10 s, correlacionado com os perfis de Krumhansl e
//   Kessler (24 tonalidades); janelas seguidas com a mesma tonalidade viram um intervalo só.
// - pace: densidade de ataques (picos do envelope por segundo) em janelas de 5 s. A Apple não documenta a escala do
//   valor; aqui é eventos por segundo.
// - structure: novidade de Foote sobre a autossimilaridade de vetores de meio segundo (cromagrama e energia em 8
//   bandas), com núcleo de 8 s para as seções e de 2 s para os segmentos (um pico só conta acima de 40% do peso do
//   núcleo, para um trecho estável não virar fronteira); as frases são grupos de 4 compassos.
// - instrumentActivity: fica nil. Separar voz, bateria e baixo pede um modelo de separação de fontes, que o mOS não
//   tem; o resultado nil é o mesmo que a sessão dá para um tipo não pedido.

import AVFAudio
import AVFoundation
import CoreMedia
import Foundation
import Darwin

internal struct _MUUnchecked<T>: @unchecked Sendable { var value: T }

// ---------------------------------------------------------------- áudio decodificado

internal struct _MUAudio: Sendable {
    var sampleRate: Double
    var channels: [[Float]]
    var frames: Int { channels.first?.count ?? 0 }
}

internal func _muAppend(_ b: AVReadOnlyAudioPCMBuffer, to audio: inout _MUAudio?) {
    let f = b.format, n = b.frameLength, nch = Int(f.channelCount)
    guard n > 0, nch > 0 else { return }
    if audio == nil { audio = _MUAudio(sampleRate: f.sampleRate, channels: Array(repeating: [], count: nch)) }
    let have = audio!.channels.count
    b.withUnsafeAudioBufferList { abl in
        let off = MemoryLayout<AudioBufferList>.offset(of: \AudioBufferList.mBuffers) ?? 8
        let bufs = UnsafeBufferPointer(start: (UnsafeRawPointer(abl) + off).assumingMemoryBound(to: AudioBuffer.self),
                                       count: Int(abl.pointee.mNumberBuffers))
        for ch in 0..<have {
            let src = min(ch, nch - 1)
            let (bi, start, step) = f.isInterleaved ? (0, src, nch) : (min(src, bufs.count - 1), 0, 1)
            guard bi >= 0, bi < bufs.count, let p = bufs[bi].mData else { continue }
            var out = [Float](repeating: 0, count: n)
            switch f.commonFormat {
            case .pcmFormatFloat32:
                let q = p.assumingMemoryBound(to: Float.self)
                for i in 0..<n { out[i] = q[start + i * step] }
            case .pcmFormatFloat64:
                let q = p.assumingMemoryBound(to: Double.self)
                for i in 0..<n { out[i] = Float(q[start + i * step]) }
            case .pcmFormatInt16:
                let q = p.assumingMemoryBound(to: Int16.self)
                for i in 0..<n { out[i] = Float(q[start + i * step]) / 32768 }
            case .pcmFormatInt32:
                let q = p.assumingMemoryBound(to: Int32.self)
                for i in 0..<n { out[i] = Float(Double(q[start + i * step]) / 2147483648) }
            default:
                continue
            }
            audio!.channels[ch].append(contentsOf: out)
        }
    }
}

internal func _muTime(_ frame: Int, _ rate: Double) -> CMTime {
    let ts = Int32(max(1, min(Double(Int32.max), rate.rounded())))
    return CMTimeMake(Int64((Double(frame) * Double(ts) / rate).rounded()), ts)
}

internal func _muRange(_ a: Int, _ b: Int, _ rate: Double) -> CMTimeRange {
    let s = _muTime(a, rate)
    return CMTimeRangeMake(s, CMTimeSubtract(_muTime(b, rate), s))
}

// ---------------------------------------------------------------- loudness (BS.1770)

internal struct _MUBiquad {
    var b0, b1, b2, a1, a2: Double
    func run(_ x: [Float]) -> [Double] {
        var y = [Double](repeating: 0, count: x.count)
        var x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0
        for i in 0..<x.count {
            let xi = Double(x[i])
            let yi = b0 * xi + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
            x2 = x1; x1 = xi; y2 = y1; y1 = yi
            y[i] = yi
        }
        return y
    }
    func run(_ x: [Double]) -> [Double] {
        var y = [Double](repeating: 0, count: x.count)
        var x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0
        for i in 0..<x.count {
            let xi = x[i]
            let yi = b0 * xi + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
            x2 = x1; x1 = xi; y2 = y1; y1 = yi
            y[i] = yi
        }
        return y
    }
}

internal func _muKWeighting(_ fs: Double) -> (_MUBiquad, _MUBiquad) {
    // prateleira: G = +4 dB em ~1682 Hz; passa-altas: ~38 Hz (os parâmetros do BS.1770 a 48 kHz, levados a fs)
    let g = 3.999843853973347, q1 = 0.7071752369554196, f1 = 1681.974450955533
    let k1 = tan(Double.pi * f1 / fs), vh = pow(10, g / 20), vb = pow(vh, 0.4996667741545416)
    let d1 = 1 + k1 / q1 + k1 * k1
    let shelf = _MUBiquad(b0: (vh + vb * k1 / q1 + k1 * k1) / d1, b1: 2 * (k1 * k1 - vh) / d1,
                          b2: (vh - vb * k1 / q1 + k1 * k1) / d1, a1: 2 * (k1 * k1 - 1) / d1, a2: (1 - k1 / q1 + k1 * k1) / d1)
    let q2 = 0.5003270373238773, f2 = 38.13547087602444
    let k2 = tan(Double.pi * f2 / fs), d2 = 1 + k2 / q2 + k2 * k2
    let hp = _MUBiquad(b0: 1, b1: -2, b2: 1, a1: 2 * (k2 * k2 - 1) / d2, a2: (1 - k2 / q2 + k2 * k2) / d2)
    return (shelf, hp)
}

internal func _muLUFS(_ ms: Double) -> Float { ms > 0 ? Float(-0.691 + 10 * log10(ms)) : -Float.infinity }

internal func _muLoudness(_ audio: _MUAudio) -> LoudnessResult {
    let fs = audio.sampleRate, n = audio.frames
    let (shelf, hp) = _muKWeighting(fs)
    // energia ponderada somada dos canais (G = 1 para L, R e C; 1,41 para os surround de 5 canais ou mais)
    var sq = [Double](repeating: 0, count: n)
    var peak: Float = 0, peakAt = 0
    for (ci, ch) in audio.channels.enumerated() {
        let w = (audio.channels.count >= 5 && (ci == 4 || ci == 5)) ? 1.41 : 1.0
        if audio.channels.count >= 6 && ci == 3 { continue }   // LFE fica de fora
        let y = hp.run(shelf.run(ch))
        for i in 0..<n { sq[i] += w * y[i] * y[i] }
        for i in 0..<n where abs(ch[i]) > peak { peak = abs(ch[i]); peakAt = i }
    }
    // somas prefixadas para médias de janela
    var pre = [Double](repeating: 0, count: n + 1)
    for i in 0..<n { pre[i + 1] = pre[i] + sq[i] }
    func mean(_ a: Int, _ len: Int) -> Double {
        let b = min(n, a + len)
        return b > a ? (pre[b] - pre[a]) / Double(len) : 0
    }
    let b400 = Int((0.4 * fs).rounded()), hop100 = max(1, Int((0.1 * fs).rounded()))
    let b3 = Int((3 * fs).rounded()), hop1 = max(1, Int(fs.rounded()))
    var momentary: [MusicUnderstandingSession.TimedValue<Float>] = []
    var blocks: [Double] = []
    var a = 0
    while a + b400 <= n {
        let z = mean(a, b400)
        blocks.append(z)
        momentary.append(.init(time: _muTime(a, fs), value: _muLUFS(z)))
        a += hop100
    }
    if momentary.isEmpty, n > 0 {
        let z = mean(0, n)
        blocks.append(z)
        momentary.append(.init(time: _muTime(0, fs), value: _muLUFS(z)))
    }
    var shortTerm: [MusicUnderstandingSession.TimedValue<Float>] = []
    a = 0
    while a + b3 <= n {
        shortTerm.append(.init(time: _muTime(a, fs), value: _muLUFS(mean(a, b3))))
        a += hop1
    }
    if shortTerm.isEmpty, n > 0 { shortTerm.append(.init(time: _muTime(0, fs), value: _muLUFS(mean(0, n)))) }
    // integrada: porta absoluta, depois a relativa
    let abs70 = blocks.filter { Double(_muLUFS($0)) > -70 }
    var integrated = -Float.infinity
    if !abs70.isEmpty {
        let rel = Double(_muLUFS(abs70.reduce(0, +) / Double(abs70.count))) - 10
        let gated = abs70.filter { Double(_muLUFS($0)) > rel }
        if !gated.isEmpty { integrated = _muLUFS(gated.reduce(0, +) / Double(gated.count)) }
    }
    let peakDB: Float = peak > 0 ? 20 * log10(peak) : -Float.infinity
    return LoudnessResult(integrated: .init(time: CMTimeMake(0, Int32(max(1, fs.rounded()))), value: integrated),
                          momentary: momentary, shortTerm: shortTerm, peak: .init(time: _muTime(peakAt, fs), value: peakDB))
}

// ---------------------------------------------------------------- espectro

internal struct _MUFFT {
    let n: Int
    let cosT: [Double], sinT: [Double], rev: [Int], window: [Double]
    init(_ n: Int) {
        self.n = n
        var c = [Double](repeating: 0, count: n / 2), s = c
        for i in 0..<n / 2 { c[i] = cos(2 * Double.pi * Double(i) / Double(n)); s[i] = -sin(2 * Double.pi * Double(i) / Double(n)) }
        cosT = c; sinT = s
        var r = [Int](repeating: 0, count: n)
        var bits = 0
        while (1 << bits) < n { bits += 1 }
        for i in 0..<n {
            var x = i, y = 0
            for _ in 0..<bits { y = (y << 1) | (x & 1); x >>= 1 }
            r[i] = y
        }
        rev = r
        window = (0..<n).map { 0.5 - 0.5 * cos(2 * Double.pi * Double($0) / Double(n)) }
    }
    // magnitudes dos bins 0...n/2 de um quadro real
    func magnitudes(_ x: UnsafeBufferPointer<Float>) -> [Double] {
        var re = [Double](repeating: 0, count: n), im = re
        for i in 0..<n { re[rev[i]] = i < x.count ? Double(x[i]) * window[i] : 0 }
        var len = 2
        while len <= n {
            let half = len / 2, step = n / len
            var i = 0
            while i < n {
                for j in 0..<half {
                    let wr = cosT[j * step], wi = sinT[j * step]
                    let a = i + j, b = a + half
                    let tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr
                    re[b] = re[a] - tr; im[b] = im[a] - ti
                    re[a] += tr; im[a] += ti
                }
                i += len
            }
            len <<= 1
        }
        return (0...n / 2).map { (re[$0] * re[$0] + im[$0] * im[$0]).squareRoot() }
    }
}

internal struct _MUFeatures: Sendable {
    var rate: Double          // taxa de trabalho (~22 kHz)
    var hop: Int
    var size: Int
    var frames: Int           // quadros da STFT
    var envelope: [Double]    // fluxo espectral normalizado (ataques)
    var chroma: [[Double]]    // 12 classes por quadro
    var bands: [[Double]]     // log-energia em 8 bandas por quadro
    var fps: Double { rate / Double(hop) }
    // amostra (na taxa original) do centro do quadro t
    func sample(ofFrame t: Int, original: Double) -> Int {
        Int(((Double(t * hop + size / 2) / rate) * original).rounded())
    }
}

internal func _muFeatures(_ audio: _MUAudio) -> _MUFeatures {
    let n = audio.frames, nch = max(1, audio.channels.count)
    var mono = [Float](repeating: 0, count: n)
    for ch in audio.channels { for i in 0..<n { mono[i] += ch[i] / Float(nch) } }
    var rate = audio.sampleRate
    while rate >= 32000 {   // decimação por 2 com média de pares (passa-baixas simples)
        var d = [Float](repeating: 0, count: mono.count / 2)
        for i in 0..<d.count { d[i] = 0.5 * (mono[2 * i] + mono[2 * i + 1]) }
        mono = d
        rate /= 2
    }
    let size = 2048, hop = 512
    let fft = _MUFFT(size)
    let frames = mono.count >= size ? 1 + (mono.count - size) / hop : (mono.isEmpty ? 0 : 1)
    var flux = [Double](repeating: 0, count: frames)
    var chroma = [[Double]](repeating: [Double](repeating: 0, count: 12), count: frames)
    var bands = [[Double]](repeating: [Double](repeating: 0, count: 8), count: frames)
    // classe de altura e banda de cada bin
    let binHz = rate / Double(size)
    var pc = [Int](repeating: -1, count: size / 2 + 1), band = [Int](repeating: -1, count: size / 2 + 1)
    for k in 1...size / 2 {
        let f = Double(k) * binHz
        if f >= 55 && f <= 5000 { pc[k] = ((Int((12 * log2(f / 440)).rounded()) + 9) % 12 + 12) % 12 }
        if f >= 40 { band[k] = min(7, max(0, Int(log2(f / 40) * 8 / log2(min(rate / 2, 16000) / 40)))) }
    }
    var prev = [Double](repeating: 0, count: size / 2 + 1)
    mono.withUnsafeBufferPointer { buf in
        for t in 0..<frames {
            let a = t * hop
            let mag = fft.magnitudes(UnsafeBufferPointer(rebasing: buf[a..<min(buf.count, a + size)]))
            var fl = 0.0
            for k in 0..<mag.count {
                let l = log1p(1000 * mag[k])
                let d = l - prev[k]
                if d > 0 { fl += d }
                prev[k] = l
                if pc[k] >= 0 { chroma[t][pc[k]] += mag[k] }
                if band[k] >= 0 { bands[t][band[k]] += mag[k] * mag[k] }
            }
            flux[t] = t == 0 ? 0 : fl
            for b in 0..<8 { bands[t][b] = log1p(bands[t][b]) }
        }
    }
    // envelope: tira a média local (~0,5 s), retifica e normaliza pelo desvio
    let w = max(1, Int(0.25 * rate / Double(hop)))
    var env = [Double](repeating: 0, count: frames)
    var pre = [Double](repeating: 0, count: frames + 1)
    for i in 0..<frames { pre[i + 1] = pre[i] + flux[i] }
    for i in 0..<frames {
        let a = max(0, i - w), b = min(frames, i + w + 1)
        env[i] = max(0, flux[i] - (pre[b] - pre[a]) / Double(b - a))
    }
    let m = env.isEmpty ? 0 : env.reduce(0, +) / Double(env.count)
    let sd = env.isEmpty ? 0 : (env.map { ($0 - m) * ($0 - m) }.reduce(0, +) / Double(env.count)).squareRoot()
    if sd > 1e-9 { for i in 0..<frames { env[i] /= sd } } else { env = [Double](repeating: 0, count: frames) }
    return _MUFeatures(rate: rate, hop: hop, size: size, frames: frames, envelope: env, chroma: chroma, bands: bands)
}

// ---------------------------------------------------------------- ritmo

internal func _muRhythm(_ ft: _MUFeatures, _ audio: _MUAudio) -> RhythmResult {
    let env = ft.envelope, n = env.count, fps = ft.fps
    guard n > Int(4 * fps), env.contains(where: { $0 > 0 }) else { return RhythmResult(beats: [], bars: [], beatsPerMinute: nil) }
    // andamento: autocorrelação com peso log-gaussiano (centro 120 BPM, 1 oitava de desvio)
    let minLag = max(1, Int(60 * fps / 240)), maxLag = min(n - 1, Int(60 * fps / 40))
    guard maxLag > minLag else { return RhythmResult(beats: [], bars: [], beatsPerMinute: nil) }
    var ac = [Double](repeating: 0, count: maxLag + 2)
    for l in minLag...(maxLag + 1) where l < n {
        var s = 0.0
        for i in 0..<(n - l) { s += env[i] * env[i + l] }
        ac[l] = s / Double(n - l)
    }
    var best = minLag, bestScore = -Double.infinity
    for l in minLag...maxLag {
        let bpm = 60 * fps / Double(l)
        let w = exp(-0.5 * pow(log2(bpm / 120), 2))
        if ac[l] * w > bestScore { bestScore = ac[l] * w; best = l }
    }
    var lag = Double(best)
    if best > minLag && best < maxLag {   // interpolação parabólica
        let y0 = ac[best - 1], y1 = ac[best], y2 = ac[best + 1], den = y0 - 2 * y1 + y2
        if abs(den) > 1e-12 { lag += max(-0.5, min(0.5, 0.5 * (y0 - y2) / den)) }
    }
    guard bestScore > 0 else { return RhythmResult(beats: [], bars: [], beatsPerMinute: nil) }
    let bpm = 60 * fps / lag
    // batidas: programação dinâmica com penalidade (log(Δ/P))² (tightness 100)
    let period = lag
    var score = env, back = [Int](repeating: -1, count: n)
    let lo = Int((period / 2).rounded(.down)), hi = Int((2 * period).rounded(.up))
    for t in 0..<n {
        var bs = -Double.infinity, bp = -1
        let a = max(0, t - hi), b = t - max(1, lo)
        if b >= a {
            for p in a...b {
                let d = Double(t - p)
                let s = score[p] - 100 * pow(log(d / period), 2)
                if s > bs { bs = s; bp = p }
            }
        }
        if bp >= 0 && bs > 0 { score[t] = env[t] + bs; back[t] = bp }
    }
    var end = max(0, n - Int(period))
    for t in end..<n where score[t] > score[end] { end = t }
    var frames: [Int] = []
    var t = end
    while t >= 0 { frames.append(t); t = back[t] }
    frames.reverse()
    let sr = audio.sampleRate
    let beats = frames.map { _muTime(min(audio.frames, ft.sample(ofFrame: $0, original: sr)), sr) }
    // compassos de 4 tempos, na fase em que as batidas têm mais acento
    var phase = 0, phaseScore = -Double.infinity
    for ph in 0..<min(4, frames.count) {
        var s = 0.0
        var i = ph
        while i < frames.count { s += env[frames[i]]; i += 4 }
        if s > phaseScore { phaseScore = s; phase = ph }
    }
    var bars: [CMTime] = []
    var i = phase
    while i < beats.count { bars.append(beats[i]); i += 4 }
    return RhythmResult(beats: beats, bars: bars, beatsPerMinute: frames.count >= 4 ? Float(bpm) : nil)
}

// ---------------------------------------------------------------- tonalidade

internal let _muMajorProfile: [Double] = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]
internal let _muMinorProfile: [Double] = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]
internal let _muMajorNames: [KeyResult.Tonic] = [.c, .dFlat, .d, .eFlat, .e, .f, .fSharp, .g, .aFlat, .a, .bFlat, .b]
internal let _muMinorNames: [KeyResult.Tonic] = [.c, .cSharp, .d, .eFlat, .e, .f, .fSharp, .g, .gSharp, .a, .bFlat, .b]

internal func _muPearson(_ a: [Double], _ b: [Double]) -> Double {
    let ma = a.reduce(0, +) / Double(a.count), mb = b.reduce(0, +) / Double(b.count)
    var num = 0.0, da = 0.0, db = 0.0
    for i in 0..<a.count { num += (a[i] - ma) * (b[i] - mb); da += (a[i] - ma) * (a[i] - ma); db += (b[i] - mb) * (b[i] - mb) }
    return da > 0 && db > 0 ? num / (da * db).squareRoot() : 0
}

internal func _muKeyOf(_ chroma: [Double]) -> KeyResult.KeySignature? {
    guard chroma.reduce(0, +) > 1e-6 else { return nil }
    var best: KeyResult.KeySignature?, bs = -2.0
    for tonic in 0..<12 {
        let rot = (0..<12).map { chroma[(tonic + $0) % 12] }
        let ma = _muPearson(rot, _muMajorProfile), mi = _muPearson(rot, _muMinorProfile)
        if ma > bs { bs = ma; best = .init(tonic: _muMajorNames[tonic], mode: .major) }
        if mi > bs { bs = mi; best = .init(tonic: _muMinorNames[tonic], mode: .minor) }
    }
    return best
}

internal func _muKey(_ ft: _MUFeatures, _ audio: _MUAudio) -> KeyResult {
    let per = max(1, Int(10 * ft.fps)), sr = audio.sampleRate
    var out: [MusicUnderstandingSession.RangedValue<KeyResult.KeySignature>] = []
    var a = 0
    while a < ft.frames {
        var b = min(ft.frames, a + per)
        if ft.frames - b < per / 2 { b = ft.frames }
        var c = [Double](repeating: 0, count: 12)
        for t in a..<b { for k in 0..<12 { c[k] += ft.chroma[t][k] } }
        if let key = _muKeyOf(c) {
            let s0 = a == 0 ? 0 : ft.sample(ofFrame: a, original: sr) - Int(Double(ft.size / 2) / ft.rate * sr)
            let s1 = b == ft.frames ? audio.frames : ft.sample(ofFrame: b, original: sr) - Int(Double(ft.size / 2) / ft.rate * sr)
            if let last = out.last, last.value == key, CMTimeCompare(CMTimeRangeGetEnd(last.range), _muTime(s0, sr)) == 0 {
                out[out.count - 1] = .init(range: CMTimeRangeMake(last.range.start, CMTimeSubtract(_muTime(s1, sr), last.range.start)), value: key)
            } else {
                out.append(.init(range: _muRange(s0, s1, sr), value: key))
            }
        }
        a = b
    }
    return KeyResult(ranges: out)
}

// ---------------------------------------------------------------- andamento percebido (pace)

internal func _muOnsets(_ env: [Double]) -> [Int] {
    var out: [Int] = []
    guard env.count > 2 else { return out }
    for i in 1..<(env.count - 1) where env[i] > 1 && env[i] >= env[i - 1] && env[i] > env[i + 1] {
        if let l = out.last, i - l < 3 { if env[i] > env[l] { out[out.count - 1] = i }; continue }
        out.append(i)
    }
    return out
}

internal func _muPace(_ ft: _MUFeatures, _ audio: _MUAudio) -> PaceResult {
    let onsets = _muOnsets(ft.envelope), sr = audio.sampleRate
    let per = 5 * sr
    var ranges: [MusicUnderstandingSession.RangedValue<Double>] = []
    var a = 0.0
    let total = Double(audio.frames)
    while a < total {
        var b = min(total, a + per)
        if total - b < per / 2 { b = total }
        let cnt = onsets.filter { let s = Double(ft.sample(ofFrame: $0, original: sr)); return s >= a && s < b }.count
        let secs = (b - a) / sr
        ranges.append(.init(range: _muRange(Int(a), Int(b), sr), value: secs > 0 ? Double(cnt) / secs : 0))
        a = b
    }
    return PaceResult(ranges: ranges)
}

// ---------------------------------------------------------------- estrutura

internal func _muNoveltyBounds(_ feat: [[Double]], kernel k: Int) -> [Int] {
    let n = feat.count
    guard n > 2 * k, k > 0 else { return [] }
    func sim(_ i: Int, _ j: Int) -> Double {
        var d = 0.0, na = 0.0, nb = 0.0
        for x in 0..<feat[i].count { d += feat[i][x] * feat[j][x]; na += feat[i][x] * feat[i][x]; nb += feat[j][x] * feat[j][x] }
        return na > 0 && nb > 0 ? d / (na * nb).squareRoot() : 0
    }
    var nov = [Double](repeating: 0, count: n)
    let sigma = Double(k) / 2
    var total = 0.0   // peso do núcleo: a novidade de uma fronteira entre duas partes opostas
    for a in -k..<k { for b in -k..<k { total += exp(-(Double(a * a + b * b)) / (2 * sigma * sigma)) } }
    for i in k..<(n - k) {
        var s = 0.0
        for a in -k..<k {
            for b in -k..<k {
                let sign: Double = ((a < 0) == (b < 0)) ? 1 : -1
                let g = exp(-(Double(a * a + b * b)) / (2 * sigma * sigma))
                s += sign * g * sim(i + a, i + b)
            }
        }
        nov[i] = max(0, s)
    }
    let m = nov.reduce(0, +) / Double(n)
    let sd = (nov.map { ($0 - m) * ($0 - m) }.reduce(0, +) / Double(n)).squareRoot()
    var out: [Int] = []
    for i in k..<(n - k) where nov[i] > m + 0.5 * sd && nov[i] > 0.4 * total {
        var peak = true
        for j in max(0, i - k)...min(n - 1, i + k) where nov[j] > nov[i] { peak = false; break }
        if peak, out.last.map({ i - $0 >= k }) ?? true { out.append(i) }
    }
    return out
}

internal func _muStructure(_ ft: _MUFeatures, _ audio: _MUAudio, bars: [CMTime]) -> StructureResult {
    let sr = audio.sampleRate
    let per = max(1, Int(0.5 * ft.fps))
    var blocks: [[Double]] = []
    var a = 0
    while a < ft.frames {
        let b = min(ft.frames, a + per)
        var v = [Double](repeating: 0, count: 20)
        for t in a..<b {
            let cs = ft.chroma[t].reduce(0, +)
            for k in 0..<12 where cs > 0 { v[k] += ft.chroma[t][k] / cs }
            for k in 0..<8 { v[12 + k] += ft.bands[t][k] }
        }
        blocks.append(v.map { $0 / Double(b - a) })
        a = b
    }
    // z-score por dimensão, para a energia não dominar o cromagrama
    if !blocks.isEmpty {
        for d in 0..<20 {
            let m = blocks.map { $0[d] }.reduce(0, +) / Double(blocks.count)
            let sd = (blocks.map { ($0[d] - m) * ($0[d] - m) }.reduce(0, +) / Double(blocks.count)).squareRoot()
            for i in 0..<blocks.count { blocks[i][d] = sd > 1e-9 ? (blocks[i][d] - m) / sd : 0 }
        }
    }
    let blockSamples = Double(per * ft.hop) / ft.rate * sr
    func ranges(_ bounds: [Int]) -> [CMTimeRange] {
        guard audio.frames > 0 else { return [] }
        var cuts = [0] + bounds.map { min(audio.frames, Int(Double($0) * blockSamples)) } + [audio.frames]
        cuts = cuts.enumerated().filter { $0.offset == 0 || $0.element > cuts[$0.offset - 1] }.map(\.element)
        return zip(cuts, cuts.dropFirst()).map { _muRange($0, $1, sr) }
    }
    let sections = ranges(_muNoveltyBounds(blocks, kernel: 16))
    let segments = ranges(_muNoveltyBounds(blocks, kernel: 4))
    var phrases: [CMTimeRange] = []
    if bars.count >= 2 {
        var i = 0
        while i < bars.count {
            let end = i + 4 < bars.count ? bars[i + 4] : _muTime(audio.frames, sr)
            if CMTimeCompare(end, bars[i]) > 0 { phrases.append(CMTimeRangeMake(bars[i], CMTimeSubtract(end, bars[i]))) }
            i += 4
        }
    }
    return StructureResult(sections: sections, segments: segments, phrases: phrases)
}

// ---------------------------------------------------------------- sessão

public actor MusicUnderstandingSession: Sendable {
    private let _pull: @Sendable () async throws -> _MUAudio?
    private var _audio: _MUAudio?
    private var _features: _MUFeatures?
    private var _running = false
    private var _cancelled = false
    private let _loudStream: AsyncThrowingStream<LoudnessResult, any Error>
    private let _loudCont: AsyncThrowingStream<LoudnessResult, any Error>.Continuation


    nonisolated public var loudnessResults: some Sendable & AsyncSequence<LoudnessResult, any Error> { _loudStream }

    public init<Provider>(audioProvider: Provider) where Provider: AsyncSequence, Provider.Element == AVReadOnlyAudioPCMBuffer, Provider.Failure == Never {
        let box = _MUUnchecked(value: audioProvider)
        _pull = {
            var audio: _MUAudio?
            for await b in box.value { _muAppend(b, to: &audio) }
            return audio
        }
        (_loudStream, _loudCont) = AsyncThrowingStream<LoudnessResult, any Error>.makeStream()
    }

    public init(asset: any AVAsset & Sendable) async throws {
        guard asset.responds(to: Selector(("URL"))), let nsurl = asset.__mosMUURL else { throw MusicUnderstandingError.invalidAsset }
        let url = URL._unconditionallyBridgeFromObjectiveC(nsurl)
        let file: AVAudioFile
        do {
            file = try AVAudioFile(forReading: url._bridgeToObjectiveC(), commonFormat: .pcmFormatFloat32, interleaved: false)
        } catch {
            throw MusicUnderstandingError.invalidAsset
        }
        var audio: _MUAudio?
        while file.framePosition < file.length {
            let chunk = try file.read(frameCount: 1 << 16)
            if chunk.frameLength == 0 { break }
            _muAppend(chunk, to: &audio)
        }
        guard let decoded = audio, decoded.frames > 0 else { throw MusicUnderstandingError.invalidAsset }
        let fixed = _MUUnchecked(value: decoded)
        _pull = { fixed.value }
        (_loudStream, _loudCont) = AsyncThrowingStream<LoudnessResult, any Error>.makeStream()
    }

    deinit { _loudCont.finish() }

    private func _checkCancel() throws {
        if _cancelled || Task.isCancelled { throw CancellationError() }
    }

    @discardableResult
    public func analyze(for analysisTypes: Set<AnalysisType>) async throws -> MusicUnderstandingSession.SessionResult {
        guard !analysisTypes.isEmpty else { throw MusicUnderstandingError.emptyAnalysisSet }
        guard !_running else { throw MusicUnderstandingError.sessionInProgress }
        _running = true
        _cancelled = false
        defer { _running = false }
        if _audio == nil {
            guard let a = try await _pull(), a.frames > 0 else { throw MusicUnderstandingError.invalidAsset }
            _audio = a
        }
        try _checkCancel()
        let audio = _audio!
        var loudness: LoudnessResult?, rhythm: RhythmResult?, key: KeyResult?, pace: PaceResult?, structure: StructureResult?
        if analysisTypes.contains(.loudness) {
            let l = _muLoudness(audio)
            loudness = l
            _loudCont.yield(l)
            await Task.yield()
            try _checkCancel()
        }
        let needsSpectrum = analysisTypes.contains(.rhythm) || analysisTypes.contains(.key)
            || analysisTypes.contains(.pace) || analysisTypes.contains(.structure)
        if needsSpectrum {
            if _features == nil { _features = _muFeatures(audio) }
            await Task.yield()
            try _checkCancel()
            let ft = _features!
            if analysisTypes.contains(.rhythm) || analysisTypes.contains(.structure) {
                let r = _muRhythm(ft, audio)
                if analysisTypes.contains(.rhythm) { rhythm = r }
                if analysisTypes.contains(.structure) { structure = _muStructure(ft, audio, bars: r.bars) }
                await Task.yield()
                try _checkCancel()
            }
            if analysisTypes.contains(.key) { key = _muKey(ft, audio) }
            if analysisTypes.contains(.pace) { pace = _muPace(ft, audio) }
            try _checkCancel()
        }
        return SessionResult(instrumentActivity: nil, key: key, loudness: loudness, pace: pace, rhythm: rhythm, structure: structure)
    }

    @discardableResult
    public func analyze() async throws -> MusicUnderstandingSession.SessionResult {
        try await analyze(for: [.instrumentActivity, .loudness, .pace, .rhythm, .structure, .key])
    }

    public func cancel() async {
        _cancelled = true
    }
}

// mOS — DataDetection, onda 13: a análise do texto por trás de dataDetectorMatches. Sem o DataDetectorsCore da Apple
// (e com o NSDataDetector do libSystem reduzido a um padrão só, sem os detalhes semânticos), cada tipo de dado é
// reconhecido aqui, sobre os escalares Unicode do texto:
//   link         esquema://..., www.... e domínio.tld[/caminho] (vira https://)
//   e-mail       local@domínio.tld, com ou sem mailto:
//   telefone     7 a 15 dígitos com +, parênteses, espaço, hífen ou ponto; rótulo pela palavra antes (tel, cel...)
//   endereço     EUA (número e rua, cidade, UF e CEP de 5 ou 9 dígitos) e Brasil (logradouro, número, cidade - UF,
//                CEP 00000-000)
//   evento       datas (ISO, numéricas d/m/a ou m/d/a pela região, por extenso em inglês, português e espanhol,
//                relativas e dias da semana), horas (15:30, 3pm, 14h, meio-dia) e intervalos (3-5pm, das 9h às 17h)
//   dinheiro     símbolo ou código ISO antes ou depois do número, ou o nome da moeda por extenso
//   medida       número e unidade de comprimento, massa, temperatura, velocidade, volume e energia
//   voo          código IATA da companhia e 1 a 4 dígitos (companhia conhecida ou a palavra "voo/flight" antes)
//   rastreio     UPS (1Z e 16 caracteres), USPS (20 a 22 dígitos, com o dígito verificador), FedEx e DHL
//                (com o nome da transportadora antes)
//   pagamento    endereço UPI (nome@banco de um provedor UPI) em textos da Índia
// Quando dois achados se sobrepõem fica o mais longo (no empate, o de prioridade maior: link, e-mail, rastreio...).

import Foundation

struct _DDAnalisador {
    typealias Achado = DataDetector.Match
    typealias D = DataDetector.Match.SemanticDetails

    let u: [Unicode.Scalar]
    let idx: [String.Index]   // idx[i] = índice do escalar i; idx[u.count] = fim
    let u16: [Int]            // u16[i] = posição UTF-16 do escalar i
    let opcoes: DataDetector.Options
    let cal: Calendar
    let referencia: Date
    let regiao: String
    let idioma: String

    init<S: StringProtocol>(texto: S, opcoes: DataDetector.Options) {
        var u: [Unicode.Scalar] = []
        var idx: [String.Index] = []
        var u16: [Int] = []
        var p = 0
        let vis = texto.unicodeScalars
        var i = vis.startIndex
        while i < vis.endIndex {
            let s = vis[i]
            u.append(s); idx.append(i); u16.append(p)
            p += s.utf16.count
            i = vis.index(after: i)
        }
        idx.append(vis.endIndex); u16.append(p)
        self.u = u; self.idx = idx; self.u16 = u16
        self.opcoes = opcoes
        var c = Calendar(identifier: .gregorian)
        c.timeZone = opcoes.documentTimeZone ?? TimeZone.current
        self.cal = c
        self.referencia = opcoes.documentDate ?? Date()
        self.regiao = (opcoes.documentRegion?.identifier ?? Locale.current.region?.identifier ?? "").uppercased()
        self.idioma = (opcoes.documentLanguageCode?.identifier ?? Locale.current.language.languageCode?.identifier ?? "en").lowercased()
    }

    // ------------------------------------------------------------ candidatos e escolha

    struct Cand {
        var ini: Int, fim: Int
        var tipo: DataDetector.MatchType
        var prio: Int
        var estilo: Achado.HighlightStyle
        var det: D
    }

    func analisar(_ tipos: DataDetector.MatchType) -> [Achado] {
        if u.isEmpty || tipos.isEmpty { return [] }
        var c: [Cand] = []
        if tipos.contains(.link) { c += links() }
        if tipos.contains(.emailAddress) { c += emails() }
        if tipos.contains(.paymentIdentifier) { c += pagamentos() }
        if tipos.contains(.shipmentTrackingNumber) { c += rastreios() }
        if tipos.contains(.postalAddress) { c += enderecos() }
        if tipos.contains(.flightNumber) { c += voos() }
        if tipos.contains(.moneyAmount) { c += dinheiro() }
        if tipos.contains(.measurement) { c += medidas() }
        if tipos.contains(.calendarEvent) { c += eventos() }
        if tipos.contains(.phoneNumber) { c += telefones() }
        c.sort { a, b in
            let la = a.fim - a.ini, lb = b.fim - b.ini
            if la != lb { return la > lb }
            if a.prio != b.prio { return a.prio < b.prio }
            return a.ini < b.ini
        }
        var ocupado = [Bool](repeating: false, count: u.count)
        var ok: [Cand] = []
        for x in c where x.fim > x.ini {
            if (x.ini..<x.fim).contains(where: { ocupado[$0] }) { continue }
            for k in x.ini..<x.fim { ocupado[k] = true }
            ok.append(x)
        }
        ok.sort { $0.ini < $1.ini }
        return ok.map {
            Achado(range: idx[$0.ini]..<idx[$0.fim], preferredHighlightStyle: $0.estilo, details: $0.det,
                   originalLocation: u16[$0.ini], originalLength: u16[$0.fim] - u16[$0.ini])
        }
    }

    // ------------------------------------------------------------ utilitários de escalar

    func ch(_ i: Int) -> Unicode.Scalar? { i >= 0 && i < u.count ? u[i] : nil }
    func digito(_ i: Int) -> Bool { if let s = ch(i) { return s.value >= 48 && s.value <= 57 } ; return false }
    func letra(_ i: Int) -> Bool { ch(i)?.properties.isAlphabetic ?? false }
    func alnum(_ i: Int) -> Bool { digito(i) || letra(i) }
    func espaco(_ i: Int) -> Bool { if let s = ch(i) { return s.properties.isWhitespace } ; return false }
    func eh(_ i: Int, _ c: Character) -> Bool { if let s = ch(i) { return Character(s) == c } ; return false }
    func maiuscula(_ i: Int) -> Bool { ch(i)?.properties.isUppercase ?? false }
    func texto(_ a: Int, _ b: Int) -> String {
        var s = String.UnicodeScalarView()
        if a < b { for k in max(0, a)..<min(b, u.count) { s.append(u[k]) } }
        return String(s)
    }
    func minusc(_ a: Int, _ b: Int) -> String { texto(a, b).lowercased() }
    func inicioDePalavra(_ i: Int) -> Bool { !alnum(i - 1) }
    func fimDePalavra(_ i: Int) -> Bool { !alnum(i) }
    /// fim da sequência de dígitos que começa em i
    func digitos(_ i: Int) -> Int { var k = i; while digito(k) { k += 1 }; return k }
    /// fim da palavra (letras) que começa em i
    func palavra(_ i: Int) -> Int { var k = i; while letra(k) || eh(k, "-") && letra(k + 1) { k += 1 }; return k }
    func valor(_ a: Int, _ b: Int) -> Int { Int(texto(a, b)) ?? 0 }
    func pulaEspacos(_ i: Int) -> Int { var k = i; while k < u.count && (eh(k, " ") || eh(k, "\u{00A0}")) { k += 1 }; return k }
    /// a palavra que termina antes de i (pulando espaços e ":"), em minúsculas
    func palavraAntes(_ i: Int) -> String {
        var k = i - 1
        while k >= 0 && (espaco(k) || eh(k, ":") || eh(k, "#") || eh(k, ".")) { k -= 1 }
        let fim = k + 1
        while k >= 0 && letra(k) { k -= 1 }
        return minusc(k + 1, fim)
    }
    /// o texto em minúsculas das n posições antes de i
    func antes(_ i: Int, _ n: Int) -> String { minusc(max(0, i - n), i) }

    // ------------------------------------------------------------ links

    static let tlds: Set<String> = ["com", "org", "net", "edu", "gov", "mil", "int", "io", "co", "info", "biz", "app",
        "dev", "me", "tv", "ai", "us", "uk", "br", "pt", "de", "fr", "es", "it", "nl", "be", "ch", "at", "se", "no",
        "dk", "fi", "pl", "cz", "ru", "jp", "cn", "kr", "in", "au", "nz", "ca", "mx", "ar", "cl", "pe", "uy", "py",
        "bo", "ve", "ec", "za", "ie", "eu", "gr", "tr", "il", "hk", "tw", "sg", "my", "id", "th", "vn", "ph", "xyz",
        "online", "site", "store", "shop", "blog", "news", "cloud", "tech", "page", "link", "art", "ly", "gg", "fm"]

    func fimDeURL(_ i: Int) -> Int {
        var k = i
        var par = 0
        while k < u.count, let s = ch(k), !s.properties.isWhitespace, !"<>\"'`{}|\\^".unicodeScalars.contains(s) {
            if s == "(" { par += 1 } else if s == ")" { if par == 0 { break }; par -= 1 }
            k += 1
        }
        while k > i, let s = ch(k - 1), ".,;:!?'\"".unicodeScalars.contains(s) { k -= 1 }
        return k
    }

    /// fim de um nome de domínio (rótulos separados por ponto, o último um TLD conhecido) que começa em i, ou nil
    func dominio(_ i: Int) -> Int? {
        var k = i
        var ultimo = i
        var rotulos = 0
        while true {
            let a = k
            while alnum(k) || (eh(k, "-") && alnum(k + 1)) { k += 1 }
            if k == a { return nil }
            rotulos += 1
            ultimo = a
            if eh(k, "."), alnum(k + 1) { k += 1; continue }
            break
        }
        if rotulos < 2 { return nil }
        let tld = minusc(ultimo, k)
        if !_DDAnalisador.tlds.contains(tld) { return nil }
        return k
    }

    func links() -> [Cand] {
        var r: [Cand] = []
        var i = 0
        while i < u.count {
            guard letra(i), inicioDePalavra(i), !eh(i - 1, "@"), !eh(i - 1, ".") else { i += 1; continue }
            // esquema://
            var k = i
            while letra(k) || digito(k) || eh(k, "+") || eh(k, "-") || eh(k, ".") { k += 1 }
            if eh(k, ":"), eh(k + 1, "/"), eh(k + 2, "/") {
                let f = fimDeURL(k + 3)
                if f > k + 3, let url = URL(string: texto(i, f)) {
                    r.append(Cand(ini: i, fim: f, tipo: .link, prio: 0, estilo: .url, det: .link(.init(url: url))))
                    i = f; continue
                }
            }
            // www. e domínio.tld
            if let fd = dominio(i), !eh(fd, "@") {
                var f = fd
                if eh(fd, "/") || eh(fd, ":") && digito(fd + 1) { f = max(fimDeURL(fd), fd) }
                let t = texto(i, f)
                if let url = URL(string: "https://" + t) {
                    r.append(Cand(ini: i, fim: f, tipo: .link, prio: 0, estilo: .url, det: .link(.init(url: url))))
                }
                i = f; continue
            }
            i = palavra(i) + 1
        }
        return r
    }

    // ------------------------------------------------------------ e-mail e pagamento

    func localAntes(_ arroba: Int) -> Int {
        var k = arroba
        while k > 0, let s = ch(k - 1), s.properties.isAlphabetic || (s.value >= 48 && s.value <= 57) || "._%+-".unicodeScalars.contains(s) { k -= 1 }
        while eh(k, ".") { k += 1 }
        return k
    }

    func emails() -> [Cand] {
        var r: [Cand] = []
        for a in 0..<u.count where eh(a, "@") {
            let ini = localAntes(a)
            guard ini < a, let f = dominio(a + 1) else { continue }
            var inicio = ini
            if ini >= 7, minusc(ini - 7, ini) == "mailto:" { inicio = ini - 7 }
            let end = texto(ini, f)
            r.append(Cand(ini: inicio, fim: f, tipo: .emailAddress, prio: 1, estilo: .url,
                          det: .emailAddress(.init(emailAddress: end, label: rotulo(antes: inicio)))))
        }
        return r
    }

    // os sufixos de provedor do UPI (NPCI) mais comuns
    static let provedoresUPI: Set<String> = ["upi", "ybl", "ibl", "axl", "apl", "okaxis", "oksbi", "okhdfcbank",
        "okicici", "paytm", "ptyes", "ptaxis", "pthdfc", "ptsbi", "sbi", "icici", "hdfcbank", "axisbank", "kotak",
        "pnb", "boi", "barodampay", "unionbank", "yesbank", "idfcbank", "indus", "freecharge", "airtel", "jupiteraxis",
        "fbl", "rbl", "citi", "hsbc", "sc", "aubank", "dbs", "federal", "kmbl", "waicici", "wahdfcbank", "wasbi"]

    func pagamentos() -> [Cand] {
        // o UPI é o sistema de pagamento da Índia: só em textos de lá, como no macOS
        guard regiao == "IN" || idioma == "hi" else { return [] }
        var r: [Cand] = []
        for a in 0..<u.count where eh(a, "@") {
            let ini = localAntes(a)
            var f = a + 1
            while letra(f) || digito(f) { f += 1 }
            guard ini < a, f > a + 1, !eh(f, "."), _DDAnalisador.provedoresUPI.contains(minusc(a + 1, f)) else { continue }
            r.append(Cand(ini: ini, fim: f, tipo: .paymentIdentifier, prio: 1, estilo: .regular,
                          det: .paymentIdentifier(.init(identifier: texto(ini, f), type: .unifiedPaymentsInterface))))
        }
        return r
    }

    /// o rótulo de um contato pela palavra que vem antes ("cel: ..." -> Mobile)
    func rotulo(antes i: Int) -> String? {
        switch palavraAntes(i) {
        case "mobile", "cell", "cellphone", "celular", "cel", "móvel", "movil", "móvil", "whatsapp": return "Mobile"
        case "home", "casa", "residencial", "res": return "Home"
        case "work", "office", "trabalho", "comercial", "escritório", "business": return "Work"
        case "fax": return "Fax"
        case "tel", "phone", "telefone", "fone", "teléfono", "telefono", "t", "ph": return "Other"
        default: return nil
        }
    }

    // ------------------------------------------------------------ telefone

    func telefones() -> [Cand] {
        var r: [Cand] = []
        var i = 0
        while i < u.count {
            let comeco = eh(i, "+") && digito(i + 1) || eh(i, "(") && digito(i + 1) || digito(i)
            guard comeco, !alnum(i - 1), !eh(i - 1, "/"), !eh(i - 1, "$"), !(eh(i - 1, ".") && digito(i - 2)),
                  !(eh(i - 1, ",") && digito(i - 2)) else { i += 1; continue }
            var k = i
            var nd = 0
            var sep = false
            var par = 0
            if eh(k, "+") { k += 1; sep = true }
            while k < u.count {
                if digito(k) { nd += 1; k += 1; continue }
                if eh(k, "(") && par == 0 && digito(k + 1) { par = 1; k += 1; sep = true; continue }
                if eh(k, ")") && par == 1 { par = 2; k += 1; continue }
                if (eh(k, " ") || eh(k, "-") || eh(k, ".")) && (digito(k + 1) || eh(k + 1, "(")) && !(eh(k, " ") && eh(k - 1, " ")) {
                    sep = true; k += 1; continue
                }
                if eh(k, " ") && (eh(k + 1, "-")) && eh(k + 2, " ") && digito(k + 3) { sep = true; k += 3; continue }
                break
            }
            let f = k
            let t = texto(i, f)
            let ehData = t.range(of: "^\\d{4}[-./]\\d{1,2}[-./]\\d{1,2}$", options: .regularExpression) != nil
                || t.range(of: "^\\d{1,2}[-./]\\d{1,2}[-./]\\d{2,4}$", options: .regularExpression) != nil
            if nd >= 7 && nd <= 15 && (sep || nd >= 10) && !ehData && fimDePalavra(f) && !eh(f, "%") {
                r.append(Cand(ini: i, fim: f, tipo: .phoneNumber, prio: 9, estilo: .url,
                              det: .phoneNumber(.init(phoneNumber: t, label: rotulo(antes: i)))))
            }
            i = max(f, i + 1)
        }
        return r
    }

    // ------------------------------------------------------------ rastreio

    static func urlDeRastreio(_ transportadora: String, _ numero: String) -> URL? {
        // o endereço que o DataDetection do macOS devolve para todas as transportadoras
        URL(string: "https://trackingshipment.apple.com/?Company=\(transportadora)&Locale=&TrackingNumber=\(numero)")
    }

    static func uspsValido(_ d: [Int]) -> Bool {
        // módulo 10 com pesos 3 e 1 a partir da direita, sem o dígito verificador
        guard let dv = d.last else { return false }
        var soma = 0
        for (n, v) in d.dropLast().reversed().enumerated() { soma += n % 2 == 0 ? v * 3 : v }
        return (10 - soma % 10) % 10 == dv
    }

    func rastreios() -> [Cand] {
        var r: [Cand] = []
        func add(_ a: Int, _ f: Int, _ t: String) {
            let n = texto(a, f)
            r.append(Cand(ini: a, fim: f, tipo: .shipmentTrackingNumber, prio: 2, estilo: .regular,
                          det: .shipmentTrackingNumber(.init(carrier: t, trackingNumber: n,
                                                             trackingURL: _DDAnalisador.urlDeRastreio(t, n)))))
        }
        var i = 0
        while i < u.count {
            guard alnum(i), inicioDePalavra(i) else { i += 1; continue }
            var f = i
            while alnum(f) { f += 1 }
            let tok = Array(u[i..<f])
            if tok.count == 18, tok[0] == "1", tok[1] == "Z" || tok[1] == "z" {
                let up = tok.map { Unicode.Scalar(Character($0).uppercased())! }
                // o formato 1Z basta (o macOS não confere o dígito verificador); só letras e dígitos maiúsculos
                if up.allSatisfy({ ($0.value >= 48 && $0.value <= 57) || ($0.value >= 65 && $0.value <= 90) }) { add(i, f, "UPS") }
            } else if tok.allSatisfy({ $0.value >= 48 && $0.value <= 57 }) {
                let d = tok.map { Int($0.value) - 48 }
                let ctx = antes(i, 24)
                if (20...22).contains(d.count), d[0] == 9, (1...5).contains(d[1]), _DDAnalisador.uspsValido(d) {
                    add(i, f, "USPS")
                } else if (d.count == 12 || d.count == 15 || d.count == 20) && ctx.contains("fedex") {
                    add(i, f, "FedEx")
                } else if (d.count == 10 || d.count == 11) && ctx.contains("dhl") {
                    add(i, f, "DHL")
                } else if (d.count == 20 || d.count == 22 || d.count == 26) && ctx.contains("usps") {
                    add(i, f, "USPS")
                }
            }
            i = f
        }
        return r
    }

    // ------------------------------------------------------------ voo

    static let companhias: Set<String> = ["AA", "UA", "DL", "WN", "B6", "AS", "F9", "NK", "HA", "G4", "SY", "AC",
        "WS", "AM", "Y4", "VB", "LA", "JJ", "G3", "AD", "AR", "AV", "CM", "H2", "BA", "VS", "LH", "AF", "KL", "IB",
        "UX", "VY", "TP", "AZ", "LX", "OS", "SN", "SK", "AY", "EI", "FR", "U2", "W6", "LO", "OK", "TK", "PC", "SU",
        "EK", "QR", "EY", "SV", "GF", "WY", "MS", "ET", "KQ", "SA", "AT", "RJ", "AI", "6E", "UK", "SG", "QF", "VA",
        "JQ", "NZ", "SQ", "TR", "CX", "UO", "CI", "BR", "JL", "NH", "KE", "OZ", "CA", "MU", "CZ", "HU", "3U", "MF",
        "TG", "VN", "PR", "MH", "AK", "GA", "QZ", "FJ", "LY", "A3", "OA", "FI", "BT", "JU", "PS", "DY", "D8"]

    func voos() -> [Cand] {
        var r: [Cand] = []
        var i = 0
        while i + 2 < u.count {
            guard inicioDePalavra(i), alnum(i), alnum(i + 1), maiuscula(i) || maiuscula(i + 1),
                  !(digito(i) && digito(i + 1)) else { i += 1; continue }
            let cod = texto(i, i + 2)
            guard cod == cod.uppercased(), !letra(i + 2) && !digito(i + 2) || digito(i + 2) else { i += 1; continue }
            var a = i + 2
            if eh(a, " ") || eh(a, "\u{00A0}") { a += 1 }
            let f = digitos(a)
            let n = f - a
            if n >= 1, n <= 4, fimDePalavra(f), !eh(f, ",") || !digito(f + 1), !eh(f, ".") || !digito(f + 1) {
                let p = palavraAntes(i)
                let chave = ["flight", "flights", "voo", "vôo", "vuelo", "vol", "flug", "volo"].contains(p)
                if chave || _DDAnalisador.companhias.contains(cod) {
                    r.append(Cand(ini: i, fim: f, tipo: .flightNumber, prio: 3, estilo: .regular,
                                  det: .flightNumber(.init(airlineCode: cod, flightNumber: valor(a, f)))))
                    i = f; continue
                }
            }
            i += 1
        }
        return r
    }

    // ------------------------------------------------------------ números

    /// um número com separadores de milhar e decimal a partir de i: (fim, valor)
    func numero(_ i: Int) -> (Int, Double)? {
        guard digito(i) else { return nil }
        var k = i
        while digito(k) || ((eh(k, ".") || eh(k, ",")) && digito(k + 1)) { k += 1 }
        var t = texto(i, k)
        let ip = t.lastIndex(of: "."), iv = t.lastIndex(of: ",")
        if let p = ip, let v = iv {
            // os dois: o último é o decimal
            if p > v { t = t.replacingOccurrences(of: ",", with: "") }
            else { t = t.replacingOccurrences(of: ".", with: "").replacingOccurrences(of: ",", with: ".") }
        } else if let sep = ip ?? iv {
            let c = t[sep]
            let ocorrencias = t.filter { $0 == c }.count
            let depois = t.distance(from: t.index(after: sep), to: t.endIndex)
            if ocorrencias > 1 || depois == 3 && t.distance(from: t.startIndex, to: sep) <= 3 {
                t = t.replacingOccurrences(of: String(c), with: "")   // separador de milhar
            } else if c == "," {
                t = t.replacingOccurrences(of: ",", with: ".")
            }
        }
        guard let v = Double(t) else { return nil }
        return (k, v)
    }

    // ------------------------------------------------------------ dinheiro

    static let simbolos: [(String, String)] = [("US$", "USD"), ("R$", "BRL"), ("A$", "AUD"), ("C$", "CAD"),
        ("NZ$", "NZD"), ("HK$", "HKD"), ("S$", "SGD"), ("MX$", "MXN"), ("$", "USD"), ("€", "EUR"), ("£", "GBP"),
        ("¥", "JPY"), ("₹", "INR"), ("₩", "KRW"), ("₽", "RUB"), ("₺", "TRY"), ("₪", "ILS"), ("₱", "PHP"),
        ("฿", "THB"), ("₫", "VND"), ("zł", "PLN"), ("Fr.", "CHF")]
    static let codigos: Set<String> = ["USD", "EUR", "GBP", "JPY", "BRL", "CAD", "AUD", "CHF", "CNY", "INR", "MXN",
        "ARS", "KRW", "SEK", "NOK", "DKK", "PLN", "RUB", "ZAR", "NZD", "HKD", "SGD", "TRY", "CLP", "COP", "PEN", "UYU",
        "PYG", "BOB", "ILS", "AED", "SAR", "THB", "PHP", "IDR", "MYR", "VND", "TWD", "CZK", "HUF", "RON", "EGP"]
    static let nomesDeMoeda: [String: String] = ["dollar": "USD", "dollars": "USD", "dólar": "USD", "dólares": "USD",
        "dolar": "USD", "dolares": "USD", "euro": "EUR", "euros": "EUR", "pound": "GBP", "pounds": "GBP",
        "libra": "GBP", "libras": "GBP", "yen": "JPY", "iene": "JPY", "ienes": "JPY", "real": "BRL", "reais": "BRL",
        "rupee": "INR", "rupees": "INR", "peso": "MXN", "pesos": "MXN", "franc": "CHF", "francs": "CHF",
        "yuan": "CNY", "won": "KRW"]

    func simbolo(em i: Int) -> (Int, String)? {
        for (s, c) in _DDAnalisador.simbolos {
            let n = s.unicodeScalars.count
            if i + n <= u.count, texto(i, i + n) == s { return (i + n, c) }
        }
        if i + 3 <= u.count, inicioDePalavra(i), fimDePalavra(i + 3) {
            let t = texto(i, i + 3)
            if _DDAnalisador.codigos.contains(t) { return (i + 3, t) }
        }
        return nil
    }

    func dinheiro() -> [Cand] {
        var r: [Cand] = []
        func add(_ a: Int, _ f: Int, _ cod: String, _ v: Double) {
            r.append(Cand(ini: a, fim: f, tipo: .moneyAmount, prio: 4, estilo: .regular,
                          det: .moneyAmount(.init(currency: Locale.Currency(cod), amount: Decimal(v)))))
        }
        var i = 0
        while i < u.count {
            // símbolo antes: $12.50, R$ 1.234,56, USD 100
            if !alnum(i - 1) || eh(i, "$"), let (fs, cod) = simbolo(em: i) {
                let a = pulaEspacos(fs)
                if a - fs <= 1, let (f, v) = numero(a), fimDePalavra(f) || eh(f, "-") {
                    let ini = eh(i - 1, "-") ? i : i
                    add(ini, f, cod, v); i = f; continue
                }
            }
            // número antes: 10 €, 100 USD, 5 dollars
            if digito(i), !alnum(i - 1), !eh(i - 1, "."), !eh(i - 1, ","), let (f, v) = numero(i) {
                let a = pulaEspacos(f)
                if a - f <= 1 {
                    if let (fs, cod) = simbolo(em: a), fimDePalavra(fs) || !letra(fs) {
                        add(i, fs, cod, v); i = fs; continue
                    }
                    if letra(a) {
                        let fp = palavra(a)
                        if let cod = _DDAnalisador.nomesDeMoeda[minusc(a, fp)] { add(i, fp, cod, v); i = fp; continue }
                    }
                }
                i = f; continue
            }
            i += 1
        }
        return r
    }

    // ------------------------------------------------------------ medidas

    func medidas() -> [Cand] {
        var r: [Cand] = []
        var i = 0
        while i < u.count {
            guard digito(i), !alnum(i - 1), !eh(i - 1, "$"), let (f, v) = numero(i) else { i += 1; continue }
            var neg = false
            if eh(i - 1, "-") && !alnum(i - 2) { neg = true }
            let a = pulaEspacos(f)
            if a - f <= 1, let (fu, dims) = _DDUnidades.unidade(em: a, analisador: self) {
                let ini = neg ? i - 1 : i
                r.append(Cand(ini: ini, fim: fu, tipo: .measurement, prio: 5, estilo: .regular,
                              det: .measurement(.init(value: neg ? -v : v, possibleDimensions: dims))))
                i = fu; continue
            }
            i = f
        }
        return r
    }

    // ------------------------------------------------------------ endereço

    static let estadosEUA: Set<String> = ["AL", "AK", "AZ", "AR", "CA", "CO", "CT", "DE", "FL", "GA", "HI", "ID",
        "IL", "IN", "IA", "KS", "KY", "LA", "ME", "MD", "MA", "MI", "MN", "MS", "MO", "MT", "NE", "NV", "NH", "NJ",
        "NM", "NY", "NC", "ND", "OH", "OK", "OR", "PA", "RI", "SC", "SD", "TN", "TX", "UT", "VT", "VA", "WA", "WV",
        "WI", "WY", "DC", "PR"]
    static let estadosBR: Set<String> = ["AC", "AL", "AP", "AM", "BA", "CE", "DF", "ES", "GO", "MA", "MT", "MS",
        "MG", "PA", "PB", "PR", "PE", "PI", "RJ", "RN", "RS", "RO", "RR", "SC", "SP", "SE", "TO"]
    static let logradouros: [String] = ["rua", "r.", "avenida", "av.", "av", "alameda", "al.", "travessa", "tv.",
        "praça", "pça.", "rodovia", "rod.", "estrada", "estr.", "largo", "viela", "vila", "calle", "avda."]

    /// os componentes separados por vírgula entre lim e fim (já sem espaços nas pontas), do último para o primeiro
    func componentes(_ lim: Int, _ fim: Int) -> [(Int, Int)] {
        var r: [(Int, Int)] = []
        var b = fim
        var k = fim - 1
        while k >= lim - 1 {
            if k < lim || eh(k, ",") || eh(k, "\n") || eh(k, ";") {
                var a = k + 1, e = b
                while a < e && espaco(a) { a += 1 }
                while e > a && (espaco(e - 1) || eh(e - 1, "-") && espaco(e - 2)) { e -= 1 }
                if a < e { r.append((a, e)) }
                if k < lim || eh(k, "\n") || eh(k, ";") { break }
                b = k
            }
            k -= 1
        }
        return r
    }

    /// o começo da rua num componente: o último "<número> <Palavra>" dele
    func ruaComNumero(_ c: (Int, Int)) -> Int? {
        var achou: Int?
        var k = c.0
        while k < c.1 {
            if digito(k), inicioDePalavra(k) {
                let f = digitos(k)
                if eh(f, " "), letra(f + 1), maiuscula(f + 1) { achou = k }
                k = f
            } else { k += 1 }
        }
        return achou
    }

    /// o começo do logradouro num componente: a última palavra de logradouro (Rua, Av., ...) dele
    func logradouro(_ c: (Int, Int)) -> Int? {
        var achou: Int?
        var k = c.0
        while k < c.1 {
            if letra(k), inicioDePalavra(k) {
                var f = palavra(k)
                if eh(f, ".") { f += 1 }
                let w = minusc(k, f)
                if _DDAnalisador.logradouros.contains(w) || _DDAnalisador.logradouros.contains(w + "."), eh(f, " ") || eh(k + w.count - 1, ".") { achou = k }
                k = f
            } else { k += 1 }
        }
        return achou
    }

    func enderecos() -> [Cand] {
        var r: [Cand] = []
        func add(_ a: Int, _ f: Int, rua: String?, cidade: String?, uf: String?, cep: String) {
            r.append(Cand(ini: a, fim: f, tipo: .postalAddress, prio: 2, estilo: .regular,
                          det: .postalAddress(.init(fullAddress: texto(a, f), street: rua, city: cidade, state: uf,
                                                    postalCode: cep, region: nil, regionCode: nil, label: nil))))
        }
        var i = 0
        while i < u.count {
            guard digito(i), inicioDePalavra(i) else { i += 1; continue }
            let f5 = digitos(i)
            // CEP do Brasil: 00000-000
            if f5 - i == 5, eh(f5, "-"), digitos(f5 + 1) - (f5 + 1) == 3, fimDePalavra(f5 + 4) {
                let fim = f5 + 4
                let comps = componentes(max(0, i - 200), i)
                if let ult = comps.first {
                    var cidade: String?, uf: String?
                    var resto = Array(comps.dropFirst())
                    let t = texto(ult.0, ult.1)
                    if let sep = t.range(of: " - ") ?? t.range(of: "/") ?? t.range(of: " – ") {
                        cidade = String(t[..<sep.lowerBound]); uf = String(t[sep.upperBound...])
                    } else if t.count == 2, let c = resto.first {
                        uf = t; cidade = texto(c.0, c.1); resto.removeFirst()
                    }
                    if let e = uf, _DDAnalisador.estadosBR.contains(e) {
                        // o logradouro: no componente mais próximo que tem Rua, Av. ...
                        for (n, c) in resto.enumerated() {
                            guard let ini = logradouro(c) else { continue }
                            var rua = texto(ini, c.1)
                            if n > 0 {
                                let seg = resto[n - 1]
                                if digito(seg.0) { rua += ", " + texto(seg.0, digitos(seg.0)) }
                            }
                            add(ini, fim, rua: rua, cidade: cidade, uf: e, cep: texto(i, fim))
                            break
                        }
                    }
                }
                i = fim; continue
            }
            // ZIP dos EUA: 00000 ou 00000-0000, depois da sigla do estado
            if f5 - i == 5, fimDePalavra(f5) || eh(f5, "-") {
                var fim = f5
                if eh(f5, "-"), digitos(f5 + 1) - (f5 + 1) == 4 { fim = f5 + 5 }
                if fimDePalavra(fim), eh(i - 1, " "), i >= 3, maiuscula(i - 3), maiuscula(i - 2), !letra(i - 4) {
                    let uf = texto(i - 3, i - 1)
                    if _DDAnalisador.estadosEUA.contains(uf) {
                        let comps = componentes(max(0, i - 200), i - 3)
                        if comps.count >= 2, let ini = ruaComNumero(comps[1]) {
                            add(ini, fim, rua: texto(ini, comps[1].1), cidade: texto(comps[0].0, comps[0].1), uf: uf,
                                cep: texto(i, fim))
                        } else if comps.count >= 3, let ini = ruaComNumero(comps[2]) {
                            // rua com complemento: "123 Main St, Suite 4, Springfield, IL ..."
                            add(ini, fim, rua: texto(ini, comps[1].1), cidade: texto(comps[0].0, comps[0].1), uf: uf,
                                cep: texto(i, fim))
                        }
                    }
                }
                i = fim; continue
            }
            i = f5
        }
        return r
    }

    // ------------------------------------------------------------ datas e horas

    static let meses: [String: Int] = [
        "january": 1, "february": 2, "march": 3, "april": 4, "may": 5, "june": 6, "july": 7, "august": 8,
        "september": 9, "october": 10, "november": 11, "december": 12,
        "jan": 1, "feb": 2, "mar": 3, "apr": 4, "jun": 6, "jul": 7, "aug": 8, "sep": 9, "sept": 9, "oct": 10,
        "nov": 11, "dec": 12,
        "janeiro": 1, "fevereiro": 2, "março": 3, "marco": 3, "abril": 4, "maio": 5, "junho": 6, "julho": 7,
        "agosto": 8, "setembro": 9, "outubro": 10, "novembro": 11, "dezembro": 12,
        "fev": 2, "abr": 4, "mai": 5, "ago": 8, "set": 9, "out": 10, "dez": 12,
        "enero": 1, "febrero": 2, "marzo": 3, "mayo": 5, "junio": 6, "julio": 7, "septiembre": 9,
        "octubre": 10, "noviembre": 11, "diciembre": 12]
    // dia da semana do Calendar (1 = domingo)
    static let diasDaSemana: [String: Int] = [
        "sunday": 1, "monday": 2, "tuesday": 3, "wednesday": 4, "thursday": 5, "friday": 6, "saturday": 7,
        "domingo": 1, "segunda": 2, "segunda-feira": 2, "terça": 3, "terça-feira": 3, "terca": 3, "terca-feira": 3,
        "quarta": 4, "quarta-feira": 4, "quinta": 5, "quinta-feira": 5, "sexta": 6, "sexta-feira": 6, "sábado": 7,
        "sabado": 7, "lunes": 2, "martes": 3, "miércoles": 4, "jueves": 5, "viernes": 6]

    struct Dia { var ini: Int, fim: Int, a: Int, m: Int, d: Int, relativo: Bool }
    struct Hora { var ini: Int, fim: Int, h: Int, min: Int, h2: Int?, min2: Int? }

    func diaDeHoje() -> (Int, Int, Int) {
        let c = cal.dateComponents([.year, .month, .day], from: referencia)
        return (c.year ?? 2000, c.month ?? 1, c.day ?? 1)
    }

    func somaDias(_ n: Int) -> (Int, Int, Int) {
        let d = cal.date(byAdding: .day, value: n, to: referencia) ?? referencia
        let c = cal.dateComponents([.year, .month, .day], from: d)
        return (c.year ?? 2000, c.month ?? 1, c.day ?? 1)
    }

    func diaDoMesValido(_ a: Int, _ m: Int, _ d: Int) -> Bool {
        guard (1...12).contains(m), d >= 1 else { return false }
        let dias = [31, (a % 4 == 0 && (a % 100 != 0 || a % 400 == 0)) ? 29 : 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
        return d <= dias[m - 1]
    }

    func ano(_ i: Int) -> (Int, Int)? {
        let f = digitos(i)
        if f - i == 4, fimDePalavra(f) { return (f, valor(i, f)) }
        return nil
    }

    /// o dia do mês com sufixo ordinal (5, 5th, 1st, 1º)
    func diaOrdinal(_ i: Int) -> (Int, Int)? {
        let f = digitos(i)
        guard f > i, f - i <= 2, inicioDePalavra(i) else { return nil }
        let v = valor(i, f)
        guard (1...31).contains(v) else { return nil }
        var k = f
        let suf = minusc(f, f + 2)
        if ["st", "nd", "rd", "th"].contains(suf), fimDePalavra(f + 2) { k = f + 2 }
        else if eh(f, "º") || eh(f, "°") { k = f + 1 }
        guard fimDePalavra(k) else { return nil }
        return (k, v)
    }

    /// nome de mês em i: (fim, mês)
    func mes(_ i: Int) -> (Int, Int)? {
        guard letra(i), inicioDePalavra(i) else { return nil }
        let f = palavra(i)
        guard let m = _DDAnalisador.meses[minusc(i, f)] else { return nil }
        return (eh(f, ".") ? f + 1 : f, m)
    }

    func diaPorExtenso(_ i: Int) -> Dia? {
        let (hy, _, _) = diaDeHoje()
        // "March 5, 2027", "Mar 5th", "March 5"
        if let (fm, m) = mes(i) {
            let a = pulaEspacos(fm)
            guard a > fm, let (fd, d) = diaOrdinal(a) else { return nil }
            var fim = fd, y = hy
            var k = fd
            if eh(k, ",") { k += 1 }
            let k2 = pulaEspacos(k)
            if let (fa, yy) = ano(k2), k2 > fd { fim = fa; y = yy }
            guard diaDoMesValido(y, m, d) else { return nil }
            return Dia(ini: i, fim: fim, a: y, m: m, d: d, relativo: false)
        }
        // "5 March 2027", "5th of March", "5 de março de 2027"
        if let (fd, d) = diaOrdinal(i) {
            var k = pulaEspacos(fd)
            guard k > fd else { return nil }
            let w = minusc(k, palavra(k))
            if w == "de" || w == "of" || w == "del" { k = pulaEspacos(palavra(k)) }
            guard let (fm, m) = mes(k) else { return nil }
            var fim = fm, y = hy
            var j = fm
            if eh(j, ",") { j += 1 }
            j = pulaEspacos(j)
            let wj = minusc(j, palavra(j))
            if wj == "de" || wj == "del" { j = pulaEspacos(palavra(j)) }
            if let (fa, yy) = ano(j), j > fm { fim = fa; y = yy }
            guard diaDoMesValido(y, m, d) else { return nil }
            return Dia(ini: i, fim: fim, a: y, m: m, d: d, relativo: false)
        }
        return nil
    }

    var diaAntesDoMes: Bool {
        // m/d nos EUA (e onde o costume é o mesmo); d/m no resto
        let md: Set<String> = ["US", "PH", "FM", "MH", "PW", "GU", "AS", "PR", "VI", "UM", "BZ"]
        return !md.contains(regiao)
    }

    func diaNumerico(_ i: Int) -> Dia? {
        guard digito(i), inicioDePalavra(i), !eh(i - 1, "/"), !eh(i - 1, "-"), !eh(i - 1, ".") else { return nil }
        let f1 = digitos(i)
        let (hy, _, _) = diaDeHoje()
        // ISO: 2027-03-05
        if f1 - i == 4, eh(f1, "-") {
            let f2 = digitos(f1 + 1)
            guard f2 - f1 - 1 >= 1, f2 - f1 - 1 <= 2, eh(f2, "-") else { return nil }
            let f3 = digitos(f2 + 1)
            guard f3 - f2 - 1 >= 1, f3 - f2 - 1 <= 2, fimDePalavra(f3), !eh(f3, "-") else { return nil }
            let y = valor(i, f1), m = valor(f1 + 1, f2), d = valor(f2 + 1, f3)
            guard diaDoMesValido(y, m, d) else { return nil }
            return Dia(ini: i, fim: f3, a: y, m: m, d: d, relativo: false)
        }
        guard f1 - i <= 2, let s = ch(f1), s == "/" || s == "." || s == "-" else { return nil }
        let f2 = digitos(f1 + 1)
        guard f2 - f1 - 1 >= 1, f2 - f1 - 1 <= 2 else { return nil }
        var fim = f2, y = hy
        if eh(f2, Character(s)) {
            let f3 = digitos(f2 + 1)
            guard f3 - f2 - 1 == 2 || f3 - f2 - 1 == 4, fimDePalavra(f3) else { return nil }
            y = valor(f2 + 1, f3); if y < 100 { y += 2000 }
            fim = f3
        } else {
            // sem ano só com barra (10/20); "3.5" e "3-5" são outra coisa
            guard s == "/", fimDePalavra(f2), !eh(f2, "/") else { return nil }
        }
        let p = valor(i, f1), q = valor(f1 + 1, f2)
        var d = p, m = q
        if p > 12 { d = p; m = q } else if q > 12 { m = p; d = q } else if !diaAntesDoMes { m = p; d = q }
        guard diaDoMesValido(y, m, d) else { return nil }
        return Dia(ini: i, fim: fim, a: y, m: m, d: d, relativo: false)
    }

    func diaRelativo(_ i: Int) -> Dia? {
        guard letra(i), inicioDePalavra(i) else { return nil }
        let f = palavra(i)
        let w = minusc(i, f)
        func rel(_ n: Int, _ fim: Int) -> Dia { let (a, m, d) = somaDias(n); return Dia(ini: i, fim: fim, a: a, m: m, d: d, relativo: true) }
        switch w {
        case "today", "tonight", "hoje", "hoy": return rel(0, f)
        case "tomorrow", "amanhã", "amanha", "mañana": return rel(1, f)
        case "yesterday", "ontem", "ayer": return rel(-1, f)
        default: break
        }
        // "next Friday", "this Monday", "próxima sexta", "sexta que vem"
        var k = i
        if ["next", "this", "próxima", "proxima", "próximo", "proximo", "esta", "este", "nesta", "neste", "on"].contains(w) {
            k = pulaEspacos(f)
            guard k > f, letra(k) else { return nil }
        }
        let fw = palavra(k)
        guard let dsem = _DDAnalisador.diasDaSemana[minusc(k, fw)] else { return nil }
        var fim = fw
        if minusc(fw, fw + 8) == " que vem", fimDePalavra(fw + 8) { fim = fw + 8 }
        let hoje = cal.component(.weekday, from: referencia)
        var n = (dsem - hoje + 7) % 7
        if n == 0 { n = 7 }
        let ini = (w == "on") ? k : i
        let (a, m, d) = somaDias(n)
        return Dia(ini: ini, fim: fim, a: a, m: m, d: d, relativo: true)
    }

    func dia(_ i: Int) -> Dia? { diaNumerico(i) ?? diaPorExtenso(i) ?? diaRelativo(i) }

    /// uma hora simples em i: (fim, h, min, tem am/pm ou "h")
    func horaSimples(_ i: Int) -> (Int, Int, Int, Bool)? {
        if letra(i), inicioDePalavra(i) {
            var f = palavra(i)
            var w = minusc(i, f)
            if w == "meio" || w == "meia", eh(f, "-") || eh(f, " ") { let f2 = palavra(f + 1); w += "-" + minusc(f + 1, f2); f = f2 }
            switch w {
            case "noon", "midday", "meio-dia", "mediodía", "mediodia": return (f, 12, 0, true)
            case "midnight", "meia-noite", "medianoche": return (f, 0, 0, true)
            default: return nil
            }
        }
        guard digito(i), inicioDePalavra(i), !eh(i - 1, "$"), !eh(i - 1, ".") else { return nil }
        let f1 = digitos(i)
        guard f1 - i <= 2 else { return nil }
        var h = valor(i, f1), mi = 0, k = f1, marca = false
        if eh(f1, ":") || eh(f1, "h") && digito(f1 + 1) {
            let f2 = digitos(f1 + 1)
            guard f2 - f1 - 1 == 2 else { return nil }
            mi = valor(f1 + 1, f2); k = f2
            if eh(f1, "h") { marca = true }
            if eh(k, ":"), digitos(k + 1) - k - 1 == 2 { k = digitos(k + 1) }
        }
        let a = pulaEspacos(k)
        let suf = minusc(a, a + 4)
        if suf.hasPrefix("a.m.") || suf.hasPrefix("p.m.") { if suf.hasPrefix("p") && h < 12 { h += 12 }; if suf.hasPrefix("a") && h == 12 { h = 0 }; k = a + 4; marca = true }
        else if (suf.hasPrefix("am") || suf.hasPrefix("pm")) && fimDePalavra(a + 2) && a - k <= 1 {
            if suf.hasPrefix("p") && h < 12 { h += 12 }
            if suf.hasPrefix("a") && h == 12 { h = 0 }
            k = a + 2; marca = true
        } else if eh(k, "h") && fimDePalavra(k + 1) && k == f1 {
            k += 1; marca = true
        } else if k == f1 {
            return nil   // só um número
        }
        guard h <= 23, mi <= 59, fimDePalavra(k) else { return nil }
        return (k, h, mi, marca)
    }

    func hora(_ i: Int) -> Hora? {
        var ini = i, k = i
        let w = letra(i) ? minusc(i, palavra(i)) : ""
        let abre = ["from", "das", "de", "desde", "between", "entre"].contains(w)
        if abre { k = pulaEspacos(palavra(i)) }
        // "3-5pm": a primeira hora sem am/pm herda a da segunda
        if digito(k), let f1 = Optional(digitos(k)), f1 - k <= 2, eh(f1, "-") || eh(f1, "–"), digito(f1 + 1),
           let (f, h2, m2, mk) = horaSimples(f1 + 1), mk {
            var h1 = valor(k, f1)
            if h2 >= 12 && h1 < 12 && h1 + 12 <= h2 { h1 += 12 }
            guard h1 <= 23 else { return nil }
            return Hora(ini: abre ? i : k, fim: f, h: h1, min: 0, h2: h2, min2: m2)
        }
        guard let (f1, h1, m1, _) = horaSimples(k) else { return nil }
        if !abre { ini = k }
        // intervalo: "9am to 5pm", "das 14h às 16h", "15:00–17:00"
        var j = pulaEspacos(f1)
        let wj = minusc(j, letra(j) ? palavra(j) : j + 1)
        if ["to", "until", "till", "às", "as", "a", "até", "ate", "and", "e", "hasta", "-", "–"].contains(wj) {
            j = pulaEspacos(letra(j) ? palavra(j) : j + 1)
            if let (f2, h2, m2, _) = horaSimples(j) {
                var hh1 = h1
                if h2 >= 12 && hh1 < 12 && hh1 + 12 <= h2 && minusc(k, f1).allSatisfy({ $0.isNumber || $0 == ":" }) { hh1 += 12 }
                return Hora(ini: ini, fim: f2, h: hh1, min: m1, h2: h2, min2: m2)
            }
        }
        if abre { ini = k }
        return Hora(ini: ini, fim: f1, h: h1, min: m1, h2: nil, min2: nil)
    }

    /// o que liga uma data e uma hora: espaços, vírgula, "at", "às", "on", "@"
    func ligacao(_ a: Int) -> Int? {
        var k = a
        if eh(k, ",") { k += 1 }
        k = pulaEspacos(k)
        if eh(k, "@") { return pulaEspacos(k + 1) }
        if letra(k) {
            let f = palavra(k)
            if ["at", "às", "as", "on", "a", "las", "la", "de", "em", "no", "na", "from", "das", "starting"].contains(minusc(k, f)) {
                let k2 = pulaEspacos(f)
                return k2 > f ? k2 : nil
            }
        }
        return k > a ? k : nil
    }

    func data(_ a: Int, _ m: Int, _ d: Int, _ h: Int, _ mi: Int) -> Date? {
        var c = DateComponents()
        c.year = a; c.month = m; c.day = d; c.hour = h; c.minute = mi; c.second = 0
        c.timeZone = cal.timeZone
        return cal.date(from: c)
    }

    func eventos() -> [Cand] {
        var r: [Cand] = []
        let (hy, hm, hd) = diaDeHoje()
        func add(_ ini: Int, _ fim: Int, dia: Dia?, hora: Hora?) {
            let (a, m, d) = dia.map { ($0.a, $0.m, $0.d) } ?? (hy, hm, hd)
            var ev: D.CalendarEvent
            var estilo: Achado.HighlightStyle = .regular
            if let h = hora {
                var fim2: Date?
                if let h2 = h.h2 { fim2 = data(a, m, d, h2, h.min2 ?? 0) }
                ev = .init(allDay: false, startDate: data(a, m, d, h.h, h.min), startTimeZone: nil, endDate: fim2,
                           endTimeZone: nil)
            } else {
                ev = .init(allDay: true, startDate: data(a, m, d, 12, 0), startTimeZone: nil, endDate: nil, endTimeZone: nil)
                if dia?.relativo == true { estilo = .hidden }
            }
            r.append(Cand(ini: ini, fim: fim, tipo: .calendarEvent, prio: 6, estilo: estilo, det: .calendarEvent(ev)))
        }
        var i = 0
        while i < u.count {
            if let d = dia(i) {
                // data e hora: "March 5, 2027 at 10:30", "3/5/2027 3-5pm", "hoje às 14:30"
                if let j = ligacao(d.fim), let h = hora(j) { add(d.ini, h.fim, dia: d, hora: h); i = h.fim; continue }
                add(d.ini, d.fim, dia: d, hora: nil); i = d.fim; continue
            }
            if let h = hora(i) {
                // hora e data: "from 9am to 5pm on June 1", "3pm tomorrow"
                if let j = ligacao(h.fim), let d = dia(j) { add(h.ini, d.fim, dia: d, hora: h); i = d.fim; continue }
                add(h.ini, h.fim, dia: nil, hora: h); i = h.fim; continue
            }
            i += 1
        }
        return r
    }
}

// ---------------------------------------------------------------- unidades de medida

enum _DDUnidades {
    // (texto da unidade, diferencia maiúsculas, tipo.símbolo das dimensões possíveis)
    static let tabela: [(String, Bool, [String])] = [
        ("km/h", false, ["speed.km/h"]), ("kmh", false, ["speed.km/h"]), ("mph", false, ["speed.mph"]),
        ("m/s", true, ["speed.m/s"]), ("knots", false, ["speed.kn"]), ("kn", false, ["speed.kn"]),
        ("km", false, ["length.km"]), ("kilometers", false, ["length.km"]), ("kilometres", false, ["length.km"]),
        ("kilometer", false, ["length.km"]), ("kilometre", false, ["length.km"]), ("quilômetros", false, ["length.km"]),
        ("quilômetro", false, ["length.km"]), ("quilometros", false, ["length.km"]),
        ("cm", false, ["length.cm"]), ("centimeters", false, ["length.cm"]), ("centímetros", false, ["length.cm"]),
        ("mm", false, ["length.mm"]), ("millimeters", false, ["length.mm"]), ("milímetros", false, ["length.mm"]),
        ("m", true, ["length.m"]), ("meters", false, ["length.m"]), ("metres", false, ["length.m"]),
        ("meter", false, ["length.m"]), ("metros", false, ["length.m"]), ("metro", false, ["length.m"]),
        ("mi", false, ["length.mi"]), ("miles", false, ["length.mi"]), ("mile", false, ["length.mi"]),
        ("milhas", false, ["length.mi"]), ("ft", false, ["length.ft"]), ("feet", false, ["length.ft"]),
        ("foot", false, ["length.ft"]), ("pés", false, ["length.ft"]), ("inches", false, ["length.in"]),
        ("inch", false, ["length.in"]), ("polegadas", false, ["length.in"]), ("yd", false, ["length.yd"]),
        ("yards", false, ["length.yd"]),
        ("kg", false, ["mass.kg"]), ("kilograms", false, ["mass.kg"]), ("kilos", false, ["mass.kg"]),
        ("quilos", false, ["mass.kg"]), ("quilogramas", false, ["mass.kg"]), ("mg", false, ["mass.mg"]),
        ("g", true, ["mass.g"]), ("grams", false, ["mass.g"]), ("gramas", false, ["mass.g"]),
        ("lbs", false, ["mass.lb"]), ("lb", false, ["mass.lb"]), ("oz", false, ["mass.oz", "volume.fl oz"]),
        ("ounces", false, ["mass.oz", "volume.fl oz"]), ("ounce", false, ["mass.oz", "volume.fl oz"]),
        ("fl oz", false, ["volume.fl oz"]),
        ("°C", true, ["temperature.°C"]), ("ºC", true, ["temperature.°C"]), ("°F", true, ["temperature.°F"]),
        ("ºF", true, ["temperature.°F"]), ("celsius", false, ["temperature.°C"]),
        ("fahrenheit", false, ["temperature.°F"]),
        ("ml", false, ["volume.mL"]), ("milliliters", false, ["volume.mL"]), ("mililitros", false, ["volume.mL"]),
        ("L", true, ["volume.L"]), ("l", true, ["volume.L"]), ("liters", false, ["volume.L"]),
        ("litres", false, ["volume.L"]), ("litros", false, ["volume.L"]), ("liter", false, ["volume.L"]),
        ("gal", false, ["volume.gal"]), ("gallons", false, ["volume.gal"]), ("galões", false, ["volume.gal"]),
        ("kcal", false, ["energy.kCal"]), ("calories", false, ["energy.kCal"]), ("calorias", false, ["energy.kCal"]),
        ("kj", false, ["energy.kJ"])]

    static func dimensao(nomeada n: String) -> Dimension? {
        switch n {
        case "length.km": return UnitLength.kilometers
        case "length.m": return UnitLength.meters
        case "length.cm": return UnitLength.centimeters
        case "length.mm": return UnitLength.millimeters
        case "length.mi": return UnitLength.miles
        case "length.ft": return UnitLength.feet
        case "length.in": return UnitLength.inches
        case "length.yd": return UnitLength.yards
        case "mass.kg": return UnitMass.kilograms
        case "mass.g": return UnitMass.grams
        case "mass.mg": return UnitMass.milligrams
        case "mass.lb": return UnitMass.pounds
        case "mass.oz": return UnitMass.ounces
        case "volume.fl oz": return UnitVolume.fluidOunces
        case "volume.mL": return UnitVolume.milliliters
        case "volume.L": return UnitVolume.liters
        case "volume.gal": return UnitVolume.gallons
        case "temperature.°C": return UnitTemperature.celsius
        case "temperature.°F": return UnitTemperature.fahrenheit
        case "speed.km/h": return UnitSpeed.kilometersPerHour
        case "speed.mph": return UnitSpeed.milesPerHour
        case "speed.m/s": return UnitSpeed.metersPerSecond
        case "speed.kn": return UnitSpeed.knots
        case "energy.kCal": return UnitEnergy.kilocalories
        case "energy.kJ": return UnitEnergy.kilojoules
        default: return nil
        }
    }

    static let nomes: [String] = ["length.km", "length.m", "length.cm", "length.mm", "length.mi", "length.ft",
        "length.in", "length.yd", "mass.kg", "mass.g", "mass.mg", "mass.lb", "mass.oz", "volume.fl oz", "volume.mL",
        "volume.L", "volume.gal", "temperature.°C", "temperature.°F", "speed.km/h", "speed.mph", "speed.m/s",
        "speed.kn", "energy.kCal", "energy.kJ"]

    static func nome(de d: Dimension) -> String? {
        nomes.first { dimensao(nomeada: $0)?.isEqual(d) == true }
    }

    /// a unidade que começa em i: (fim, dimensões)
    static func unidade(em i: Int, analisador z: _DDAnalisador) -> (Int, [Dimension])? {
        var melhor: (Int, [Dimension])?
        for (t, caixa, dims) in tabela {
            let n = t.unicodeScalars.count
            guard i + n <= z.u.count else { continue }
            let s = z.texto(i, i + n)
            guard caixa ? s == t : s.lowercased() == t.lowercased() else { continue }
            // a unidade termina numa fronteira de palavra (o "°" e o "/" já fazem parte dela)
            guard z.fimDePalavra(i + n), !(z.eh(i + n, "/") && z.letra(i + n + 1)), !z.eh(i + n, "²") else { continue }
            if melhor == nil || i + n > melhor!.0 { melhor = (i + n, dims.compactMap { dimensao(nomeada: $0) }) }
        }
        return melhor
    }
}

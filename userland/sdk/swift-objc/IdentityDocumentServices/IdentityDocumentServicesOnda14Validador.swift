// mOS — o validador do pedido cru de documento de identidade da web (IdentityDocumentWebPresentmentRawRequestValidator)
// e o CBOR que ele lê. O pedido é o do protocolo "org-iso-mdoc" da Digital Credentials API (ISO/IEC TS 18013-7,
// anexo C): um JSON {"deviceRequest": <base64url de um DeviceRequest CBOR>, "encryptionInfo": <base64url de
// ["dcapi", {"nonce": bstr, "recipientPublicKey": COSE_Key}]>}.
//
// Regras medidas no IdentityDocumentServices do Mac (macOS 27.2), com pedidos montados à mão:
//  - aceita base64 com o alfabeto da URL ou o padrão, com ou sem "="; chaves a mais no JSON são ignoradas;
//  - DeviceRequest "1.0": um PresentmentRequest obrigatório (isMandatory true) com um DocumentRequestSet por
//    DocRequest, na ordem; o deviceRequestInfo é ignorado;
//  - "1.1": o deviceRequestInfo precisa de useCases não vazio; cada UseCase vira um
//    PresentmentRequest (mandatory → isMandatory, cada documentSets[i] → um DocumentRequestSet com os DocRequest
//    daqueles índices); um índice fora da lista é erro; DocRequest que nenhum caso cita fica de fora;
//  - outra versão: "unsupported version"; campo que falta ou com tipo errado: "could not parse";
//  - itemsRequest e deviceRequestInfo valem como tag 24 (bstr .cbor) ou como o bstr sem a marca; nameSpaces só com
//    booleanos (IntentToRetain);
//    requestInfo.issuerIdentifiers ([bstr]) vira issuerKeyIdentifiers e as outras chaves ficam como extensões;
//  - a origem é serializada como "esquema://host[:porta]" (o host como veio, a porta só se não for a padrão do
//    esquema, sem usuário nem caminho); sem esquema ou host, "cannot be serialized" (conferido depois do parse);
//  - readerAuth (por DocRequest) e readerAuthAll (só na 1.1): COSE_Sign1 com alg -7 (ES256) no cabeçalho protegido e
//    x5chain (rótulo 33) no não protegido. A assinatura (r||s, 64 bytes) cobre o Sig_structure ["Signature1",
//    protegido, h'', ReaderAuthenticationBytes], com ReaderAuthentication = ["ReaderAuthentication",
//    SessionTranscript, ItemsRequestBytes] (ou ["ReaderAuthenticationAll", SessionTranscript, [ItemsRequestBytes...],
//    DeviceRequestInfoBytes ou null]) e SessionTranscript = [null, null, ["dcapi", SHA-256(CBOR([encryptionInfo em
//    base64 como veio, origem serializada]))]]. Assinatura que não confere: "invalid signature"; sem alg ES256, sem
//    x5chain ou com o certificado ilegível, o readerAuth é ignorado; x5chain no cabeçalho protegido não confere.
//    Cada cadeia válida vira um RequestAuthentication, sem repetir cadeias iguais.
import Foundation

// ---------------------------------------------------------------- CBOR (RFC 8949), só o que o pedido usa

/// um item CBOR decodificado; `bruto` guarda os bytes exatos do item (os nomes "...Bytes" do ISO 18013-5 são os
/// bytes como vieram, não uma recodificação)
internal indirect enum _IDSCBOR: Sendable, Equatable {
    case inteiro(Int64)            // tipos 0 e 1
    case bytes(Data)               // tipo 2
    case texto(String)             // tipo 3
    case lista([_IDSCBOR])         // tipo 4
    case mapa([(_IDSCBOR, _IDSCBOR)], bruto: Data)   // tipo 5
    case marca(UInt64, _IDSCBOR)   // tipo 6
    case booleano(Bool)
    case nulo
    case indefinido
    case real(Double)

    static func == (a: _IDSCBOR, b: _IDSCBOR) -> Bool {
        switch (a, b) {
        case let (.inteiro(x), .inteiro(y)): return x == y
        case let (.bytes(x), .bytes(y)): return x == y
        case let (.texto(x), .texto(y)): return x == y
        case let (.lista(x), .lista(y)): return x == y
        case let (.mapa(_, x), .mapa(_, y)): return x == y
        case let (.marca(t, x), .marca(u, y)): return t == u && x == y
        case let (.booleano(x), .booleano(y)): return x == y
        case (.nulo, .nulo), (.indefinido, .indefinido): return true
        case let (.real(x), .real(y)): return x == y
        default: return false
        }
    }

    subscript(_ chave: String) -> _IDSCBOR? {
        guard case let .mapa(pares, _) = self else { return nil }
        for (k, v) in pares { if case let .texto(s) = k, s == chave { return v } }
        return nil
    }

    subscript(_ rotulo: Int64) -> _IDSCBOR? {
        guard case let .mapa(pares, _) = self else { return nil }
        for (k, v) in pares { if case let .inteiro(n) = k, n == rotulo { return v } }
        return nil
    }

    /// o item sem a marca 18 (COSE_Sign1 marcado)
    var semMarcaCOSE: _IDSCBOR {
        if case let .marca(18, v) = self { return v }
        return self
    }
}

internal struct _IDSFalhaCBOR: Error {}

internal struct _IDSLeitorCBOR {
    let b: [UInt8]
    var i = 0
    var profundidade = 0

    init(_ d: Data) { b = [UInt8](d) }

    /// decodifica um item e exige que ele ocupe todos os bytes
    static func decodificar(_ d: Data) throws -> _IDSCBOR {
        var l = _IDSLeitorCBOR(d)
        let v = try l.item()
        guard l.i == l.b.count else { throw _IDSFalhaCBOR() }
        return v
    }

    mutating func byte() throws -> UInt8 {
        guard i < b.count else { throw _IDSFalhaCBOR() }
        defer { i += 1 }
        return b[i]
    }

    mutating func argumento(_ info: UInt8) throws -> UInt64 {
        switch info {
        case 0..<24: return UInt64(info)
        case 24: return UInt64(try byte())
        case 25, 26, 27:
            let n = info == 25 ? 2 : info == 26 ? 4 : 8
            var v: UInt64 = 0
            for _ in 0..<n { v = v << 8 | UInt64(try byte()) }
            return v
        default: throw _IDSFalhaCBOR()   // 28...30 reservados; 31 (tamanho indefinido) tratado por quem chama
        }
    }

    mutating func pedaco(_ n: UInt64) throws -> [UInt8] {
        guard n <= UInt64(b.count - i) else { throw _IDSFalhaCBOR() }
        defer { i += Int(n) }
        return Array(b[i..<(i + Int(n))])
    }

    mutating func item() throws -> _IDSCBOR {
        profundidade += 1
        defer { profundidade -= 1 }
        guard profundidade < 64 else { throw _IDSFalhaCBOR() }
        let inicio = i
        let ib = try byte()
        let tipo = ib >> 5, info = ib & 0x1f
        switch tipo {
        case 0:
            let v = try argumento(info)
            guard v <= UInt64(Int64.max) else { throw _IDSFalhaCBOR() }
            return .inteiro(Int64(v))
        case 1:
            let v = try argumento(info)
            guard v <= UInt64(Int64.max) else { throw _IDSFalhaCBOR() }
            return .inteiro(-1 - Int64(v))
        case 2, 3:
            var bytes: [UInt8] = []
            if info == 31 {   // cadeia em pedaços
                while true {
                    if i < b.count, b[i] == 0xff { i += 1; break }
                    let p = try byte()
                    guard p >> 5 == tipo, p & 0x1f != 31 else { throw _IDSFalhaCBOR() }
                    bytes += try pedaco(try argumento(p & 0x1f))
                }
            } else {
                bytes = try pedaco(try argumento(info))
            }
            if tipo == 2 { return .bytes(Data(bytes)) }
            guard let s = String(bytes: bytes, encoding: .utf8) else { throw _IDSFalhaCBOR() }
            return .texto(s)
        case 4:
            var itens: [_IDSCBOR] = []
            if info == 31 {
                while true {
                    if i < b.count, b[i] == 0xff { i += 1; break }
                    itens.append(try item())
                }
            } else {
                let n = try argumento(info)
                guard n <= UInt64(b.count - i) else { throw _IDSFalhaCBOR() }
                for _ in 0..<n { itens.append(try item()) }
            }
            return .lista(itens)
        case 5:
            var pares: [(_IDSCBOR, _IDSCBOR)] = []
            if info == 31 {
                while true {
                    if i < b.count, b[i] == 0xff { i += 1; break }
                    pares.append((try item(), try item()))
                }
            } else {
                let n = try argumento(info)
                guard n <= UInt64(b.count - i) else { throw _IDSFalhaCBOR() }
                for _ in 0..<n { pares.append((try item(), try item())) }
            }
            return .mapa(pares, bruto: Data(b[inicio..<i]))
        case 6:
            return .marca(try argumento(info), try item())
        default:
            switch info {
            case 20: return .booleano(false)
            case 21: return .booleano(true)
            case 22: return .nulo
            case 23: return .indefinido
            case 25:
                let h = UInt16(try argumento(25))   // meia precisão, sem o Float16 (ausente no x86_64)
                let exp = Int(h >> 10 & 0x1f), man = Double(h & 0x3ff)
                let mag = exp == 0 ? man * 0x1p-24 : exp == 31 ? (man == 0 ? Double.infinity : Double.nan)
                    : (1 + man / 1024) * Double(sign: .plus, exponent: exp - 15, significand: 1)
                return .real(h & 0x8000 != 0 ? -mag : mag)
            case 26: return .real(Double(Float(bitPattern: UInt32(try argumento(26)))))
            case 27: return .real(Double(bitPattern: try argumento(27)))
            default:
                if info < 24 { return .inteiro(Int64(info)) }   // simples sem nome: só o valor
                throw _IDSFalhaCBOR()
            }
        }
    }
}

/// codificação CBOR na forma mais curta (a dos exemplos do ISO 18013-5), para os SessionTranscript e Sig_structure
internal enum _IDSEscritorCBOR {
    static func cabecalho(_ tipo: UInt8, _ n: UInt64, _ s: inout [UInt8]) {
        let t = tipo << 5
        switch n {
        case 0..<24: s.append(t | UInt8(n))
        case 24..<0x100: s += [t | 24, UInt8(n)]
        case 0x100..<0x10000: s += [t | 25, UInt8(n >> 8), UInt8(n & 0xff)]
        case 0x10000..<0x1_0000_0000: s += [t | 26] + (0..<4).reversed().map { UInt8((n >> (8 * UInt64($0))) & 0xff) }
        default: s += [t | 27] + (0..<8).reversed().map { UInt8((n >> (8 * UInt64($0))) & 0xff) }
        }
    }

    static func codificar(_ v: _IDSCBOR) -> Data {
        var s: [UInt8] = []
        escrever(v, &s)
        return Data(s)
    }

    static func escrever(_ v: _IDSCBOR, _ s: inout [UInt8]) {
        switch v {
        case let .inteiro(n): n >= 0 ? cabecalho(0, UInt64(n), &s) : cabecalho(1, UInt64(-1 - n), &s)
        case let .bytes(d): cabecalho(2, UInt64(d.count), &s); s += [UInt8](d)
        case let .texto(t): let u = [UInt8](t.utf8); cabecalho(3, UInt64(u.count), &s); s += u
        case let .lista(l): cabecalho(4, UInt64(l.count), &s); for x in l { escrever(x, &s) }
        case let .mapa(_, bruto): s += [UInt8](bruto)
        case let .marca(t, x): cabecalho(6, t, &s); escrever(x, &s)
        case let .booleano(x): s.append(x ? 0xf5 : 0xf4)
        case .nulo: s.append(0xf6)
        case .indefinido: s.append(0xf7)
        case let .real(d):
            s.append(0xfb)
            let p = d.bitPattern
            s += (0..<8).reversed().map { UInt8((p >> (8 * UInt64($0))) & 0xff) }
        }
    }

    /// #6.24(bstr .cbor X): os bytes de um item embutido
    static func embutido(_ bytes: Data) -> _IDSCBOR { .marca(24, .bytes(bytes)) }
}

// ---------------------------------------------------------------- validador

public struct IdentityDocumentWebPresentmentRawRequestValidator {
    public init() {}

    public func validateISO18013MobileDocumentRequest(_ requestData: Data, origin: URL) throws
        -> ISO18013MobileDocumentRequest {
        try _IDSValidacao(requestData, origin: origin).executar()
    }
}

internal enum _IDSMensagem {
    static let parse = "The given request could not parse into an ISO 18013-7 (Annex C) request."
    static let versao = "The given ISO 18013-5 device request has an unsupported version."
    static let semCasos = "The given ISO 18013-5 device request has version 1.1, but is missing use cases."
    static let indice = "The given use case references a document request index that is out of range."
    static let assinatura = "The request contains an ReaderAuth or ReaderAuthAll structure with an invalid signature."
    static let origem = "The origin of the requesting website cannot be serialized."
}

internal struct _IDSValidacao {
    let dados: Data
    let origem: URL

    init(_ dados: Data, origin: URL) {
        self.dados = dados
        origem = origin
    }

    static func erro(_ m: String) -> IdentityDocumentPresentmentError {
        IdentityDocumentPresentmentError(code: .invalidRequest, debugDescription: m)
    }

    /// base64 do alfabeto da URL ou do padrão, com ou sem "="
    static func base64(_ s: String) -> Data? {
        var t = s.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
        while t.hasSuffix("=") { t.removeLast() }
        guard !t.contains("=") else { return nil }
        let resto = t.count % 4
        if resto == 1 { return nil }
        if resto > 0 { t += String(repeating: "=", count: 4 - resto) }
        return Data(base64Encoded: t)
    }

    /// a serialização ASCII da origem (HTML): esquema://host[:porta]
    static func serializar(_ u: URL) -> String? {
        guard let esquema = u.scheme, !esquema.isEmpty, let host = u.host, !host.isEmpty else { return nil }
        let e = esquema.lowercased()
        guard e != "file" else { return nil }
        var s = "\(esquema)://" + (host.contains(":") && !host.hasPrefix("[") ? "[\(host)]" : host)
        if let p = u.port {
            let padrao = e == "https" || e == "wss" ? 443 : e == "http" || e == "ws" ? 80 : -1
            if p != padrao { s += ":\(p)" }
        }
        return s
    }

    /// um DocRequest já lido: o pedido do documento, os bytes do ItemsRequest e o readerAuth, se veio
    struct Doc {
        var pedido: ISO18013MobileDocumentRequest.DocumentRequest
        var itensBytes: Data
        var leitor: _IDSCBOR?
    }

    struct FalhaParse: Error { let m: String }

    func executar() throws -> ISO18013MobileDocumentRequest {
        let lido: (ISO18013MobileDocumentRequest, [Doc], _IDSCBOR?, Data?, Bool, String)
        do { lido = try ler() } catch let f as FalhaParse { throw Self.erro(f.m) } catch { throw Self.erro(_IDSMensagem.parse) }
        let (resultado, docs, tudo, infoBytes, v11, eiTexto) = lido
        guard let origemTexto = Self.serializar(origem) else { throw Self.erro(_IDSMensagem.origem) }

        // SessionTranscript do anexo C: [null, null, ["dcapi", SHA-256(CBOR([encryptionInfo, origem]))]]
        let info = _IDSEscritorCBOR.codificar(.lista([.texto(eiTexto), .texto(origemTexto)]))
        let transcricao: _IDSCBOR = .lista([.nulo, .nulo, .lista([.texto("dcapi"), .bytes(Self.sha256(info))])])

        var cadeias: [[Data]] = []
        func verificar(_ ra: _IDSCBOR, _ carga: _IDSCBOR) throws -> [Data]? {
            do { return try Self.verificar(ra, carga: carga) } catch let f as FalhaParse { throw Self.erro(f.m) }
        }
        func juntar(_ c: [Data]?) { if let c, !cadeias.contains(c) { cadeias.append(c) } }
        for d in docs {
            guard let ra = d.leitor else { continue }
            let carga: _IDSCBOR = .lista([.texto("ReaderAuthentication"), transcricao, _IDSEscritorCBOR.embutido(d.itensBytes)])
            juntar(try verificar(ra, carga))
        }
        if v11, case let .lista(todos)? = tudo {
            let itens: _IDSCBOR = .lista(docs.map { _IDSEscritorCBOR.embutido($0.itensBytes) })
            let infoItem: _IDSCBOR = infoBytes.map { _IDSEscritorCBOR.embutido($0) } ?? .nulo
            let carga: _IDSCBOR = .lista([.texto("ReaderAuthenticationAll"), transcricao, itens, infoItem])
            for ra in todos { juntar(try verificar(ra, carga)) }
        }
        var r = resultado
        r.requestAuthentications = cadeias.map { ISO18013MobileDocumentRequest.RequestAuthentication(der: $0) }
        return r
    }

    static func sha256(_ d: Data) -> Data {
        var md = [UInt8](repeating: 0, count: 32)
        d.withUnsafeBytes { p in _ = CC_SHA256(p.baseAddress ?? UnsafeRawPointer(bitPattern: 1)!, UInt32(d.count), &md) }
        return Data(md)
    }

    /// confere um COSE_Sign1 de leitor; devolve a cadeia (DER) se a assinatura confere, nil se o readerAuth não dá
    /// para verificar (sem ES256, sem x5chain, certificado ilegível) e lança se a assinatura não confere
    static func verificar(_ item: _IDSCBOR, carga: _IDSCBOR) throws -> [Data]? {
        guard case let .lista(c) = item.semMarcaCOSE, c.count == 4,
              case let .bytes(protegido) = c[0] else { throw FalhaParse(m: _IDSMensagem.parse) }
        let naoProtegido = c[1]
        guard case .mapa = naoProtegido, case let .bytes(assinatura) = c[3] else { throw FalhaParse(m: _IDSMensagem.parse) }
        let cabecalho: _IDSCBOR = protegido.isEmpty ? .mapa([], bruto: Data([0xa0])) : ((try? _IDSLeitorCBOR.decodificar(protegido)) ?? .nulo)
        guard case .mapa = cabecalho, cabecalho[Int64(1)] == .inteiro(-7) else { return nil }
        if cabecalho[Int64(33)] != nil { throw erro(_IDSMensagem.assinatura) }
        var cadeia: [Data] = []
        switch naoProtegido[Int64(33)] {
        case let .bytes(d)?: cadeia = [d]
        case let .lista(l)?:
            for x in l { guard case let .bytes(d) = x else { return nil }; cadeia.append(d) }
        default: return nil
        }
        guard let folha = cadeia.first, let cert = SecCertificateCreateWithData(nil, _idsCFData(folha)),
              let chave = SecCertificateCopyKey(cert) else { return nil }
        let cargaBytes = _IDSEscritorCBOR.codificar(_IDSEscritorCBOR.embutido(_IDSEscritorCBOR.codificar(carga)))
        let estrutura = _IDSEscritorCBOR.codificar(.lista([.texto("Signature1"), .bytes(protegido), .bytes(Data()), .bytes(cargaBytes)]))
        guard assinatura.count == 64,
              SecKeyVerifySignature(chave, kSecKeyAlgorithmECDSASignatureMessageRFC4754SHA256, _idsCFData(estrutura),
                                    _idsCFData(assinatura), nil)
        else { throw erro(_IDSMensagem.assinatura) }
        return cadeia
    }

    /// COSE_Sign1 = [protegido: bstr, não protegido: mapa, carga: bstr / nil, assinatura: bstr], marcado ou não
    static func conferirCOSE(_ v: _IDSCBOR) throws {
        guard case let .lista(c) = v.semMarcaCOSE, c.count == 4, case .bytes = c[0], case .mapa = c[1],
              case .bytes = c[3] else { throw FalhaParse(m: _IDSMensagem.parse) }
        switch c[2] {
        case .bytes, .nulo: break
        default: throw FalhaParse(m: _IDSMensagem.parse)
        }
    }

    /// o conteúdo de um #6.24(bstr), de um bstr sem a marca ou o próprio mapa; devolve o item e os bytes dele
    static func embutido(_ v: _IDSCBOR?) throws -> (_IDSCBOR, Data) {
        switch v {
        case let .marca(24, .bytes(d))?, let .bytes(d)?: return (try _IDSLeitorCBOR.decodificar(d), d)
        case let .mapa(p, bruto)?: return (.mapa(p, bruto: bruto), bruto)
        default: throw FalhaParse(m: _IDSMensagem.parse)
        }
    }

    func ler() throws -> (ISO18013MobileDocumentRequest, [Doc], _IDSCBOR?, Data?, Bool, String) {
        guard let json = _IDSJSON.objetoDeTextos(dados),
              let drTexto = json["deviceRequest"], let eiTexto = json["encryptionInfo"],
              let drDados = Self.base64(drTexto), let eiDados = Self.base64(eiTexto) else { throw FalhaParse(m: _IDSMensagem.parse) }

        // EncryptionInfo = ["dcapi", {"nonce": bstr, "recipientPublicKey": COSE_Key}]
        let ei = try _IDSLeitorCBOR.decodificar(eiDados)
        guard case let .lista(eiLista) = ei, eiLista.count == 2, eiLista[0] == .texto("dcapi"),
              case .bytes? = eiLista[1]["nonce"], case .mapa? = eiLista[1]["recipientPublicKey"]
        else { throw FalhaParse(m: _IDSMensagem.parse) }

        let dr = try _IDSLeitorCBOR.decodificar(drDados)
        guard case let .texto(versao)? = dr["version"], case let .lista(docReqs)? = dr["docRequests"]
        else { throw FalhaParse(m: _IDSMensagem.parse) }

        var docs: [Doc] = []
        for d in docReqs {
            guard case .mapa = d else { throw FalhaParse(m: _IDSMensagem.parse) }
            let (itens, bytes) = try Self.embutido(d["itemsRequest"])
            guard case let .texto(tipo)? = itens["docType"], case let .mapa(nss, _)? = itens["nameSpaces"]
            else { throw FalhaParse(m: _IDSMensagem.parse) }
            var namespaces: [String: [String: ISO18013MobileDocumentRequest.ElementInfo]] = [:]
            for (k, v) in nss {
                guard case let .texto(ns) = k, case let .mapa(els, _) = v else { throw FalhaParse(m: _IDSMensagem.parse) }
                var m: [String: ISO18013MobileDocumentRequest.ElementInfo] = [:]
                for (ek, ev) in els {
                    guard case let .texto(e) = ek, case let .booleano(reter) = ev else { throw FalhaParse(m: _IDSMensagem.parse) }
                    m[e] = .init(isRetaining: reter)
                }
                namespaces[ns] = m
            }
            var pedido = ISO18013MobileDocumentRequest.DocumentRequest(documentType: tipo, namespaces: namespaces)
            if let ri = itens["requestInfo"] {
                guard case let .mapa(pares, _) = ri else { throw FalhaParse(m: _IDSMensagem.parse) }
                for (k, v) in pares {
                    guard case let .texto(chave) = k else { throw FalhaParse(m: _IDSMensagem.parse) }
                    if chave == "issuerIdentifiers" {
                        guard case let .lista(ids) = v else { throw FalhaParse(m: _IDSMensagem.parse) }
                        pedido.issuerKeyIdentifiers = try ids.map {
                            guard case let .bytes(b) = $0 else { throw FalhaParse(m: _IDSMensagem.parse) }
                            return b
                        }
                    } else {
                        pedido._extensoes[chave] = v
                    }
                }
            }
            let leitor = d["readerAuth"]
            if let l = leitor { try Self.conferirCOSE(l) }   // o tipo do COSE_Sign1 é conferido já no parse
            docs.append(Doc(pedido: pedido, itensBytes: bytes, leitor: leitor))
        }

        var apresentacoes: [ISO18013MobileDocumentRequest.PresentmentRequest] = []
        var infoBytes: Data?
        var tudo: _IDSCBOR?
        switch versao {
        case "1.0":
            apresentacoes = [.init(documentRequestSets: docs.map { .init(requests: [$0.pedido]) }, isMandatory: true)]
        case "1.1":
            if let ra = dr["readerAuthAll"] {
                guard case let .lista(l) = ra else { throw FalhaParse(m: _IDSMensagem.parse) }
                for x in l { try Self.conferirCOSE(x) }
                tudo = ra
            }
            guard let dri = dr["deviceRequestInfo"] else { throw FalhaParse(m: _IDSMensagem.semCasos) }
            let (info, bytes) = try Self.embutido(dri)
            infoBytes = bytes
            guard case let .lista(casos)? = info["useCases"], !casos.isEmpty else { throw FalhaParse(m: _IDSMensagem.semCasos) }
            for caso in casos {
                guard case let .booleano(obrigatorio)? = caso["mandatory"], case let .lista(conjuntos)? = caso["documentSets"]
                else { throw FalhaParse(m: _IDSMensagem.parse) }
                var sets: [ISO18013MobileDocumentRequest.DocumentRequestSet] = []
                for c in conjuntos {
                    guard case let .lista(indices) = c else { throw FalhaParse(m: _IDSMensagem.parse) }
                    var pedidos: [ISO18013MobileDocumentRequest.DocumentRequest] = []
                    for x in indices {
                        guard case let .inteiro(n) = x, n >= 0 else { throw FalhaParse(m: _IDSMensagem.parse) }
                        guard n < Int64(docs.count) else { throw FalhaParse(m: _IDSMensagem.indice) }
                        pedidos.append(docs[Int(n)].pedido)
                    }
                    sets.append(.init(requests: pedidos))
                }
                apresentacoes.append(.init(documentRequestSets: sets, isMandatory: obrigatorio))
            }
        default:
            throw FalhaParse(m: _IDSMensagem.versao)
        }
        return (ISO18013MobileDocumentRequest(presentmentRequests: apresentacoes, requestAuthentications: []),
                docs, tudo, infoBytes, versao == "1.1", eiTexto)
    }
}

// ---------------------------------------------------------------- JSON

/// leitor JSON (RFC 8259) do objeto de topo do pedido: devolve as chaves cujo valor é texto e valida o resto (o
/// Foundation do mOS não traz o JSONSerialization para os overlays)
internal struct _IDSJSON {
    let b: [UInt8]
    var i = 0

    static func objetoDeTextos(_ d: Data) -> [String: String]? {
        var j = _IDSJSON(b: [UInt8](d))
        j.espacos()
        guard j.i < j.b.count, j.b[j.i] == UInt8(ascii: "{") else { return nil }
        var saida: [String: String] = [:]
        guard j.objeto(&saida, profundidade: 0) else { return nil }
        j.espacos()
        return j.i == j.b.count ? saida : nil
    }

    mutating func espacos() {
        while i < b.count, b[i] == 0x20 || b[i] == 0x09 || b[i] == 0x0a || b[i] == 0x0d { i += 1 }
    }

    mutating func objeto(_ topo: inout [String: String], profundidade: Int) -> Bool {
        guard profundidade < 64 else { return false }
        i += 1
        espacos()
        if i < b.count, b[i] == UInt8(ascii: "}") { i += 1; return true }
        while true {
            espacos()
            guard let k = texto() else { return false }
            espacos()
            guard i < b.count, b[i] == UInt8(ascii: ":") else { return false }
            i += 1
            espacos()
            if profundidade == 0, i < b.count, b[i] == UInt8(ascii: "\"") {
                guard let v = texto() else { return false }
                topo[k] = v
            } else {
                guard valor(profundidade + 1) else { return false }
            }
            espacos()
            guard i < b.count else { return false }
            if b[i] == UInt8(ascii: ",") { i += 1; continue }
            if b[i] == UInt8(ascii: "}") { i += 1; return true }
            return false
        }
    }

    mutating func valor(_ profundidade: Int) -> Bool {
        guard profundidade < 64, i < b.count else { return false }
        switch b[i] {
        case UInt8(ascii: "\""): return texto() != nil
        case UInt8(ascii: "{"):
            var lixo: [String: String] = [:]
            return objeto(&lixo, profundidade: profundidade)
        case UInt8(ascii: "["):
            i += 1
            espacos()
            if i < b.count, b[i] == UInt8(ascii: "]") { i += 1; return true }
            while true {
                espacos()
                guard valor(profundidade + 1) else { return false }
                espacos()
                guard i < b.count else { return false }
                if b[i] == UInt8(ascii: ",") { i += 1; continue }
                if b[i] == UInt8(ascii: "]") { i += 1; return true }
                return false
            }
        case UInt8(ascii: "t"): return palavra("true")
        case UInt8(ascii: "f"): return palavra("false")
        case UInt8(ascii: "n"): return palavra("null")
        default: return numero()
        }
    }

    mutating func palavra(_ p: String) -> Bool {
        let u = [UInt8](p.utf8)
        guard b.count - i >= u.count, Array(b[i..<(i + u.count)]) == u else { return false }
        i += u.count
        return true
    }

    mutating func numero() -> Bool {
        let inicio = i
        if i < b.count, b[i] == UInt8(ascii: "-") { i += 1 }
        let digitos = i
        while i < b.count, (0x30...0x39).contains(b[i]) { i += 1 }
        guard i > digitos else { return false }
        if i < b.count, b[i] == UInt8(ascii: ".") {
            i += 1
            let f = i
            while i < b.count, (0x30...0x39).contains(b[i]) { i += 1 }
            guard i > f else { return false }
        }
        if i < b.count, b[i] == UInt8(ascii: "e") || b[i] == UInt8(ascii: "E") {
            i += 1
            if i < b.count, b[i] == UInt8(ascii: "+") || b[i] == UInt8(ascii: "-") { i += 1 }
            let e = i
            while i < b.count, (0x30...0x39).contains(b[i]) { i += 1 }
            guard i > e else { return false }
        }
        return i > inicio
    }

    mutating func hex4() -> UInt32? {
        guard b.count - i >= 4 else { return nil }
        var v: UInt32 = 0
        for _ in 0..<4 {
            let c = b[i]
            i += 1
            switch c {
            case 0x30...0x39: v = v << 4 | UInt32(c - 0x30)
            case 0x41...0x46: v = v << 4 | UInt32(c - 0x37)
            case 0x61...0x66: v = v << 4 | UInt32(c - 0x57)
            default: return nil
            }
        }
        return v
    }

    mutating func texto() -> String? {
        guard i < b.count, b[i] == UInt8(ascii: "\"") else { return nil }
        i += 1
        var u: [UInt8] = []
        while i < b.count {
            let c = b[i]
            i += 1
            if c == UInt8(ascii: "\"") { return String(bytes: u, encoding: .utf8) }
            if c < 0x20 { return nil }
            if c != UInt8(ascii: "\\") { u.append(c); continue }
            guard i < b.count else { return nil }
            let e = b[i]
            i += 1
            switch e {
            case UInt8(ascii: "\""), UInt8(ascii: "\\"), UInt8(ascii: "/"): u.append(e)
            case UInt8(ascii: "b"): u.append(0x08)
            case UInt8(ascii: "f"): u.append(0x0c)
            case UInt8(ascii: "n"): u.append(0x0a)
            case UInt8(ascii: "r"): u.append(0x0d)
            case UInt8(ascii: "t"): u.append(0x09)
            case UInt8(ascii: "u"):
                guard var cp = hex4() else { return nil }
                if (0xd800..<0xdc00).contains(cp) {
                    guard palavra("\\u"), let lo = hex4(), (0xdc00..<0xe000).contains(lo) else { return nil }
                    cp = 0x10000 + ((cp - 0xd800) << 10) + (lo - 0xdc00)
                }
                guard let s = Unicode.Scalar(cp) else { return nil }
                u += Array(String(Character(s)).utf8)
            default: return nil
            }
        }
        return nil
    }
}

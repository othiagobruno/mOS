// mOS — FoundationModels (macOS 27): a LanguageModelSession com qualquer LanguageModel. Os inicializadores novos
// aceitam `some LanguageModel`; com o SystemLanguageModel tudo segue como antes (sem o modelo no mOS, o pedido termina
// com GenerationError.assetsUnavailable). Com outro modelo — o Private Cloud Compute ou um modelo do próprio app — a
// sessão faz o que o macOS faz: monta o LanguageModelExecutorGenerationRequest com o transcript, as ferramentas e as
// opções, chama o respond(to:model:streamingInto:) do executor, junta os eventos do canal em entradas do transcript
// (raciocínio, chamadas de ferramenta, dados e a resposta), chama as ferramentas pedidas e repete até o modelo
// responder, e devolve o conteúdo (texto ou o tipo Generable pedido).

import Foundation
import Observation

/// O estado da sessão que o macOS 27 acrescentou: o modelo que não é o do sistema, as instruções e o perfil dinâmicos,
/// as ferramentas que eles trazem e as propriedades da sessão.
final class EstadoSessaoOnda11: @unchecked Sendable {
    var modelo: (any LanguageModel)?
    var instrucoesDinamicas: AnyDynamicInstructions?
    var perfil: PerfilResolvido?
    var ferramentasDinamicas: [any Tool] = []
    var propriedades: SessionPropertyValues?

    deinit {
        // o perfil sai de uso junto com a sessão
        if let p = perfil {
            for f in p.aoDesativar { let c = AcaoPerfil(f); Task { await c.rodar() } }
        }
    }
}

/// Uma ação de ativar/desativar do perfil, levada para a Task que a roda (ela roda no isolamento em que foi criada).
struct AcaoPerfil: @unchecked Sendable {
    let acao: @isolated(any) () async -> Void

    init(_ acao: @escaping @isolated(any) () async -> Void) { self.acao = acao }

    func rodar() async { await acao() }
}

/// O trabalho de um pedido, guardado no ResponseStream até alguém percorrer o fluxo ou chamar collect().
struct ProdutorResposta<Content: Generable>: @unchecked Sendable {
    let executar: () async throws -> LanguageModelSession.Response<Content>
}

extension LanguageModelSession.Response {
    func comoSnapshot() throws -> LanguageModelSession.ResponseStream<Content>.Snapshot {
        LanguageModelSession.ResponseStream<Content>.Snapshot(content: try Content.PartiallyGenerated(rawContent),
                                                              rawContent: rawContent, transcriptEntries: transcriptEntries,
                                                              usage: usage)
    }
}

extension LanguageModelSession.ResponseStream {
    /// Um fluxo com uma resposta já pronta: um snapshot com ela inteira.
    init(pronta resposta: LanguageModelSession.Response<Content>) {
        self.init(falha: nil, produtor: ProdutorResposta { resposta })
    }
}

// MARK: - inicializadores com qualquer modelo

extension LanguageModelSession {
    /// Liga o modelo à sessão: o SystemLanguageModel fica no caminho de sempre; os outros passam pelo executor.
    final func usarModelo(_ model: any LanguageModel) {
        _onda11.modelo = (model is SystemLanguageModel) ? nil : model
    }

    static func modeloDoSistema(_ model: any LanguageModel) -> SystemLanguageModel {
        (model as? SystemLanguageModel) ?? .default
    }

    public convenience init<Failure>(model: some LanguageModel, tools: [any Tool] = [],
                                     @InstructionsBuilder instructions: () throws(Failure) -> Instructions) throws(Failure)
        where Failure: Swift.Error {
        let i = try instructions()
        self.init(modelo: Self.modeloDoSistema(model), ferramentas: tools, instrucoes: i)
        usarModelo(model)
    }

    public convenience init(model: some LanguageModel, tools: [any Tool] = [], transcript: Transcript) {
        self.init(modelo: Self.modeloDoSistema(model), ferramentas: tools, transcript: transcript)
        usarModelo(model)
    }

    public convenience init(model: some LanguageModel, tools: [any Tool] = [], instructions: Instructions? = nil) {
        self.init(modelo: Self.modeloDoSistema(model), ferramentas: tools, instrucoes: instructions)
        usarModelo(model)
    }

    @_disfavoredOverload
    public convenience init(model: some LanguageModel, tools: [any Tool] = [], instructions: String? = nil) {
        self.init(modelo: Self.modeloDoSistema(model), ferramentas: tools, instrucoes: instructions.map { Instructions($0) })
        usarModelo(model)
    }
}

extension LanguageModelSession {
    /// Instruções dinâmicas: avaliadas agora e de novo antes de cada pedido (as SessionProperty podem ter mudado).
    public convenience init(model: some LanguageModel = SystemLanguageModel.default,
                            dynamicInstructions: sending some DynamicInstructions,
                            history: some Collection<Transcript.Entry> = []) {
        self.init(modelo: Self.modeloDoSistema(model), ferramentas: [], transcript: Transcript(entries: history))
        usarModelo(model)
        _onda11.instrucoesDinamicas = AnyDynamicInstructions(dynamicInstructions)
        reavaliarDinamicos()
    }

    /// Um perfil dinâmico: as instruções, o modelo, as opções, o tratamento do histórico e as ações do perfil.
    public convenience init(profile: sending some DynamicProfile, history: some Collection<Transcript.Entry> = []) {
        self.init(modelo: .default, ferramentas: [], transcript: Transcript(entries: history))
        var r = PerfilResolvido()
        ContextoSessao.local.withValue(properties) { resolverPerfil(profile, &r) }
        _onda11.perfil = r
        if let m = r.modelo { usarModelo(m) }
        if let p = r.politica { politica = p }
        _onda11.instrucoesDinamicas = r.instrucoes
        reavaliarDinamicos()
        for f in r.aoAtivar { let c = AcaoPerfil(f); Task { await c.rodar() } }
    }

    /// As propriedades da sessão, lidas e escritas pelas SessionProperty das instruções, perfis e ferramentas.
    public final var properties: SessionPropertyValues {
        if let p = _onda11.propriedades { return p }
        let p = SessionPropertyValues(sessao: self)
        _onda11.propriedades = p
        return p
    }

    /// Avalia de novo as instruções dinâmicas e põe o resultado na primeira entrada do transcript.
    final func reavaliarDinamicos() {
        guard let d = _onda11.instrucoesDinamicas else { return }
        var c = ColetaInstrucoes()
        ContextoSessao.local.withValue(properties) { coletarInstrucoes(d, &c) }
        _onda11.ferramentasDinamicas = c.ferramentas
        let todas = ferramentas + c.ferramentas
        let entrada = Transcript.Entry.instructions(
            Transcript.Instructions(segments: c.segmentos, toolDefinitions: todas.map { Transcript.ToolDefinition(tool: $0) }))
        if let primeira = _transcript.entradas.first, case .instructions = primeira {
            _transcript.entradas[0] = entrada
        } else if !c.segmentos.isEmpty || !todas.isEmpty {
            _transcript.entradas.insert(entrada, at: 0)
        }
    }
}

// MARK: - pedidos

extension LanguageModelSession {
    /// As opções do perfil entram onde o pedido não disse nada.
    final func opcoesComPerfil(_ o: GenerationOptions) -> GenerationOptions {
        guard let p = _onda11.perfil else { return o }
        var r = o
        if r.temperature == nil { r.temperature = p.temperatura }
        if r.sampling == nil { r.sampling = p.amostragem }
        if r.maximumResponseTokens == nil { r.maximumResponseTokens = p.maximoDeTokens }
        if r.toolCallingMode == nil { r.toolCallingMode = p.modoFerramentas }
        return r
    }

    final func contextoComPerfil(_ c: ContextOptions) -> ContextOptions {
        guard let p = _onda11.perfil else { return c }
        var r = c
        if r.reasoningLevel == nil { r.reasoningLevel = p.raciocinio }
        return r
    }

    final func pedirAsync<Content: Generable>(_ prompt: Prompt, formato: Transcript.ResponseFormat?, opcoes: GenerationOptions,
                                              contexto: ContextOptions,
                                              metadados: [String: any ConvertibleToGeneratedContent]) async throws
        -> LanguageModelSession.Response<Content> {
        reavaliarDinamicos()
        let opcoes = opcoesComPerfil(opcoes)
        let contexto = contextoComPerfil(contexto)
        guard let modelo = _onda11.modelo else {
            if let p = _onda11.perfil, !p.aoPrompt.isEmpty, !respondendo {
                let entrada = Transcript.Prompt(metadata: metadados, segments: prompt.segmentos, options: opcoes,
                                                responseFormat: formato, contextOptions: contexto)
                for f in p.aoPrompt { try await f(entrada) }
            }
            throw pedir(prompt, formato: formato, opcoes: opcoes, contexto: contexto, metadados: metadados)
        }
        if respondendo { throw GenerationError.concurrentRequests(.init(debugDescription: "a sessão já está respondendo")) }
        let entrada = Transcript.Prompt(metadata: metadados, segments: prompt.segmentos, options: opcoes,
                                        responseFormat: formato, contextOptions: contexto)
        let inicio = _transcript.entradas.count
        _transcript.entradas.append(.prompt(entrada))
        respondendo = true
        defer { respondendo = false }
        do {
            if let p = _onda11.perfil { for f in p.aoPrompt { try await f(entrada) } }
            return try await executarModelo(modelo, inicio: inicio, formato: formato, opcoes: opcoes, contexto: contexto,
                                            metadados: metadados)
        } catch {
            if politica?.reverte == true, inicio <= _transcript.entradas.count {
                _transcript.entradas.removeSubrange(inicio...)
            }
            throw error
        }
    }

    final func fluxoAsync<Content: Generable>(_ prompt: Prompt, formato: Transcript.ResponseFormat?, opcoes: GenerationOptions,
                                              contexto: ContextOptions,
                                              metadados: [String: any ConvertibleToGeneratedContent])
        -> ResponseStream<Content> {
        guard _onda11.modelo != nil else {
            reavaliarDinamicos()
            return ResponseStream<Content>(falha: pedir(prompt, formato: formato, opcoes: opcoesComPerfil(opcoes),
                                                        contexto: contextoComPerfil(contexto), metadados: metadados))
        }
        let caixa = CaixaPedido(prompt: prompt, metadados: metadados)
        return ResponseStream<Content>(falha: nil, produtor: ProdutorResposta { [self] in
            try await self.pedirAsync(caixa.prompt, formato: formato, opcoes: opcoes, contexto: contexto,
                                      metadados: caixa.metadados)
        })
    }

    /// Roda o executor do modelo até ele responder sem pedir ferramenta.
    final func executarModelo<M: LanguageModel, Content: Generable>(_ modelo: M, inicio: Int,
                                                                   formato: Transcript.ResponseFormat?,
                                                                   opcoes: GenerationOptions, contexto: ContextOptions,
                                                                   metadados: [String: any ConvertibleToGeneratedContent])
        async throws -> LanguageModelSession.Response<Content> {
        let executor = try M.Executor(configuration: modelo.executorConfiguration)
        let todas = ferramentas + _onda11.ferramentasDinamicas
        let semFerramentas = opcoes.toolCallingMode?.kind == .disallowed
        var esquema: GenerationSchema?
        if let f = formato, case .schema(let s) = f.kind { esquema = s }
        var usoTotal = LanguageModelSession.Usage.zero
        for _ in 0..<32 {
            var historico = Array(_transcript.entradas)
            if let t = _onda11.perfil?.transformaHistorico { historico = t(historico) }
            let pedido = LanguageModelExecutorGenerationRequest(
                id: UUID(), transcript: Transcript(entries: historico),
                enabledTools: semFerramentas ? [] : todas.map { Transcript.ToolDefinition(tool: $0) }, schema: esquema,
                generationOptions: opcoes, contextOptions: contexto, metadata: metadados)
            let canal = LanguageModelExecutorGenerationChannel()
            do {
                try await executor.respond(to: pedido, model: modelo, streamingInto: canal)
                canal.caixa.terminar(nil)
            } catch {
                canal.caixa.terminar(error)
                throw error
            }
            var acc = AcumuladorCanal()
            for try await ev in canal { acc.aplicar(ev) }
            usoTotal = usoTotal.somando(acc.uso)
            _uso = _uso.somando(acc.uso)
            let novas = acc.entradas()
            for e in novas {
                _transcript.entradas.append(e)
                if let p = _onda11.perfil {
                    switch e {
                    case .reasoning(let r): for f in p.aoRaciocinio { try await f(r) }
                    case .toolCalls(let tc): for c in tc { for f in p.aoChamarFerramenta { try await f(c) } }
                    default: break
                    }
                }
            }
            let chamadas = novas.compactMap { e -> Transcript.ToolCalls? in
                if case .toolCalls(let c) = e { return c }
                return nil
            }
            let resposta = novas.compactMap { e -> Transcript.Response? in
                if case .response(let r) = e { return r }
                return nil
            }.last
            if !chamadas.isEmpty && resposta == nil {
                for grupo in chamadas {
                    for chamada in grupo {
                        let saida = try await chamarFerramenta(chamada, entre: todas)
                        _transcript.entradas.append(.toolOutput(saida))
                        if let p = _onda11.perfil { for f in p.aoSairFerramenta { try await f(chamada, saida) } }
                    }
                }
                continue
            }
            let r = resposta ?? Transcript.Response(assetIDs: [], segments: [])
            if let p = _onda11.perfil { for f in p.aoResponder { try await f(r) } }
            let (conteudo, bruto) = try Self.conteudo(de: r, como: Content.self)
            let fim = _transcript.entradas.endIndex
            let entradas = _transcript.entradas[min(inicio, fim)..<fim]
            return LanguageModelSession.Response<Content>(content: conteudo, rawContent: bruto, transcriptEntries: entradas,
                                                          usage: usoTotal)
        }
        throw GenerationError.decodingFailure(.init(debugDescription: "o modelo pediu ferramentas 32 vezes seguidas sem responder"))
    }

    /// Chama a ferramenta pelo nome com os argumentos que o modelo gerou; a saída vira a entrada toolOutput.
    final func chamarFerramenta(_ chamada: Transcript.ToolCall, entre todas: [any Tool]) async throws -> Transcript.ToolOutput {
        guard let ferramenta = todas.first(where: { $0.name == chamada.toolName }) else {
            throw GenerationError.decodingFailure(.init(debugDescription: "o modelo chamou a ferramenta \(chamada.toolName), que a sessão não tem"))
        }
        do {
            let segmentos = try await Self.chamar(ferramenta, chamada.arguments)
            return Transcript.ToolOutput(id: chamada.id, toolName: chamada.toolName, segments: segmentos)
        } catch {
            throw ToolCallError(tool: ferramenta, underlyingError: error)
        }
    }

    static func chamar<T: Tool>(_ ferramenta: T, _ argumentos: GeneratedContent) async throws -> [Transcript.Segment] {
        let a = try T.Arguments(argumentos)
        let saida = try await ferramenta.call(arguments: a)
        return saida.promptRepresentation.segmentos
    }

    /// O conteúdo da resposta: o texto para String; senão o segmento estruturado ou o JSON do texto, lido como o tipo.
    static func conteudo<Content: Generable>(de r: Transcript.Response, como: Content.Type) throws -> (Content, GeneratedContent) {
        var texto = ""
        var estrutura: GeneratedContent?
        for s in r.segments {
            switch s {
            case .text(let t): texto += t.content
            case .structure(let e): estrutura = e.content
            case .attachment: break
            }
        }
        if Content.self == String.self, let c = texto as? Content {
            return (c, GeneratedContent(texto))
        }
        let bruto = try estrutura ?? GeneratedContent(json: texto)
        return (try Content(bruto), bruto)
    }
}

/// O prompt e os metadados do pedido em fluxo, guardados até o fluxo ser lido.
final class CaixaPedido: @unchecked Sendable {
    let prompt: Prompt
    let metadados: [String: any ConvertibleToGeneratedContent]

    init(prompt: Prompt, metadados: [String: any ConvertibleToGeneratedContent]) {
        self.prompt = prompt
        self.metadados = metadados
    }
}

extension LanguageModelSession.Usage {
    func somando(_ o: LanguageModelSession.Usage) -> LanguageModelSession.Usage {
        var r = self
        r.input.totalTokenCount += o.input.totalTokenCount
        r.input.cachedTokenCount += o.input.cachedTokenCount
        r.output.totalTokenCount += o.output.totalTokenCount
        r.output.reasoningTokenCount += o.output.reasoningTokenCount
        for (k, v) in o.metadata { r.metadata[k] = v }
        return r
    }
}

// MARK: - os eventos do canal viram entradas do transcript

struct AcumuladorCanal {
    struct Texto {
        var segmentos: [Transcript.Segment] = []
        var metadados: [String: GeneratedContent] = [:]
        var assinatura: Data?

        mutating func juntar(_ conteudo: String, id: String?) {
            if let id, let i = segmentos.firstIndex(where: { $0.id == id }), case .text(var t) = segmentos[i] {
                t.content += conteudo
                segmentos[i] = .text(t)
            } else if id == nil, let ultimo = segmentos.last, case .text(var t) = ultimo {
                t.content += conteudo
                segmentos[segmentos.count - 1] = .text(t)
            } else {
                segmentos.append(.text(Transcript.TextSegment(id: id ?? UUID().uuidString, content: conteudo)))
            }
        }

        mutating func trocar(_ conteudo: String, id: String?) {
            if let id, let i = segmentos.firstIndex(where: { $0.id == id }), case .text(var t) = segmentos[i] {
                t.content = conteudo
                segmentos[i] = .text(t)
            } else if id == nil, let i = segmentos.lastIndex(where: { if case .text = $0 { return true }; return false }),
                      case .text(var t) = segmentos[i] {
                t.content = conteudo
                segmentos[i] = .text(t)
            } else {
                segmentos.append(.text(Transcript.TextSegment(id: id ?? UUID().uuidString, content: conteudo)))
            }
        }
    }

    struct Chamada {
        var id: String
        var nome: String
        var argumentos = ""
        var metadados: [String: GeneratedContent] = [:]
    }

    var resposta: Texto?
    var idResposta: String?
    var raciocinio: Texto?
    var idRaciocinio: String?
    var chamadas: [Chamada] = []
    var idChamadas: String?
    var metadadosChamadas: [String: GeneratedContent] = [:]
    var dados: [(String?, LanguageModelExecutorGenerationChannel.DataEntry.Update)] = []
    var uso = LanguageModelSession.Usage.zero

    mutating func usar(_ u: LanguageModelExecutorGenerationChannel.Usage) {
        uso = LanguageModelSession.Usage(
            input: .init(totalTokenCount: u.input.totalTokenCount, cachedTokenCount: u.input.cachedTokenCount),
            output: .init(totalTokenCount: u.output.totalTokenCount, reasoningTokenCount: u.output.reasoningTokenCount),
            metadata: u.metadata)
    }

    mutating func aplicar(_ ev: LanguageModelExecutorGenerationChannel.Event) {
        switch ev.tipo {
        case .response(let r):
            if let id = r.entryID { idResposta = id }
            var t = resposta ?? Texto()
            switch r.action.tipo {
            case .texto(let f): t.juntar(f.content, id: f.segmentID)
            case .troca(let f): t.trocar(f.content, id: f.segmentID)
            case .anexo(let a): t.segmentos.append(.attachment(a))
            case .tiraAnexo(let id): t.segmentos.removeAll { $0.id == id }
            case .metadados(let m): for (k, v) in m.values { t.metadados[k] = v }
            case .uso(let u): usar(u)
            }
            resposta = t
        case .reasoning(let r):
            if let id = r.entryID { idRaciocinio = id }
            var t = raciocinio ?? Texto()
            switch r.action.tipo {
            case .texto(let f): t.juntar(f.content, id: f.segmentID)
            case .troca(let f): t.trocar(f.content, id: f.segmentID)
            case .assinatura(let a): t.assinatura = a.signature
            case .metadados(let m): for (k, v) in m.values { t.metadados[k] = v }
            case .uso(let u): usar(u)
            }
            raciocinio = t
        case .toolCalls(let c):
            if let id = c.entryID { idChamadas = id }
            switch c.action.tipo {
            case .chamada(let ch):
                var atual = chamadas.first(where: { $0.id == ch.id }) ?? Chamada(id: ch.id, nome: ch.name)
                atual.nome = ch.name
                switch ch.action.tipo {
                case .argumentos(let a): atual.argumentos += a.content
                case .metadados(let m): for (k, v) in m.values { atual.metadados[k] = v }
                }
                if let i = chamadas.firstIndex(where: { $0.id == ch.id }) { chamadas[i] = atual } else { chamadas.append(atual) }
            case .tiraChamada(let id): chamadas.removeAll { $0.id == id }
            case .metadados(let m): for (k, v) in m.values { metadadosChamadas[k] = v }
            case .uso(let u): usar(u)
            }
        case .data(let d):
            dados.append((d.entryID, d.action.atualizacao))
        }
    }

    /// Na ordem do macOS: raciocínio, dados, chamadas de ferramenta e a resposta.
    func entradas() -> [Transcript.Entry] {
        var out: [Transcript.Entry] = []
        if let r = raciocinio {
            out.append(.reasoning(Transcript.Reasoning(id: idRaciocinio ?? UUID().uuidString, metadata: r.metadados,
                                                       segments: r.segmentos, signature: r.assinatura)))
        }
        for (id, u) in dados {
            out.append(.data(Transcript.DataEntry(id: id ?? UUID().uuidString, contentType: u.contentType, content: u.content,
                                                  metadata: u.metadata)))
        }
        if !chamadas.isEmpty {
            let lista = chamadas.map { c -> Transcript.ToolCall in
                let args = (try? GeneratedContent(json: c.argumentos.isEmpty ? "{}" : c.argumentos)) ?? GeneratedContent(c.argumentos)
                return Transcript.ToolCall(id: c.id, metadata: c.metadados, toolName: c.nome, arguments: args)
            }
            out.append(.toolCalls(Transcript.ToolCalls(id: idChamadas ?? UUID().uuidString, lista)))
        }
        if let r = resposta {
            out.append(.response(Transcript.Response(id: idResposta ?? UUID().uuidString, metadata: r.metadados,
                                                     segments: r.segmentos)))
        }
        return out
    }
}

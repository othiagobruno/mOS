// mOS — FoundationModels. A implementação fica nos arquivos FoundationModelsOnda7*.swift desta pasta, com as
// assinaturas do FoundationModels.swiftinterface do SDK (a versão anterior deste arquivo tinha tipos com outra ABI:
// Generable sem requisitos, UseCase como enum, Prompt guardando só texto, respond sem nonisolated(nonsending)):
//   FoundationModelsOnda7JSON.swift        valor JSON interno (leitor tolerante a JSON parcial e escrita)
//   FoundationModelsOnda7Prompt.swift      Prompt, Instructions, builders, Attachment
//   FoundationModelsOnda7Conteudo.swift    GeneratedContent, GenerationID, Generable e os tipos básicos
//   FoundationModelsOnda7Esquema.swift     GenerationGuide, GenerationSchema, DynamicGenerationSchema
//   FoundationModelsOnda7Transcript.swift  Transcript, entradas, segmentos, HistoryView e Codable
//   FoundationModelsOnda7Modelo.swift      SystemLanguageModel (sem modelo no mOS: indisponível)
//   FoundationModelsOnda7Sessao.swift      LanguageModelSession, GenerationOptions, Tool, erros e feedback

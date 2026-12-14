// mOS — DiskImageKit: as configurações de criação e de abertura e os erros do framework.

import Foundation

// MARK: - Criação

/// Cria uma imagem ASIF (formato esparso do macOS). No mOS a criação lança UnsupportedFormatError (DiskImage).
@available(macOS 27.0, *)
public struct ASIFCreationConfiguration: DiskImage.CreationConfiguration {
    public var _mosDestino: URL { _url }
    internal let _url: URL
    internal let _blockCount: Int
    internal let _blockSize: DiskImage.BlockSize

    /// Uma camada ASIF para pôr em cima de outra imagem.
    public static func layer(url: URL, type: DiskImage.LayerType) -> ASIFLayerCreationConfiguration {
        ASIFLayerCreationConfiguration(_url: url, _type: type)
    }
}

/// Cria uma camada ASIF (cache ou sobreposição) para uma pilha.
@available(macOS 27.0, *)
public struct ASIFLayerCreationConfiguration: DiskImage.CreationConfiguration, DiskImage.StackableLayer {
    public var _mosDestino: URL { _url }
    public var _mosTipoDaCamada: DiskImage.LayerType { _type }
    internal let _url: URL
    internal let _type: DiskImage.LayerType
}

/// Cria uma imagem RAW: o arquivo é o disco, com blockCount blocos de 512 bytes.
@available(macOS 27.0, *)
public struct RAWCreationConfiguration: DiskImage.CreationConfiguration {
    public var _mosDestino: URL { _url }
    internal let _url: URL
    internal let _blockCount: Int
}

@available(macOS 27.0, *)
extension DiskImage.CreationConfiguration where Self == ASIFCreationConfiguration {
    public static func asif(url: URL, blockCount: Int, blockSize: DiskImage.BlockSize) -> Self {
        ASIFCreationConfiguration(_url: url, _blockCount: blockCount, _blockSize: blockSize)
    }
}

@available(macOS 27.0, *)
extension DiskImage.CreationConfiguration where Self == ASIFLayerCreationConfiguration {
    @_alwaysEmitIntoClient public static func asifLayer(url: URL, type: DiskImage.LayerType) -> Self {
        ASIFCreationConfiguration.layer(url: url, type: type)
    }
}

@available(macOS 27.0, *)
extension DiskImage.CreationConfiguration where Self == RAWCreationConfiguration {
    public static func raw(url: URL, blockCount: Int) -> Self {
        RAWCreationConfiguration(_url: url, _blockCount: blockCount)
    }
}

// MARK: - Abertura

/// O que abrir e como.
@available(macOS 27.0, *)
public protocol OpenConfigurationProtocol {
    var url: URL { get }
    var mode: OpenConfiguration.Mode { get }
}

@available(macOS 27.0, *)
public struct OpenConfiguration: OpenConfigurationProtocol {
    public enum Mode {
        /// Leitura e gravação quando o arquivo deixa; senão, só leitura.
        case automatic
        case readOnly
        case readWrite
    }
    public let url: URL
    public let mode: Mode
    public init(url: URL, mode: Mode = .automatic) {
        self.url = url
        self.mode = mode
    }
}

@available(macOS 27.0, *)
extension OpenConfigurationProtocol where Self == OpenConfiguration {
    public static func open(url: URL, mode: OpenConfiguration.Mode = .automatic) -> Self {
        OpenConfiguration(url: url, mode: mode)
    }
}

// MARK: - Erros

/// As imagens não podem formar a pilha pedida.
@available(macOS 27.0, *)
public struct IncompatibleStackingError: Error, LocalizedError {
    public let reason: String
    public var errorDescription: String? { "Não foi possível empilhar as imagens de disco: \(reason)" }
}

/// O número de blocos pedido não serve (zero, negativo ou grande demais).
@available(macOS 27.0, *)
public struct InvalidBlockCountError: Error, LocalizedError {
    public var errorDescription: String? { "O número de blocos da imagem de disco não é válido." }
}

/// O arquivo da imagem está danificado.
@available(macOS 27.0, *)
public struct CorruptedImageError: Error, LocalizedError {
    public let underlyingError: any Error
    public var errorDescription: String? { "A imagem de disco está danificada." }
}

/// O formato da imagem não é suportado.
@available(macOS 27.0, *)
public struct UnsupportedFormatError: Error, LocalizedError {
    public let underlyingError: any Error
    public var errorDescription: String? { "O formato da imagem de disco não é suportado." }
}

// mOS — DiskImageKit (macOS 27): criar, abrir e redimensionar imagens de disco por um arquivo.
//
// O que o mOS faz de verdade: a imagem RAW (o arquivo é o disco, bloco a bloco, em blocos de 512 bytes). Criar grava
// o arquivo com blockCount × 512 bytes (substitui um que já exista, como o macOS 27.2); abrir confere o tamanho (um
// arquivo vazio ou fora da medida do bloco não é imagem: UnsupportedFormatError, como no macOS); truncate muda o
// número de blocos (numa imagem aberta só para leitura, EROFS); blockCount, size e blockSize vêm do arquivo aberto.
//
// ASIF (o formato esparso do macOS, assinatura "shdw") não tem especificação pública e o mOS não tem o driver: criar
// uma imagem ASIF, abrir um arquivo ASIF ou pôr uma camada ASIF em cima de uma imagem lança UnsupportedFormatError com
// o erro do macOS para "formato não suportado por este sistema" (com.apple.DiskImages2.ErrorDomain 161). Uma imagem já
// aberta só vira camada de outra se for ASIF: appending(_: DiskImage) lança IncompatibleStackingError.

import Foundation
import Darwin

@available(macOS 27.0, *)
public class DiskImage {
    /// O formato do arquivo da imagem.
    public enum Format {
        case asif
        case raw
        case stack
    }

    /// O papel de uma camada numa pilha de imagens.
    public struct LayerType: Equatable, Sendable {
        internal enum _Tipo: Equatable, Sendable { case cache, overlay }
        internal let _tipo: _Tipo
        internal let _blockCount: Int?

        /// Uma camada de cache: guarda os blocos lidos da camada de baixo.
        public static let cache = LayerType(_tipo: .cache, _blockCount: nil)
        /// Uma camada de sobreposição com o tamanho da camada de baixo: recebe as gravações.
        public static let overlay = LayerType(_tipo: .overlay, _blockCount: nil)
        /// Uma camada de sobreposição com outro número de blocos.
        public static func overlay(blockCount: Int) -> LayerType { LayerType(_tipo: .overlay, _blockCount: blockCount) }

        public static func == (lhs: LayerType, rhs: LayerType) -> Bool {
            lhs._tipo == rhs._tipo && lhs._blockCount == rhs._blockCount
        }
    }

    /// O tamanho de um bloco da imagem.
    public enum BlockSize: Int, CaseIterable, Sendable {
        case bytes512 = 512
        case bytes4096 = 4096
    }

    /// Uma configuração que cria uma imagem nova (.raw, .asif, .asifLayer).
    public protocol CreationConfiguration {
        /// O arquivo que a configuração cria (uso interno do framework).
        var _mosDestino: URL { get }
    }
    /// Uma configuração de camada que pode ir para cima de outra imagem.
    public protocol StackableLayer {
        /// O papel da camada na pilha (uso interno do framework).
        var _mosTipoDaCamada: DiskImage.LayerType { get }
    }

    // ---- estado: o arquivo aberto
    internal let _fd: Int32
    internal let _format: Format
    internal let _blockSize: BlockSize
    internal let _mode: OpenConfiguration.Mode

    /// O número de blocos da imagem (o tamanho do arquivo dividido pelo bloco).
    public var blockCount: Int { _tamanho() / _blockSize.rawValue }
    public var blockSize: BlockSize { _blockSize }
    /// O tamanho da imagem em bytes.
    public var size: Int { _tamanho() }
    /// O papel da imagem numa pilha; nil para uma imagem que não é camada (toda imagem RAW).
    public var layerType: LayerType? { nil }
    /// O identificador da camada; nil para uma imagem que não é camada.
    public var layerUUID: UUID? { nil }
    /// O identificador da camada de baixo; nil para uma imagem que não é camada.
    public var parentUUID: UUID? { nil }
    public var format: Format { _format }
    /// O modo em que a imagem foi aberta (.automatic vira .readWrite ou .readOnly ao abrir).
    public var openMode: OpenConfiguration.Mode { _mode }
    public final let url: URL

    internal init(_url: URL, fd: Int32, format: Format, blockSize: BlockSize, mode: OpenConfiguration.Mode) {
        url = _url
        _fd = fd
        _format = format
        _blockSize = blockSize
        _mode = mode
    }

    /// Cria uma imagem nova a partir da configuração e a deixa aberta para leitura e gravação.
    public convenience init(creating configuration: some CreationConfiguration) throws {
        if let raw = configuration as? RAWCreationConfiguration {
            guard raw._blockCount > 0, raw._blockCount <= Int.max / BlockSize.bytes512.rawValue else {
                throw InvalidBlockCountError()
            }
            let fd = open(raw._url.path, O_RDWR | O_CREAT | O_TRUNC, 0o644)
            if fd < 0 { throw _erroPOSIX() }
            if ftruncate(fd, off_t(raw._blockCount * BlockSize.bytes512.rawValue)) != 0 {
                let e = _erroPOSIX()
                close(fd)
                throw e
            }
            self.init(_url: raw._url, fd: fd, format: .raw, blockSize: .bytes512, mode: .readWrite)
            return
        }
        if let asif = configuration as? ASIFCreationConfiguration, asif._blockCount <= 0 {
            throw InvalidBlockCountError()
        }
        // ASIF e camadas ASIF: sem o driver do formato no mOS (ver o topo do arquivo)
        throw UnsupportedFormatError(underlyingError: _erroFormatoNaoSuportado(configuration._mosDestino, "imagem ASIF"))
    }

    /// Abre uma imagem que já existe.
    public convenience init(opening configuration: some OpenConfigurationProtocol) throws {
        let caminho = configuration.url.path
        var fd: Int32
        var modo = configuration.mode
        switch configuration.mode {
        case .readOnly:
            fd = open(caminho, O_RDONLY)
        case .readWrite:
            fd = open(caminho, O_RDWR)
        case .automatic:
            fd = open(caminho, O_RDWR)
            modo = .readWrite
            if fd < 0 && (errno == EACCES || errno == EROFS || errno == EPERM) {
                fd = open(caminho, O_RDONLY)
                modo = .readOnly
            }
        }
        if fd < 0 { throw _erroPOSIX() }
        var st = stat()
        if fstat(fd, &st) != 0 { let e = _erroPOSIX(); close(fd); throw e }
        if (st.st_mode & S_IFMT) == S_IFDIR { close(fd); throw POSIXError(.EISDIR) }
        var assinatura = [UInt8](repeating: 0, count: 4)
        let lidos = assinatura.withUnsafeMutableBytes { pread(fd, $0.baseAddress, 4, 0) }
        if lidos == 4 && assinatura == Array("shdw".utf8) {
            close(fd)
            throw UnsupportedFormatError(underlyingError: _erroFormatoNaoSuportado(configuration.url, "imagem ASIF"))
        }
        let tamanho = Int(st.st_size)
        if tamanho <= 0 || tamanho % BlockSize.bytes512.rawValue != 0 {
            close(fd)
            throw UnsupportedFormatError(underlyingError: _erroFormatoNaoSuportado(configuration.url,
                                                                                   "tamanho fora da medida do bloco"))
        }
        self.init(_url: configuration.url, fd: fd, format: .raw, blockSize: .bytes512, mode: modo)
    }

    /// Põe outra imagem como camada de cima desta e devolve a pilha.
    public consuming func appending(_ layer: consuming DiskImage) throws -> any StackedImage {
        let motivo = layer._motivoSemPilha
        throw IncompatibleStackingError(reason: motivo)
    }

    /// Cria uma camada nova em cima desta e devolve a pilha.
    public consuming func appending(_ configuration: any CreationConfiguration & StackableLayer) throws -> any StackedImage {
        // a camada nova é ASIF: sem o driver do formato no mOS
        let papel = configuration._mosTipoDaCamada == .cache ? "de cache" : "de sobreposição"
        throw UnsupportedFormatError(underlyingError: _erroFormatoNaoSuportado(configuration._mosDestino,
                                                                               "camada ASIF \(papel)"))
    }

    /// Muda o número de blocos da imagem (aumenta com zeros ou corta o fim).
    public func truncate(blockCount: Int) throws {
        guard blockCount > 0, blockCount <= Int.max / _blockSize.rawValue else { throw InvalidBlockCountError() }
        guard _mode == .readWrite else { throw POSIXError(.EROFS) }
        if ftruncate(_fd, off_t(blockCount * _blockSize.rawValue)) != 0 { throw _erroPOSIX() }
    }

    deinit {
        close(_fd)
    }

    internal var _motivoSemPilha: String {
        "só imagens ASIF viram camadas de uma pilha, e a camada pedida é \(_format == .raw ? "RAW" : "de outro formato")."
    }

    internal func _tamanho() -> Int {
        var st = stat()
        return fstat(_fd, &st) == 0 ? Int(st.st_size) : 0
    }
}

/// O erro do macOS para um formato de imagem que o sistema não lê (com.apple.DiskImages2.ErrorDomain 161).
@available(macOS 27.0, *)
internal func _erroFormatoNaoSuportado(_ url: URL, _ motivo: String) -> NSError {
    NSError(domain: "com.apple.DiskImages2.ErrorDomain", code: 161,
            userInfo: [NSLocalizedDescriptionKey: "O formato da imagem de disco não é suportado por este sistema.",
                       NSLocalizedFailureReasonErrorKey: motivo, "NSFilePath": url.path])
}

@available(macOS 27.0, *)
internal func _erroPOSIX() -> POSIXError {
    POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO)
}

/// Uma pilha de imagens: a de baixo e as camadas por cima dela.
@available(macOS 27.0, *)
public protocol StackedImage: DiskImage {
    var layers: [DiskImage] { get }
}

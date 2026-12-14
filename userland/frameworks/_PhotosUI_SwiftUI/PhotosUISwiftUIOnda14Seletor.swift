// mOS — _PhotosUI_SwiftUI: o PhotosPicker (botão que abre o seletor numa folha, ou o seletor no lugar da view com os
// estilos inline e compact), os ajustes de ambiente do seletor e as folhas de álbum compartilhado.
//
// O seletor mostra a biblioteca do Photos do mOS (a pasta ~/Imagens, a mesma do PHPickerViewController do
// PhotosUI.framework): a busca pelo nome do arquivo, o limite de itens, a seleção numerada (ordered) e a entrega a
// cada toque (continuous). Sem acesso à biblioteca (TCC kTCCServicePhotos), o seletor pede o acesso e fica vazio
// enquanto ele não vem, como o seletor do PhotosUI.framework do mOS.
//
// Os inits públicos do PhotosPicker e o photosPicker(isPresented:) recebem o PHPickerFilter, que é um tipo Swift do
// módulo PhotosUI; esse módulo importa o UIKit, que não convive com o AppKit do SwiftUI no mesmo módulo (ver
// include/_PhotosUI_SwiftUI_mos.h). Eles entram quando o PhotosUI puder ser importado aqui; o filtro chega ao seletor
// como o predicado _MOSPedidoSeletor.filtro (o _mosMatchesMediaType:subtypes: do __PHPickerFilter).
public import Foundation
public import OpenSwiftUI
public import UniformTypeIdentifiers

// MARK: - ambiente do seletor

internal struct _MOSAmbienteSeletor {
    var estilo: PhotosPickerStyle = .presentation
    var acessorios: Visibility = .automatic
    var bordasAcessorios: Edge.Set = .all
    var desativadas: PHPickerCapabilities = []
    var busca: String? = nil
}

internal struct _MOSChaveSeletor: EnvironmentKey {
    static let defaultValue = _MOSAmbienteSeletor()
}

extension EnvironmentValues {
    internal var _mosSeletorFotos: _MOSAmbienteSeletor {
        get { self[_MOSChaveSeletor.self] }
        set { self[_MOSChaveSeletor.self] = newValue }
    }
}

// MARK: - a biblioteca

internal struct _MOSAssetSeletor: Identifiable {
    let id: String          // identificador local = caminho do arquivo
    let nome: String
    let video: Bool
}

internal enum _MOSBiblioteca {
    /// PHAssetMediaType: 1 imagem, 2 vídeo, 3 áudio; o filtro recebe o tipo e os subtipos do asset
    static func assets(filtro: ((Int, Int) -> Bool)?) -> [_MOSAssetSeletor] {
        let r = PHAsset.fetchAssets(withOptions: nil)
        var out: [_MOSAssetSeletor] = []
        var i = 0
        while i < r.count {
            defer { i += 1 }
            guard let a = r.object(at: i) as? PHAsset else { continue }
            if let filtro, !filtro(a.mediaType, a.mediaSubtypes) { continue }
            let id = a.localIdentifier
            out.append(_MOSAssetSeletor(id: id, nome: URL(fileURLWithPath: id).lastPathComponent, video: a.mediaType == 2))
        }
        return out
    }

    static var autorizada: Bool { PHPhotoLibrary.authorizationStatus() == 3 || PHPhotoLibrary.authorizationStatus() == 4 }
}

// MARK: - a configuração de uma apresentação do seletor

internal struct _MOSPedidoSeletor {
    var limite: Int                     // 0 = sem limite
    var comportamento: PhotosPickerSelectionBehavior
    var filtro: ((Int, Int) -> Bool)?
    var politica: PhotosPickerItem.EncodingDisambiguationPolicy
    var comBiblioteca: Bool             // photoLibrary: dado -> o item leva o identificador
    var atual: [PhotosPickerItem]
    /// nil = cancelado
    var concluir: ([PhotosPickerItem]?) -> Void
}

internal struct _MOSSeletorFotos: View {
    let pedido: _MOSPedidoSeletor
    let embutido: Bool
    let compacto: Bool
    @Environment(\._mosSeletorFotos) private var amb
    @State private var itens: [_MOSAssetSeletor] = []
    @State private var marcados: [String] = []
    @State private var busca: String = ""
    @State private var carregou = false

    private var visiveis: [_MOSAssetSeletor] {
        let b = busca.trimmingCharacters(in: .whitespaces).lowercased()
        return b.isEmpty ? itens : itens.filter { $0.nome.lowercased().contains(b) }
    }

    private var mostraAcoes: Bool {
        !amb.desativadas.contains(.selectionActions) && amb.acessorios != .hidden && !pedido.comportamento._continua
    }

    private func itens(de ids: [String]) -> [PhotosPickerItem] {
        ids.map { PhotosPickerItem(_caminho: $0, identificador: pedido.comBiblioteca ? $0 : nil, politica: pedido.politica) }
    }

    private func carregar() {
        guard !carregou else { return }
        carregou = true
        busca = amb.busca ?? ""
        marcados = pedido.atual.map { $0._caminho }
        if !_MOSBiblioteca.autorizada {
            // como o PHPhotoLibrary: o pedido de acesso passa pelo TCC; com a resposta, a grade é refeita
            PHPhotoLibrary.requestAuthorization { _ in
                Task { @MainActor in itens = _MOSBiblioteca.assets(filtro: pedido.filtro) }
            }
        }
        itens = _MOSBiblioteca.assets(filtro: pedido.filtro)
    }

    private func tocar(_ id: String) {
        if let i = marcados.firstIndex(of: id) {
            marcados.remove(at: i)
        } else {
            if pedido.limite == 1 { marcados = [id] }
            else if pedido.limite == 0 || marcados.count < pedido.limite { marcados.append(id) }
            else { return }
        }
        if pedido.comportamento._continua {
            pedido.concluir(itens(de: marcados))
        } else if pedido.limite == 1 && !embutido {
            // limite 1 com a seleção padrão: o toque já conclui, como no PHPicker
            pedido.concluir(itens(de: marcados))
        }
    }

    private func linha(_ a: _MOSAssetSeletor) -> some View {
        let n = marcados.firstIndex(of: a.id)
        return Button { tocar(a.id) } label: {
            HStack(spacing: 8) {
                Text(verbatim: n == nil ? "○" : (pedido.comportamento._ordenada ? "\(n! + 1)" : "●"))
                    .frame(width: 22)
                Text(verbatim: a.video ? "▶︎" : "▢").foregroundStyle(Color.secondary)
                Text(verbatim: a.nome)
                Spacer()
            }
            .padding(.vertical, 4)
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if mostraAcoes && !compacto {
                HStack {
                    Button("Cancelar") { pedido.concluir(nil) }
                    Spacer()
                    Text(verbatim: marcados.isEmpty ? "Fotos" : "\(marcados.count) selecionado(s)").font(.headline)
                    Spacer()
                    Button("Adicionar") { pedido.concluir(itens(de: marcados)) }
                }
            }
            if !amb.desativadas.contains(.search) && !compacto {
                TextField("Buscar", text: $busca)
            }
            if visiveis.isEmpty {
                Text(verbatim: _MOSBiblioteca.autorizada ? "Nenhuma foto ou vídeo" : "Sem acesso à biblioteca de fotos")
                    .foregroundStyle(Color.secondary)
                    .frame(maxWidth: .infinity, maxHeight: compacto ? nil : .infinity)
            } else if compacto {
                ScrollView(.horizontal) {
                    HStack(spacing: 12) { ForEach(visiveis) { linha($0) } }
                }
            } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 0) { ForEach(visiveis) { linha($0) } }
                }
            }
        }
        .padding(12)
        .frame(minWidth: embutido ? nil : 420, minHeight: embutido ? nil : (compacto ? nil : 480))
        .onAppear { carregar() }
    }
}

// MARK: - PhotosPicker

internal enum _MOSSelecao: @unchecked Sendable {
    case um(Binding<PhotosPickerItem?>)
    case varios(Binding<[PhotosPickerItem]>)

    var atual: [PhotosPickerItem] {
        switch self {
        case .um(let b): return b.wrappedValue.map { [$0] } ?? []
        case .varios(let b): return b.wrappedValue
        }
    }

    func gravar(_ itens: [PhotosPickerItem]) {
        switch self {
        case .um(let b): b.wrappedValue = itens.first
        case .varios(let b): b.wrappedValue = itens
        }
    }
}

@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
@MainActor @preconcurrency
public struct PhotosPicker<Label>: View where Label: View {
    internal let _selecao: _MOSSelecao
    internal let _limite: Int
    internal let _comportamento: PhotosPickerSelectionBehavior
    internal let _filtro: ((Int, Int) -> Bool)?
    internal let _politica: PhotosPickerItem.EncodingDisambiguationPolicy
    internal let _biblioteca: PHPhotoLibrary?
    internal let _rotulo: Label
    @State private var _mostrando = false
    @Environment(\._mosSeletorFotos) private var _amb

    /// O init que os públicos (selection:matching:preferredItemEncoding:[photoLibrary:]label: e os de título) chamam
    /// com o predicado do PHPickerFilter; limite 0 = sem limite.
    nonisolated internal init(_selecao: _MOSSelecao, limite: Int, comportamento: PhotosPickerSelectionBehavior,
                              filtro: ((Int, Int) -> Bool)?, politica: PhotosPickerItem.EncodingDisambiguationPolicy,
                              biblioteca: PHPhotoLibrary?, rotulo: Label) {
        self._selecao = _selecao; _limite = max(0, limite); _comportamento = comportamento; _filtro = filtro
        _politica = politica; _biblioteca = biblioteca; _rotulo = rotulo
    }

    internal func _pedido(continuo: Bool, fechar: @escaping () -> Void) -> _MOSPedidoSeletor {
        let sel = _selecao
        let comportamento = continuo && !_comportamento._continua
            ? (_comportamento._ordenada ? PhotosPickerSelectionBehavior.continuousAndOrdered : .continuous) : _comportamento
        return _MOSPedidoSeletor(limite: _limite, comportamento: comportamento, filtro: _filtro, politica: _politica,
                                 comBiblioteca: _biblioteca != nil, atual: sel.atual) { itens in
            if let itens { sel.gravar(itens) }
            if itens == nil || !comportamento._continua { fechar() }
        }
    }

    @MainActor @preconcurrency
    public var body: some View {
        Group {
            if _amb.estilo == .presentation {
                Button { _mostrando = true } label: { _rotulo }
                    .sheet(isPresented: $_mostrando) {
                        _MOSSeletorFotos(pedido: _pedido(continuo: false) { _mostrando = false }, embutido: false, compacto: false)
                    }
            } else {
                // inline e compact: o seletor no lugar, entregando a seleção a cada toque (como na Apple)
                _MOSSeletorFotos(pedido: _pedido(continuo: true) {}, embutido: true, compacto: _amb.estilo == .compact)
            }
        }
    }
}

@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
extension PhotosPicker: Sendable {}

// MARK: - os ajustes do seletor

@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
extension View {
    /// presentation (botão + folha), inline (a grade no lugar) ou compact (uma faixa no lugar)
    nonisolated public func photosPickerStyle(_ style: PhotosPickerStyle) -> some View {
        transformEnvironment(\._mosSeletorFotos) { $0.estilo = style }
    }

    /// a barra com Cancelar/Adicionar (e a busca) do seletor; hidden tira as duas
    nonisolated public func photosPickerAccessoryVisibility(_ visibility: Visibility, edges: Edge.Set = .all) -> some View {
        transformEnvironment(\._mosSeletorFotos) { $0.acessorios = visibility; $0.bordasAcessorios = edges }
    }

    /// .search tira a busca; .selectionActions tira Cancelar/Adicionar; o seletor do mOS não tem área de preparação nem
    /// navegação por álbuns
    nonisolated public func photosPickerDisabledCapabilities(_ disabledCapabilities: PHPickerCapabilities) -> some View {
        transformEnvironment(\._mosSeletorFotos) { $0.desativadas = disabledCapabilities }
    }

    /// o texto inicial da busca (pelo nome do arquivo) quando o seletor abre
    @available(iOS 27, macOS 27, visionOS 27, *)
    nonisolated public func photosPickerSearchText(_ searchText: String?) -> some View {
        transformEnvironment(\._mosSeletorFotos) { $0.busca = searchText }
    }
}

// MARK: - álbuns compartilhados

/// Os álbuns compartilhados moram no iCloud Fotos, que o mOS não tem: ao abrir, a folha termina na hora com
/// PHPhotosErrorAccessRestricted (o mesmo do Mac sem iCloud Fotos ligado) e o isPresented volta a false.
internal struct _MOSFolhaAlbumCompartilhado: ViewModifier {
    let apresentado: Binding<Bool>
    let falhar: (NSError) -> Void

    private func conferir(_ aberto: Bool) {
        guard aberto else { return }
        apresentado.wrappedValue = false
        falhar(_MOSErroFotos.erro(_MOSErroFotos.acessoRestrito, "Os álbuns compartilhados precisam do iCloud Fotos"))
    }

    func body(content: Content) -> some View {
        content
            .onAppear { conferir(apresentado.wrappedValue) }
            .onChange(of: apresentado.wrappedValue) { _, novo in conferir(novo) }
    }
}

@available(iOS 26.0, macOS 26.0, visionOS 26.0, *)
extension View {
    nonisolated public func photosSharedAlbumCustomizationSheet(isPresented: Binding<Bool>, albumIdentifier: String?,
                                                                photoLibrary: PHPhotoLibrary,
                                                                onCompletion: (((any Error)?) -> Void)? = nil) -> some View {
        modifier(_MOSFolhaAlbumCompartilhado(apresentado: isPresented) { e in onCompletion?(e) })
    }

    nonisolated public func postToPhotosSharedAlbumSheet(isPresented: Binding<Bool>, items: [PhotosPickerItem],
                                                         photoLibrary: PHPhotoLibrary, defaultAlbumIdentifier: String? = nil,
                                                         completion: ((Result<Void, any Error>) -> Void)? = nil) -> some View {
        modifier(_MOSFolhaAlbumCompartilhado(apresentado: isPresented) { e in completion?(.failure(e)) })
    }


    nonisolated public func photosSharedAlbumPostingSheet(isPresented: Binding<Bool>, items: [PhotosPickerItem],
                                                          defaultAlbumIdentifier: String? = nil, photoLibrary: PHPhotoLibrary,
                                                          completion: ((Result<String, any Error>) -> Void)? = nil) -> some View {
        modifier(_MOSFolhaAlbumCompartilhado(apresentado: isPresented) { e in completion?(.failure(e)) })
    }

}

#!/usr/bin/env python3
"""Cobertura da API pública do SwiftUI e do SwiftUICore do mOS.

O `.tbd` do MacOSX.sdk lista também a implementação interna do SwiftUI da Apple (DisplayList, ViewGraph, Solarium,
FlexInteraction...), que nenhum app chama e que o OpenSwiftUI organiza de outro jeito. A API pública é o que o
`.swiftinterface` declara. Este script mede só ela:

1. compila o `.swiftinterface` x86_64 do SDK em módulo binário (SwiftUICore primeiro, depois o SwiftUI);
2. gera o tbd desse módulo (`-emit-tbd -embed-tbd-for-module`, com um arquivo vazio), ou seja, os símbolos que as
   declarações públicas produzem;
   As declarações `@available(macOS, unavailable)` (visionOS, iOS) ficam de fora (-unavailable-decl-optimization=complete);
3. fica só com os nomes que também estão no `.tbd` do SDK, que é o que o dylib da Apple exporta de fato;
4. compara com a export trie do dylib do SwiftUI do mOS.

Precisa do Xcode (swift-frontend com o SDK do macOS). O passo 1 e 2 levam ~1 min e ficam em cache em
build/cache/swiftui-api-publica/<versão do SDK>.

uso: tools/swiftui-api-publica.py [--dylib SwiftUI] [--faltando PASTA]
  --dylib     o binário do SwiftUI do mOS (padrão: o de build/frentes/swiftui)
  --faltando  escreve em PASTA/faltando-<framework>.txt os nomes que faltam, já demangled
"""
import argparse, importlib.util, os, re, struct, subprocess, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FWS = ['SwiftUICore', 'SwiftUI']   # nesta ordem: o SwiftUI importa o SwiftUICore


def modulo(nome, arquivo):
    sp = importlib.util.spec_from_file_location(nome, os.path.join(RAIZ, 'tools', arquivo))
    m = importlib.util.module_from_spec(sp)
    sp.loader.exec_module(m)
    return m


def sh(*a):
    return subprocess.run(a, check=True, capture_output=True, text=True).stdout.strip()


def exports(binario):
    """Nomes da export trie (LC_DYLD_INFO ou LC_DYLD_EXPORTS_TRIE) de um Mach-O de 64 bits."""
    ma = modulo('macho_alias', 'macho-alias.py')
    b = open(binario, 'rb').read()
    n = struct.unpack_from('<I', b, 16)[0]
    off, eo, es = 32, 0, 0
    for _ in range(n):
        c, s = struct.unpack_from('<II', b, off)
        if c in (ma.LC_DYLD_INFO, ma.LC_DYLD_INFO_ONLY):
            eo, es = struct.unpack_from('<II', b, off + 40)
        elif c == ma.LC_DYLD_EXPORTS_TRIE:
            eo, es = struct.unpack_from('<II', b, off + 8)
        off += s
    return {x.decode() for x in ma.ler_trie(b[eo:eo + es])}


def simbolos_publicos(sdk, cache):
    """{framework: conjunto de nomes públicos que o dylib do SDK exporta}, com cache por versão do SDK."""
    fe = sh('xcrun', '-f', 'swift-frontend')
    cob = modulo('sdk_cobertura', 'sdk-cobertura.py')
    os.makedirs(cache, exist_ok=True)
    vazio = os.path.join(cache, 'vazio.swift')
    open(vazio, 'w').close()
    saida = {}
    for fw in FWS:
        lista = os.path.join(cache, fw + '.publicos-mac.txt')
        if not os.path.exists(lista):
            base = os.path.join(sdk, 'System/Library/Frameworks', fw + '.framework/Versions/A')
            iface = os.path.join(base, 'Modules', fw + '.swiftmodule', 'x86_64-apple-macos.swiftinterface')
            comum = ['-sdk', sdk, '-target', 'x86_64-apple-macos27.0', '-I', cache]
            subprocess.run([fe, '-frontend', '-compile-module-from-interface', iface, '-module-name', fw,
                            '-o', os.path.join(cache, fw + '.swiftmodule')] + comum, check=True)
            tbd = os.path.join(cache, fw + '.tbd')
            obj = os.path.join(cache, 'vazio.o')
            # o arquivo vazio não pode se chamar SwiftUICore (o módulo só aceita ser importado pelo SwiftUI)
            subprocess.run([fe, '-frontend', '-emit-object', vazio, '-o', obj, '-module-name', 'MOSVazio' + fw,
                            '-parse-as-library', '-emit-tbd', '-emit-tbd-path', tbd, '-embed-tbd-for-module', fw,
                            '-tbd-install_name', '/x',
                            # sem as declarações @available(macOS, unavailable): um app de Mac não as chama
                            '-unavailable-decl-optimization=complete'] + comum, check=True)
            os.remove(obj)
            # o tbd sai em JSON, com entradas $ld$hide$... na frente de alguns nomes
            txt = open(tbd, encoding='utf-8', errors='replace').read()
            gerados = {'_' + x.lstrip('_') for x in re.findall(r'_?\$s[A-Za-z0-9_$]+', txt)}
            os.remove(tbd)
            reais = cob.ler_tbd(os.path.join(base, fw + '.tbd'))[1]
            open(lista, 'w').write('\n'.join(sorted(gerados & reais)) + '\n')
        saida[fw] = set(open(lista).read().split())
    return saida


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--dylib', default=os.path.join(
        RAIZ, 'build/frentes/swiftui/swift/objc/dylib/System/Library/Frameworks/SwiftUI.framework/Versions/A/SwiftUI'))
    ap.add_argument('--faltando')
    a = ap.parse_args()
    sdk = sh('xcrun', '--show-sdk-path')
    versao = sh('xcrun', '--show-sdk-version')
    pub = simbolos_publicos(sdk, os.path.join(RAIZ, 'build/cache/swiftui-api-publica', versao))
    tem = exports(a.dylib)   # o SwiftUICore do mOS só reexporta o SwiftUI: os dois saem do mesmo dylib
    tot_p = tot_t = 0
    for fw in FWS:
        p, t = len(pub[fw] & tem), len(pub[fw])
        tot_p += p
        tot_t += t
        print('%s: API pública %d/%d (%.1f%%)' % (fw, p, t, 100.0 * p / max(t, 1)))
        if a.faltando:
            os.makedirs(a.faltando, exist_ok=True)
            falta = sorted(pub[fw] - tem)
            dem = subprocess.run(['xcrun', 'swift-demangle', '--simplified'], input='\n'.join(x[1:] for x in falta),
                                 capture_output=True, text=True).stdout
            open(os.path.join(a.faltando, 'faltando-%s.txt' % fw), 'w').write(dem)
    print('total: %d/%d (%.1f%%)' % (tot_p, tot_t, 100.0 * tot_p / max(tot_t, 1)))


if __name__ == '__main__':
    sys.exit(main())

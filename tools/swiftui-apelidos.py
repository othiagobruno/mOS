#!/usr/bin/env python3
# mOS — gera userland/sdk/swift-objc/SwiftUI/apelidos-sdk.txt, os pares "<nosso nome> <nome do SDK>" que o
# tools/build-swiftui-objc.py põe como apelidos na export trie do SwiftUI.framework (tools/macho-alias.py).
#   tools/swiftui-apelidos.py <SwiftUI do mOS, antes dos apelidos> [MacOSX.sdk]
# O caso: a mesma declaração sai com o contexto de extensão num lado e sem ele no outro. A Apple declara
# EnvironmentValues.dismiss no módulo do tipo (…EnvironmentValuesV7dismiss…), o OpenSwiftUI declara numa extensão no
# outro módulo, que também tem o nome ABI SwiftUI (…EnvironmentValuesVAAE7dismiss…). E o contrário (ForEach.create).
# A entidade é a mesma, então o apelido é o comportamento certo. Só entram pares em que um nome do .tbd do SDK que nos
# falta fica igual a um export nosso ao tirar ou pôr um "AAE" (extensão no módulo de substituição 0). Só nomes do
# .tbd ou das tabelas de lacunas do corpus (docs/lacunas) entram no arquivo.
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def tbd(p):
    return set(re.findall(r"'?(_\$s[^\s,'\]]+)'?", open(p).read()))


def main():
    binario = sys.argv[1]
    sdk = sys.argv[2] if len(sys.argv) > 2 else subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip()
    sdk_nomes = set()
    for fw in ('SwiftUI', 'SwiftUICore'):
        sdk_nomes |= tbd('%s/System/Library/Frameworks/%s.framework/Versions/A/%s.tbd' % (sdk, fw, fw))
    # os nomes que os apps do corpus pedem (docs/lacunas/*.md): binários feitos com SDKs antigos usam a forma antiga do
    # nome (o EnvironmentValues ainda no SwiftUI, sem o contexto de extensão), que o .tbd atual não lista
    lac = os.path.join(ROOT, 'docs', 'lacunas')
    if os.path.isdir(lac):
        for f in sorted(os.listdir(lac)):
            if f.endswith('.md'):
                for linha in open(os.path.join(lac, f), encoding='utf-8'):
                    if '| SwiftUI.framework |' in linha or '| SwiftUICore.framework |' in linha:
                        sdk_nomes |= set(re.findall(r'`(_\$s[^`]+)`', linha))
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import importlib.util
    spec = importlib.util.spec_from_file_location('macho_alias', os.path.join(ROOT, 'tools', 'macho-alias.py'))
    ma = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(ma)
    import struct
    m = open(binario, 'rb').read()
    ncmds = struct.unpack_from('<I', m, 16)[0]
    off, eo, es = 32, 0, 0
    for _ in range(ncmds):
        cmd, csz = struct.unpack_from('<II', m, off)
        if cmd in (ma.LC_DYLD_INFO, ma.LC_DYLD_INFO_ONLY):
            eo, es = struct.unpack_from('<II', m, off + 40)
        elif cmd == ma.LC_DYLD_EXPORTS_TRIE:
            eo, es = struct.unpack_from('<II', m, off + 8)
        off += csz
    nossos = set(n.decode() for n in ma.ler_trie(m[eo:eo + es]))
    dest = os.path.join(ROOT, 'userland', 'sdk', 'swift-objc', 'SwiftUI', 'apelidos-sdk.txt')
    # o binário pode já ter os apelidos da lista anterior: eles não são exports "nossos"
    if os.path.exists(dest):
        for linha in open(dest):
            c = linha.split('#', 1)[0].split()
            if len(c) == 2:
                nossos.discard(c[1])
    falta = sdk_nomes - nossos
    pares = {}
    for o in nossos:                       # nosso com AAE, SDK sem
        i = o.find('AAE')
        while i != -1:
            c = o[:i] + o[i + 3:]
            if c in falta:
                pares.setdefault(c, o)
            i = o.find('AAE', i + 1)
    for f in falta:                        # SDK com AAE, nosso sem
        if f in pares:
            continue
        i = f.find('AAE')
        while i != -1:
            c = f[:i] + f[i + 3:]
            if c in nossos:
                pares[f] = c
                break
            i = f.find('AAE', i + 1)
    with open(dest, 'w') as fp:
        fp.write('# gerado por tools/swiftui-apelidos.py: <export do SwiftUI do mOS> <nome do SDK>, mesma declaração com\n'
                 '# e sem o contexto de extensão. Aplicado por tools/macho-alias.py no link do SwiftUI.framework.\n')
        for sdkn, nosso in sorted(pares.items()):
            fp.write('%s %s\n' % (nosso, sdkn))
    print('%s: %d pares (SDK %d nomes, nossos %d, faltavam %d)' % (dest, len(pares), len(sdk_nomes), len(nossos), len(falta)))


if __name__ == '__main__':
    main()

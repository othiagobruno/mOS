#!/usr/bin/env python3
# mOS — gera userland/sdk/swift-objc/SwiftUI/apelidos-sdk.txt, os pares "<nosso nome> <nome do SDK>" que o
# tools/build-swiftui-objc.py põe como apelidos na export trie do SwiftUI.framework (tools/macho-alias.py).
#   tools/swiftui-apelidos.py <SwiftUI do mOS, antes dos apelidos> [MacOSX.sdk]
# O caso: a mesma declaração sai com o contexto de extensão num lado e sem ele no outro. A Apple declara
# EnvironmentValues.dismiss no módulo do tipo (…EnvironmentValuesV7dismiss…), o OpenSwiftUI declara numa extensão no
# outro módulo, que também tem o nome ABI SwiftUI (…EnvironmentValuesVAAE7dismiss…). E o contrário (ForEach.create).
# A entidade é a mesma, então o apelido é o comportamento certo. Só entram pares em que um nome do .tbd do SDK que nos
# falta fica igual a um export nosso ao tirar ou pôr um "AAE" (extensão no módulo de substituição 0).
# O segundo caso: a mesma assinatura genérica com as restrições em outra ordem. O swiftc ordena as restrições pelo
# nome real do módulo do protocolo: na Apple Swift.Hashable vem antes de SwiftUICore.ShapeStyle; aqui o módulo real
# é OpenSwiftUICore, que vem antes de Swift (…ColorVyACxcSHRzAA10ShapeStyleRz… contra …ColorVyACxcAA10ShapeStyleRzSHRz…).
# O par só entra se os dois nomes têm os mesmos caracteres, o candidato é único e o swift-demangle dá o mesmo texto
# com as cláusulas where ordenadas. O terceiro: um nome do SDK que temos definido mas oculto na tabela de símbolos
# (override de membro ObjC de outro módulo, como NSHostingView.isFlipped) entra como "<nome> <nome>". O quarto: a função async @isolated(any)
# (…YaYAc… no nome) que o nosso swift-frontend compila sem o @isolated(any) (…Yac…). O valor da função é o mesmo, com
# duas palavras e o isolamento guardado no contexto (deslocamento 16, medido no IR do swiftc do Xcode), e a função async
# pula sozinha para o próprio ator ao começar, então o nome do SDK aponta para a nossa entrada. O quinto: um tipo aninhado que o SDK
# declara numa extensão vinda de outro módulo (…AcAE…) e o mOS no próprio módulo do tipo pai (…AC…), às vezes junto com o primeiro caso. Só nomes do .tbd, das tabelas de lacunas do corpus (docs/lacunas) ou dos imports dos apps (docs/swiftui-imports-faltam.tsv) entram.
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def tbd(p):
    return set(re.findall(r"'?(_\$s[^\s,'\]]+)'?", open(p).read()))


def _demangle(nomes):
    try:
        r = subprocess.run(['xcrun', 'swift-demangle', '--compact'], input='\n'.join(nomes), capture_output=True,
                           text=True, check=True)
    except (OSError, subprocess.CalledProcessError):
        return None
    saida = r.stdout.split('\n')
    return saida[:len(nomes)] if len(saida) >= len(nomes) else None


def _where_ordenado(txt):
    """O texto demangled com os itens de cada cláusula `where` (no nível de cima dos <>) em ordem alfabética."""
    out, i = [], 0
    while True:
        j = txt.find(' where ', i)
        if j == -1:
            out.append(txt[i:])
            return ''.join(out)
        out.append(txt[i:j + 7])
        k, prof, itens, ini = j + 7, 0, [], j + 7
        while k < len(txt):
            c = txt[k]
            if c in '<([':
                prof += 1
            elif c in ')]' or (c == '>' and prof > 0):
                prof -= 1
            elif c == '>' and prof == 0:
                break
            elif c == ',' and prof == 0:
                itens.append(txt[ini:k].strip())
                ini = k + 1
            k += 1
        itens.append(txt[ini:k].strip())
        out.append(', '.join(sorted(itens)))
        i = k


def main():
    binario = sys.argv[1]
    sdk = sys.argv[2] if len(sys.argv) > 2 else subprocess.check_output(['xcrun', '--sdk', 'macosx', '--show-sdk-path'], text=True).strip()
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
    # e os que os apps instalados num Mac importam (docs/swiftui-imports-faltam.tsv, o nm -u de 65 apps, primeira coluna
    # sem o "_"): compilados com o SDK interno, pedem a forma sem o contexto de extensão (EnvironmentValuesV13dismiss…)
    tsv = os.path.join(ROOT, 'docs', 'swiftui-imports-faltam.tsv')
    if os.path.exists(tsv):
        for linha in open(tsv, encoding='utf-8'):
            if linha.startswith('$s'):
                sdk_nomes.add('_' + linha.split('\t', 1)[0].strip())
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
    # restrições genéricas em outra ordem (ver o cabeçalho): mesmos caracteres, candidato único, mesmo demangle
    from collections import defaultdict
    por_letras = defaultdict(list)
    for o in nossos - sdk_nomes:
        por_letras[(len(o), ''.join(sorted(o)))].append(o)
    cand = [(f, por_letras[(len(f), ''.join(sorted(f)))][0]) for f in sorted(falta - set(pares))
            if len(por_letras.get((len(f), ''.join(sorted(f))), [])) == 1]
    if cand:
        dm = _demangle([x for par in cand for x in par])
        if dm:
            for n, (f, o) in enumerate(cand):
                a, b = dm[2 * n], dm[2 * n + 1]
                if a != b and _where_ordenado(a) == _where_ordenado(b):
                    pares[f] = o
    # tipo aninhado declarado numa extensão de outro módulo no SDK (Color.ResolvedHDR: …5ColorV…AcAE08ResolvedE0V…) e no
    # próprio módulo do tipo aqui (…AC08ResolvedE0V…): a substituição do tipo pai perde o "<módulo>E" do contexto
    for f in sorted(falta - set(pares)):
        for mt in re.finditer(r'A([a-z]*)([a-z])AE', f):
            c = f[:mt.start()] + 'A' + mt.group(1) + mt.group(2).upper() + f[mt.end():]
            # o membro também pode vir de uma extensão no SDK (Font.resolve(in:) -> Font.Resolved: …4FontVAAE7resolve…)
            k = next((k for k in (c, c.replace('AAE', '', 1)) if k in nossos), None)
            if k:
                pares[f] = k
                break
    # @isolated(any) que o nosso swift-frontend tira do tipo (…yyYaYAcn… no SDK, …yyYacn… aqui; ver o cabeçalho)
    for f in sorted(falta - set(pares)):
        if 'YaYA' not in f:
            continue
        c = f.replace('YaYA', 'Ya')
        for k in (c, c.replace('AAE', '', 1)):
            if k in nossos:
                pares[f] = k
                break
    # nomes do SDK que temos definidos e ocultos (override de membro ObjC de outro módulo): exportados com o próprio nome
    oc = ma.ocultos(m)
    for f in sorted(falta - set(pares)):
        if f.encode() in oc:
            pares[f] = f
    with open(dest, 'w') as fp:
        fp.write('# gerado por tools/swiftui-apelidos.py: <export do SwiftUI do mOS> <nome do SDK>, mesma declaração com\n'
                 '# e sem o contexto de extensão, ou com as restrições genéricas em outra ordem. Aplicado por\n'
                 '# tools/macho-alias.py no link do SwiftUI.framework.\n')
        for sdkn, nosso in sorted(pares.items()):
            fp.write('%s %s\n' % (nosso, sdkn))
    print('%s: %d pares (SDK %d nomes, nossos %d, faltavam %d)' % (dest, len(pares), len(sdk_nomes), len(nossos), len(falta)))


if __name__ == '__main__':
    main()

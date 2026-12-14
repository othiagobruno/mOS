#!/usr/bin/env python3
# mOS — acrescenta apelidos à export trie de uma dylib Mach-O fina (x86_64 ou arm64), depois do link.
#   tools/macho-alias.py <dylib> <pares.txt>
# Cada linha de pares.txt: "<símbolo existente> <apelido>" (com o _ inicial; # comenta). O apelido exporta o mesmo
# endereço e as mesmas flags do símbolo existente, como o -alias do ld64. O linker do zig 0.17.1 não tem -alias_list
# e resolve errado um N_INDR, então o apelido entra aqui, na trie que o dyld e o carregador do mOS
# (kernel/compat/macho.c, trie_find) leem. Pares cujo símbolo não existe ou cujo apelido já existe são ignorados.
# O símbolo existente pode também ser um definido e oculto da tabela de símbolos (um override de membro ObjC de outro
# módulo sai "private external" com library evolution, e a Apple o exporta): o par "<nome> <nome>" o exporta.
# A trie nova vai no fim do arquivo, dentro do __LINKEDIT (que cresce). A tabela de símbolos não muda: o nm não mostra
# os apelidos; o `dyld_info -exports` (ou o `xcrun dyldinfo -export`) mostra.
import struct
import sys

MH_MAGIC_64 = 0xFEEDFACF
LC_SEGMENT_64 = 0x19
LC_DYLD_INFO = 0x22
LC_DYLD_INFO_ONLY = 0x80000022
LC_DYLD_EXPORTS_TRIE = 0x80000033
LC_SYMTAB = 0x2
N_TYPE, N_SECT, N_STAB = 0x0E, 0x0E, 0xE0


def uleb(b, i):
    r = s = 0
    while True:
        c = b[i]
        i += 1
        r |= (c & 0x7F) << s
        s += 7
        if c < 0x80:
            return r, i


def enc_uleb(v):
    out = bytearray()
    while True:
        c = v & 0x7F
        v >>= 7
        if v:
            out.append(c | 0x80)
        else:
            out.append(c)
            return bytes(out)


def ler_trie(t):
    """{nome: bytes da informação terminal}"""
    out = {}
    pilha = [(0, b'')]
    vistos = set()
    while pilha:
        off, pref = pilha.pop()
        if off in vistos or off >= len(t):
            continue
        vistos.add(off)
        tsz, i = uleb(t, off)
        if tsz:
            out[pref] = bytes(t[i:i + tsz])
        i += tsz
        n = t[i]
        i += 1
        for _ in range(n):
            j = t.index(0, i)
            edge = bytes(t[i:j])
            i = j + 1
            co, i = uleb(t, i)
            pilha.append((co, pref + edge))
    return out


class No:
    __slots__ = ('term', 'filhos', 'off')

    def __init__(self):
        self.term = None
        self.filhos = []     # [(aresta, No)]
        self.off = 0


def montar(exports):
    raiz = No()
    # trie por caractere e depois compressão das cadeias sem bifurcação nem terminal
    for nome in sorted(exports):
        n = raiz
        for c in nome:
            ch = bytes([c])
            prox = None
            for e, f in n.filhos:
                if e == ch:
                    prox = f
                    break
            if prox is None:
                prox = No()
                n.filhos.append((ch, prox))
            n = prox
        n.term = exports[nome]

    def comprimir(n):
        novos = []
        for e, f in n.filhos:
            while f.term is None and len(f.filhos) == 1:
                e2, f2 = f.filhos[0]
                e, f = e + e2, f2
            comprimir(f)
            novos.append((e, f))
        n.filhos = novos
    comprimir(raiz)
    ordem = []
    fila = [raiz]
    while fila:
        n = fila.pop(0)
        ordem.append(n)
        fila.extend(f for _, f in n.filhos)

    def tam(n):
        s = 0
        if n.term is not None:
            s += len(enc_uleb(len(n.term))) + len(n.term)
        else:
            s += 1
        s += 1
        for e, f in n.filhos:
            s += len(e) + 1 + len(enc_uleb(f.off))
        return s
    while True:
        mudou = False
        off = 0
        for n in ordem:
            if n.off != off:
                n.off = off
                mudou = True
            off += tam(n)
        if not mudou:
            break
    out = bytearray()
    for n in ordem:
        assert len(out) == n.off
        if n.term is not None:
            out += enc_uleb(len(n.term)) + n.term
        else:
            out.append(0)
        out.append(len(n.filhos))
        for e, f in n.filhos:
            out += e + b'\0' + enc_uleb(f.off)
    while len(out) % 8:
        out.append(0)
    return bytes(out)


def ocultos(m):
    """Os símbolos definidos (N_SECT) da tabela de símbolos: nome -> endereço relativo à base da imagem (o __TEXT)."""
    ncmds = struct.unpack_from('<I', m, 16)[0]
    off, base, st = 32, None, None
    for _ in range(ncmds):
        cmd, csz = struct.unpack_from('<II', m, off)
        if cmd == LC_SEGMENT_64 and m[off + 8:off + 24].rstrip(b'\0') == b'__TEXT':
            base = struct.unpack_from('<Q', m, off + 24)[0]
        elif cmd == LC_SYMTAB:
            st = struct.unpack_from('<IIII', m, off + 8)
        off += csz
    r = {}
    if st is None or base is None:
        return r
    symoff, nsyms, stroff, strsize = st
    for i in range(nsyms):
        strx, ntype, _sect, _desc, valor = struct.unpack_from('<IBBHQ', m, symoff + 16 * i)
        if ntype & N_STAB or (ntype & N_TYPE) != N_SECT:
            continue
        fim = m.index(b'\0', stroff + strx)
        r[bytes(m[stroff + strx:fim])] = valor - base
    return r


def main():
    path, pares_path = sys.argv[1], sys.argv[2]
    m = bytearray(open(path, 'rb').read())
    if struct.unpack_from('<I', m, 0)[0] != MH_MAGIC_64:
        raise SystemExit('%s: não é Mach-O 64 fino' % path)
    ncmds, sizeofcmds = struct.unpack_from('<II', m, 16)
    off = 32
    trie_cmd = None      # (offset do campo export_off, export_size)
    linkedit = None
    for _ in range(ncmds):
        cmd, csz = struct.unpack_from('<II', m, off)
        if cmd == LC_SEGMENT_64 and m[off + 8:off + 24].rstrip(b'\0') == b'__LINKEDIT':
            linkedit = off
        elif cmd in (LC_DYLD_INFO, LC_DYLD_INFO_ONLY):
            trie_cmd = off + 40
        elif cmd == LC_DYLD_EXPORTS_TRIE:
            trie_cmd = off + 8
        off += csz
    if trie_cmd is None or linkedit is None:
        raise SystemExit('%s: sem export trie ou sem __LINKEDIT' % path)
    eo, es = struct.unpack_from('<II', m, trie_cmd)
    exports = ler_trie(m[eo:eo + es])
    novos = 0
    tabela = None
    for linha in open(pares_path):
        linha = linha.split('#', 1)[0].split()
        if len(linha) != 2:
            continue
        alvo, apelido = (s.encode() for s in linha)
        if apelido in exports:
            continue
        if alvo in exports:
            exports[apelido] = exports[alvo]
            novos += 1
            continue
        if tabela is None:
            tabela = ocultos(m)
        if alvo in tabela:
            exports[apelido] = enc_uleb(0) + enc_uleb(tabela[alvo])   # flags 0 (regular), endereço
            novos += 1
    if not novos:
        print('%s: nenhum apelido novo' % path)
        return
    t = montar(exports)
    # a trie nova no fim do arquivo, alinhada a 8, dentro do __LINKEDIT
    while len(m) % 8:
        m.append(0)
    novo_off = len(m)
    m += t
    struct.pack_into('<II', m, trie_cmd, novo_off, len(t))
    vmaddr, vmsize, fileoff, filesize = struct.unpack_from('<QQQQ', m, linkedit + 24)
    filesize = len(m) - fileoff
    pagina = 0x4000
    vmsize = max(vmsize, (filesize + pagina - 1) // pagina * pagina)
    struct.pack_into('<QQQQ', m, linkedit + 24, vmaddr, vmsize, fileoff, filesize)
    open(path, 'wb').write(m)
    print('%s: %d apelido(s) na export trie (%d exports)' % (path, novos, len(exports)))


if __name__ == '__main__':
    main()

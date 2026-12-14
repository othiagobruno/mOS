#!/usr/bin/env python3
# Manifesto de um volume montado pelo macOS no mesmo formato do tools/fsoracle.c, e comparação dos dois.
#   fs_oracle_manifest.py gerar <ponto-de-montagem>      > macos.txt
#   fs_oracle_manifest.py comparar <macos.txt> <mos.txt>  (imprime as diferenças; sai 1 se houver)
# Usado por tools/fs_macos_oracle_test.sh. O macOS é o oráculo: o que o stat/getxattr dele mostra do volume.
import ctypes, os, stat, sys, unicodedata, zlib

IGNORAR = {'.fseventsd', '.Trashes', '.Spotlight-V100', '.TemporaryItems', '.DocumentRevisions-V100'}

libc = ctypes.CDLL(None, use_errno=True)
libc.listxattr.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_int]
libc.listxattr.restype = ctypes.c_ssize_t
libc.getxattr.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint32, ctypes.c_int]
libc.getxattr.restype = ctypes.c_ssize_t
NOFOLLOW = 1


def xattrs(p):
    b = os.fsencode(p)
    n = libc.listxattr(b, None, 0, NOFOLLOW)
    if n <= 0:
        return []
    buf = ctypes.create_string_buffer(n)
    n = libc.listxattr(b, buf, n, NOFOLLOW)
    out = []
    for nm in buf.raw[:n].split(b'\0'):
        if not nm:
            continue
        sz = libc.getxattr(b, nm, None, 0, 0, NOFOLLOW)
        v = ctypes.create_string_buffer(max(sz, 1))
        sz = libc.getxattr(b, nm, v, sz, 0, NOFOLLOW)
        out.append((nm.decode(), sz, zlib.crc32(v.raw[:sz]) & 0xffffffff))
    return out


def gerar(raiz):
    linhas = []

    def walk(d, rel):
        for nome in sorted(os.listdir(d), key=lambda s: unicodedata.normalize('NFC', s).lower()):
            if rel == '' and nome in IGNORAR:
                continue
            p = os.path.join(d, nome)
            r = rel + '/' + unicodedata.normalize('NFC', nome)
            # o macOS acha o nome pela forma NFC (o HFS+ decompõe o nome pedido e compara com o guardado): um nome
            # gravado sem a decomposição canônica certa aparece na listagem mas não abre, nem pelo nome listado
            try:
                os.lstat(os.path.join(d, unicodedata.normalize('NFC', nome)))
                st = os.lstat(p)
            except OSError:
                linhas.append('! %s não abre pelo nome' % r)
                continue
            if stat.S_ISLNK(st.st_mode):
                linhas.append('L %s %s' % (r, os.readlink(p)))
                continue
            if stat.S_ISDIR(st.st_mode):
                linhas.append('D %s %o %x' % (r, st.st_mode & 0o7777, st.st_flags))
            else:
                with open(p, 'rb') as f:
                    dados = f.read()
                linhas.append('F %s %o %d %08x %d %x' % (r, st.st_mode & 0o7777, len(dados),
                                                        zlib.crc32(dados) & 0xffffffff, int(st.st_mtime), st.st_flags))
            for nm, sz, crc in xattrs(p):
                linhas.append('X %s %s %d %08x' % (r, nm, sz, crc))
            if stat.S_ISDIR(st.st_mode):
                walk(p, r)
    walk(raiz, '')
    print('\n'.join(linhas))


def ler(arq, sem_modo=False, sem_mtime=False):
    s = set()
    for l in open(arq, encoding='utf-8', errors='replace'):
        l = l.rstrip('\n')
        if not l or l.startswith('==') or l.startswith('dfs:') or l.startswith('apfs:') or l.startswith('hfs'):
            continue
        partes = l.split(' ')
        comp = partes[1].lstrip('/').split('/') if len(partes) > 1 else []
        if any(c in IGNORAR for c in comp[:2]):     # na raiz do volume (ou de cada volume, com --com-volume)
            continue
        if sem_modo and partes[0] in ('D', 'F') and len(partes) > 2:
            partes[-5 if partes[0] == 'F' else -2] = '*'   # modo (o msdosfs do macOS mostra a máscara da montagem)
            l = ' '.join(partes)
        if sem_mtime and partes[0] == 'F' and len(partes) > 6:
            partes[-2] = '*'   # FAT: hora local; o voltest grava com o relógio do teste, o macOS lê no fuso dele
            l = ' '.join(partes)
        s.add(l)
    return s


def comparar(a, b, sem_modo=False, sem_mtime=False):
    ma, mb = ler(a, sem_modo, sem_mtime), ler(b, sem_modo, sem_mtime)
    so_mac, so_mos = sorted(ma - mb), sorted(mb - ma)
    for l in so_mac:
        print('  macOS: ' + l)
    for l in so_mos:
        print('  mOS:   ' + l)
    print('%d entradas no macOS, %d iguais no mOS, %d diferenças' % (len(ma), len(ma & mb), len(so_mac) + len(so_mos)))
    return 1 if so_mac or so_mos else 0


if __name__ == '__main__':
    if sys.argv[1] == 'gerar':
        gerar(sys.argv[2])
    else:
        sys.exit(comparar(sys.argv[2], sys.argv[3], '--sem-modo' in sys.argv[4:], '--sem-mtime' in sys.argv[4:]))

#!/bin/bash
# utf8_compose do kernel (nomes NFD do HFS+ -> NFC do VFS) contra o unicodedata.normalize('NFC') do Python:
# todo caractere com decomposição canônica, as 11 172 sílabas hangul, nomes aleatórios com marcas em NFD (como o HFS+
# guarda) e em NFC (como o APFS costuma guardar: precisa sair igual) e nomes mistos.
#   nfc_compose_test.sh [dir-de-saída]      (roda igual no Linux e no macOS/Darwin: só gcc e python3)
set -eu
cd "$(dirname "$0")/.."
D=${1:-$(mktemp -d)}
mkdir -p "$D"
S="kernel/fs/apfs.c kernel/fs/blkdev.c kernel/fs/bzip2.c kernel/fs/dfs.c kernel/fs/dmg.c kernel/fs/hfsplus.c kernel/fs/hfsplus_wr.c kernel/fs/inflate.c kernel/fs/lzfse.c kernel/fs/xz.c kernel/fs/fat.c"
gcc -O1 -w -fsanitize=address,undefined -DMOS_HOST_TEST -Ikernel/include -Itools tools/nfc_compose_host.c $S -o "$D/nfc"
python3 -I - "$D" <<'PY'
import os, random, subprocess, sys, unicodedata
d = sys.argv[1]
casos = []
for cp in range(0x110000):
    if 0xD800 <= cp < 0xE000:
        continue
    c = chr(cp)
    nfd = unicodedata.normalize('NFD', c)
    if nfd != c:
        casos.append(nfd)
casos += [unicodedata.normalize('NFD', chr(cp)) for cp in range(0xAC00, 0xD7A4)]
r = random.Random(42)
marcas = [0x300, 0x301, 0x302, 0x303, 0x308, 0x323, 0x327, 0x328, 0x30C, 0x31B, 0x3099, 0x309A, 0x5B4, 0x93C]
bases = 'aeiouAEIOUcCnNsSgGzZyYwW' + 'かきくけこさはひふへほカキクケコハヒフヘホ' + 'αεηιουω'
for _ in range(20000):   # base + marcas em ordem qualquer (o NFD do macOS vem ordenado; aqui também fora de ordem)
    s = ''.join(r.choice(bases) + ''.join(chr(r.choice(marcas)) for _ in range(r.randint(0, 3))) for _ in range(r.randint(1, 6)))
    casos.append(unicodedata.normalize('NFD', s))   # o que o HFS+ guarda
    casos.append(unicodedata.normalize('NFC', s))   # o que o APFS costuma guardar: já em NFC, fica igual
casos += ['Configuração', unicodedata.normalize('NFD', 'Ações e Ícones ção ñ ü Ş ğ č ą ő ư Việt Nam'),
          unicodedata.normalize('NFD', '한국어 파일 ガギグゲゴ パピプペポ'), 'emoji 😀🎉', '́ marca no começo', 'a' * 250 + '́']
entrada = '\n'.join(casos) + '\n'
saida = subprocess.run([os.path.join(d, 'nfc')], input=entrada.encode(), capture_output=True, check=True).stdout.decode().split('\n')
erros = 0
for c, s in zip(casos, saida):
    if s != unicodedata.normalize('NFC', c):
        erros += 1
        if erros <= 10:
            print('FALHA: %r -> %r (esperado %r)' % (c, s, unicodedata.normalize('NFC', c)))
print('nfc_compose: %d nomes, %d falha(s) (Unicode %s)' % (len(casos), erros, unicodedata.unidata_version))
sys.exit(1 if erros else 0)
PY

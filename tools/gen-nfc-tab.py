#!/usr/bin/env python3
# Gera kernel/fs/nfc_tab.inc: as composições canônicas primárias do Unicode (pares base + marca -> composto, sem as
# exclusões de composição) e as classes de combinação (ccc) das marcas, para o utf8_compose do kernel/fs/dfs.c
# recompor em NFC os nomes que o HFS+ guarda decompostos. Hangul é algorítmico e fica fora das tabelas.
# Com --nfd, gera kernel/fs/nfd_tab.inc: a decomposição canônica completa (NFD) de cada caractere, fora as faixas
# que o HFS+ não decompõe (U+2000-2FFF, U+F900-FAFF, U+2F800-2FAFF), para o kernel/fs/hfsplus_wr.c gravar os nomes
# como o macOS grava.
#   python3 tools/gen-nfc-tab.py > kernel/fs/nfc_tab.inc
#   python3 tools/gen-nfc-tab.py --nfd > kernel/fs/nfd_tab.inc
# Fonte: o banco de dados Unicode do próprio Python (unicodedata).
import sys, unicodedata

if '--nfd' in sys.argv:
    isento = lambda c: 0x2000 <= c <= 0x2FFF or 0xF900 <= c <= 0xFAFF or 0x2F800 <= c <= 0x2FAFF or 0xAC00 <= c <= 0xD7A3
    t = []
    for cp in range(0x110000):
        if 0xD800 <= cp < 0xE000 or isento(cp):
            continue
        d = unicodedata.normalize('NFD', chr(cp))
        if d != chr(cp):
            t.append((cp, [ord(x) for x in d]))
    o = sys.stdout
    o.write('/* gerado por tools/gen-nfc-tab.py --nfd a partir do Unicode %s; não editar à mão */\n' % unicodedata.unidata_version)
    o.write('static const struct { u32 c; u8 n; u32 d[4]; } NFD_TAB[%d] = {\n' % len(t))
    for i in range(0, len(t), 3):
        o.write('    ' + ' '.join('{0x%X, %d, {%s}},' % (c, len(d), ', '.join('0x%X' % x for x in d)) for c, d in t[i:i + 3]) + '\n')
    o.write('};\n')
    sys.exit(0)

pares = []
for cp in range(0x110000):
    if 0xAC00 <= cp <= 0xD7A3:
        continue
    d = unicodedata.decomposition(chr(cp))
    if not d or d.startswith('<'):
        continue
    partes = [int(x, 16) for x in d.split()]
    if len(partes) != 2:
        continue
    # exclusões de composição (e singletons): o NFC da decomposição não volta ao próprio caractere
    if unicodedata.normalize('NFC', chr(partes[0]) + chr(partes[1])) != chr(cp):
        continue
    pares.append((partes[0], partes[1], cp))
pares.sort()

faixas = []
for cp in range(0x110000):
    c = unicodedata.combining(chr(cp))
    if not c:
        continue
    if faixas and faixas[-1][1] == cp - 1 and faixas[-1][2] == c:
        faixas[-1][1] = cp
    else:
        faixas.append([cp, cp, c])

o = sys.stdout
o.write('/* gerado por tools/gen-nfc-tab.py a partir do Unicode %s; não editar à mão */\n' % unicodedata.unidata_version)
o.write('static const struct { u32 a, b, c; } NFC_PAIRS[%d] = {\n' % len(pares))
for i in range(0, len(pares), 4):
    o.write('    ' + ' '.join('{0x%X, 0x%X, 0x%X},' % p for p in pares[i:i + 4]) + '\n')
o.write('};\n')
o.write('static const struct { u32 lo, hi; u8 ccc; } NFC_CCC[%d] = {\n' % len(faixas))
for i in range(0, len(faixas), 4):
    o.write('    ' + ' '.join('{0x%X, 0x%X, %d},' % tuple(f) for f in faixas[i:i + 4]) + '\n')
o.write('};\n')

#!/usr/bin/env python3
"""mOS — lista de reftests do web-platform-tests para o placar do motor web (tools/web_host_wpt.c).

uso: python3 tools/wpt-placar.py <wpt> <lista-saída> <pasta> [<pasta>...]
Cada linha: "<teste> <referência> <==|!=>" (caminhos relativos ao checkout do wpt). Só entram testes com
<link rel=match|mismatch>; os de testharness.js (asserções em JavaScript) ficam de fora. Testes com mais de
uma referência usam só a primeira.
"""
import os, re, sys

LINK = re.compile(r'<link\b[^>]*>', re.I)
REL = re.compile(r'\brel\s*=\s*["\']?(match|mismatch)\b', re.I)
HREF = re.compile(r'\bhref\s*=\s*["\']?([^"\'\s>]+)', re.I)

def main():
    root, out, dirs = sys.argv[1], sys.argv[2], sys.argv[3:]
    linhas = []
    for d in dirs:
        for base, _, files in os.walk(os.path.join(root, d)):
            if '/support' in base or '/reference' in base or base.endswith('/support'):
                continue
            for f in sorted(files):
                if not f.endswith(('.html', '.htm', '.xht', '.xhtml')) or '-ref.' in f or f.endswith('-notref.html'):
                    continue
                p = os.path.join(base, f)
                try:
                    src = open(p, encoding='utf-8', errors='replace').read(20000)
                except OSError:
                    continue
                for l in LINK.findall(src):
                    m, h = REL.search(l), HREF.search(l)
                    if not m or not h:
                        continue
                    href = h.group(1)
                    ref = os.path.normpath(os.path.join(root, href.lstrip('/'))) if href.startswith('/') else \
                        os.path.normpath(os.path.join(base, href))
                    if not os.path.exists(ref):
                        break
                    linhas.append('%s %s %s' % (os.path.relpath(p, root), os.path.relpath(ref, root),
                                                '==' if m.group(1).lower() == 'match' else '!='))
                    break
    with open(out, 'w') as fo:
        fo.write('\n'.join(linhas) + '\n')
    print('%d reftests' % len(linhas))

if __name__ == '__main__':
    main()

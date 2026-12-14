#!/usr/bin/env python3
# mOS — gera as fontes JS do motor web embutidas como string C: kernel/web/web_stream_js.h (de web_stream.js) e
# kernel/web/web_cssom_js.h (de web_cssom.js) e kernel/web/web_dom2_js.h (de web_dom2.js). Rode depois de editar um
# dos .js.
import os
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
for base, var in (('web_stream', 'web_stream_src'), ('web_cssom', 'web_cssom_src'), ('web_dom2', 'web_dom2_src')):
    src = open(os.path.join(root, 'kernel/web/%s.js' % base), encoding='utf-8').read()
    out = ['/* gerado por tools/gen_stream_js.py a partir de kernel/web/%s.js — não edite à mão */' % base,
           'static const char %s[] =' % var]
    for line in src.split('\n'):
        esc = line.replace('\\', '\\\\').replace('"', '\\"')
        out.append('    "' + esc + '\\n"')
    out[-1] += ';'
    open(os.path.join(root, 'kernel/web/%s_js.h' % base), 'w', encoding='utf-8').write('\n'.join(out) + '\n')

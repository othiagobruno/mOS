#!/bin/sh
# /usr/sbin/installer e /usr/sbin/pkgutil do mOS, compilados no host, instalando pacotes gerados por tools/mkpkg.py
# num volume de teste (pasta). Os scripts dos pacotes de teste só escrevem dentro desse volume.
set -e
cd "$(dirname "$0")/.."
D=$(mktemp -d /tmp/instest.XXXX)
for f in installer pkgutil; do
    gcc -std=gnu11 -O1 -g -fsanitize=address,undefined -w -Iuserland/pkg userland/cli-macos/$f.c -o "$D/$f"
done
python3 -I - "$D" "$(pwd)/tools" <<'PY'
import sys, os, gzip, subprocess, plistlib
D, tools = sys.argv[1], sys.argv[2]
sys.path.insert(0, tools)
import mkpkg
ok = fails = 0
def check(c, what):
    global ok, fails
    if c: ok += 1
    else: fails += 1; print('FALHA:', what)
def run(*a):
    p = subprocess.run([*a], capture_output=True, text=True, env={**os.environ, 'TMPDIR': D, 'ASAN_OPTIONS': 'detect_leaks=0'})
    return p.returncode, p.stdout + p.stderr
vol = D + '/vol'
os.makedirs(vol)
inst, pku = D + '/installer', D + '/pkgutil'
pre = b'#!/bin/sh\necho "pre $1|$2|$3|$4|$DSTROOT|$DSTVOLUME|$SCRIPT_NAME|$COMMAND_LINE_INSTALL" > "$3/pre.txt"\n[ -f "$2/App.app/Contents/x" ] && echo payload-cedo >> "$3/pre.txt"\nexit 0\n'
post = b'#!/bin/sh\n[ -f "$2/App.app/Contents/x" ] && echo "post ok $SCRIPT_NAME" > "$3/post.txt"\nexit 0\n'
scripts = gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./preinstall', 0o100755, pre), ('./postinstall', 0o100755, post)]))
payload_raw = mkpkg.cpio_odc([('.', 0o40755, b''), ('./App.app', 0o40755, b''), ('./App.app/Contents', 0o40755, b''),
                              ('./App.app/Contents/x', 0o100755, b'BIN' * 1000), ('./App.app/Contents/link', 0o120755, b'x')])
bom = open(tools + '/../tools/testdata_bom', 'rb').read() if os.path.exists(tools + '/testdata_bom') else None
# 1) pacote de componente, gzip
mkpkg.build_xar([('PackageInfo', mkpkg.pkginfo('com.mos.teste.app', '1.2', '/Applications')), ('Payload', gzip.compress(payload_raw)), ('Scripts', scripts)], D + '/a.pkg')
rc, out = run(inst, '-pkg', D + '/a.pkg', '-target', vol, '-verbose')
check(rc == 0 and 'The install was successful' in out, 'instalar a.pkg: ' + out)
check(open(vol + '/Applications/App.app/Contents/x', 'rb').read() == b'BIN' * 1000, 'conteúdo instalado')
check(os.stat(vol + '/Applications/App.app/Contents/x').st_mode & 0o777 == 0o755, 'modo do cpio')
check(int(os.stat(vol + '/Applications/App.app/Contents/x').st_mtime) == 1700000000, 'data do cpio')
check(os.readlink(vol + '/Applications/App.app/Contents/link') == 'x', 'link simbólico')
p = open(vol + '/pre.txt').read()
check(p.startswith('pre ' + D + '/a.pkg|' + vol + '/Applications|' + vol + '|' + vol + '|' + vol + '/Applications|' + vol + '|preinstall|1'), 'argumentos e ambiente do preinstall: ' + p)
check('payload-cedo' not in p, 'preinstall roda antes da carga')
check(open(vol + '/post.txt').read() == 'post ok postinstall\n', 'postinstall depois da carga')
r = plistlib.load(open(vol + '/var/db/receipts/com.mos.teste.app.plist', 'rb'))
check(r['PackageIdentifier'] == 'com.mos.teste.app' and r['PackageVersion'] == '1.2' and r['InstallPrefixPath'] == 'Applications', 'recibo: %r' % r)
rc, out = run(pku, '--volume', vol, '--pkgs')
check(rc == 0 and out.strip() == 'com.mos.teste.app', 'pkgutil --pkgs: ' + out)
rc, out = run(pku, '--volume', vol, '--pkg-info', 'com.mos.teste.app')
check('version: 1.2' in out and 'location: Applications' in out, 'pkgutil --pkg-info: ' + out)
rc, out = run(pku, '--volume', vol, '--pkgs=^com\\.mos\\..*app$')
check(out.strip() == 'com.mos.teste.app', 'pkgutil --pkgs=regex')
# 2) product archive com Distribution, dois componentes, pbzx; escolha desligada por -applyChoiceChangesXML
dist = b'''<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2"><title>Produto de Teste</title>
<pkg-ref id="com.mos.teste.um"/><pkg-ref id="com.mos.teste.dois"/>
<choices-outline><line choice="um"/><line choice="dois"/></choices-outline>
<choice id="um" title="Um"><pkg-ref id="com.mos.teste.um"/></choice>
<choice id="dois" title="Dois"><pkg-ref id="com.mos.teste.dois"/></choice>
<pkg-ref id="com.mos.teste.um" version="3.0" onConclusion="none">#um.pkg</pkg-ref>
<pkg-ref id="com.mos.teste.dois" version="3.0">#dois.pkg</pkg-ref>
</installer-gui-script>
'''
p1 = mkpkg.cpio_odc([('.', 0o40755, b''), ('./um.txt', 0o100644, b'um' * 5000)])
p2 = mkpkg.cpio_odc([('.', 0o40755, b''), ('./dois.txt', 0o100644, b'dois')])
mkpkg.build_xar([('Distribution', dist), ('um.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.um', '3.0', '/opt/teste', scripts=False)),
                 ('um.pkg/Payload', mkpkg.pbzx(p1)), ('dois.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.dois', '3.0', '/opt/teste', scripts=False)),
                 ('dois.pkg/Payload', gzip.compress(p2))], D + '/b.pkg')
rc, out = run(inst, '-pkginfo', '-pkg', D + '/b.pkg')
check(out.split() == ['com.mos.teste.um', 'com.mos.teste.dois'], '-pkginfo: ' + out)
rc, out = run(inst, '-showChoicesXML', '-pkg', D + '/b.pkg')
check('<string>um</string>' in out and '<string>dois</string>' in out, '-showChoicesXML')
ch = D + '/ch.plist'
plistlib.dump([{'choiceIdentifier': 'dois', 'choiceAttribute': 'selected', 'attributeSetting': 0}], open(ch, 'wb'))
rc, out = run(inst, '-pkg', D + '/b.pkg', '-target', vol, '-applyChoiceChangesXML', ch)
check(rc == 0 and 'Package name is Produto de Teste' in out, 'instalar b.pkg: ' + out)
check(open(vol + '/opt/teste/um.txt', 'rb').read() == b'um' * 5000, 'pbzx instalado')
check(not os.path.exists(vol + '/opt/teste/dois.txt'), 'escolha desligada não instala')
rc, out = run(pku, '--volume', vol, '--pkgs')
check(out.split() == ['com.mos.teste.app', 'com.mos.teste.um'], 'recibos depois do produto: ' + out)
# 3) recusas: script que falha, caminho com .., checksum
bad_pre = gzip.compress(mkpkg.cpio_odc([('./preinstall', 0o100755, b'#!/bin/sh\nexit 3\n')]))
mkpkg.build_xar([('PackageInfo', mkpkg.pkginfo('com.mos.teste.falha', '1', '/falha')), ('Payload', gzip.compress(mkpkg.cpio_odc([('./f', 0o100644, b'x')]))), ('Scripts', bad_pre)], D + '/c.pkg')
rc, out = run(inst, '-pkg', D + '/c.pkg', '-target', vol)
check(rc == 1 and 'The install failed' in out and 'preinstall' in out, 'preinstall com erro cancela: ' + out)
check(not os.path.exists(vol + '/falha/f') and not os.path.exists(vol + '/var/db/receipts/com.mos.teste.falha.plist'), 'nada instalado depois da falha')
mkpkg.build_xar([('PackageInfo', mkpkg.pkginfo('com.mos.teste.mau', '1', '/mau', scripts=False)), ('Payload', gzip.compress(mkpkg.cpio_odc([('./../../fora', 0o100644, b'x')])))], D + '/d.pkg')
rc, out = run(inst, '-pkg', D + '/d.pkg', '-target', vol)
check(rc == 1 and not os.path.exists(D + '/fora'), 'caminho com .. recusado: ' + out)
mkpkg.build_xar([('PackageInfo', mkpkg.pkginfo('com.mos.teste.x', '1', '/x', scripts=False)), ('Payload', gzip.compress(p2))], D + '/e.pkg', corrupt=True)
rc, out = run(inst, '-pkg', D + '/e.pkg', '-target', vol)
check(rc == 1 and 'checksum' in out, 'checksum errado recusado: ' + out)
rc, out = run(inst, '-pkg', D + '/nao-existe.pkg', '-target', vol)
check(rc == 1, 'pacote que não existe')
# 4) pkgutil --forget, --expand, --payload-files
rc, out = run(pku, '--volume', vol, '--forget', 'com.mos.teste.um')
check(rc == 0 and not os.path.exists(vol + '/var/db/receipts/com.mos.teste.um.plist'), '--forget')
rc, out = run(pku, '--expand', D + '/b.pkg', D + '/exp')
check(rc == 0 and os.path.exists(D + '/exp/Distribution') and os.path.exists(D + '/exp/um.pkg/Payload'), '--expand')
rc, out = run(pku, '--payload-files', D + '/b.pkg')
check('./um.txt' in out and './dois.txt' in out, '--payload-files: ' + out)
rc, out = run(pku, '--check-signature', D + '/a.pkg')
check(rc == 1 and 'no signature' in out, '--check-signature sem assinatura')
# 5) formato antigo: pasta .pkg com Info.plist, Archive.pax.gz e scripts em Resources (preflight/postflight)
b = D + '/Velho.pkg/Contents'
os.makedirs(b + '/Resources')
plistlib.dump({'CFBundleIdentifier': 'com.mos.teste.velho', 'CFBundleShortVersionString': '0.9', 'IFPkgFlagDefaultLocation': '/Applications'}, open(b + '/Info.plist', 'wb'))
open(b + '/Archive.pax.gz', 'wb').write(gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./Velho.app', 0o40755, b''), ('./Velho.app/v', 0o100644, b'velho')])))
for nm in ('preflight', 'postflight'):
    open(b + '/Resources/' + nm, 'wb').write(b'#!/bin/sh\necho %s >> "$3/flight.txt"\n' % nm.encode())
    os.chmod(b + '/Resources/' + nm, 0o755)
rc, out = run(inst, '-pkg', D + '/Velho.pkg', '-target', vol)
check(rc == 0 and open(vol + '/Applications/Velho.app/v').read() == 'velho', 'pacote em pasta: ' + out)
check(open(vol + '/flight.txt').read() == 'preflight\npostflight\n', 'preflight e postflight')
check(os.path.exists(vol + '/var/db/receipts/com.mos.teste.velho.plist'), 'recibo do pacote em pasta')
# 6) Distribution com JavaScript: <script>, installation-check, volume-check, escolhas e pkg-ref active
def dist_js(head, choices_xml, refs):
    return ('<?xml version="1.0" encoding="utf-8"?>\n<installer-gui-script minSpecVersion="2"><title>JS</title>\n' + head +
            '\n<pkg-ref id="com.mos.teste.js"/><pkg-ref id="com.mos.teste.extra"/>\n' + choices_xml + refs +
            '<pkg-ref id="com.mos.teste.js" version="1.0">#js.pkg</pkg-ref>\n<pkg-ref id="com.mos.teste.extra" version="1.0">#extra.pkg</pkg-ref>\n'
            '</installer-gui-script>\n').encode()
CH = ('<choices-outline><line choice="base"/><line choice="extra"/></choices-outline>\n'
      '<choice id="base" title="Base"><pkg-ref id="com.mos.teste.js"/></choice>\n'
      '<choice id="extra" title="Extra" start_selected="my.choice.packageUpgradeAction == \'clean\'"><pkg-ref id="com.mos.teste.extra"/></choice>\n')
def js_pkg(name, dist):
    mkpkg.build_xar([('Distribution', dist),
                     ('js.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.js', '1.0', '/js', scripts=False)),
                     ('js.pkg/Payload', gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./base.txt', 0o100644, b'base')]))),
                     ('extra.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.extra', '1.0', '/js', scripts=False)),
                     ('extra.pkg/Payload', gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./extra.txt', 0o100644, b'extra')])))], D + '/' + name)
    return D + '/' + name
check_fn = """<script><![CDATA[
function precisa(v) {
    var partes = system.version.ProductVersion.split('.');
    if (partes.length < 2 || isNaN(parseInt(partes[0]))) { my.result.message = 'versão estranha'; return false; }
    if (system.compareVersions(system.version.ProductVersion, v) < 0) {
        my.result.type = 'Fatal';
        my.result.title = 'Sistema antigo';
        my.result.message = system.localizedStringWithFormat('Precisa do macOS %@ ou mais novo', v);
        return false;
    }
    return true;
}
]]></script>"""
pk = js_pkg('js-velho.pkg', dist_js(check_fn + '<installation-check script="precisa(\'99.0\')"/>', CH, ''))
vjs = D + '/vjs'
os.makedirs(vjs)
rc, out = run(inst, '-pkg', pk, '-target', vjs)
check(rc == 1 and 'Precisa do macOS 99.0 ou mais novo' in out and not os.path.exists(vjs + '/js/base.txt'), 'installation-check falso recusa: ' + out)
pk = js_pkg('js-ok.pkg', dist_js(check_fn + '<installation-check script="precisa(\'10.0\')"/><options hostArchitectures="x86_64,arm64,i386"/>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vjs)
check(rc == 0 and open(vjs + '/js/base.txt').read() == 'base' and os.path.exists(vjs + '/js/extra.txt'), 'installation-check verdadeiro instala: ' + out)
os.unlink(vjs + '/js/extra.txt')
rc, out = run(inst, '-pkg', pk, '-target', vjs)
check(rc == 0 and not os.path.exists(vjs + '/js/extra.txt'), 'start_selected com packageUpgradeAction: reinstalação pula o extra: ' + out)
rc, out = run(inst, '-showChoicesXML', '-pkg', pk, '-target', vjs)
check('<string>extra</string>\n\t\t<key>choiceIsSelected</key>\n\t\t<integer>0</integer>' in out, '-showChoicesXML com a expressão: ' + out)
# arquitetura, volume-check com allowed-os-versions e script
pk = js_pkg('js-ppc.pkg', dist_js('<options hostArchitectures="ppc"/>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vjs)
check(rc == 1 and 'ppc' in out, 'hostArchitectures recusa: ' + out)
vol13 = D + '/vol13'
os.makedirs(vol13 + '/System/Library/CoreServices')
plistlib.dump({'ProductVersion': '13.5', 'ProductBuildVersion': '22G74'}, open(vol13 + '/System/Library/CoreServices/SystemVersion.plist', 'wb'), fmt=plistlib.FMT_XML)
pk = js_pkg('js-v14.pkg', dist_js('<volume-check><allowed-os-versions><os-version min="14.0"/></allowed-os-versions></volume-check>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vol13)
check(rc == 1 and '13.5' in out and '14.0' in out, 'allowed-os-versions recusa o 13.5: ' + out)
vc = """<script>function vc() { var v = my.target.systemVersion; if (v == null) return false;
  if (!system.files.fileExistsAtPath(my.target.mountpoint + '/System')) { my.result.message = 'sem System'; return false; }
  return v.ProductBuildVersion == '22G74'; }</script>
<volume-check script="vc()"><allowed-os-versions><os-version min="13.0" before="14"/></allowed-os-versions></volume-check>"""
pk = js_pkg('js-v13.pkg', dist_js(vc, CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vol13)
check(rc == 0 and os.path.exists(vol13 + '/js/base.txt'), 'allowed-os-versions e volume-check aceitam o 13.5: ' + out)
rc, out = run(inst, '-pkg', pk, '-target', vjs)
check(rc == 1 and 'não tem um sistema' in out, 'volume sem SystemVersion recusado: ' + out)
# JavaScript mais novo na Distribution: regex, arrow function, template string, new e instanceof
modern = """<script><![CDATA[
function Versao(s) { var m = /^(\\d+)\\.(\\d+)/.exec(s); if (!m) throw new Error(`versão estranha: ${s}`); this.maj = parseInt(m[1]); this.min = parseInt(m[2]); }
Versao.prototype.menorQue = function(o) { return this.maj < o.maj || (this.maj == o.maj && this.min < o.min); };
function moderno(min) {
    try {
        var v = new Versao(my.target.systemVersion.ProductVersion), alvo = new Versao(min);
        var ok = [v].filter(x => x instanceof Versao).every(x => !x.menorQue(alvo));
        if (!ok) { my.result.type = 'Fatal'; my.result.message = `Precisa do ${min.replace(/\\.0$/, '')}; este volume tem ${v.maj}.${v.min}`; }
        return ok;
    } catch (e) { my.result.message = e.message; return false; }
}
]]></script>"""
pk = js_pkg('js-moderno14.pkg', dist_js(modern + '<volume-check script="moderno(\'14.0\')"/>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vol13)
check(rc == 1 and 'Precisa do 14; este volume tem 13.5' in out, 'Distribution com regex/arrow/template/new recusa o 13.5: ' + out)
pk = js_pkg('js-moderno13.pkg', dist_js(modern + '<volume-check script="moderno(\'13.0\')"/>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vol13)
check(rc == 0, 'Distribution com regex/arrow/template/new aceita o 13.5: ' + out)
# system.applications: um app em execução (cópia do sleep dentro de um .app) faz o installation-check recusar
if sys.platform == 'darwin':
    import time
    app = D + '/Rodando.app'
    os.makedirs(app + '/Contents/MacOS')
    open(D + '/dorme.c', 'w').write('#include <unistd.h>\n#include <stdlib.h>\nint main(int c, char **v) { sleep(c > 1 ? atoi(v[1]) : 1); return 0; }\n')
    subprocess.run(['cc', D + '/dorme.c', '-o', app + '/Contents/MacOS/rodando'], check=True)   # cópia do /bin/sleep perde a assinatura
    plistlib.dump({'CFBundleIdentifier': 'com.mos.teste.rodando', 'CFBundleName': 'Rodando'}, open(app + '/Contents/Info.plist', 'wb'))
    chk = """<script>function fechado() { var l = system.applications.fromIdentifier('com.mos.teste.rodando');
      if (l.length) { var a = system.applications.fromPID(l[0].pid); my.result.message = 'Feche ' + a.CFBundleName + ' (' + a.bundleIdentifier + ')'; return false; }
      return system.applications.all().every(x => x.bundleIdentifier != 'com.mos.teste.rodando'); }</script>
<installation-check script="fechado()"/>"""
    pk = js_pkg('js-apps.pkg', dist_js(chk, CH, ''))
    pr = subprocess.Popen([app + '/Contents/MacOS/rodando', '30'])
    time.sleep(0.3)
    rc, out = run(inst, '-pkg', pk, '-target', vjs)
    check(rc == 1 and 'Feche Rodando (com.mos.teste.rodando)' in out, 'system.applications vê o app aberto: ' + out)
    pr.kill(); pr.wait()
    rc, out = run(inst, '-pkg', pk, '-target', vjs)
    check(rc == 0, 'system.applications sem o app aberto instala: ' + out)
# pkg-ref active, escolha desabilitada que -applyChoiceChangesXML não muda, aviso (Warning) e erro de sintaxe
CH2 = ('<choices-outline><line choice="base"/><line choice="extra"/></choices-outline>\n'
       '<choice id="base" title="Base" enabled="system.compareVersions(\'1\', \'2\') &gt; 0"><pkg-ref id="com.mos.teste.js"/></choice>\n'
       '<choice id="extra" title="Extra"><pkg-ref id="com.mos.teste.extra"/></choice>\n')
warn = '<script>function w() { my.result.type = "Warning"; my.result.message = "só um aviso"; return false; }</script><installation-check script="w()"/>'
pk = js_pkg('js-active.pkg', dist_js(warn, CH2, '<pkg-ref id="com.mos.teste.extra" active="1 == 2"/>\n'))
vact = D + '/vact'
os.makedirs(vact)
plistlib.dump([{'choiceIdentifier': 'base', 'choiceAttribute': 'selected', 'attributeSetting': 0}], open(ch, 'wb'))
rc, out = run(inst, '-pkg', pk, '-target', vact, '-applyChoiceChangesXML', ch)
check(rc == 0 and os.path.exists(vact + '/js/base.txt') and not os.path.exists(vact + '/js/extra.txt') and 'só um aviso' in out,
      'active falso, escolha desabilitada e aviso: ' + out)
rc, out = run(inst, '-showChoicesXML', '-pkg', pk)
check('<string>base</string>\n\t\t<key>choiceIsSelected</key>\n\t\t<integer>1</integer>\n\t\t<key>choiceIsEnabled</key>\n\t\t<false/>' in out, '-showChoicesXML com enabled falso: ' + out)
pk = js_pkg('js-sintaxe.pkg', dist_js('<script>function f( { return 1; }</script>', CH, ''))
rc, out = run(inst, '-pkg', pk, '-target', vact)
check(rc == 1 and 'SyntaxError' in out, 'erro de sintaxe no script recusa: ' + out)
# 7) relocatable: o bundle que já está noutro lugar do volume (Info.plist binário) recebe a atualização
vrel = D + '/vrel'
os.makedirs(vrel + '/Applications/Utils/Rel.app/Contents/MacOS')
plistlib.dump({'CFBundleIdentifier': 'com.mos.teste.rel', 'CFBundleShortVersionString': '1.0', 'CFBundleName': 'Relocável ç'},
              open(vrel + '/Applications/Utils/Rel.app/Contents/Info.plist', 'wb'), fmt=plistlib.FMT_BINARY)
rel_extra = '<bundle id="com.mos.teste.rel" path="./Rel.app" CFBundleShortVersionString="2.0"/><relocate><bundle id="com.mos.teste.rel"/></relocate>'
rel_payload = gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./Rel.app', 0o40755, b''), ('./Rel.app/Contents', 0o40755, b''),
                                            ('./Rel.app/Contents/MacOS', 0o40755, b''), ('./Rel.app/Contents/MacOS/rel', 0o100755, b'v2'),
                                            ('./Leia.txt', 0o100644, b'fora do bundle')]))
mkpkg.build_xar([('PackageInfo', mkpkg.pkginfo('com.mos.teste.rel', '2.0', '/Applications', scripts=False, extra=rel_extra)), ('Payload', rel_payload)], D + '/rel.pkg')
rc, out = run(inst, '-pkg', D + '/rel.pkg', '-target', vrel, '-verbose')
check(rc == 0 and open(vrel + '/Applications/Utils/Rel.app/Contents/MacOS/rel', 'rb').read() == b'v2'
      and not os.path.exists(vrel + '/Applications/Rel.app') and os.path.exists(vrel + '/Applications/Leia.txt'), 'relocatable segue o bundle movido: ' + out)
vrel2 = D + '/vrel2'
os.makedirs(vrel2)
rc, out = run(inst, '-pkg', D + '/rel.pkg', '-target', vrel2)
check(rc == 0 and os.path.exists(vrel2 + '/Applications/Rel.app/Contents/MacOS/rel'), 'relocatable sem bundle anterior instala no install-location: ' + out)
# pacote em pasta com Info.plist binário
b = D + '/Bin.pkg/Contents'
os.makedirs(b)
plistlib.dump({'CFBundleIdentifier': 'com.mos.teste.bin', 'CFBundleShortVersionString': '4.2', 'IFPkgFlagDefaultLocation': '/opt/bin'}, open(b + '/Info.plist', 'wb'), fmt=plistlib.FMT_BINARY)
open(b + '/Archive.pax.gz', 'wb').write(gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./b.txt', 0o100644, b'bin')])))
rc, out = run(inst, '-pkg', D + '/Bin.pkg', '-target', vol)
r = plistlib.load(open(vol + '/var/db/receipts/com.mos.teste.bin.plist', 'rb')) if os.path.exists(vol + '/var/db/receipts/com.mos.teste.bin.plist') else {}
check(rc == 0 and open(vol + '/opt/bin/b.txt').read() == 'bin' and r.get('PackageVersion') == '4.2', 'pacote em pasta com Info.plist binário: ' + out)
# 8) system.localizedString com o Localizable.strings do pacote (UTF-16 com BOM, comentários, escapes)
strings = '/* mensagens */\n"MSG_VELHO" = "Este Mac não serve: %@ \\"agora\\"";\n// outra\n"TITULO" = "Título";\n'.encode('utf-16')
dloc = dist_js('<script>function f() { my.result.message = system.localizedStringWithFormat("MSG_VELHO", system.localizedString("TITULO")); return false; }</script><installation-check script="f()"/>', CH, '')
mkpkg.build_xar([('Distribution', dloc), ('Resources/pt.lproj/Localizable.strings', strings),
                 ('js.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.js', '1.0', '/js', scripts=False)),
                 ('js.pkg/Payload', gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./base.txt', 0o100644, b'base')]))),
                 ('extra.pkg/PackageInfo', mkpkg.pkginfo('com.mos.teste.extra', '1.0', '/js', scripts=False)),
                 ('extra.pkg/Payload', gzip.compress(mkpkg.cpio_odc([('.', 0o40755, b''), ('./extra.txt', 0o100644, b'extra')])))], D + '/loc.pkg')
rc, out = run(inst, '-pkg', D + '/loc.pkg', '-target', vact)
check(rc == 1 and 'Este Mac não serve: Título "agora"' in out, 'localizedString lê o Localizable.strings: ' + out)
print('installer: %d verificações, %d falha(s)' % (ok + fails, fails))
sys.exit(1 if fails else 0)
PY
r=$?
rm -rf "$D"
exit $r

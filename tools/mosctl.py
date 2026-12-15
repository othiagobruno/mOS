#!/usr/bin/env python3
"""mOS — harness de testes para agentes: sobe o mOS no QEMU e conversa com ele pelo canal de controle (COM2).

O lado do mOS é o kernel/ui/mosctl.c (só liga numa imagem de teste). Em vez de adivinhar coordenadas numa captura, o
agente lê as janelas (id, app, título, quadro, foco), abre apps por nome, clica em coordenadas relativas ao conteúdo de
uma janela e espera uma janela aparecer. O guia está em docs/harness-ia.md.

  tools/mosctl.py preparar [--out build]           imagem de teste: build/harness/mOS.img (uma vez por build)
  tools/mosctl.py snapshot [--sem-apps]            salva o desktop pronto (uma vez por imagem): boot em ~1 s
  tools/mosctl.py boot [--nome N] [--janela] [--frio]   sobe a VM em segundo plano e espera o canal responder
  tools/mosctl.py janelas | apps | estado | ping   (qualquer comando do mOS passa direto; "ajuda" lista todos)
  tools/mosctl.py abrir Calculadora
  tools/mosctl.py abrir --env K=V [--env K=V] "/Volumes/MOS-APPS/Aplicativos/X.app"   variáveis para o processo
  tools/mosctl.py esperar --app Calculadora [--titulo T] [--sumir] [--timeout 30]
  tools/mosctl.py clicar <id> <x> <y> [direito|duplo]    tecla cmd+q    texto "olá"
  tools/mosctl.py captura tela.png [--janela <id>]
  tools/mosctl.py serial [-n 40] [--grep appguard]
  tools/mosctl.py roteiro passos.txt               um comando por linha (inclui esperar, captura, dormir <ms>)
  tools/mosctl.py parar [--nome N]

Cada VM tem nome (padrão "padrao", ou MOS_HARNESS_NOME) e pasta própria em build/harness/<nome>: sockets, pid, log serial
e capturas. Nada grava na imagem: sem snapshot a VM roda com -snapshot; com snapshot, cada boot grava num clone dos
arquivos do snapshot na pasta da VM. Várias VMs (de várias sessões) usam a mesma imagem ao mesmo tempo.
Saída: uma linha JSON por comando; código de saída 1 quando o mOS responde "ok": false ou o tempo acaba."""

import argparse, json, os, re, signal, socket, struct, subprocess, sys, time, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = os.environ.get("MOS_HARNESS_DIR", os.path.join(ROOT, "build", "harness"))
FLAG = "Sistema/Biblioteca/Preferencias/com.mos.teste.mosctl"
SEM_ASSISTENTE = "Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente"


def die(msg, code=1):
    print(json.dumps({"ok": False, "erro": msg}, ensure_ascii=False))
    sys.exit(code)


def run_dir(nome):
    d = os.path.join(BASE, nome)
    os.makedirs(d, exist_ok=True)
    return d


# ------------------------------------------------------------------ imagem de teste
def preparar(out, dest):
    out = os.path.abspath(out)
    esp, mkimg = os.path.join(out, "esp"), os.path.join(out, "mkimg")
    if not os.path.isdir(os.path.join(esp, "mOS")) or not os.path.exists(mkimg):
        die(f"preparar: falta o build em {out} (esp/ e mkimg); rode tools/build-mac.sh --out {out}")
    ovl = os.path.join(os.path.dirname(dest), "overlay")
    subprocess.run(["rm", "-rf", ovl], check=True)
    for rel in (FLAG, SEM_ASSISTENTE):
        p = os.path.join(ovl, "mOS", rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "w").close()
    # medido como o mkimg grava: ele segue os links (os Versions/Current -> A dos frameworks viram cópias), arredonda
    # cada arquivo para o cluster de 1 KiB e dá a cada pasta ao menos um cluster com as entradas (32 B, mais as LFN)
    total = 0
    for dp, ds, fs in os.walk(esp, followlinks=True):
        total += 1024 + (len(ds) + len(fs) + 2) * 32 * 4
        for f in fs:
            try:
                total += (os.stat(os.path.join(dp, f)).st_size + 1023) // 1024 * 1024
            except OSError:
                pass
    mib = max(128, (total * 9 // 8 + (16 << 20) + 1048575) // 1048576)   # + FAT, GPT e o manifesto
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    key = os.environ.get("MOS_CHAVE_ATUALIZACAO", os.path.join(ROOT, "tools", "chave-atualizacao.semente"))
    for tentativa in range(4):                # se ainda faltar espaço, cresce 50% e tenta de novo
        mib = (mib + 15) // 16 * 16
        for f in (dest, dest[:-4] + ".vars.fd"):
            if os.path.exists(f):
                os.remove(f)
        r = subprocess.run([mkimg, dest, esp, str(mib), "--test-overlay", ovl, "--key", key],
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        if not (r.returncode and "pequena demais" in r.stderr):
            break
        mib = mib * 3 // 2
    subprocess.run(["rm", "-rf", ovl])
    if r.returncode:
        die("preparar: mkimg falhou: " + r.stderr.strip()[-400:])
    subprocess.run(["rm", "-rf", os.path.join(os.path.dirname(dest), "snapshot")])   # o snapshot era da imagem antiga
    print(json.dumps({"ok": True, "imagem": dest, "mib": mib}, ensure_ascii=False))


# ------------------------------------------------------------------ canal de controle
class Mos:
    """Uma conexão com o canal de controle. mos.cmd("janelas") devolve o dicionário da resposta; os eventos que
    chegam no meio ficam em mos.eventos."""

    def __init__(self, nome="padrao", timeout=15):
        self.dir = run_dir(nome)
        self.sock_path = os.path.join(self.dir, "ctl.sock")
        self.timeout = timeout
        self.s = None
        self.buf = b""
        self.n = int(time.time() * 1000) % 1000000000   # ids não se repetem entre conexões (resposta atrasada de outra)
        self.eventos = []

    def conectar(self, espera=0, levantar=False):
        fim = time.time() + espera
        while True:
            try:
                s = socket.socket(socket.AF_UNIX)
                s.connect(self.sock_path)
                self.s = s
                return self
            except OSError:
                s.close()
                if time.time() >= fim:
                    if levantar:
                        raise ConnectionError(self.sock_path)
                    die(f"sem conexão com {self.sock_path} (a VM está de pé? tools/mosctl.py boot)")
                time.sleep(0.2)

    def _linha(self, ate):
        while b"\n" not in self.buf:
            falta = ate - time.time()
            if falta <= 0:
                return None
            self.s.settimeout(falta)
            try:
                d = self.s.recv(65536)
            except socket.timeout:
                return None
            if not d:
                die("o canal fechou (a VM caiu? veja tools/mosctl.py serial)")
            self.buf += d
        l, self.buf = self.buf.split(b"\n", 1)
        return l.decode("utf-8", "replace")

    def enviar(self, local, remoto):
        """copia um arquivo do host para a VM rodando, sem reboot: pelo disco de troca (centenas de MB/s); sem ele, pela
        COM2 (env / linhas =base64 / env-fim, ~110 KiB/s)"""
        import base64, struct
        dados = open(local, "rb").read()
        t0 = time.time()
        h = 2166136261
        for x in dados:
            h = ((h ^ x) * 16777619) & 0xFFFFFFFF
        drop = os.path.join(self.dir, "drop.raw")
        if os.path.exists(drop) and 4096 + len(dados) <= os.path.getsize(drop):
            seq = int(time.time() * 1000) % 1000000000      # cabe no strtol de 32 bits do kernel
            with open(drop, "r+b") as f:
                f.seek(4096)
                f.write(dados)
                f.seek(0)
                f.write(b"MOSDROP1" + struct.pack("<QQI", seq, len(dados), h))
                f.flush()
                os.fsync(f.fileno())
            r = self.cmd(f"env-disco {seq} {remoto}", timeout=max(30, len(dados) / 5e6))
            if r.get("ok") or "sem disco de troca" not in str(r.get("erro", "")):
                s = time.time() - t0
                r.update(s=round(s, 2), via="disco", kib_s=round(len(dados) / 1024 / max(s, 1e-3)))
                return r
        r = self.cmd(f"env {len(dados)} {remoto}")
        if not r.get("ok"):
            return r
        b = base64.b64encode(dados)
        PED = 3000                                   # cabe na linha de 4096 bytes do canal
        self.s.settimeout(None)
        self.s.sendall(b"".join(b"=" + b[i:i + PED] + b"\n" for i in range(0, len(b), PED)))
        r = self.cmd("env-fim", timeout=max(30, len(dados) / 20000))
        if r.get("ok") and r.get("fnv") != f"{h:08x}":
            r = {"ok": False, "erro": f"soma diferente na VM ({r.get('fnv')} != {h:08x})"}
        s = time.time() - t0
        r.update(s=round(s, 2), via="com2", kib_s=round(len(dados) / 1024 / max(s, 1e-3)))
        return r

    def cmd(self, texto, timeout=None):
        if not self.s:
            self.conectar()
        self.n += 1
        n = self.n
        self.s.sendall(f"#{n} {texto}\n".encode())
        ate = time.time() + (timeout or self.timeout)
        while True:
            l = self._linha(ate)
            if l is None:
                return {"ok": False, "erro": f"sem resposta a '{texto}' em {timeout or self.timeout} s"}
            try:
                j = json.loads(l)
            except ValueError:
                continue                     # lixo de antes da conexão
            if "evento" in j:
                self.eventos.append(j)
            elif j.get("id") == n:
                j.pop("id", None)
                return j

    def janelas(self):
        r = self.cmd("janelas")
        return r.get("janelas", []) if r.get("ok") else []

    def esperar(self, titulo=None, app=None, sumir=False, timeout=30):
        def bate(w):
            if titulo and titulo.lower() not in w["titulo"].lower():
                return False
            if app and app.lower() not in (w["app"].lower(), w["exec"].lower()):
                return False
            return True
        fim = time.time() + timeout
        while True:
            ws = [w for w in self.janelas() if bate(w) and not w.get("aba_oculta") and not w.get("fechando")]
            if sumir and not ws:
                return {"ok": True}
            if not sumir and ws:
                return {"ok": True, "janela": ws[0]}
            if time.time() >= fim:
                return {"ok": False, "erro": f"esperar: o tempo acabou ({timeout} s)"}
            time.sleep(0.05)

    def ocioso(self, timeout=10):
        """espera a fila de entrada sintética esvaziar (clique, texto) e mais dois quadros"""
        fim = time.time() + timeout
        while time.time() < fim:
            if self.cmd("ocioso").get("ocioso"):
                time.sleep(0.05)
                return True
            time.sleep(0.03)
        return False


# perfil enxuto da VM de teste (o qemu-mac.sh, feito para uso interativo, sobe com 4 GiB, 6 núcleos e 2 GiB de cache
# do TCG). Ajustável por ambiente; o snapshot guarda smp e mem, e o boot restaura com os mesmos.
SMP = int(os.environ.get("MOS_HARNESS_SMP") or 2)
MEM = int(os.environ.get("MOS_HARNESS_MEM") or 512)
TB = int(os.environ.get("MOS_HARNESS_TB") or 256)

_CONEXOES = {}


def mos_de(nome):
    """a conexão com a VM, reaproveitada no mesmo processo (o servidor MCP chama várias vezes)"""
    m = _CONEXOES.get(nome)
    if m is None or m.s is None:
        m = _CONEXOES[nome] = Mos(nome).conectar()
    return m


def soltar(nome):
    m = _CONEXOES.pop(nome, None)
    if m and m.s:
        m.s.close()


# ------------------------------------------------------------------ QMP e capturas
def qmp(nome, execute, **args):
    path = os.path.join(run_dir(nome), "qmp.sock")
    s = socket.socket(socket.AF_UNIX)
    try:
        s.connect(path)
    except OSError:
        die(f"sem QMP em {path}")
    f = s.makefile("rw")
    f.readline()
    for ex, a in (("qmp_capabilities", None), (execute, args)):
        f.write(json.dumps({"execute": ex, "arguments": a} if a else {"execute": ex}) + "\n")
        f.flush()
        while True:
            r = json.loads(f.readline())
            if "return" in r or "error" in r:
                break
    s.close()
    return r


def ppm_png(ppm, png, crop=None):
    data = open(ppm, "rb").read()
    hdr, i = [], 0
    while len(hdr) < 4:
        while data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b"#":
            while data[i:i + 1] != b"\n":
                i += 1
            continue
        j = i
        while not data[j:j + 1].isspace():
            j += 1
        hdr.append(data[i:j])
        i = j
    i += 1
    W, H = int(hdr[1]), int(hdr[2])
    x0, y0, w, h = 0, 0, W, H
    if crop:
        x0, y0 = max(0, crop["x"]), max(0, crop["y"])
        w, h = min(W, crop["x"] + crop["w"]) - x0, min(H, crop["y"] + crop["h"]) - y0
        if w <= 0 or h <= 0:
            die("captura: a janela está fora da tela")
    rows = []
    for y in range(y0, y0 + h):
        a = i + (y * W + x0) * 3
        rows.append(b"\x00" + data[a:a + w * 3])

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(png, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(b"".join(rows), 1)) + chunk(b"IEND", b""))
    return w, h


def captura(nome, png, janela=None, mos=None):
    crop = None
    if janela is not None:
        ws = [w for w in (mos or Mos(nome)).janelas() if w["id"] == janela]
        if not ws:
            die(f"captura: a janela {janela} não existe")
        crop = ws[0]["quadro"]
    if crop is None:                           # tela inteira: o próprio QEMU grava o PNG (C, sem passar pelo Python)
        png = os.path.abspath(png)
        if os.path.exists(png):
            os.remove(png)
        r = qmp(nome, "screendump", filename=png, format="png")
        if "error" not in r:
            for _ in range(100):
                if os.path.exists(png) and os.path.getsize(png) > 0:
                    with open(png, "rb") as f:
                        w, h = struct.unpack(">II", f.read(24)[16:24])
                    return {"ok": True, "arquivo": png, "w": w, "h": h}
                time.sleep(0.02)
    ppm = os.path.join(run_dir(nome), "captura.ppm")
    if os.path.exists(ppm):
        os.remove(ppm)
    r = qmp(nome, "screendump", filename=ppm)
    if "error" in r:
        die("captura: " + r["error"].get("desc", "screendump falhou"))
    for _ in range(50):
        if os.path.exists(ppm) and os.path.getsize(ppm) > 0:
            break
        time.sleep(0.02)
    w, h = ppm_png(ppm, png, crop)
    os.remove(ppm)
    return {"ok": True, "arquivo": os.path.abspath(png), "w": w, "h": h}


# ------------------------------------------------------------------ VM
def pid_vivo(pid):
    try:                                       # filho deste processo (servidor MCP): recolhe o zumbi, senão conta como vivo
        if os.waitpid(pid, os.WNOHANG)[0] == pid:
            return False
    except ChildProcessError:
        pass
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def ler_pid(d):
    try:
        return int(open(os.path.join(d, "pid")).read())
    except (OSError, ValueError):
        return 0


def apps_de(a):
    """o disco de apps desta execução: caminho absoluto ou "" (sem disco)"""
    if a.sem_apps:
        return ""
    apps = os.path.abspath(a.apps or os.path.join(ROOT, "build", "apps.img"))
    return apps if os.path.exists(apps) else ""


def esperar_canal(nome, p, t0, timeout, log):
    """repete "estado" até o canal responder; devolve a resposta"""
    d = run_dir(nome)
    ctl = os.path.join(d, "ctl.sock")
    m = Mos(nome)
    fim = time.time() + timeout
    while time.time() < fim:
        if p.poll() is not None:
            die("o QEMU saiu: " + open(os.path.join(d, "qemu.log")).read().strip()[-400:])
        if os.path.exists(ctl):
            try:
                m.conectar(levantar=True)
                r = m.cmd("estado", timeout=1)
                if r.get("ok"):
                    r.update(nome=nome, pid=p.pid, boot_s=round(time.time() - t0, 2), pasta=d)
                    return r
                m.s.close()
                m.s = None
            except ConnectionError:
                m.s = None
        time.sleep(0.1)
    tail = open(log, errors="replace").read()[-600:] if os.path.exists(log) else ""
    die(f"o canal não respondeu em {timeout} s (imagem sem mosctl? kernel antigo?). Fim do serial: {tail}")


DROP_MIB = 512


def drop_de(nome):
    """disco de troca da VM <nome> (arquivo esparso; o envio grava nele e a VM lê pelo NVMe)"""
    f = os.path.join(run_dir(nome), "drop.raw")
    if not os.path.exists(f) or os.path.getsize(f) != DROP_MIB << 20:
        os.makedirs(os.path.dirname(f), exist_ok=True)
        with open(f, "wb") as h:
            h.truncate(DROP_MIB << 20)
    return f


def iniciar_vm(nome, img, apps, janela=False, smp=None, mem=None, vars_=None, loadvm=None, efemera=True):
    """sobe o QEMU (qemu-mac.sh) em segundo plano para a VM <nome>; devolve (Popen, t0, log)"""
    d = run_dir(nome)
    pid = ler_pid(d)
    if pid and pid_vivo(pid):
        die(f"a VM '{nome}' já está de pé (pid {pid}); tools/mosctl.py parar --nome {nome}")
    ctl, qsock = os.path.join(d, "ctl.sock"), os.path.join(d, "qmp.sock")
    if len(ctl) > 100:
        die(f"caminho de socket longo demais ({ctl}); use MOS_HARNESS_DIR mais curto")
    for f in (ctl, qsock):
        if os.path.exists(f):
            os.remove(f)
    log = os.path.join(d, "serial.log")
    cmd = ["bash", os.path.join(ROOT, "tools", "qemu-mac.sh"), "--img", img, "--ctl", ctl, "--qmp", qsock,
           "--log", log, "--apps", apps or "/nao-existe"]
    if efemera:
        cmd.append("--snapshot")
    if vars_:
        cmd += ["--vars", vars_]
    if loadvm:
        cmd += ["--loadvm", loadvm]
    if not janela:
        cmd.append("--sem-janela")
    if smp:
        cmd += ["--smp", str(smp)]
    if mem:
        cmd += ["--mem", str(mem)]
    cmd += ["--tb", str(TB), "--drop", drop_de(nome)]
    t0 = time.time()
    p = subprocess.Popen(cmd, stdout=open(os.path.join(d, "qemu.log"), "w"), stderr=subprocess.STDOUT,
                         start_new_session=True)
    open(os.path.join(d, "pid"), "w").write(str(p.pid))      # o qemu-mac.sh faz exec: é o pid do QEMU
    return p, t0, log


# ------------------------------------------------------------------ snapshot do desktop pronto
# build/harness/snapshot/: desktop.qcow2 (sobre o mOS.img), vars.qcow2 (o estado salvo fica nele), apps.qcow2 (sobre o
# disco de apps, se houver) e info.json. O savevm pede todos os discos graváveis em qcow2. Cada boot clona os três com
# cp -c (APFS: cópia por referência, instantânea) e grava só na cópia dele.
# imagem e snapshot são de cada nome (frente): BASE/_img/<nome>/mOS.img e .../snapshot. Antes eram um par só em BASE,
# e uma sessão trocava a imagem da outra no meio do teste.
def img_de(nome):
    return os.path.join(BASE, "_img", nome, "mOS.img")


def snap_de(img):
    return os.path.join(os.path.dirname(img), "snapshot")


SNAP_TAG = "desktop"
CLONES = ("desktop.qcow2", "vars.qcow2", "apps.qcow2")


def edk2_vars():
    """o modelo das variáveis UEFI, do mesmo par que o qemu-mac.sh escolhe para o código do firmware"""
    if os.environ.get("MOS_OVMF_VARS"):
        return os.environ["MOS_OVMF_VARS"]
    if sys.platform == "darwin":
        brew = subprocess.run(["brew", "--prefix"], capture_output=True, text=True).stdout.strip() or "/opt/homebrew"
        return os.path.join(brew, "share", "qemu", "edk2-i386-vars.fd")
    for code, vars_ in (("/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/OVMF/OVMF_VARS_4M.fd"),
                        ("/usr/share/qemu/edk2-x86_64-code.fd", "/usr/share/qemu/edk2-i386-vars.fd"),
                        ("/usr/share/edk2/ovmf/OVMF_CODE.fd", "/usr/share/edk2/ovmf/OVMF_VARS.fd"),
                        ("/usr/share/OVMF/OVMF_CODE.fd", "/usr/share/OVMF/OVMF_VARS.fd")):
        if os.path.exists(code) and os.path.exists(vars_):
            return vars_
    die("sem firmware UEFI (apt install ovmf, ou MOS_OVMF_CODE/MOS_OVMF_VARS)")


def qemu_img(*args):
    r = subprocess.run(["qemu-img", *args], capture_output=True, text=True)
    if r.returncode:
        die("qemu-img " + " ".join(args[:2]) + ": " + r.stderr.strip()[-300:])


def assinatura(img, apps):
    """o que o snapshot precisa casar: a imagem e o disco de apps (caminho, tamanho e data)"""
    def st(f):
        if not f:
            return None
        s = os.stat(f)
        return [f, s.st_size, int(s.st_mtime)]
    return {"imagem": st(img), "apps": st(apps)}


def snapshot_valido(img, apps):
    try:
        info = json.load(open(os.path.join(snap_de(img), "info.json")))
    except (OSError, ValueError):
        return False
    return info.get("assinatura") == assinatura(img, apps) and all(
        os.path.exists(os.path.join(snap_de(img), f)) for f in CLONES[:2])


def snapshot(a):
    img = os.path.abspath(a.img or img_de(a.nome))
    SNAP = snap_de(img)
    if not os.path.exists(img):
        die(f"snapshot: falta {img}: rode tools/build-rapido.sh --out build/frentes/{a.nome}")
    apps = apps_de(a)
    subprocess.run(["rm", "-rf", SNAP])
    os.makedirs(SNAP)
    desk, vars_, appsq = (os.path.join(SNAP, f) for f in CLONES)
    qemu_img("create", "-q", "-f", "qcow2", "-b", img, "-F", "raw", desk)
    qemu_img("convert", "-O", "qcow2", edk2_vars(), vars_)
    if apps:
        qemu_img("create", "-q", "-f", "qcow2", "-b", apps, "-F", "raw", appsq)
    nome = f"_snap-{a.nome}"            # a VM do snapshot também é por nome: dois snapshots ao mesmo tempo
    a.smp, a.mem = a.smp or SMP, a.mem or MEM
    p, t0, log = iniciar_vm(nome, desk, appsq if apps else "", smp=a.smp, mem=a.mem, vars_=vars_, efemera=False)
    try:
        esperar_canal(nome, p, t0, a.timeout, log)
        # o desktop se acomoda (serviços de login, apps que abrem sozinhos): espera a lista de janelas parar de mudar
        m = Mos(nome).conectar()
        fim, ultima, desde = time.time() + a.timeout, None, time.time()
        while time.time() < fim:
            ws = [(w["id"], w["titulo"]) for w in m.janelas()]
            if ws != ultima:
                ultima, desde = ws, time.time()
            elif time.time() - desde >= a.calmo:
                break
            time.sleep(0.3)
        m.s.close()
        t1 = time.time()
        r = qmp(nome, "human-monitor-command", **{"command-line": f"savevm {SNAP_TAG}"})
        if "error" in r or r.get("return"):
            die("snapshot: savevm falhou: " + json.dumps(r, ensure_ascii=False))
        t_save = time.time() - t1
        qmp(nome, "quit")
        p.wait(timeout=30)
    finally:
        if p.poll() is None:
            p.kill()
    info = {"assinatura": assinatura(img, apps), "janelas": [{"id": i, "titulo": t} for i, t in ultima or []],
            "criado": time.strftime("%Y-%m-%d %H:%M:%S"), "smp": a.smp, "mem": a.mem}
    json.dump(info, open(os.path.join(SNAP, "info.json"), "w"), ensure_ascii=False, indent=1)
    print(json.dumps({"ok": True, "snapshot": SNAP, "boot_e_calma_s": round(t1 - t0, 1), "savevm_s": round(t_save, 1),
                      "janelas": info["janelas"]}, ensure_ascii=False))


def clonar(src, dst):
    if os.path.exists(dst):
        os.remove(dst)
    if sys.platform != "darwin":                               # Linux: reflink no btrfs/xfs, cópia comum no ext4
        subprocess.run(["cp", "--reflink=auto", src, dst], check=True)
    elif subprocess.run(["/bin/cp", "-c", src, dst], capture_output=True).returncode:
        subprocess.run(["cp", src, dst], check=True)          # fora do APFS: cópia comum


def boot(a):
    soltar(a.nome)
    img = os.path.abspath(a.img or img_de(a.nome))
    SNAP = snap_de(img)
    if not os.path.exists(img):
        die(f"boot: falta {img}: rode tools/build-rapido.sh --out build/frentes/{a.nome} (ou mosctl.py --nome {a.nome} preparar --out <build>)")
    apps = apps_de(a)
    d = run_dir(a.nome)
    usar = not a.frio and snapshot_valido(img, apps)
    if usar:
        info = json.load(open(os.path.join(SNAP, "info.json")))
        for f in CLONES:
            if os.path.exists(os.path.join(SNAP, f)):
                clonar(os.path.join(SNAP, f), os.path.join(d, f))
        # o estado salvo tem a CPU e a memória da hora do snapshot: smp/mem diferentes não restauram
        p, t0, log = iniciar_vm(a.nome, os.path.join(d, CLONES[0]), os.path.join(d, CLONES[2]) if apps else "",
                                janela=a.janela, smp=info.get("smp"), mem=info.get("mem"),
                                vars_=os.path.join(d, CLONES[1]), loadvm=SNAP_TAG, efemera=False)
    else:
        p, t0, log = iniciar_vm(a.nome, img, apps, janela=a.janela, smp=a.smp or SMP, mem=a.mem or MEM)
    r = esperar_canal(a.nome, p, t0, a.timeout, log)
    r["snapshot"] = usar
    print(json.dumps(r, ensure_ascii=False))


def parar(nome):
    soltar(nome)
    d = run_dir(nome)
    pid = ler_pid(d)
    if pid and pid_vivo(pid) and os.path.exists(os.path.join(d, "qmp.sock")):
        try:                                   # quit pelo QMP: o QEMU com TCG demora segundos para atender o SIGTERM
            s = socket.socket(socket.AF_UNIX)
            s.settimeout(2)
            s.connect(os.path.join(d, "qmp.sock"))
            f = s.makefile("rw")
            f.readline()
            for ex in ("qmp_capabilities", "quit"):
                f.write(json.dumps({"execute": ex}) + "\n")
                f.flush()
                f.readline()
            s.close()
            for _ in range(30):
                if not pid_vivo(pid):
                    break
                time.sleep(0.05)
        except (OSError, ValueError):
            pass
    if pid and pid_vivo(pid):
        os.kill(pid, signal.SIGTERM)
        for _ in range(40):
            if not pid_vivo(pid):
                break
            time.sleep(0.1)
        else:
            os.kill(pid, signal.SIGKILL)
    for f in ("pid", "ctl.sock", "qmp.sock") + CLONES:
        try:
            os.remove(os.path.join(d, f))
        except OSError:
            pass
    print(json.dumps({"ok": True, "parada": nome, "pid": pid or None}))


def serial(nome, n, padrao):
    log = os.path.join(run_dir(nome), "serial.log")
    if not os.path.exists(log):
        die(f"sem {log}")
    ls = open(log, errors="replace").read().splitlines()
    if padrao:
        ls = [l for l in ls if re.search(padrao, l)]
    print("\n".join(ls[-n:]))


# ------------------------------------------------------------------ árvore de controles e smoke test
def tocar(mos, argv):
    """tocar <id> <texto> [--direito|--duplo]: clica no centro do controle cujo rótulo é o texto (o ax dá os controles)"""
    p = argparse.ArgumentParser(prog="tocar")
    p.add_argument("janela", type=int)
    p.add_argument("texto")
    p.add_argument("--direito", action="store_true")
    p.add_argument("--duplo", action="store_true")
    o = p.parse_args(argv)
    ax = mos.cmd(f"ax {o.janela}")
    if not ax.get("ok"):
        return ax
    alvo = o.texto.casefold()
    cs = ax["controles"]
    c = next((c for c in cs if c["texto"].casefold() == alvo), None) \
        or next((c for c in cs if alvo in c["texto"].casefold()), None)
    if not c:                                  # texto solto (link, célula de lista sem controle próprio)
        c = next((t for t in ax["textos"] if t["texto"].casefold() == alvo), None) \
            or next((t for t in ax["textos"] if alvo in t["texto"].casefold()), None)
    if not c:
        return {"ok": False, "erro": f"tocar: nada com o texto '{o.texto}' na janela {o.janela}",
                "rotulos": [c["texto"] for c in cs if c["texto"]][:40]}
    modo = " direito" if o.direito else " duplo" if o.duplo else ""
    r = mos.cmd(f"clicar {o.janela} {c['x'] + c['w'] // 2} {c['y'] + c['h'] // 2}{modo}")
    r["alvo"] = c
    return r


FALHAS_SERIAL = re.compile(r"appguard|p[aâ]nico|panic|SIGSEGV|SIGBUS|SIGILL|exce[cç][aã]o|#PF|#GP|abort", re.I)


def smoke(mos, nome, argv):
    """smoke [--apps a,b] [--timeout s] [--capturas DIR] [--pular a,b]: abre cada app do registro, espera a janela,
    lê a árvore de controles, procura falhas no serial e fecha. Uma linha JSON por app no stderr; no fim, o resumo."""
    p = argparse.ArgumentParser(prog="smoke")
    p.add_argument("--apps", help="só estes (exec ou nome, separados por vírgula)")
    p.add_argument("--pular", default="", help="exec ou nome a pular")
    p.add_argument("--timeout", type=float, default=8, help="segundos para a janela aparecer")
    p.add_argument("--capturas", help="pasta: grava a janela de cada app em PNG")
    p.add_argument("--terceiros", nargs="?", const="/Volumes/MOS-APPS/Aplicativos", metavar="PASTA",
                   help="os .app da pasta (padrão: o disco de apps) em vez do registro do sistema")
    o = p.parse_args(argv)
    if o.terceiros:
        return smoke_terceiros(mos, nome, o)
    r = mos.cmd("apps")
    if not r.get("ok"):
        return r
    pular = {x.strip().casefold() for x in o.pular.split(",") if x.strip()}
    so = {x.strip().casefold() for x in o.apps.split(",")} if o.apps else None
    apps = [a for a in r["apps"] if not ({a["exec"].casefold(), a["nome"].casefold()} & pular)
            and (so is None or {a["exec"].casefold(), a["nome"].casefold()} & so)
            and (so is not None or not a["rodando"])]  # os que já rodam no boot (Finder, barra de status) ficam
    log = os.path.join(run_dir(nome), "serial.log")
    if o.capturas:
        os.makedirs(o.capturas, exist_ok=True)
    res = []
    t_ini = time.time()
    # logo depois de um boot a frio, com a máquina carregada, o desktop ainda termina de subir (rede, launchd,
    # processos do boot): o canal responde, mas um abrir pode passar dos 15 s. Espera a fila de entrada esvaziar antes
    mos.ocioso(timeout=60)
    for a in apps:
        t0 = time.time()
        pos = os.path.getsize(log) if os.path.exists(log) else 0
        item = {"app": a["exec"], "nome": a["nome"]}
        if any(j["exec"] == a["exec"] for j in mos.janelas()):   # já aberto (pedido em --apps): fecha antes
            mos.cmd(f"sair {a['exec']}")
            mos.esperar(app=a["exec"], sumir=True, timeout=3)
        antes = {w["id"] for w in mos.janelas()}
        ab = mos.cmd(f"abrir {a['exec']}")
        if not ab.get("ok") and str(ab.get("erro", "")).startswith("sem resposta"):
            mos.ocioso(timeout=60)             # VM lenta, não recusa: espera e tenta de novo com prazo longo
            if not any(j["exec"] == a["exec"] for j in mos.janelas()):
                ab = mos.cmd(f"abrir {a['exec']}", timeout=60)
            else:
                ab = {"ok": True}
            item["abrir_repetido"] = True
        if not ab.get("ok"):
            item.update(resultado="erro-abrir", erro=ab.get("erro"))
        else:
            fim = time.time() + o.timeout
            w = None
            while time.time() < fim and not w:
                novas = [j for j in _janelas_novas(mos, antes) if not j.get("aba_oculta")]
                # a do próprio app primeiro; senão a de outro app que ele acionou (ex.: o navegador de arquivos)
                w = next((j for j in novas if j["exec"] == a["exec"]), None) or (novas[0] if novas else None)
                if not w:
                    time.sleep(0.05)
            if w and w["exec"] != a["exec"]:
                item["delegou"] = w["exec"]
            if not w:
                # sem janela nenhuma: se o app já terminou sozinho (barra de ferramenta, só uma notificação), é um
                # utilitário sem janela, não uma falha; se continua rodando sem janela, é "sem-janela"
                rod = next((x for x in (mos.cmd("apps").get("apps") or []) if x["exec"] == a["exec"]), {})
                item["resultado"] = "sem-janela" if rod.get("rodando") else "ok-sem-janela"
                mos.cmd("tecla esc")           # fecha uma barra ou um painel que tenha ficado na tela
            else:
                item.update(resultado="ok", janela=w["id"], titulo=w["titulo"], abriu_s=round(time.time() - t0, 2))
                mos.ocioso()
                ax = mos.cmd(f"ax {w['id']}")
                if ax.get("ok"):
                    item["controles"] = len(ax["controles"])
                    item["textos"] = len(ax["textos"])
                else:
                    item.update(resultado="sem-pintura", erro=ax.get("erro"))
                if o.capturas:
                    captura(nome, os.path.join(o.capturas, f"{a['exec']}.png"), w["id"], mos)
            if item.get("delegou"):
                mos.cmd(f"sair {w['id']}")
            mos.cmd(f"sair {a['exec']}")
            sumiu = mos.esperar(app=a["exec"], sumir=True, timeout=3)
            if not sumiu.get("ok"):
                mos.cmd(f"forcar-sair {a['exec']}")
                sumiu = mos.esperar(app=a["exec"], sumir=True, timeout=3)
                item["forcado"] = True
                if not sumiu.get("ok"):
                    item["nao_fechou"] = True
        time.sleep(0.05)                       # o serial do QEMU chega ao arquivo um pouco depois
        if os.path.exists(log):
            with open(log, "rb") as f:
                f.seek(pos)
                novas = f.read().decode("utf-8", "replace").splitlines()
            falhas = [l for l in novas if FALHAS_SERIAL.search(l)]
            if falhas:
                item["serial"] = falhas[:8]
                if item.get("resultado") == "ok":
                    item["resultado"] = "falha-serial"
        if item.get("nao_fechou") and item.get("resultado") == "ok":
            item["resultado"] = "nao-fechou"
        item["s"] = round(time.time() - t0, 2)
        print(json.dumps(item, ensure_ascii=False), file=sys.stderr, flush=True)
        res.append(item)
    cont = {}
    for i in res:
        cont[i["resultado"]] = cont.get(i["resultado"], 0) + 1
    bons = ("ok", "ok-sem-janela")
    return {"ok": all(i["resultado"] in bons for i in res), "total": len(res), "placar": cont,
            "s": round(time.time() - t_ini, 1), "problemas": [i for i in res if i["resultado"] not in bons], "apps": res}


FALHAS_DYLD = re.compile(r"dyld|s[ií]mbolo|symbol not found|Library not loaded|n[aã]o resolvid", re.I)


def _janelas_novas(mos, antes):
    return [j for j in mos.janelas() if j["id"] not in antes and not j.get("fechando")]


def smoke_terceiros(mos, nome, o):
    """cada .app da pasta: abre pelo Launch Services, espera uma janela nova (apps do macOS aparecem com exec "macapp"),
    lê o ax, guarda as linhas do serial com falha ou dyld e fecha pela janela (sair, depois forcar-sair)"""
    r = mos.cmd(f"listar {o.terceiros}")
    if not r.get("ok"):
        return r
    pular = {x.strip().casefold() for x in o.pular.split(",") if x.strip()}
    so = {x.strip().casefold() for x in o.apps.split(",")} if o.apps else None
    apps = [e["nome"] for e in r["entradas"] if e["pasta"] and e["nome"].endswith(".app")
            and e["nome"][:-4].casefold() not in pular and (so is None or e["nome"][:-4].casefold() in so)]
    timeout = o.timeout if o.timeout != 8 else 120  # Electron no TCG leva bem mais que um app nativo
    log = os.path.join(run_dir(nome), "serial.log")
    if o.capturas:
        os.makedirs(o.capturas, exist_ok=True)
    res, t_ini = [], time.time()
    mos.ocioso(timeout=60)                    # depois de um boot a frio, os processos do boot ainda abrem janela
    for app in apps:
        t0 = time.time()
        pos = os.path.getsize(log) if os.path.exists(log) else 0
        ja = mos.janelas()
        antes = {w["id"] for w in ja}
        # janela nova só conta se for de um processo que não tinha janela antes do abrir: processos do boot
        # (exec "macapp") podem abrir ou repintar uma janela no meio
        procs_antes = {w["app"] for w in ja}
        item = {"app": app}
        ab = mos.cmd(f"abrir {o.terceiros}/{app}", timeout=max(timeout, 300))  # o ls_open roda no laço do desktop
        item["ls_open_s"] = round(time.time() - t0, 1)
        if not ab.get("ok"):
            item.update(resultado="erro-abrir", erro=ab.get("erro"))
        else:
            fim, w = time.time() + timeout, None
            while time.time() < fim and not w:
                w = next((j for j in _janelas_novas(mos, antes) if j.get("visivel", True)
                          and j["app"] not in procs_antes), None)
                if not w:
                    time.sleep(0.25)
            if not w:
                item["resultado"] = "sem-janela"
            else:
                item.update(resultado="ok", janela=w["id"], processo=w["app"], titulo=w["titulo"],
                            abriu_s=round(time.time() - t0, 1))
                mos.ocioso()
                ax = mos.cmd(f"ax {w['id']}")
                if ax.get("ok"):
                    item["textos"] = len(ax["textos"]) + sum(1 for c in ax["controles"] if c["texto"])
                if o.capturas:
                    captura(nome, os.path.join(o.capturas, app[:-4] + ".png"), w["id"], mos)
            # fecha pela janela: o app do macOS não tem exec próprio no registro
            for modo in ("sair", "forcar-sair"):
                novas = [j for j in _janelas_novas(mos, antes) if j["app"] not in procs_antes]
                if not novas:
                    break
                if modo == "forcar-sair":
                    item["forcado"] = True
                mos.cmd(f"{modo} {novas[0]['id']}")
                fim = time.time() + 8
                while time.time() < fim and any(j["app"] not in procs_antes for j in _janelas_novas(mos, antes)):
                    time.sleep(0.2)
            if any(j["app"] not in procs_antes for j in _janelas_novas(mos, antes)):
                item["nao_fechou"] = True
        time.sleep(0.2)
        if os.path.exists(log):
            with open(log, "rb") as f:
                f.seek(pos)
                linhas = f.read().decode("utf-8", "replace").splitlines()
            falhas = [l for l in linhas if FALHAS_SERIAL.search(l)]
            dyld = [l for l in linhas if FALHAS_DYLD.search(l)]
            if falhas:
                item["serial"] = falhas[:8]
                if item.get("resultado") == "ok":
                    item["resultado"] = "falha-serial"
            if dyld:
                item["dyld"] = dyld[:12]
        if item.get("nao_fechou") and item.get("resultado") == "ok":
            item["resultado"] = "nao-fechou"
        item["s"] = round(time.time() - t0, 1)
        print(json.dumps(item, ensure_ascii=False), file=sys.stderr, flush=True)
        res.append(item)
    cont = {}
    for i in res:
        cont[i["resultado"]] = cont.get(i["resultado"], 0) + 1
    return {"ok": bool(res) and cont.get("ok", 0) == len(res), "total": len(res), "placar": cont,
            "s": round(time.time() - t_ini, 1), "problemas": [i for i in res if i["resultado"] != "ok"], "apps": res}


# ------------------------------------------------------------------ recarregar / vigiar (hot reload)
def _args_recarregar(argv, prog):
    p = argparse.ArgumentParser(prog=prog)
    p.add_argument("--build", help="comando do host que recompila o que mudou (ex.: make -C userland/x)")
    p.add_argument("--enviar", action="append", default=[], metavar="LOCAL:/CAMINHO",
                   help="arquivo a mandar para a VM depois do build (repita para vários)")
    p.add_argument("--app", help="exec, nome ou caminho do app a fechar e abrir de novo")
    p.add_argument("--captura", help="PNG da janela nova")
    p.add_argument("--timeout", type=float, default=30)
    if prog == "recarregar":
        p.add_argument("--kernel", action="store_true", help="mudou kernel/**: build-rapido e boot a frio (~11 s)")
    if prog == "vigiar":
        p.add_argument("--fontes", action="append", default=[], metavar="CAMINHO",
                       help="arquivo ou pasta a observar (repita); kernel/ muda o kernel: reinício a frio da VM")
        p.add_argument("--intervalo", type=float, default=0.3)
    return p.parse_args(argv)


def recarregar(mos, nome, o, kernel=False):
    """um ciclo de hot reload: build no host, envio dos arquivos (disco de troca), fecha e abre o app, captura.
    kernel=True: o código mudou dentro do kernel (não há como trocar a quente): build-rapido e boot a frio (~10 s)"""
    t, fase = time.time(), {}
    est = os.path.join(run_dir(nome), "recarregar.json")
    if o.build:
        t0 = time.time()
        r = subprocess.run(o.build, shell=True, cwd=ROOT, capture_output=True, text=True)
        fase["build_s"] = round(time.time() - t0, 2)
        if r.returncode:
            return {"ok": False, "erro": "build falhou", "saida": (r.stdout + r.stderr)[-1500:], **fase}
    if kernel:
        t0 = time.time()
        r = subprocess.run(["bash", os.path.join(ROOT, "tools", "build-rapido.sh"), "--out",
                            os.path.join(ROOT, "build", "frentes", nome)],
                           cwd=ROOT, capture_output=True, text=True, env={**os.environ, "MOS_HARNESS_NOME": nome})
        fase["kernel_s"] = round(time.time() - t0, 2)
        if r.returncode:
            return {"ok": False, "erro": "kernel não compilou", "saida": (r.stdout + r.stderr)[-1500:], **fase}
        t0 = time.time()
        soltar(nome)
        subprocess.run([sys.executable, os.path.abspath(__file__), "--nome", nome, "parar"], capture_output=True)
        r = subprocess.run([sys.executable, os.path.abspath(__file__), "--nome", nome, "boot", "--frio"],
                           capture_output=True, text=True)
        fase["boot_s"] = round(time.time() - t0, 2)
        if '"ok": true' not in r.stdout:
            return {"ok": False, "erro": "boot falhou", "saida": r.stdout[-800:], **fase}
        mos = mos_de(nome)
    t0 = time.time()
    for par in o.enviar:
        local, _, remoto = par.rpartition(":")
        r = mos.enviar(os.path.join(ROOT, local) if not os.path.isabs(local) else local, remoto)
        if not r.get("ok"):
            return {"ok": False, "erro": f"envio de {local}: {r.get('erro')}", **fase}
    if o.enviar:
        fase["envio_s"] = round(time.time() - t0, 2)
    if o.app:
        t0 = time.time()
        try:
            velhas = set(json.load(open(est)).get("janelas", []))
        except (OSError, ValueError):
            velhas = set()
        js = mos.janelas()
        fechar = [w for w in js if w["id"] in velhas or w["exec"] == o.app or w["app"] == o.app]
        for w in fechar[:1]:
            mos.cmd(f"sair {w['id']}")
        fim = time.time() + 5
        while time.time() < fim and any(w["id"] in {x["id"] for x in fechar} and not w.get("fechando")
                                        for w in mos.janelas()):
            time.sleep(0.05)
        resto = [w for w in mos.janelas() if w["id"] in {x["id"] for x in fechar} and not w.get("fechando")]
        if resto:
            mos.cmd(f"forcar-sair {resto[0]['id']}")
        antes = {w["id"] for w in mos.janelas()}
        ab = mos.cmd(f"abrir {o.app}", timeout=max(o.timeout, 60))
        if not ab.get("ok"):
            return {"ok": False, "erro": ab.get("erro"), "alerta": ab.get("alerta"), **fase}
        fim, w = time.time() + o.timeout, None
        while time.time() < fim and not w:
            w = next((j for j in mos.janelas() if j["id"] not in antes and not j.get("fechando")), None)
            if not w:
                time.sleep(0.05)
        fase["app_s"] = round(time.time() - t0, 2)
        if not w:
            return {"ok": False, "erro": "o app não abriu janela", **fase}
        json.dump({"janelas": [w["id"]]}, open(est, "w"))
        fase.update(janela=w["id"], titulo=w["titulo"])
        if o.captura:
            mos.ocioso()
            captura(nome, o.captura, w["id"], mos)
            fase["captura"] = o.captura
    return {"ok": True, "s": round(time.time() - t, 2), **fase}


def vigiar(mos, nome, o):
    """observa as fontes e roda um recarregar a cada mudança (uma linha JSON por ciclo, até Ctrl-C)"""
    if not o.fontes:
        die("vigiar: falta --fontes (arquivos ou pastas)")

    def estado():
        m = {}
        for f in o.fontes:
            f = f if os.path.isabs(f) else os.path.join(ROOT, f)
            if os.path.isdir(f):
                for dp, ds, fs in os.walk(f):
                    ds[:] = [d for d in ds if not d.startswith(".")]
                    for x in fs:
                        if not x.startswith("."):
                            q = os.path.join(dp, x)
                            try:
                                m[q] = os.stat(q).st_mtime_ns
                            except OSError:
                                pass
            elif os.path.exists(f):
                m[f] = os.stat(f).st_mtime_ns
        return m
    ant = estado()
    print(json.dumps({"ok": True, "vigiando": len(ant), "arquivos": "Ctrl-C para parar"}, ensure_ascii=False),
          flush=True)
    kdir = os.path.join(ROOT, "kernel") + os.sep
    try:
        while True:
            time.sleep(o.intervalo)
            agora = estado()
            mud = [f for f in agora if agora[f] != ant.get(f)] + [f for f in ant if f not in agora]
            if not mud:
                continue
            time.sleep(0.15)                       # o editor costuma gravar em mais de um passo
            ant = estado()
            r = recarregar(mos_de(nome), nome, o, kernel=any(f.startswith(kdir) for f in mud))
            r["mudou"] = [os.path.relpath(f, ROOT) for f in mud[:5]]
            print(json.dumps(r, ensure_ascii=False), flush=True)
    except KeyboardInterrupt:
        return {"ok": True, "parado": True}


# ------------------------------------------------------------------ passos (CLI e roteiro)
def passo(mos, nome, argv):
    """um passo: comandos do próprio harness (esperar, captura, dormir) ou um comando do mOS, passado direto"""
    c = argv[0]
    if c == "esperar":
        p = argparse.ArgumentParser(prog="esperar")
        p.add_argument("--titulo")
        p.add_argument("--app")
        p.add_argument("--sumir", action="store_true")
        p.add_argument("--timeout", type=float, default=30)
        o = p.parse_args(argv[1:])
        return mos.esperar(o.titulo, o.app, o.sumir, o.timeout)
    if c == "captura":
        p = argparse.ArgumentParser(prog="captura")
        p.add_argument("arquivo")
        p.add_argument("--janela", type=int)
        p.add_argument("--espera", type=int, default=0,
                       help="ms a mais depois da entrada (o SwiftUI pinta num timer depois do evento)")
        o = p.parse_args(argv[1:])
        mos.ocioso()
        if o.espera:
            time.sleep(o.espera / 1000)
        return captura(nome, o.arquivo, o.janela, mos)
    if c == "tocar":
        return tocar(mos, argv[1:])
    if c == "smoke":
        return smoke(mos, nome, argv[1:])
    if c == "dormir":
        time.sleep(int(argv[1]) / 1000)
        return {"ok": True}
    if c == "ocioso":
        return {"ok": mos.ocioso()}
    if c == "recarregar":
        o = _args_recarregar(argv[1:], "recarregar")
        return recarregar(mos, nome, o, kernel=o.kernel)
    if c == "vigiar":
        return vigiar(mos, nome, _args_recarregar(argv[1:], "vigiar"))
    if c == "enviar":
        if len(argv) != 3:
            die("uso: enviar <arquivo do host> </caminho/na/vm>")
        return mos.enviar(argv[1], argv[2])
    # o abrir de um .app grande segura o laço do desktop (Launch Services registra o bundle) por bem mais de 15 s no TCG
    return mos.cmd(" ".join(argv), timeout=300 if c == "abrir" else None)


def main():
    nome = os.environ.get("MOS_HARNESS_NOME", "padrao")
    argv = sys.argv[1:]
    if "--nome" in argv:                       # vale em qualquer posição, para todos os subcomandos
        i = argv.index("--nome")
        nome = argv[i + 1]
        del argv[i:i + 2]
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__)
        return
    c = argv[0]
    if c == "preparar":
        p = argparse.ArgumentParser(prog="preparar")
        p.add_argument("--out", default=os.path.join(ROOT, "build"))
        p.add_argument("--img")
        o = p.parse_args(argv[1:])
        preparar(o.out, os.path.abspath(o.img or img_de(nome)))
    elif c == "boot":
        p = argparse.ArgumentParser(prog="boot")
        p.add_argument("--img")
        p.add_argument("--apps")
        p.add_argument("--sem-apps", action="store_true")
        p.add_argument("--janela", action="store_true", help="mostra a tela do QEMU (padrão: sem janela)")
        p.add_argument("--frio", action="store_true", help="boot do zero mesmo com snapshot válido")
        p.add_argument("--smp", type=int)
        p.add_argument("--mem", type=int)
        p.add_argument("--timeout", type=float, default=180)
        o = p.parse_args(argv[1:])
        o.nome = nome
        boot(o)
    elif c == "snapshot":
        p = argparse.ArgumentParser(prog="snapshot")
        p.add_argument("--img")
        p.add_argument("--apps")
        p.add_argument("--sem-apps", action="store_true")
        p.add_argument("--smp", type=int)
        p.add_argument("--mem", type=int)
        p.add_argument("--calmo", type=float, default=6, help="segundos sem mudança nas janelas antes do savevm")
        p.add_argument("--timeout", type=float, default=180)
        o = p.parse_args(argv[1:])
        o.nome = nome
        snapshot(o)
    elif c == "parar":
        parar(nome)
    elif c == "serial":
        p = argparse.ArgumentParser(prog="serial")
        p.add_argument("-n", type=int, default=40)
        p.add_argument("--grep")
        o = p.parse_args(argv[1:])
        serial(nome, o.n, o.grep)
    elif c == "roteiro":
        import shlex
        mos = mos_de(nome)
        falhou = False
        for num, l in enumerate(open(argv[1], encoding="utf-8"), 1):
            l = l.strip()
            if not l or l.startswith("//") or l.startswith(";"):
                continue
            r = passo(mos, nome, shlex.split(l))
            r["passo"] = num
            r["linha"] = l
            print(json.dumps(r, ensure_ascii=False), flush=True)
            if not r.get("ok"):
                falhou = True
                break
        sys.exit(1 if falhou else 0)
    else:
        mos = mos_de(nome)
        r = passo(mos, nome, argv)
        if mos.eventos and os.environ.get("MOS_HARNESS_EVENTOS"):
            r["eventos"] = mos.eventos
        print(json.dumps(r, ensure_ascii=False))
        sys.exit(0 if r.get("ok") else 1)


if __name__ == "__main__":
    main()

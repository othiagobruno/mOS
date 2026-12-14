#!/usr/bin/env python3
"""mOS — harness de testes para agentes: sobe o mOS no QEMU e conversa com ele pelo canal de controle (COM2).

O lado do mOS é o kernel/ui/mosctl.c (só liga numa imagem de teste). Em vez de adivinhar coordenadas numa captura, o
agente lê as janelas (id, app, título, quadro, foco), abre apps por nome, clica em coordenadas relativas ao conteúdo de
uma janela e espera uma janela aparecer. O guia está em docs/harness-ia.md.

  tools/mosctl.py preparar [--out build]           imagem de teste: build/harness/mOS.img (uma vez por build)
  tools/mosctl.py boot [--nome N] [--janela]       sobe a VM em segundo plano e espera o canal responder
  tools/mosctl.py janelas | apps | estado | ping   (qualquer comando do mOS passa direto; "ajuda" lista todos)
  tools/mosctl.py abrir Calculadora
  tools/mosctl.py esperar --app Calculadora [--titulo T] [--sumir] [--timeout 30]
  tools/mosctl.py clicar <id> <x> <y> [direito|duplo]    tecla cmd+q    texto "olá"
  tools/mosctl.py captura tela.png [--janela <id>]
  tools/mosctl.py serial [-n 40] [--grep appguard]
  tools/mosctl.py roteiro passos.txt               um comando por linha (inclui esperar, captura, dormir <ms>)
  tools/mosctl.py parar [--nome N]

Cada VM tem nome (padrão "padrao", ou MOS_HARNESS_NOME) e pasta própria em build/harness/<nome>: sockets, pid, log serial
e capturas. A imagem roda com -snapshot: nada grava nela, e várias VMs (de várias sessões) usam a mesma imagem.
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
    total = 0
    for dp, _, fs in os.walk(esp):
        for f in fs:
            try:
                total += os.lstat(os.path.join(dp, f)).st_size
            except OSError:
                pass
    mib = max(128, (total * 5 // 4 + 1048575) // 1048576)
    mib = (mib + 15) // 16 * 16
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    for f in (dest, dest[:-4] + ".vars.fd"):
        if os.path.exists(f):
            os.remove(f)
    key = os.environ.get("MOS_CHAVE_ATUALIZACAO", os.path.join(ROOT, "tools", "chave-atualizacao.semente"))
    r = subprocess.run([mkimg, dest, esp, str(mib), "--test-overlay", ovl, "--key", key],
                       stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
    subprocess.run(["rm", "-rf", ovl])
    if r.returncode:
        die("preparar: mkimg falhou: " + r.stderr.strip()[-400:])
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
        self.n = 0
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
            ws = [w for w in self.janelas() if bate(w) and not w.get("aba_oculta")]
            if sumir and not ws:
                return {"ok": True}
            if not sumir and ws:
                return {"ok": True, "janela": ws[0]}
            if time.time() >= fim:
                return {"ok": False, "erro": f"esperar: o tempo acabou ({timeout} s)"}
            time.sleep(0.2)

    def ocioso(self, timeout=10):
        """espera a fila de entrada sintética esvaziar (clique, texto) e mais dois quadros"""
        fim = time.time() + timeout
        while time.time() < fim:
            if self.cmd("ocioso").get("ocioso"):
                time.sleep(0.05)
                return True
            time.sleep(0.03)
        return False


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
                + chunk(b"IDAT", zlib.compress(b"".join(rows), 6)) + chunk(b"IEND", b""))
    return w, h


def captura(nome, png, janela=None, mos=None):
    crop = None
    if janela is not None:
        ws = [w for w in (mos or Mos(nome)).janelas() if w["id"] == janela]
        if not ws:
            die(f"captura: a janela {janela} não existe")
        crop = ws[0]["quadro"]
    ppm = os.path.join(run_dir(nome), "captura.ppm")
    if os.path.exists(ppm):
        os.remove(ppm)
    r = qmp(nome, "screendump", filename=ppm)
    if "error" in r:
        die("captura: " + r["error"].get("desc", "screendump falhou"))
    for _ in range(50):
        if os.path.exists(ppm) and os.path.getsize(ppm) > 0:
            break
        time.sleep(0.05)
    w, h = ppm_png(ppm, png, crop)
    os.remove(ppm)
    return {"ok": True, "arquivo": os.path.abspath(png), "w": w, "h": h}


# ------------------------------------------------------------------ VM
def pid_vivo(pid):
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


def boot(a):
    d = run_dir(a.nome)
    pid = ler_pid(d)
    if pid and pid_vivo(pid):
        die(f"boot: a VM '{a.nome}' já está de pé (pid {pid}); tools/mosctl.py parar --nome {a.nome}")
    img = os.path.abspath(a.img or os.path.join(BASE, "mOS.img"))
    if not os.path.exists(img):
        die(f"boot: falta {img} (tools/mosctl.py preparar)")
    ctl, qsock = os.path.join(d, "ctl.sock"), os.path.join(d, "qmp.sock")
    if len(ctl) > 100:
        die(f"boot: caminho de socket longo demais ({ctl}); use MOS_HARNESS_DIR mais curto")
    for f in (ctl, qsock):
        if os.path.exists(f):
            os.remove(f)
    log = os.path.join(d, "serial.log")
    cmd = ["bash", os.path.join(ROOT, "tools", "qemu-mac.sh"), "--img", img, "--ctl", ctl, "--qmp", qsock,
           "--snapshot", "--log", log]
    if not a.janela:
        cmd.append("--sem-janela")
    apps = a.apps or os.path.join(ROOT, "build", "apps.img")
    cmd += ["--apps", os.path.abspath(apps) if not a.sem_apps else "/nao-existe"]
    if a.smp:
        cmd += ["--smp", str(a.smp)]
    if a.mem:
        cmd += ["--mem", str(a.mem)]
    t0 = time.time()
    p = subprocess.Popen(cmd, stdout=open(os.path.join(d, "qemu.log"), "w"), stderr=subprocess.STDOUT,
                         start_new_session=True)
    open(os.path.join(d, "pid"), "w").write(str(p.pid))      # o qemu-mac.sh faz exec: é o pid do QEMU
    m = Mos(a.nome)
    fim = time.time() + a.timeout
    while time.time() < fim:
        if p.poll() is not None:
            die("boot: o QEMU saiu: " + open(os.path.join(d, "qemu.log")).read().strip()[-400:])
        if os.path.exists(ctl):
            try:
                m.conectar(levantar=True)
                r = m.cmd("estado", timeout=1)
                if r.get("ok"):
                    r.update(nome=a.nome, pid=p.pid, boot_s=round(time.time() - t0, 1), pasta=d)
                    print(json.dumps(r, ensure_ascii=False))
                    return
                m.s.close()
                m.s = None
            except ConnectionError:
                m.s = None
        time.sleep(0.5)
    tail = open(log, errors="replace").read()[-600:] if os.path.exists(log) else ""
    die(f"boot: o canal não respondeu em {a.timeout} s (imagem sem mosctl? kernel antigo?). Fim do serial: {tail}")


def parar(nome):
    d = run_dir(nome)
    pid = ler_pid(d)
    if pid and pid_vivo(pid):
        os.kill(pid, signal.SIGTERM)
        for _ in range(40):
            if not pid_vivo(pid):
                break
            time.sleep(0.1)
        else:
            os.kill(pid, signal.SIGKILL)
    for f in ("pid", "ctl.sock", "qmp.sock"):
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
        o = p.parse_args(argv[1:])
        mos.ocioso()
        return captura(nome, o.arquivo, o.janela, mos)
    if c == "dormir":
        time.sleep(int(argv[1]) / 1000)
        return {"ok": True}
    if c == "ocioso":
        return {"ok": mos.ocioso()}
    return mos.cmd(" ".join(argv))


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
        p.add_argument("--img", default=os.path.join(BASE, "mOS.img"))
        o = p.parse_args(argv[1:])
        preparar(o.out, os.path.abspath(o.img))
    elif c == "boot":
        p = argparse.ArgumentParser(prog="boot")
        p.add_argument("--img")
        p.add_argument("--apps")
        p.add_argument("--sem-apps", action="store_true")
        p.add_argument("--janela", action="store_true", help="mostra a tela do QEMU (padrão: sem janela)")
        p.add_argument("--smp", type=int)
        p.add_argument("--mem", type=int)
        p.add_argument("--timeout", type=float, default=180)
        o = p.parse_args(argv[1:])
        o.nome = nome
        boot(o)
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
        mos = Mos(nome).conectar()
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
        mos = Mos(nome).conectar()
        r = passo(mos, nome, argv)
        if mos.eventos and os.environ.get("MOS_HARNESS_EVENTOS"):
            r["eventos"] = mos.eventos
        print(json.dumps(r, ensure_ascii=False))
        sys.exit(0 if r.get("ok") else 1)


if __name__ == "__main__":
    main()

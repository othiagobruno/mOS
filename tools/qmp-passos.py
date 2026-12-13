#!/usr/bin/env python3
"""mOS — passos de entrada (mouse/teclado) e capturas num QEMU que já está rodando, pelo QMP num socket unix.
A versão para macOS e Linux do tools/qmp-passos.ps1 (que fala QMP por TCP no Windows).
  MOS_QEMU_EXTRA="-qmp unix:/tmp/mos-qmp.sock,server,nowait" tools/qemu-mac.sh --img <cópia da imagem> --sem-janela &
  python3 tools/qmp-passos.py /tmp/mos-qmp.sock build/shots "wait:25000;shot:boot;move:1006,689;click;key:meta_l+q"
Passos separados por ';': wait:<ms>  shot:<nome>  move:<x>,<y>  click  rclick  dclick  key:<qcode>[+<qcode>]
  type:<texto>  scroll:<n>. As capturas saem em <saída>/<nome>.png (sem dependência fora da biblioteca padrão).
O mouse é o usb-tablet do qemu-mac.sh: coordenadas absolutas em pixels da tela do convidado (padrão 1440x900, depois
o tamanho da última captura). ⌘ é meta_l. type: manda as teclas pela posição do teclado US: com o leiaute ABNT2
(o padrão do assistente) a letra e o número saem certos, mas '/' sai ';' — use letras, números, espaço, '.', ',' e '-'.
O Enter vai como passo próprio (key:ret): os passos são aparados e um '\n' no fim se perde.
Use uma cópia da imagem: o assistente e a sessão gravam nela."""

import json, socket, sys, time, os, struct, zlib

def ppm_to_png(ppm, png):
    with open(ppm, 'rb') as f:
        data = f.read()
    # cabeçalho P6
    parts = []
    i = 0
    while len(parts) < 4:
        while data[i:i+1].isspace(): i += 1
        if data[i:i+1] == b'#':
            while data[i:i+1] != b'\n': i += 1
            continue
        j = i
        while not data[j:j+1].isspace(): j += 1
        parts.append(data[i:j]); i = j
    i += 1
    w, h = int(parts[1]), int(parts[2])
    px = data[i:i + w * h * 3]
    raw = b''.join(b'\x00' + px[y*w*3:(y+1)*w*3] for y in range(h))
    def chunk(t, d):
        c = struct.pack('>I', len(d)) + t + d
        return c + struct.pack('>I', zlib.crc32(t + d) & 0xffffffff)
    with open(png, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
    return w, h

class Qmp:
    def __init__(self, path):
        for _ in range(80):
            try:
                self.s = socket.socket(socket.AF_UNIX); self.s.connect(path); break
            except OSError:
                time.sleep(0.25)
        else:
            sys.exit('qmp: sem conexão')
        self.f = self.s.makefile('rw')
        self.f.readline()
        self.cmd('qmp_capabilities')
    def cmd(self, ex, **args):
        self.f.write(json.dumps({'execute': ex, 'arguments': args} if args else {'execute': ex}) + '\n'); self.f.flush()
        while True:
            r = json.loads(self.f.readline())
            if 'return' in r or 'error' in r:
                if 'error' in r: print('qmp erro:', ex, r['error'], file=sys.stderr)
                return r

W, H = 1440, 900
KEYMAP = {' ': 'spc', '\n': 'ret', '.': 'dot', ',': 'comma', '-': 'minus', '/': 'slash', '=': 'equal', ';': 'semicolon'}

def main():
    global W, H
    sock, out, passos = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(out, exist_ok=True)
    q = Qmp(sock)
    def btn(b, down):
        q.cmd('input-send-event', events=[{'type': 'btn', 'data': {'down': down, 'button': b}}])
    def keys(codes, hold=0.06):
        ev = [{'type': 'key', 'data': {'down': True, 'key': {'type': 'qcode', 'data': c}}} for c in codes]
        q.cmd('input-send-event', events=ev); time.sleep(hold)
        ev = [{'type': 'key', 'data': {'down': False, 'key': {'type': 'qcode', 'data': c}}} for c in reversed(codes)]
        q.cmd('input-send-event', events=ev); time.sleep(0.05)
    for p in [x.strip() for x in passos.split(';') if x.strip()]:
        op, _, a = p.partition(':')
        if op == 'wait': time.sleep(int(a) / 1000)
        elif op == 'shot':
            ppm = os.path.join(out, a + '.ppm')
            q.cmd('screendump', filename=ppm); time.sleep(0.3)
            W, H = ppm_to_png(ppm, os.path.join(out, a + '.png')); os.remove(ppm)
            print(f'shot {a}.png {W}x{H}')
        elif op == 'move':
            x, y = (int(v) for v in a.split(','))
            q.cmd('input-send-event', events=[
                {'type': 'abs', 'data': {'axis': 'x', 'value': int(x * 32767 / (W - 1))}},
                {'type': 'abs', 'data': {'axis': 'y', 'value': int(y * 32767 / (H - 1))}}])
            time.sleep(0.1)
        elif op in ('click', 'rclick'):
            b = 'left' if op == 'click' else 'right'
            btn(b, True); time.sleep(0.08); btn(b, False); time.sleep(0.1)
        elif op == 'dclick':
            for _ in range(2): btn('left', True); time.sleep(0.05); btn('left', False); time.sleep(0.08)
        elif op == 'key': keys(a.split('+'))
        elif op == 'type':
            for ch in a:
                if ch.isupper(): keys(['shift', ch.lower()])
                elif ch.isalnum(): keys([ch])
                elif ch in KEYMAP: keys([KEYMAP[ch]])
        elif op == 'scroll':
            n = int(a)
            for _ in range(abs(n)):
                b = 'wheel-down' if n > 0 else 'wheel-up'
                btn(b, True); btn(b, False); time.sleep(0.05)
        else: print('passo desconhecido', p, file=sys.stderr)

main()

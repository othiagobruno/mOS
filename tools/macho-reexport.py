#!/usr/bin/env python3
"""Troca o LC_LOAD_DYLIB de uma dependência por LC_REEXPORT_DYLIB numa dylib Mach-O de 64 bits.

O linker do zig 0.17.1 não aceita -reexport_library (nem -reexport-l). O comando tem o mesmo formato
(dylib_command), então basta trocar o número e tirar do cabeçalho o MH_NO_REEXPORTED_DYLIBS, como o ld64 faz.
Uso: tools/macho-reexport.py <dylib> <install name da dependência>
"""
import struct
import sys

MH_MAGIC_64 = 0xFEEDFACF
LC_LOAD_DYLIB = 0x0C
LC_REEXPORT_DYLIB = 0x8000001F
MH_NO_REEXPORTED_DYLIBS = 0x100000


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    caminho, alvo = sys.argv[1], sys.argv[2].encode()
    dados = bytearray(open(caminho, "rb").read())
    magic, _cpu, _sub, _ft, ncmds, _size, flags = struct.unpack_from("<7I", dados, 0)
    if magic != MH_MAGIC_64:
        sys.exit(f"{caminho}: não é Mach-O de 64 bits little-endian")
    off, achou = 32, False
    for _ in range(ncmds):
        cmd, tam = struct.unpack_from("<2I", dados, off)
        if cmd in (LC_LOAD_DYLIB, LC_REEXPORT_DYLIB):
            noff = struct.unpack_from("<I", dados, off + 8)[0]
            nome = bytes(dados[off + noff: off + tam]).split(b"\0", 1)[0]
            if nome == alvo:
                struct.pack_into("<I", dados, off, LC_REEXPORT_DYLIB)
                achou = True
        off += tam
    if not achou:
        sys.exit(f"{caminho}: nenhum LC_LOAD_DYLIB de {alvo.decode()}")
    struct.pack_into("<I", dados, 24, flags & ~MH_NO_REEXPORTED_DYLIBS)
    open(caminho, "wb").write(dados)


if __name__ == "__main__":
    main()

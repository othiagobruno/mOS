/* mOS — porta serial COM1 (log de depuração) */
#include "kernel.h"

#define COM1 0x3F8
static bool serial_ok;

void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x01); /* 115200 baud */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0xC7);
    outb(COM1 + 4, 0x0B);
    serial_ok = inb(COM1 + 5) != 0xFF;
}

void serial_putc(char c) {
    if (!serial_ok) return;
    for (int i = 0; i < 100000 && !(inb(COM1 + 5) & 0x20); i++) {}
    outb(COM1, (u8)c);
}

void serial_write(const char *s) { while (*s) serial_putc(*s++); }

/* COM2: canal de controle do harness de testes (ui/mosctl.c). Só por sondagem, sem IRQ; quem liga é o mosctl, e só
 * numa imagem de teste. Sem a porta (inb devolve 0xFF), tudo vira nada. */
#define COM2 0x2F8
static bool serial2_ok;

bool serial2_init(void) {
    outb(COM2 + 1, 0x00);
    outb(COM2 + 3, 0x80);
    outb(COM2 + 0, 0x01);
    outb(COM2 + 1, 0x00);
    outb(COM2 + 3, 0x03);
    outb(COM2 + 2, 0xC7);
    outb(COM2 + 4, 0x0B);
    serial2_ok = inb(COM2 + 5) != 0xFF;
    return serial2_ok;
}

int serial2_getc(void) {
    if (!serial2_ok || !(inb(COM2 + 5) & 1)) return -1;
    return inb(COM2);
}

void serial2_putc(char c) {
    if (!serial2_ok) return;
    for (int i = 0; i < 100000 && !(inb(COM2 + 5) & 0x20); i++) {}
    outb(COM2, (u8)c);
}

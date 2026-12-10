#include "keyboard.h"
#include "vga.h"
#include "../cpu/ports.h"
#include "../proc/scheduler.h"
#include <stdint.h>

#define KBD_BUF_SIZE 256

static volatile char kbd_buffer[KBD_BUF_SIZE];
static volatile uint32_t kbd_head = 0;
static volatile uint32_t kbd_tail = 0;
static volatile int shift_pressed = 0;

static const char scancode_normal[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0,  '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' ', 0
};

static const char scancode_shift[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0,  'A','S','D','F','G','H','J','K','L',':','"','~',
    0,  '|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' ', 0
};

void keyboard_irq_callback(void) {
    uint8_t scancode = inb(0x60);

    if (scancode == 0x2A || scancode == 0x36) {
        shift_pressed = 1;
    } else if (scancode == 0xAA || scancode == 0xB6) {
        shift_pressed = 0;
    } else if (!(scancode & 0x80) && scancode < 128) {
        char c = shift_pressed ? scancode_shift[scancode] : scancode_normal[scancode];
        if (c != 0) {
            uint32_t next = (kbd_head + 1) % KBD_BUF_SIZE;
            if (next != kbd_tail) {
                kbd_buffer[kbd_head] = c;
                kbd_head = next;
            }
        }
    }

    outb(0x20, 0x20); // EOI al PIC maestro
}

void keyboard_init(void) {
    kbd_head = 0;
    kbd_tail = 0;
    shift_pressed = 0;
    while (inb(0x64) & 0x01) {
        (void)inb(0x60); // Vaciar buffer residual del controlador PS/2
    }
}

static char keyboard_getchar(void) {
    while (kbd_head == kbd_tail) {
        scheduler_yield(); // Cede CPU a otros hilos mientras espera teclas
        __asm__ volatile ("hlt");
    }
    char c = kbd_buffer[kbd_tail];
    kbd_tail = (kbd_tail + 1) % KBD_BUF_SIZE;
    return c;
}

int keyboard_readline(void *context, char *buffer, shell_size_t capacity) {
    (void)context;
    if (!buffer || capacity == 0) return -1;

    shell_size_t len = 0;
    while (1) {
        char c = keyboard_getchar();
        if (c == '\n') {
            vga_putchar('\n');
            buffer[len] = '\0';
            return 1;
        } else if (c == '\b') {
            if (len > 0) {
                len--;
                vga_putchar('\b');
            }
        } else if (c >= ' ' && c <= '~') {
            if (len + 1 < capacity) {
                buffer[len++] = c;
                vga_putchar(c);
            }
        }
    }
}

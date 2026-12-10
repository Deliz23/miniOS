#ifndef DRIVERS_VGA_H
#define DRIVERS_VGA_H

#include <stdint.h>

void vga_init(void);
void vga_clear(void);
void vga_putchar(char c);
void vga_puts(const char *str);
void vga_set_color(uint8_t fg, uint8_t bg);

/* Callbacks compatibles con shell_io_t */
void console_write(void *context, const char *text);
void console_clear(void *context);

#endif

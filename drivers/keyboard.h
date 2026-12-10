#ifndef DRIVERS_KEYBOARD_H
#define DRIVERS_KEYBOARD_H

#include "../shell/shell.h"

void keyboard_init(void);
int keyboard_readline(void *context, char *buffer, shell_size_t capacity);

#endif

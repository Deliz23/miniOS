#ifndef MINIOS_SHELL_H
#define MINIOS_SHELL_H

typedef unsigned int shell_size_t;

#define SHELL_LINE_MAX 128U
#define SHELL_ARG_MAX 8U
#define SHELL_COMMAND_MAX 16U
#define SHELL_NAME_MAX 16U

typedef struct {
    void *context;
    /* read_line blocks until a line arrives; returns 1, 0 on shutdown, <0 on error. */
    int (*read_line)(void *context, char *buffer, shell_size_t capacity);
    void (*write)(void *context, const char *text);
    void (*clear)(void *context);
} shell_io_t;

typedef int (*shell_command_handler_t)(int argc, const char *const argv[],
                                       const shell_io_t *io);

int shell_init(const shell_io_t *io);
int shell_run(void);
int shell_execute_line(char *line);
int shell_register_command(const char *name, const char *help,
                           shell_command_handler_t handler);

#endif

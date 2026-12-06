#include "shell.h"
#include "../fs/vfs.h"
#include "../mm/pmm.h"

typedef struct {
    int used;
    char name[SHELL_NAME_MAX];
    const char *help;
    shell_command_handler_t handler;
} shell_command_t;

static shell_io_t shell_io;
static shell_command_t extension_commands[SHELL_COMMAND_MAX];
static int initialized;

static shell_size_t str_length(const char *text) {
    shell_size_t length = 0U;
    if (text == 0) return 0U;
    while (text[length] != '\0') ++length;
    return length;
}

static int str_equal(const char *left, const char *right) {
    shell_size_t index = 0U;
    if (left == 0 || right == 0) return 0;
    while (left[index] != '\0' && right[index] != '\0') {
        if (left[index] != right[index]) return 0;
        ++index;
    }
    return left[index] == right[index];
}

static void write_text(const char *text) {
    if (shell_io.write != 0 && text != 0) shell_io.write(shell_io.context, text);
}

static void write_uint(unsigned int value) {
    char digits[11];
    unsigned int count = 0U;
    if (value == 0U) {
        write_text("0");
        return;
    }
    while (value != 0U && count < sizeof(digits)) {
        digits[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (count > 0U) {
        char digit[2];
        digit[0] = digits[--count];
        digit[1] = '\0';
        write_text(digit);
    }
}

static void write_error(const char *message) {
    write_text("error: ");
    write_text(message);
    write_text("\n");
}

static int tokenize(char *line, char *argv[], int max_args) {
    int argc = 0;
    shell_size_t index = 0U;
    while (line[index] != '\0') {
        while (line[index] == ' ' || line[index] == '\t' || line[index] == '\r' || line[index] == '\n')
            line[index++] = '\0';
        if (line[index] == '\0') break;
        if (argc >= max_args) return -1;
        argv[argc++] = &line[index];
        while (line[index] != '\0' && line[index] != ' ' && line[index] != '\t' &&
               line[index] != '\r' && line[index] != '\n') ++index;
    }
    return argc;
}

static void command_help(void) {
    shell_size_t index;
    write_text("Built-in commands:\n");
    write_text("  help                 show this help\n");
    write_text("  clear                clear the console\n");
    write_text("  mem                  show physical frame usage\n");
    write_text("  ls                   list files in RamFS\n");
    write_text("  touch <name>         create an empty file\n");
    write_text("  write <name> <text>  replace a file's contents\n");
    write_text("  cat <name>           display a file\n");
    write_text("  rm <name>            remove a file\n");
    write_text("  echo <text>          display text\n");
    for (index = 0U; index < SHELL_COMMAND_MAX; ++index) {
        if (extension_commands[index].used) {
            write_text("  ");
            write_text(extension_commands[index].name);
            write_text("  ");
            write_text(extension_commands[index].help);
            write_text("\n");
        }
    }
}

static void list_file(const char *name, vfs_size_t size, void *context) {
    (void)context;
    write_text(name);
    write_text("  ");
    write_uint(size);
    write_text(" bytes\n");
}

static int command_mem(void) {
    if (!pmm_is_initialized()) {
        write_error("physical memory manager is not initialized");
        return -1;
    }
    write_text("Physical frames: ");
    write_uint(pmm_used_frames());
    write_text(" used / ");
    write_uint(pmm_total_frames());
    write_text(" total, ");
    write_uint(pmm_free_frames());
    write_text(" free\n");
    return 0;
}

static int command_write(int argc, char *argv[]) {
    shell_size_t length = 0U;
    shell_size_t index;
    char content[SHELL_LINE_MAX];
    int result;
    if (argc < 3) {
        write_error("usage: write <name> <text>");
        return -1;
    }
    for (index = 2U; index < (shell_size_t)argc; ++index)
        length += str_length(argv[index]) + (index + 1U < (shell_size_t)argc ? 1U : 0U);
    if (length > VFS_FILE_MAX_SIZE) {
        write_error("text exceeds the RamFS file limit");
        return -1;
    }
    if (length >= SHELL_LINE_MAX) {
        write_error("text exceeds the shell line limit");
        return -1;
    }
    length = 0U;
    for (index = 2U; index < (shell_size_t)argc; ++index) {
        shell_size_t character;
        for (character = 0U; argv[index][character] != '\0'; ++character)
            content[length++] = argv[index][character];
        if (index + 1U < (shell_size_t)argc) content[length++] = ' ';
    }
    content[length] = '\0';
    result = vfs_write(argv[1], content, length);
    if (result != VFS_OK) write_error("could not write file");
    else write_text("file updated\n");
    return result;
}

int shell_init(const shell_io_t *io) {
    shell_size_t index;
    if (io == 0 || io->read_line == 0 || io->write == 0) return -1;
    shell_io = *io;
    for (index = 0U; index < SHELL_COMMAND_MAX; ++index) extension_commands[index].used = 0;
    initialized = 1;
    return 0;
}

int shell_register_command(const char *name, const char *help,
                           shell_command_handler_t handler) {
    shell_size_t index;
    shell_size_t length;
    if (!initialized || name == 0 || help == 0 || handler == 0) return -1;
    length = str_length(name);
    if (length == 0U || length >= SHELL_NAME_MAX) return -1;
    for (index = 0U; index < SHELL_COMMAND_MAX; ++index) {
        shell_size_t character;
        if (extension_commands[index].used && str_equal(extension_commands[index].name, name)) return -1;
        if (extension_commands[index].used) continue;
        for (character = 0U; character <= length; ++character)
            extension_commands[index].name[character] = name[character];
        extension_commands[index].help = help;
        extension_commands[index].handler = handler;
        extension_commands[index].used = 1;
        return 0;
    }
    return -1;
}

int shell_execute_line(char *line) {
    char *argv[SHELL_ARG_MAX];
    int argc;
    shell_size_t index;
    if (!initialized || line == 0) return -1;
    argc = tokenize(line, argv, (int)SHELL_ARG_MAX);
    if (argc < 0) {
        write_error("too many arguments");
        return -1;
    }
    if (argc == 0) return 0;

    if (str_equal(argv[0], "help")) {
        if (argc != 1) { write_error("usage: help"); return -1; }
        command_help();
    } else if (str_equal(argv[0], "clear")) {
        if (argc != 1) { write_error("usage: clear"); return -1; }
        if (shell_io.clear != 0) shell_io.clear(shell_io.context);
        else write_text("\n\n\n\n");
    } else if (str_equal(argv[0], "mem")) {
        if (argc != 1) { write_error("usage: mem"); return -1; }
        command_mem();
    } else if (str_equal(argv[0], "ls")) {
        int result;
        if (argc != 1) { write_error("usage: ls"); return -1; }
        result = vfs_list(list_file, 0);
        if (result != VFS_OK) write_error("RamFS is not initialized");
    } else if (str_equal(argv[0], "touch")) {
        int result;
        if (argc != 2) { write_error("usage: touch <name>"); return -1; }
        result = vfs_create(argv[1]);
        if (result == VFS_OK) write_text("file created\n");
        else if (result == VFS_ERR_EXISTS) write_error("file already exists");
        else write_error("could not create file");
    } else if (str_equal(argv[0], "write")) {
        command_write(argc, argv);
    } else if (str_equal(argv[0], "cat")) {
        char content[VFS_FILE_MAX_SIZE + 1U];
        vfs_size_t bytes_read = 0U;
        int result;
        if (argc != 2) { write_error("usage: cat <name>"); return -1; }
        result = vfs_read(argv[1], content, VFS_FILE_MAX_SIZE, &bytes_read);
        if (result != VFS_OK) write_error("file not found or RamFS is unavailable");
        else {
            content[bytes_read] = '\0';
            write_text(content);
            write_text("\n");
        }
    } else if (str_equal(argv[0], "rm")) {
        int result;
        if (argc != 2) { write_error("usage: rm <name>"); return -1; }
        result = vfs_remove(argv[1]);
        if (result == VFS_OK) write_text("file removed\n");
        else write_error("file not found or RamFS is unavailable");
    } else if (str_equal(argv[0], "echo")) {
        if (argc < 2) { write_error("usage: echo <text>"); return -1; }
        for (index = 1U; index < (shell_size_t)argc; ++index) {
            if (index > 1U) write_text(" ");
            write_text(argv[index]);
        }
        write_text("\n");
    } else {
        for (index = 0U; index < SHELL_COMMAND_MAX; ++index) {
            if (extension_commands[index].used && str_equal(argv[0], extension_commands[index].name))
                return extension_commands[index].handler(argc, (const char *const *)argv, &shell_io);
        }
        write_error("unknown command (try 'help')");
        return -1;
    }
    return 0;
}

int shell_run(void) {
    char line[SHELL_LINE_MAX];
    if (!initialized) return -1;
    for (;;) {
        int result;
        write_text("miniOS> ");
        result = shell_io.read_line(shell_io.context, line, SHELL_LINE_MAX);
        if (result == 0) return 0;
        if (result < 0) return result;
        line[SHELL_LINE_MAX - 1U] = '\0';
        (void)shell_execute_line(line);
    }
}

void kernel_main(void) {
    char *vga = (char *)0xB8000;
    const char *msg = "miniOS UNSA 2026-B iniciado correctamente!";
    for (int i = 0; msg[i] != '\0'; i++) {
        vga[i * 2] = msg[i];
        vga[i * 2 + 1] = 0x0A; // Texto verde claro sobre negro
    }
}

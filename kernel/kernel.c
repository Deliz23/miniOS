#include <stdint.h>
#include "cpu/gdt.h"
#include "cpu/idt.h"
#include "cpu/timer.h"
#include "drivers/vga.h"
#include "drivers/keyboard.h"
#include "mm/pmm.h"
#include "mm/paging.h"
#include "fs/vfs.h"
#include "proc/proc.h"
#include "proc/scheduler.h"
#include "shell/shell.h"

#define MULTIBOOT_BOOTLOADER_MAGIC 0x2BADB002U
#define MULTIBOOT_INFO_MEM_MAP     (1U << 6)
#define MAX_BOOT_REGIONS           32U

typedef struct {
    uint32_t flags;
    uint32_t mem_lower;
    uint32_t mem_upper;
    uint32_t boot_device;
    uint32_t cmdline;
    uint32_t mods_count;
    uint32_t mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length;
    uint32_t mmap_addr;
} __attribute__((packed)) multiboot_info_t;

typedef struct {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} __attribute__((packed)) multiboot_mmap_entry_t;

extern uint8_t kernel_end;

static void kernel_halt(const char *reason) {
    vga_set_color(0x0C, 0x00);
    vga_puts("[FATAL] ");
    vga_puts(reason);
    vga_puts("\nSistema detenido.\n");
    __asm__ volatile("cli");
    for (;;) __asm__ volatile("hlt");
}

static pmm_size_t parse_multiboot_regions(uint32_t magic, uint32_t addr,
                                          pmm_region_t *out_regions,
                                          pmm_size_t max_regions) {
    if (magic == MULTIBOOT_BOOTLOADER_MAGIC && addr != 0) {
        const multiboot_info_t *mbi = (const multiboot_info_t *)addr;
        if ((mbi->flags & MULTIBOOT_INFO_MEM_MAP) && mbi->mmap_addr != 0 && mbi->mmap_length > 0) {
            pmm_size_t count = 0;
            uint32_t offset = 0;
            while (offset < mbi->mmap_length && count < max_regions) {
                const multiboot_mmap_entry_t *entry =
                    (const multiboot_mmap_entry_t *)(mbi->mmap_addr + offset);
                out_regions[count].base   = entry->addr;
                out_regions[count].length = entry->len;
                out_regions[count].type   = entry->type;
                count++;
                offset += entry->size + sizeof(entry->size);
            }
            if (count > 0) return count;
        }
    }

    // Respaldo estándar si el cargador no entrega mmap
    out_regions[0].base   = 0x00000000ULL;
    out_regions[0].length = 0x0009F000ULL;
    out_regions[0].type   = 1U;
    out_regions[1].base   = 0x00100000ULL;
    out_regions[1].length = 0x07F00000ULL;
    out_regions[1].type   = 1U;
    return 2U;
}

void kernel_main(uint32_t magic, uint32_t addr) {
    gdt_init();
    idt_init();
    vga_init();

    vga_set_color(0x0A, 0x00);
    vga_puts("====================================================\n");
    vga_puts("   miniOS UNSA 2026-B - Sistemas Operativos         \n");
    vga_puts("====================================================\n");
    vga_set_color(0x0F, 0x00);

    pmm_region_t regions[MAX_BOOT_REGIONS];
    pmm_size_t region_count = parse_multiboot_regions(magic, addr, regions, MAX_BOOT_REGIONS);
    uint32_t reserved_end = (uint32_t)&kernel_end;

    if (pmm_init(regions, region_count, reserved_end) == 0) {
        vga_puts("[OK] PMM inicializado\n");
    } else {
        kernel_halt("fallo al inicializar el PMM");
    }

    if (paging_init_identity() == 0) {
        vga_puts("[OK] Paginacion 32-bit identity-map (4 MiB) activa\n");
    } else {
        kernel_halt("fallo al activar paginacion");
    }

    vfs_init();
    {
        vga_puts("[OK] RamFS virtual inicializado\n");
    }

    if (proc_init() != 0) kernel_halt("fallo al inicializar procesos");

    shell_io_t io = {
        .context   = 0,
        .read_line = keyboard_readline,
        .write     = console_write,
        .clear     = console_clear
    };

    if (shell_init(&io) != 0) kernel_halt("fallo al inicializar el shell");
    if (proc_register_shell_commands() != 0)
        kernel_halt("fallo al registrar comandos de procesos");

    timer_init(100U); // 100 Hz (10 ms por tick)
    keyboard_init();

    __asm__ volatile ("sti");
    scheduler_start();

    vga_puts("[OK] Kernel listo. Escribe 'help' para ver los comandos.\n\n");
    shell_run();

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

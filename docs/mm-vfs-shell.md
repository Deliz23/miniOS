# Memoria, RamFS y shell

Este documento describe los módulos de memoria, RamFS y shell. No dependen de
libc y se conectan al kernel mediante sus interfaces públicas y los callbacks
de consola.

## Gestor de marcos físicos (`mm/`)

`pmm.h` y `pmm.c` implementan un asignador de marcos físicos de 4 KiB mediante
bitmap. Se inicializa con regiones de memoria, donde `type == 1` indica RAM
usable (el valor coincide con Multiboot). El PMM administra hasta 1 GiB y
reserva siempre los primeros 1 MiB y todo lo que quede antes de `reserved_end`.
Sus dos mapas de bits ocupan 64 KiB. El llamador debe establecer `reserved_end`
después del kernel y los datos de arranque que quiera conservar.

```c
pmm_region_t regions[] = {
    { 0x00000000ULL, 0x0009F000ULL, 1 },
    { 0x00100000ULL, 0x07F00000ULL, 1 }
};
if (pmm_init(regions, 2, kernel_end) == 0) {
    void *physical_frame = pmm_alloc_frame();
    /* La dirección devuelta es física; mapearla antes de desreferenciarla. */
}
```

Las regiones deben provenir del mapa de memoria real entregado por el
bootloader; no se debe copiar el mapa ilustrativo anterior como si describiera
la máquina. El PMM rechaza liberaciones desalineadas, duplicadas, no usables y
reservadas. Consultas de contadores: `pmm_total_frames()`, `pmm_free_frames()`
y `pmm_used_frames()`.

`paging.h` y `paging.c` crean tablas x86 de 32 bits sin PAE, identity-map los
primeros 4 MiB y activan `CR0.PG`. `paging_map()` y `paging_unmap()` gestionan
páginas de 4 KiB en direcciones virtuales menores a 1 GiB. El módulo mantiene
un pool estático de 256 tablas; no ofrece reemplazo ni mapeo de páginas grandes.
Debe habilitarse después de que el kernel y los datos de arranque necesarios
estén en la zona identity-mapped. Es una base educativa, no aislamiento entre
procesos.

## Sistema de archivos virtual en RAM (`fs/`)

`vfs.h` y `vfs.c` proporcionan un RamFS plano con hasta 32 archivos y 1024 bytes
por archivo. No accede a disco y el contenido se pierde al reiniciar.

1. Llamar a `vfs_init()` una vez durante el arranque.
2. Usar `vfs_create(path)`, `vfs_write(path, data, size)`,
   `vfs_read(path, buffer, capacity, &bytes_read)`, `vfs_size()` y
   `vfs_remove()`.
3. `vfs_list(callback, context)` recorre los archivos activos. Las rutas son
   nombres planos: se permite un `/` inicial, pero no subdirectorios.

Las funciones devuelven `VFS_OK` o un error `VFS_ERR_*`. Una escritura reemplaza
el contenido completo y puede contener bytes nulos; el shell usa texto.
PMM y RamFS no incluyen bloqueos: deben usarse desde un solo contexto hasta que
el módulo de concurrencia agregue la sincronización acordada.

## Shell (`shell/`)

El shell recibe entrada/salida mediante `shell_io_t`; de este modo no conoce
VGA, puertos de teclado ni IRQ. El controlador de teclado debe proporcionar una
función bloqueante `read_line` que devuelva `1` al entregar una línea, `0` al
solicitar el cierre, o un valor negativo ante error. El callback de escritura
debe imprimir una cadena terminada en nulo. `clear` es opcional.

```c
shell_io_t io = { context, keyboard_readline, console_write, console_clear };
vfs_init();
/* Inicializar el PMM con el mapa real antes de ejecutar `mem`. */
shell_init(&io);
shell_run();
```

Comandos incluidos: `help`, `clear`, `mem`, `memtest`, `pageinfo`, `ls`,
`touch`, `write`, `cat`, `rm` y `echo`. `memtest` asigna un marco, crea un
mapeo temporal, verifica la traduccion y libera el marco. `pageinfo <hex>`
muestra la direccion fisica y permisos de una pagina virtual. El parser admite
hasta 8 argumentos, lineas de 127 caracteres utiles y no interpreta comillas.
`write <nombre> <texto>` reemplaza el archivo.

Los comandos de procesos (`ps`, `kill`, `sched`, `deadlock` y `procdemo`) ya se
registran mediante `shell_register_command(name, help, handler)`. Los nombres y
textos de ayuda registrados deben permanecer validos durante la ejecucion; la
tabla admite 16 comandos externos.

## Inicialización en el kernel actual

`kernel/kernel.c` lee el mapa Multiboot (con un mapa de respaldo si no esta
disponible), reserva la memoria hasta `kernel_end`, inicializa PMM, habilita el
identity map inicial, inicializa RamFS y registra los comandos de procesos.
Luego configura `shell_io_t` con `keyboard_readline`, `console_write` y
`console_clear`, inicia PIT y teclado, y finalmente llama a `scheduler_start()`
y `shell_run()`. El mapa identity inicial cubre 4 MiB; el PMM administra marcos
usables de hasta 1 GiB. La consola de miniOS es texto VGA, no una interfaz
grafica.

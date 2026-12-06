# Memoria, RamFS y shell

Este documento describe los módulos asignados al integrante 3. Los módulos no
dependen de libc y no modifican el kernel, el arranque ni los controladores de
pantalla/teclado.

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

Comandos incluidos: `help`, `clear`, `mem`, `ls`, `touch`, `write`, `cat`,
`rm` y `echo`. El parser admite hasta 8 argumentos, líneas de 127 caracteres
útiles y no interpreta comillas. `write <nombre> <texto>` reemplaza el archivo.

El integrante responsable de procesos puede conectar `ps`, `kill`, `sched` o
`deadlock` con `shell_register_command(name, help, handler)`. Así el shell no
inventa resultados de módulos que aún no existen. Los nombres y textos de ayuda
registrados deben permanecer válidos durante la ejecución; la tabla admite 16
comandos externos.

## Orden sugerido de integración

1. El arranque entrega al kernel el mapa Multiboot y el kernel identifica el
   final de sus secciones para llamar a `pmm_init()`.
2. Si se habilita paginación, llamar a `paging_init_identity()` mientras el
   código, la pila y los datos necesarios están debajo de 4 MiB.
3. Inicializar `vfs_init()` y los controladores de VGA/teclado.
4. Construir `shell_io_t`, llamar a `shell_init()`, registrar comandos de
   procesos cuando estén disponibles y finalmente ejecutar `shell_run()`.

El acoplamiento pendiente con arranque y drivers consiste en suministrar el
mapa Multiboot, definir `kernel_end` y crear los callbacks reales de consola y
teclado. No requiere que esos drivers se dupliquen dentro de `shell/`.

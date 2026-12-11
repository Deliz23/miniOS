# miniOS

miniOS es un kernel educativo de 32 bits para x86, escrito en C y Assembly. Arranca con GRUB y se puede ejecutar en QEMU. El proyecto demuestra los componentes principales de un sistema operativo pequeño mediante una consola interactiva.

## Equipo

**Curso:** Sistemas Operativos

**Integrantes:**

- Joselin Sharon Condori Catunta
- Fabiana Paola Rojas Condori
- Flor de Liz Velazque Quispe

## Qué incluye

- Arranque Multiboot, GDT, IDT, interrupciones, temporizador PIT y controladores de teclado y VGA.
- Gestor de marcos físicos de 4 KiB con bitmap y paginación x86 de 32 bits. Al iniciar, se mapean los primeros 4 MiB; no hay espacios de direcciones separados.
- Sistema de archivos virtual en RAM (RamFS): hasta 32 archivos de 1024 bytes cada uno. Los datos se pierden al reiniciar.
- Shell con comandos de memoria, archivos, procesos y sincronización.
- Hilos de kernel con Round Robin por prioridad, quantum de 5 ticks, envejecimiento, métricas, mutex, semáforos y demostración de interbloqueo.

Es una base didáctica: no ofrece procesos de usuario, protección entre tareas, almacenamiento persistente ni una interfaz gráfica.

## Compilar

En Ubuntu o WSL instala GCC con soporte de 32 bits, NASM, GNU binutils, GRUB, xorriso y QEMU. Luego, desde el directorio del repositorio:

```sh
make clean
make
```

Para iniciar la ISO en la ventana de QEMU:

```sh
make run
```

En una terminal de Ubuntu/WSL también puedes ejecutar el modo de texto:

```sh
make run QEMUFLAGS="-cdrom minios.iso -accel tcg -nic none -display curses -monitor none -no-reboot -no-shutdown"
```

Para salir de QEMU en modo curses, usa `Ctrl+C` en la terminal que lo esta ejecutando. Si la terminal captura esa combinacion, cierra la ventana de QEMU.

### Toolchain instalado en una carpeta de usuario

Si las herramientas estan en `~/.local/opt/minios-toolchain` y no se instalaron en el sistema, configura sus rutas en Ubuntu/WSL:

```sh
MINIOS_TOOLS="$HOME/.local/opt/minios-toolchain"
export PATH="$MINIOS_TOOLS/usr/bin:$MINIOS_TOOLS/usr/sbin:$PATH"
export LD_LIBRARY_PATH="$MINIOS_TOOLS/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QEMU_MODULE_DIR="$MINIOS_TOOLS/usr/lib/x86_64-linux-gnu/qemu"

make clean
make AS="$MINIOS_TOOLS/usr/bin/nasm" \
  GRUB_MKRESCUE="$MINIOS_TOOLS/usr/bin/grub-mkrescue" \
  GRUB_FLAGS="--directory=$MINIOS_TOOLS/usr/lib/grub/i386-pc --xorriso=$MINIOS_TOOLS/usr/bin/xorriso"

make run QEMU="$MINIOS_TOOLS/usr/bin/qemu-system-i386" \
  QEMUFLAGS="-L $MINIOS_TOOLS/usr/share/qemu -cdrom minios.iso -accel tcg -nic none -display curses -monitor none -no-reboot -no-shutdown"
```

## Recorrido de comandos

En el prompt `miniOS>` prueba los siguientes pasos:

```text
help
mem
pageinfo 0x100000
memtest
touch saludo
write saludo hola desde RamFS
cat saludo
ls
sched reset
procdemo rr
procdemo metricas
ps
sched stats
procdemo deadlock
deadlock
deadlock resolve
```

`memtest` asigna un marco físico, lo mapea temporalmente, consulta la traducción y lo libera. El total de marcos libres debe ser el mismo antes y después. `pageinfo` permite consultar una dirección virtual; ingrésala en hexadecimal. `procdemo metricas` hace que tres hilos de igual prioridad esperen los mismos ticks del PIT y compara su avance y los cambios de contexto. `sched reset` reinicia los contadores y `sched stats` los muestra.

Comandos de archivos: `ls`, `touch <nombre>`, `write <nombre> <texto>`, `cat <nombre>` y `rm <nombre>`. Los comandos de procesos incluyen `ps`, `kill <pid>`, `sched`, `deadlock` y `procdemo`.

## Módulos y notas técnicas

- `boot/`, `kernel/`, `cpu/`, `drivers/`: arranque e integración con VGA, teclado e interrupciones.
- `mm/`, `fs/`, `shell/`: memoria física y virtual, RamFS y consola.
- `proc/`: planificador, hilos, sincronización y deadlocks.
- `docs/mm-vfs-shell.md`: interfaces y límites de memoria, RamFS y shell.
- `docs/proc-sched.md`: API y comportamiento del planificador y la sincronización.
- `docs/screenshots/`: capturas de la ISO ejecutándose en QEMU.

## Cobertura de la consigna

| Requisito del proyecto | Implementación en miniOS |
| --- | --- |
| Kernel y proceso de arranque | Kernel x86 de 32 bits con arranque Multiboot por GRUB. |
| Shell con comandos propios | Consola interactiva con comandos de memoria, archivos y procesos. |
| Gestión de procesos y PCB | Tabla de tareas del kernel con PID, estado, prioridad y métricas. |
| Planificación de CPU | Round Robin por prioridad, quantum, envejecimiento y contadores. |
| Threads y sincronización | Hilos del kernel, mutex, semáforos y demostraciones de concurrencia. |
| Gestión de memoria y paginación | Asignador físico con bitmap y paginación x86 de 32 bits. |
| Manejo de E/S | Salida VGA y entrada de teclado mediante interrupciones. |
| Sistema de archivos virtual | RamFS en memoria para crear, listar, leer, escribir y eliminar archivos. |
| Detección y gestión de deadlocks | Detección de ciclos de mutex y resolución finalizando una tarea víctima. |

## Recorrido visual

### 1. Inicio y comandos

![Shell y comandos disponibles](docs/screenshots/01-shell-help.png)

- El kernel arranca y `help` agrupa los comandos de consola, memoria, archivos y procesos.

### 2. Memoria y paginación

![Asignación de marcos y consulta de paginación](docs/screenshots/02-memory-paging.png)

- `mem` informa los marcos disponibles; `pageinfo` consulta una traducción virtual-física.
- `memtest` asigna, mapea y libera un marco. El contador de marcos libres queda igual que al inicio.

### 3. Archivos en RamFS

![Crear, escribir, leer y listar archivos en RamFS](docs/screenshots/03-files.png)

- Se crea `saludo`, se escribe texto, se lee con `cat` y se comprueba su tamaño con `ls`.

### 4. Métricas del planificador

![Métricas del planificador](docs/screenshots/04-scheduler.png)

- Tres hilos de igual prioridad avanzan cuatro ticks cada uno.
- La salida presenta los ticks PIT, los cambios de contexto y el estado de las tareas.

### 5. Detección de interbloqueos

![Detección y resolución de interbloqueo](docs/screenshots/05-deadlock.png)

- Dos hilos quedan bloqueados esperando mutex en ciclo. El sistema detecta el ciclo y `deadlock resolve` finaliza una tarea para liberar los recursos.

### 6. Turnos Round Robin

![Demostración Round Robin](docs/screenshots/06-round-robin.png)

- La secuencia `A B C` permite ver cómo se turnan tres hilos de la misma prioridad; después se muestran los cambios de contexto.

## Cierre

miniOS reúne en una ISO ejecutable los componentes de software solicitados para demostrar principios de Sistemas Operativos. En QEMU se pueden observar la asignación de memoria, las operaciones del RamFS, la planificación y la gestión de deadlocks desde la shell. Su alcance es educativo: ejecuta hilos de kernel, RamFS pierde los datos al reiniciar y la interfaz es de texto. La consigna no exige una interfaz gráfica ni un sistema comercial.

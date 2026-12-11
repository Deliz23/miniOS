# miniOS

miniOS es un kernel educativo de 32 bits para x86, escrito en C y Assembly. Arranca con GRUB y se puede ejecutar en QEMU. El proyecto demuestra los componentes principales de un sistema operativo pequeño mediante una consola interactiva.

## Que incluye

- Arranque Multiboot, GDT, IDT, interrupciones, temporizador PIT y controladores de teclado y VGA.
- Gestor de marcos fisicos de 4 KiB con bitmap y paginacion x86 de 32 bits. Al iniciar, se mapean los primeros 4 MiB; no hay espacios de direcciones separados.
- Sistema de archivos virtual en RAM (RamFS): hasta 32 archivos de 1024 bytes cada uno. Los datos se pierden al reiniciar.
- Shell con comandos de memoria, archivos, procesos y sincronizacion.
- Hilos de kernel con Round Robin por prioridad, quantum de 5 ticks, envejecimiento, metricas, mutex, semaforos y demostracion de interbloqueo.

Es una base didactica: no ofrece procesos de usuario, proteccion entre tareas, almacenamiento persistente ni una interfaz grafica.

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

En una terminal de Ubuntu/WSL tambien puedes ejecutar el modo de texto:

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

`memtest` asigna un marco fisico, lo mapea temporalmente, consulta la traduccion y lo libera. El total de marcos libres debe ser el mismo antes y despues. `pageinfo` permite consultar una direccion virtual; ingresa la direccion en hexadecimal. `procdemo metricas` hace que tres hilos de igual prioridad esperen los mismos ticks del PIT y compara su avance y los cambios de contexto. `sched reset` reinicia los contadores y `sched stats` los muestra.

Comandos de archivos: `ls`, `touch <nombre>`, `write <nombre> <texto>`, `cat <nombre>` y `rm <nombre>`. Los comandos de procesos incluyen `ps`, `kill <pid>`, `sched`, `deadlock` y `procdemo`.

## Modulos y notas tecnicas

- `boot/`, `kernel/`, `cpu/`, `drivers/`: arranque e integracion con VGA, teclado e interrupciones.
- `mm/`, `fs/`, `shell/`: memoria fisica y virtual, RamFS y consola.
- `proc/`: planificador, hilos, sincronizacion y deadlocks.
- `docs/mm-vfs-shell.md`: interfaces y limites de memoria, RamFS y shell.
- `docs/proc-sched.md`: API y comportamiento del planificador y la sincronizacion.
- `docs/screenshots/`: capturas de la ISO ejecutandose en QEMU.

## Capturas

![Shell y comandos disponibles](docs/screenshots/01-shell-help.png)

![Asignacion de marcos y consulta de paginacion](docs/screenshots/02-memory-paging.png)

![Crear, escribir, leer y listar archivos en RamFS](docs/screenshots/03-files.png)

![Metricas del planificador](docs/screenshots/04-scheduler.png)

![Deteccion y resolucion de interbloqueo](docs/screenshots/05-deadlock.png)

![Demostracion Round Robin](docs/screenshots/06-round-robin.png)

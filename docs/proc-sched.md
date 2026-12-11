# Procesos, planificación y concurrencia

`proc/` implementa tareas de kernel cooperativas y con cambio por temporizador.
Cada PCB representa un hilo de kernel y contiene su estado, prioridad, métricas,
contexto y una pila estática de 4 KiB. La tabla admite 16 tareas contando el
hilo de arranque (PID 0); no hay memoria virtual por proceso ni cambio de espacio
de direcciones. Las prioridades siguen la API de PCB: 0 es la más alta y 3 la
más baja.

## Integración con el kernel

1. Llamar `proc_init()` una vez, después de establecer la pila y el runtime C.
2. Inicializar los mutex y semáforos globales; crear los hilos con
   `scheduler_create_thread(nombre, funcion, argumento, prioridad, &pid)`.
   La prioridad válida va de 0 (alta) a 3 (baja).
3. Después de `shell_init()`, llamar a `proc_register_shell_commands()` para
   agregar `ps`, `kill`, `sched` y `deadlock`.
4. Desde la interrupción del PIT, llamar `scheduler_tick()` en cada tick después
   de enviar el EOI al PIC. La interrupción debe guardar/restaurar el estado de
   los registros conforme a la ABI de C.
5. Con la IDT, el PIC y el PIT listos, llamar a `scheduler_start()`. El primer
   cambio de contexto inicia los hilos creados. El contexto sintético empieza
   con interrupciones habilitadas; por eso el paso 5 requiere que la IDT esté
   operativa.

El planificador usa Round Robin con un quantum fijo de 5 ticks entre tareas con
la misma prioridad efectiva. Siempre elige primero la prioridad más alta; cada
10 ticks de espera, una tarea lista gana un nivel de prioridad, acercándose a 0.
Esto reduce la inanición. `scheduler_yield()` permite ceder la CPU sin esperar al
PIT. Si el PIT no llama a `scheduler_tick()`, solo habrá cambios cooperativos.

## Hilos y sincronización

```c
#include "proc/proc.h"
#include "proc/scheduler.h"
#include "proc/sync.h"

static mutex_t lock;
static semaphore_t ready;

static void worker(void *argument) {
    (void)argument;
    (void)mutex_lock(&lock);
    /* Sección crítica */
    (void)mutex_unlock(&lock);
    (void)semaphore_post(&ready);
}

proc_init();
mutex_init(&lock);
semaphore_init(&ready, 0U);
scheduler_create_thread("worker", worker, 0, 2U, 0);
/* Configurar IDT/PIC/PIT antes de iniciar el planificador. */
scheduler_start();
```

`mutex_lock()` y `semaphore_wait()` bloquean al hilo actual hasta que el recurso
esté disponible. El hilo PID 0 es el contexto de arranque, tiene la prioridad
más baja y no puede bloquearse;
use estos esperadores desde hilos creados por el planificador. Los mutex son no
recursivos y solo su propietario puede liberarlos. Hay un registro fijo de 32
mutex para permitir la recuperación si se termina un hilo propietario.

El detector construye un grafo de espera para mutex y reporta ciclos. El comando
`deadlock resolve` termina la tarea con menor prioridad del ciclo (en empate,
la de PID mayor) y libera sus mutex para desbloquear las demás. Las esperas de
semáforos no forman aristas de propiedad y no se incluyen en el análisis.

## Comandos de shell

- `ps`: lista PID, nombre, estado, prioridad base, ticks de CPU y espera.
- `kill <pid>`: termina un hilo (PID 0 está protegido). Sus mutex se liberan.
- `sched`: muestra quantum, política, ticks del PIT, cambios de contexto y tarea actual.
- `sched stats`: muestra los mismos contadores; `sched reset` los reinicia.
- `deadlock`: informa un ciclo de espera, si existe.
- `deadlock resolve`: termina un hilo víctima y libera los mutex que poseía.
- `procdemo rr`: muestra turnos de tres hilos con la misma prioridad.
- `procdemo metricas`: compara tres hilos de igual prioridad que esperan la misma
  cantidad de ticks PIT; presenta su avance y los cambios de contexto observados.
- `procdemo deadlock`: inicia dos hilos que forman un ciclo de mutex; después
  se puede inspeccionar con `deadlock` y resolver con `deadlock resolve`.

La tabla de tareas, las pilas, los mutex registrados y el grafo de espera son
estáticos. El módulo está pensado para una sola CPU; no ofrece SMP, procesos de
usuario, `join`, semáforos con propiedad ni protección de memoria entre tareas.

## Verificación en QEMU

Después de conectar `proc_init()`, la interrupción PIT y los comandos al kernel:

1. Ejecutar `procdemo rr`; la salida debe alternar `A B C` cuatro veces y
   mostrar los cambios de contexto observados.
2. Ejecutar `sched reset`, luego `procdemo metricas` y `sched stats`; los tres
   hilos deben avanzar de forma similar y los contadores del PIT/contexto deben
   aumentar.
3. Ejecutar `ps`; debe mostrar PID, prioridad, CPU y espera de las tareas activas.
4. Ejecutar `procdemo deadlock`; luego `deadlock` debe mostrar un ciclo de dos
   PID en estado `BLOCKED`.
5. Ejecutar `deadlock resolve`; debe informar el PID terminado. `ps` debe mostrar
   al hilo sobreviviente listo o ejecutándose y este debe poder finalizar.
6. Verificar que `kill 0` sea rechazado y que `kill <pid>` termine una tarea
   creada por el usuario.

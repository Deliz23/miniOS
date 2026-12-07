#include "proc.h"
#include "scheduler.h"
#include "sync.h"
#include "deadlock.h"
#include "../shell/shell.h"

static mutex_t demo_lock_a;
static mutex_t demo_lock_b;
static semaphore_t demo_a_ready;
static semaphore_t demo_b_ready;
static proc_pid_t demo_pid_a;
static proc_pid_t demo_pid_b;
static proc_pid_t demo_rr_pids[3];
static struct {
    const shell_io_t *io;
    char label;
} demo_rr_tasks[3];

static void round_robin_demo(void *argument) {
    unsigned int turn;
    const unsigned int index = *(const unsigned int *)argument;
    const shell_io_t *io = demo_rr_tasks[index].io;
    char label[3] = { demo_rr_tasks[index].label, ' ', '\0' };
    for (turn = 0U; turn < 4U; ++turn) {
        io->write(io->context, label);
        scheduler_yield();
    }
}

static void deadlock_demo_a(void *argument) {
    (void)argument;
    if (mutex_lock(&demo_lock_a) != SYNC_OK) return;
    (void)semaphore_post(&demo_a_ready);
    (void)semaphore_wait(&demo_b_ready);
    if (mutex_lock(&demo_lock_b) == SYNC_OK) (void)mutex_unlock(&demo_lock_b);
    (void)mutex_unlock(&demo_lock_a);
}

static void deadlock_demo_b(void *argument) {
    (void)argument;
    if (mutex_lock(&demo_lock_b) != SYNC_OK) return;
    (void)semaphore_wait(&demo_a_ready);
    (void)semaphore_post(&demo_b_ready);
    if (mutex_lock(&demo_lock_a) == SYNC_OK) (void)mutex_unlock(&demo_lock_a);
    (void)mutex_unlock(&demo_lock_b);
}

static void write_number(const shell_io_t *io, unsigned int value) {
    char digits[11];
    unsigned int count = 0U;
    if (value == 0U) { io->write(io->context, "0"); return; }
    while (value != 0U && count < sizeof(digits)) {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    }
    while (count > 0U) {
        char digit[2];
        digit[0] = digits[--count];
        digit[1] = '\0';
        io->write(io->context, digit);
    }
}

static const char *state_name(proc_state_t state) {
    switch (state) {
        case PROC_READY: return "READY";
        case PROC_RUNNING: return "RUNNING";
        case PROC_BLOCKED: return "BLOCKED";
        case PROC_TERMINATED: return "TERMINATED";
        default: return "UNUSED";
    }
}

static int text_equal(const char *left, const char *right) {
    unsigned int index = 0U;
    while (left[index] != '\0' && right[index] != '\0') {
        if (left[index] != right[index]) return 0;
        ++index;
    }
    return left[index] == right[index];
}

static void print_task(const pcb_t *task, void *context) {
    const shell_io_t *io = (const shell_io_t *)context;
    write_number(io, task->pid);
    io->write(io->context, "  ");
    io->write(io->context, task->name);
    io->write(io->context, "  ");
    io->write(io->context, state_name(task->state));
    io->write(io->context, "  prioridad=");
    write_number(io, task->priority);
    io->write(io->context, "  ticks=");
    write_number(io, task->cpu_ticks);
    io->write(io->context, "\n");
}

static int command_ps(int argc, const char *const argv[], const shell_io_t *io) {
    (void)argv;
    if (argc != 1) { io->write(io->context, "uso: ps\n"); return -1; }
    io->write(io->context, "PID  NOMBRE  ESTADO  PRIORIDAD  TICKS\n");
    scheduler_list(print_task, (void *)io);
    return 0;
}

static int parse_pid(const char *text, proc_pid_t *pid) {
    proc_pid_t value = 0U;
    unsigned int index;
    if (text == 0 || text[0] == '\0' || pid == 0) return -1;
    for (index = 0U; text[index] != '\0'; ++index) {
        unsigned int digit;
        if (text[index] < '0' || text[index] > '9') return -1;
        digit = (unsigned int)(text[index] - '0');
        if (value > (0xFFFFFFFFU - digit) / 10U) return -1;
        value = value * 10U + digit;
    }
    *pid = value;
    return 0;
}

static int command_kill(int argc, const char *const argv[], const shell_io_t *io) {
    proc_pid_t pid;
    if (argc != 2 || parse_pid(argv[1], &pid) != 0) {
        io->write(io->context, "uso: kill <pid>\n");
        return -1;
    }
    if (scheduler_kill(pid) != 0) {
        io->write(io->context, "no se pudo terminar ese hilo\n");
        return -1;
    }
    io->write(io->context, "hilo terminado\n");
    return 0;
}

static int command_sched(int argc, const char *const argv[], const shell_io_t *io) {
    const pcb_t *current;
    (void)argv;
    if (argc != 1) { io->write(io->context, "uso: sched\n"); return -1; }
    io->write(io->context, "Planificacion: Round Robin (prioridad 0 alta, 3 baja), quantum=");
    write_number(io, PROC_TIME_SLICE_TICKS);
    io->write(io->context, " ticks, envejecimiento cada 10 ticks.\nTareas activas: ");
    write_number(io, scheduler_task_count());
    current = scheduler_current();
    io->write(io->context, "\nTarea actual: PID ");
    write_number(io, current != 0 ? current->pid : 0U);
    io->write(io->context, "\n");
    return 0;
}

static int command_deadlock(int argc, const char *const argv[], const shell_io_t *io) {
    deadlock_report_t report;
    int result;
    proc_u32 index;
    if (argc > 2 || (argc == 2 && !text_equal(argv[1], "resolve"))) {
        io->write(io->context, "uso: deadlock [resolve]\n");
        return -1;
    }
    result = deadlock_detect(&report);
    if (result < 0) { io->write(io->context, "error al revisar esperas\n"); return -1; }
    if (result == 0) { io->write(io->context, "No se detectaron deadlocks.\n"); return 0; }
    if (argc == 2) {
        proc_pid_t victim = 0U;
        result = deadlock_resolve(&victim);
        if (result == 1) {
            io->write(io->context, "Deadlock resuelto: terminado PID ");
            write_number(io, victim);
            io->write(io->context, " y liberados sus mutex.\n");
            return 0;
        }
        io->write(io->context, "No se pudo resolver el deadlock.\n");
        return -1;
    }
    io->write(io->context, "Deadlock detectado; ciclo de PID:");
    for (index = 0U; index < report.count; ++index) {
        io->write(io->context, " ");
        write_number(io, report.tasks[index]);
    }
    io->write(io->context, "\nUse: deadlock resolve\n");
    return 1;
}

static int command_procdemo(int argc, const char *const argv[], const shell_io_t *io) {
    unsigned int index;
    if (argc != 2 || (!text_equal(argv[1], "deadlock") && !text_equal(argv[1], "rr"))) {
        io->write(io->context, "uso: procdemo rr|deadlock\n");
        return -1;
    }
    if (scheduler_find(demo_pid_a) != 0 || scheduler_find(demo_pid_b) != 0 ||
        scheduler_find(demo_rr_pids[0]) != 0 || scheduler_find(demo_rr_pids[1]) != 0 ||
        scheduler_find(demo_rr_pids[2]) != 0) {
        io->write(io->context, "la demostracion anterior aun esta activa\n");
        return -1;
    }
    if (text_equal(argv[1], "rr")) {
        static const unsigned int indexes[3] = { 0U, 1U, 2U };
        static const char labels[3] = { 'A', 'B', 'C' };
        for (index = 0U; index < 3U; ++index) {
            demo_rr_tasks[index].io = io;
            demo_rr_tasks[index].label = labels[index];
            if (scheduler_create_thread("rr-demo", round_robin_demo,
                                        (void *)&indexes[index], 2U,
                                        &demo_rr_pids[index]) != 0) {
                while (index > 0U) (void)scheduler_kill(demo_rr_pids[--index]);
                io->write(io->context, "no hay espacio en la tabla de tareas\n");
                return -1;
            }
        }
        io->write(io->context, "Turnos Round Robin (A, B, C):\n");
        scheduler_yield();
        io->write(io->context, "\n");
        return 0;
    }
    if (semaphore_init(&demo_a_ready, 0U) != SYNC_OK ||
        semaphore_init(&demo_b_ready, 0U) != SYNC_OK) {
        io->write(io->context, "no se pudieron reiniciar los semaforos\n");
        return -1;
    }
    if (scheduler_create_thread("demo-A", deadlock_demo_a, 0, 1U, &demo_pid_a) != 0 ||
        scheduler_create_thread("demo-B", deadlock_demo_b, 0, 1U, &demo_pid_b) != 0) {
        if (scheduler_find(demo_pid_a) != 0) (void)scheduler_kill(demo_pid_a);
        io->write(io->context, "no hay espacio en la tabla de tareas\n");
        return -1;
    }
    io->write(io->context, "Hilos de prueba iniciados. Ejecute deadlock y luego deadlock resolve.\n");
    scheduler_yield();
    return 0;
}

int proc_init(void) {
    scheduler_init();
    sync_init();
    deadlock_init();
    if (mutex_init(&demo_lock_a) != SYNC_OK || mutex_init(&demo_lock_b) != SYNC_OK ||
        semaphore_init(&demo_a_ready, 0U) != SYNC_OK ||
        semaphore_init(&demo_b_ready, 0U) != SYNC_OK) return -1;
    demo_pid_a = 0xFFFFFFFFU;
    demo_pid_b = 0xFFFFFFFFU;
    demo_rr_pids[0] = 0xFFFFFFFFU;
    demo_rr_pids[1] = 0xFFFFFFFFU;
    demo_rr_pids[2] = 0xFFFFFFFFU;
    return 0;
}

int proc_register_shell_commands(void) {
    if (shell_register_command("ps", "listar hilos", command_ps) != 0) return -1;
    if (shell_register_command("kill", "kill <pid>: terminar hilo", command_kill) != 0) return -1;
    if (shell_register_command("sched", "mostrar politica del planificador", command_sched) != 0) return -1;
    if (shell_register_command("deadlock", "detectar o resolver ciclos de mutex", command_deadlock) != 0) return -1;
    if (shell_register_command("procdemo", "probar deteccion de deadlock", command_procdemo) != 0) return -1;
    return 0;
}

#include "deadlock.h"
#include "scheduler.h"
#include "sync.h"

typedef struct {
    proc_pid_t waiter;
    proc_pid_t owner;
    void *resource;
    int used;
} wait_edge_t;

static wait_edge_t edges[PROC_MAX_TASKS];

static proc_u32 irq_save(void) {
    proc_u32 flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(proc_u32 flags) {
    __asm__ volatile("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

void deadlock_init(void) {
    proc_u32 index;
    proc_u32 flags = irq_save();
    for (index = 0U; index < PROC_MAX_TASKS; ++index) {
        edges[index].waiter = 0U;
        edges[index].owner = 0U;
        edges[index].resource = 0;
        edges[index].used = 0;
    }
    irq_restore(flags);
}

void deadlock_begin_wait(proc_pid_t waiter, void *resource, proc_pid_t owner) {
    proc_u32 index;
    proc_u32 free_slot = PROC_MAX_TASKS;
    proc_u32 flags = irq_save();
    for (index = 0U; index < PROC_MAX_TASKS; ++index) {
        if (edges[index].used && edges[index].waiter == waiter) {
            free_slot = index;
            break;
        }
        if (!edges[index].used && free_slot == PROC_MAX_TASKS) free_slot = index;
    }
    if (free_slot == PROC_MAX_TASKS) { irq_restore(flags); return; }
    edges[free_slot].waiter = waiter;
    edges[free_slot].owner = owner;
    edges[free_slot].resource = resource;
    edges[free_slot].used = 1;
    irq_restore(flags);
}

void deadlock_end_wait(proc_pid_t waiter) {
    proc_u32 index;
    proc_u32 flags = irq_save();
    for (index = 0U; index < PROC_MAX_TASKS; ++index)
        if (edges[index].used && edges[index].waiter == waiter) edges[index].used = 0;
    irq_restore(flags);
}

static proc_pid_t next_owner(proc_pid_t waiter) {
    proc_u32 index;
    const pcb_t *task = scheduler_find(waiter);
    if (task == 0 || task->state != PROC_BLOCKED || task->wait_object == 0) return 0xFFFFFFFFU;
    for (index = 0U; index < PROC_MAX_TASKS; ++index)
        if (edges[index].used && edges[index].waiter == waiter &&
            edges[index].resource == task->wait_object) return edges[index].owner;
    return 0xFFFFFFFFU;
}

int deadlock_detect(deadlock_report_t *report) {
    proc_u32 edge_index;
    proc_u32 flags;
    if (report == 0) return -1;
    flags = irq_save();
    report->count = 0U;
    for (edge_index = 0U; edge_index < PROC_MAX_TASKS; ++edge_index) {
        proc_pid_t path[PROC_MAX_TASKS];
        proc_u32 path_count = 0U;
        proc_pid_t current;
        proc_u32 step;
        const pcb_t *first;
        if (!edges[edge_index].used) continue;
        first = scheduler_find(edges[edge_index].waiter);
        if (first == 0 || first->state != PROC_BLOCKED || first->wait_object != edges[edge_index].resource)
            continue;
        current = edges[edge_index].waiter;
        for (step = 0U; step <= PROC_MAX_TASKS; ++step) {
            proc_u32 seen;
            proc_pid_t owner;
            for (seen = 0U; seen < path_count; ++seen) {
                if (path[seen] == current) {
                    proc_u32 path_index;
                    for (path_index = seen; path_index < path_count; ++path_index)
                        report->tasks[report->count++] = path[path_index];
                    irq_restore(flags);
                    return 1;
                }
            }
            if (path_count >= PROC_MAX_TASKS) break;
            path[path_count++] = current;
            owner = next_owner(current);
            if (owner == 0xFFFFFFFFU) break;
            current = owner;
        }
    }
    irq_restore(flags);
    return 0;
}

int deadlock_resolve(proc_pid_t *victim_out) {
    deadlock_report_t report;
    proc_pid_t victim = 0U;
    proc_u32 index;
    proc_u32 flags = irq_save();
    int detected = deadlock_detect(&report);
    if (detected <= 0) { irq_restore(flags); return detected; }
    for (index = 0U; index < report.count; ++index) {
        const pcb_t *candidate = scheduler_find(report.tasks[index]);
        const pcb_t *selected;
        if (candidate == 0 || candidate->pid == 0U) continue;
        selected = scheduler_find(victim);
        if (victim == 0U || selected == 0 || candidate->priority < selected->priority ||
            (candidate->priority == selected->priority && candidate->pid > selected->pid))
            victim = candidate->pid;
    }
    if (victim == 0U) { irq_restore(flags); return -1; }
    sync_release_owned_by(victim);
    deadlock_end_wait(victim);
    if (scheduler_kill(victim) != 0) { irq_restore(flags); return -1; }
    if (victim_out != 0) *victim_out = victim;
    irq_restore(flags);
    return 1;
}

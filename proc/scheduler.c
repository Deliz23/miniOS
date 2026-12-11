#include "scheduler.h"
#include "sync.h"
#include "deadlock.h"

extern void switch_context(void **old_stack, void *new_stack);

#define SCHEDULER_AGE_INTERVAL 10U

static pcb_t tasks[PROC_MAX_TASKS];
static pcb_t *current_task;
static proc_u32 scan_after;
static proc_u32 slice_ticks;
static proc_pid_t next_pid;
static proc_u32 scheduler_timer_ticks;
static proc_u32 scheduler_context_switches;
static int initialized;
static int started;

static proc_u32 irq_save(void) {
    proc_u32 flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(proc_u32 flags) {
    __asm__ volatile("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

static void copy_name(char *destination, const char *source) {
    proc_u32 index;
    if (source == 0) source = "thread";
    for (index = 0U; index + 1U < PROC_NAME_MAX && source[index] != '\0'; ++index)
        destination[index] = source[index];
    destination[index] = '\0';
    while (++index < PROC_NAME_MAX) destination[index] = '\0';
}

static proc_u32 effective_priority(const pcb_t *task) {
    proc_u32 boost = task->age_ticks / SCHEDULER_AGE_INTERVAL;
    return boost >= task->priority ? PROC_PRIORITY_MIN : task->priority - boost;
}

static proc_u32 waiting_priority(const pcb_t *task) {
    proc_u32 boost = task->wait_ticks / SCHEDULER_AGE_INTERVAL;
    return boost >= task->priority ? PROC_PRIORITY_MIN : task->priority - boost;
}

static pcb_t *choose_next(void) {
    proc_u32 offset;
    proc_u32 best_priority = 0xFFFFFFFFU;
    pcb_t *best = 0;
    for (offset = 1U; offset <= PROC_MAX_TASKS; ++offset) {
        proc_u32 index = (scan_after + offset) % PROC_MAX_TASKS;
        pcb_t *candidate = &tasks[index];
        proc_u32 priority;
        if (candidate->state != PROC_READY && candidate->state != PROC_RUNNING) continue;
        priority = effective_priority(candidate);
        if (best == 0 || priority < best_priority) {
            best = candidate;
            best_priority = priority;
        }
    }
    if (best == 0 && (tasks[0].state == PROC_READY || tasks[0].state == PROC_RUNNING))
        best = &tasks[0];
    return best;
}

static void switch_to(pcb_t *next) {
    pcb_t *previous = current_task;
    if (next == 0) return;
    if (next == previous) {
        next->state = PROC_RUNNING;
        slice_ticks = 0U;
        return;
    }
    ++scheduler_context_switches;
    if (previous != 0 && previous->state == PROC_RUNNING) previous->state = PROC_READY;
    next->state = PROC_RUNNING;
    next->age_ticks = 0U;
    current_task = next;
    scan_after = (proc_u32)(next - tasks);
    slice_ticks = 0U;
    switch_context(previous != 0 ? &previous->saved_esp : 0, next->saved_esp);
}

static void thread_bootstrap(void) {
    pcb_t *task = current_task;
    proc_thread_entry_t entry = task != 0 ? task->entry : 0;
    void *argument = task != 0 ? task->argument : 0;
    if (entry != 0) entry(argument);
    (void)scheduler_kill(task->pid);
    for (;;) __asm__ volatile("hlt");
}

void scheduler_init(void) {
    proc_u32 index;
    proc_u32 flags = irq_save();
    for (index = 0U; index < PROC_MAX_TASKS; ++index) {
        tasks[index].pid = 0U;
        tasks[index].state = PROC_UNUSED;
        tasks[index].saved_esp = 0;
        tasks[index].entry = 0;
        tasks[index].argument = 0;
        tasks[index].wait_object = 0;
        tasks[index].age_ticks = 0U;
        tasks[index].cpu_ticks = 0U;
        tasks[index].wait_ticks = 0U;
        tasks[index].priority = 0U;
        tasks[index].name[0] = '\0';
    }
    copy_name(tasks[0].name, "kernel");
    tasks[0].pid = 0U;
    tasks[0].state = PROC_RUNNING;
    tasks[0].priority = PROC_PRIORITY_MAX;
    current_task = &tasks[0];
    scan_after = 0U;
    slice_ticks = 0U;
    next_pid = 1U;
    scheduler_timer_ticks = 0U;
    scheduler_context_switches = 0U;
    started = 0;
    initialized = 1;
    irq_restore(flags);
}

int scheduler_create_thread(const char *name, proc_thread_entry_t entry,
                            void *argument, proc_u32 priority, proc_pid_t *pid_out) {
    proc_u32 index;
    proc_u32 flags;
    pcb_t *task = 0;
    proc_u32 *stack;
    if (!initialized || entry == 0 || priority > PROC_PRIORITY_MAX) return -1;
    flags = irq_save();
    for (index = 1U; index < PROC_MAX_TASKS; ++index)
        if (tasks[index].state == PROC_UNUSED || tasks[index].state == PROC_TERMINATED) {
            task = &tasks[index];
            break;
        }
    if (task == 0) { irq_restore(flags); return -1; }
    task->pid = next_pid++;
    if (next_pid == 0U) next_pid = 1U;
    copy_name(task->name, name);
    task->state = PROC_READY;
    task->priority = priority;
    task->age_ticks = 0U;
    task->cpu_ticks = 0U;
    task->wait_ticks = 0U;
    task->wait_object = 0;
    task->entry = entry;
    task->argument = argument;
    stack = (proc_u32 *)(task->stack + PROC_STACK_SIZE);
    *--stack = (proc_u32)thread_bootstrap;
    *--stack = 0x202U; /* switch_context restores EFLAGS before returning. */
    *--stack = 0U; /* ebp */
    *--stack = 0U; /* ebx */
    *--stack = 0U; /* esi */
    *--stack = 0U; /* edi */
    task->saved_esp = stack;
    if (pid_out != 0) *pid_out = task->pid;
    irq_restore(flags);
    return 0;
}

void scheduler_start(void) {
    proc_u32 flags = irq_save();
    if (!initialized) { irq_restore(flags); return; }
    started = 1;
    irq_restore(flags);
    scheduler_yield();
}

void scheduler_yield(void) {
    proc_u32 flags;
    pcb_t *next;
    if (!initialized) return;
    flags = irq_save();
    if (current_task != 0 && current_task->state == PROC_RUNNING)
        current_task->state = PROC_READY;
    next = choose_next();
    if (next == 0) {
        if (current_task != 0 && current_task->state == PROC_READY) next = current_task;
        else next = &tasks[0];
    }
    switch_to(next);
    irq_restore(flags);
}

void scheduler_tick(void) {
    proc_u32 index;
    proc_u32 flags;
    pcb_t *next;
    if (!initialized || !started) return;
    flags = irq_save();
    ++scheduler_timer_ticks;
    for (index = 0U; index < PROC_MAX_TASKS; ++index) {
        if (tasks[index].state == PROC_READY) {
            if (tasks[index].age_ticks < 0xFFFFFFFFU) ++tasks[index].age_ticks;
        }
        if (tasks[index].state == PROC_READY || tasks[index].state == PROC_BLOCKED)
            if (tasks[index].wait_ticks < 0xFFFFFFFFU) ++tasks[index].wait_ticks;
    }
    if (current_task != 0 && current_task->state == PROC_RUNNING) {
        ++current_task->cpu_ticks;
        ++slice_ticks;
    }
    next = choose_next();
    if (next != 0 && next != current_task &&
        effective_priority(next) < effective_priority(current_task)) {
        switch_to(next);
        irq_restore(flags);
        return;
    }
    if (slice_ticks >= PROC_TIME_SLICE_TICKS) scheduler_yield();
    irq_restore(flags);
}

int scheduler_kill(proc_pid_t pid) {
    proc_u32 index;
    proc_u32 flags;
    pcb_t *task = 0;
    if (!initialized || pid == 0U) return -1;
    flags = irq_save();
    for (index = 1U; index < PROC_MAX_TASKS; ++index)
        if (tasks[index].pid == pid && tasks[index].state != PROC_UNUSED &&
            tasks[index].state != PROC_TERMINATED) { task = &tasks[index]; break; }
    if (task == 0) { irq_restore(flags); return -1; }
    task->state = PROC_TERMINATED;
    task->wait_object = 0;
    deadlock_end_wait(pid);
    sync_release_owned_by(pid);
    if (task == current_task) {
        pcb_t *next = choose_next();
        if (next == 0) next = &tasks[0];
        switch_to(next);
    }
    irq_restore(flags);
    return 0;
}

int scheduler_block_current(void *wait_object) {
    pcb_t *next;
    proc_u32 flags;
    if (!initialized || current_task == 0 || current_task->pid == 0U || wait_object == 0)
        return -1;
    flags = irq_save();
    current_task->state = PROC_BLOCKED;
    current_task->wait_object = wait_object;
    current_task->wait_ticks = 0U;
    next = choose_next();
    if (next == 0) {
        current_task->state = PROC_RUNNING;
        current_task->wait_object = 0;
        irq_restore(flags);
        return -1;
    }
    switch_to(next);
    return 0;
}

proc_pid_t scheduler_wake_one(void *wait_object) {
    proc_u32 index;
    proc_u32 flags;
    pcb_t *best = 0;
    if (!initialized || wait_object == 0) return 0U;
    flags = irq_save();
    for (index = 1U; index < PROC_MAX_TASKS; ++index) {
        pcb_t *task = &tasks[index];
        if (task->state == PROC_BLOCKED && task->wait_object == wait_object &&
            (best == 0 || waiting_priority(task) < waiting_priority(best))) best = task;
    }
    if (best != 0) {
        best->state = PROC_READY;
        best->wait_object = 0;
        best->age_ticks = best->wait_ticks;
        best->wait_ticks = 0U;
    }
    irq_restore(flags);
    return best != 0 ? best->pid : 0U;
}

void scheduler_wake_all(void *wait_object) {
    while (scheduler_wake_one(wait_object) != 0U) { }
}

const pcb_t *scheduler_current(void) { return current_task; }

const pcb_t *scheduler_find(proc_pid_t pid) {
    proc_u32 index;
    if (!initialized) return 0;
    for (index = 0U; index < PROC_MAX_TASKS; ++index)
        if (tasks[index].pid == pid && tasks[index].state != PROC_UNUSED &&
            tasks[index].state != PROC_TERMINATED) return &tasks[index];
    return 0;
}

pcb_t *scheduler_task_at(unsigned int slot) {
    if (!initialized || slot >= PROC_MAX_TASKS) return 0;
    return &tasks[slot];
}

int scheduler_set_task_state(proc_pid_t pid, proc_state_t state) {
    proc_u32 flags;
    pcb_t *task;
    if (!initialized || (state != PROC_READY && state != PROC_RUNNING)) return -1;
    flags = irq_save();
    task = (pcb_t *)scheduler_find(pid);
    if (task == 0) { irq_restore(flags); return -1; }
    if (task->state == state) { irq_restore(flags); return 0; }
    if (state == PROC_READY && task->state == PROC_BLOCKED) {
        task->wait_object = 0;
        task->state = PROC_READY;
        deadlock_end_wait(pid);
        irq_restore(flags);
        return 0;
    }
    if (state == PROC_RUNNING && task == current_task && task->state == PROC_READY) {
        task->state = PROC_RUNNING;
        irq_restore(flags);
        return 0;
    }
    irq_restore(flags);
    return -1;
}

void scheduler_list(scheduler_list_callback_t callback, void *context) {
    proc_u32 index;
    if (!initialized || callback == 0) return;
    for (index = 0U; index < PROC_MAX_TASKS; ++index)
        if (tasks[index].state != PROC_UNUSED && tasks[index].state != PROC_TERMINATED)
            callback(&tasks[index], context);
}

proc_u32 scheduler_task_count(void) {
    proc_u32 index;
    proc_u32 count = 0U;
    if (!initialized) return 0U;
    for (index = 0U; index < PROC_MAX_TASKS; ++index)
        if (tasks[index].state != PROC_UNUSED && tasks[index].state != PROC_TERMINATED) ++count;
    return count;
}

int scheduler_is_started(void) { return started; }

void scheduler_get_stats(scheduler_stats_t *stats) {
    proc_u32 flags;
    if (stats == 0) return;
    flags = irq_save();
    stats->timer_ticks = scheduler_timer_ticks;
    stats->context_switches = scheduler_context_switches;
    irq_restore(flags);
}

void scheduler_reset_stats(void) {
    proc_u32 flags;
    if (!initialized) return;
    flags = irq_save();
    scheduler_timer_ticks = 0U;
    scheduler_context_switches = 0U;
    irq_restore(flags);
}

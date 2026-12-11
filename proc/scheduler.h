#ifndef MINIOS_SCHEDULER_H
#define MINIOS_SCHEDULER_H

#include "pcb.h"

typedef void (*scheduler_list_callback_t)(const pcb_t *process, void *context);

typedef struct {
    proc_u32 timer_ticks;
    proc_u32 context_switches;
} scheduler_stats_t;

void scheduler_init(void);
int scheduler_create_thread(const char *name, proc_thread_entry_t entry,
                            void *argument, proc_u32 priority, proc_pid_t *pid_out);
void scheduler_start(void);
void scheduler_yield(void);
void scheduler_tick(void);
int scheduler_kill(proc_pid_t pid);
int scheduler_block_current(void *wait_object);
proc_pid_t scheduler_wake_one(void *wait_object);
void scheduler_wake_all(void *wait_object);
const pcb_t *scheduler_current(void);
const pcb_t *scheduler_find(proc_pid_t pid);
pcb_t *scheduler_task_at(unsigned int slot);
int scheduler_set_task_state(proc_pid_t pid, proc_state_t state);
void scheduler_list(scheduler_list_callback_t callback, void *context);
proc_u32 scheduler_task_count(void);
int scheduler_is_started(void);
void scheduler_get_stats(scheduler_stats_t *stats);
void scheduler_reset_stats(void);

#endif

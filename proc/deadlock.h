#ifndef MINIOS_DEADLOCK_H
#define MINIOS_DEADLOCK_H

#include "pcb.h"

typedef struct {
    proc_u32 count;
    proc_pid_t tasks[PROC_MAX_TASKS];
} deadlock_report_t;

void deadlock_init(void);
void deadlock_begin_wait(proc_pid_t waiter, void *resource, proc_pid_t owner);
void deadlock_end_wait(proc_pid_t waiter);
int deadlock_detect(deadlock_report_t *report);
int deadlock_resolve(proc_pid_t *victim_out);

#endif

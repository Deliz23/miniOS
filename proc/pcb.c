#include "pcb.h"
#include "scheduler.h"

void pcb_init(void) {
    scheduler_init();
}

proc_pid_t pcb_create(const char *name, proc_entry_t entry, void *argument,
                      unsigned int priority) {
    proc_pid_t pid = PROC_INVALID_PID;
    if (scheduler_create_thread(name, entry, argument, priority, &pid) != 0)
        return PROC_INVALID_PID;
    return pid;
}

pcb_t *pcb_get(proc_pid_t pid) {
    return (pcb_t *)scheduler_find(pid);
}

pcb_t *pcb_at(unsigned int slot) {
    return scheduler_task_at(slot);
}

proc_status_t pcb_set_state(proc_pid_t pid, proc_state_t state) {
    if (state == PROC_TERMINATED) return pcb_terminate(pid);
    if (state != PROC_READY && state != PROC_RUNNING) return PROC_ERR_STATE;
    if (pcb_get(pid) == 0) return PROC_ERR_NOT_FOUND;
    return scheduler_set_task_state(pid, state) == 0 ? PROC_OK : PROC_ERR_STATE;
}

proc_status_t pcb_terminate(proc_pid_t pid) {
    if (pid == PROC_INVALID_PID) return PROC_ERR_STATE;
    if (pcb_get(pid) == 0) return PROC_ERR_NOT_FOUND;
    return scheduler_kill(pid) == 0 ? PROC_OK : PROC_ERR_STATE;
}

unsigned int pcb_active_count(void) {
    return scheduler_task_count();
}

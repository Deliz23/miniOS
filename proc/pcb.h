#ifndef MINIOS_PROC_PCB_H
#define MINIOS_PROC_PCB_H

typedef unsigned int proc_pid_t;
typedef void (*proc_entry_t)(void *argument);

#define PROC_MAX_PROCESSES 16U
#define PROC_NAME_MAX 24U
#define PROC_PRIORITY_LEVELS 4U
#define PROC_INVALID_PID 0U

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY,
    PROC_RUNNING,
    PROC_BLOCKED,
    PROC_TERMINATED
} proc_state_t;

typedef enum {
    PROC_OK = 0,
    PROC_ERR_INVALID = -1,
    PROC_ERR_FULL = -2,
    PROC_ERR_NOT_FOUND = -3,
    PROC_ERR_STATE = -4
} proc_status_t;

/*
 * Process Control Block. saved_esp is filled when the assembly context-switch
 * frame is defined; stack memory ownership is intentionally left to the
 * scheduler/integration layer.
 */
typedef struct {
    proc_pid_t pid;
    proc_state_t state;
    unsigned int priority; /* 0 is highest; valid range is 0..3. */
    void *saved_esp;
    proc_entry_t entry;
    void *argument;
    char name[PROC_NAME_MAX];
} pcb_t;

void pcb_init(void);
proc_pid_t pcb_create(const char *name, proc_entry_t entry, void *argument,
                      unsigned int priority);
pcb_t *pcb_get(proc_pid_t pid);
pcb_t *pcb_at(unsigned int slot);
proc_status_t pcb_set_state(proc_pid_t pid, proc_state_t state);
proc_status_t pcb_terminate(proc_pid_t pid);
unsigned int pcb_active_count(void);

#endif

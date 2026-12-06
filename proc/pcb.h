#ifndef MINIOS_PCB_H
#define MINIOS_PCB_H

typedef unsigned int proc_pid_t;
typedef unsigned int proc_u32;
typedef void (*proc_thread_entry_t)(void *argument);

#define PROC_MAX_TASKS 16U
#define PROC_NAME_MAX 16U
#define PROC_STACK_SIZE 4096U
#define PROC_PRIORITY_MIN 0U
#define PROC_PRIORITY_MAX 3U
#define PROC_TIME_SLICE_TICKS 5U

typedef enum {
    PROC_UNUSED = 0,
    PROC_READY,
    PROC_RUNNING,
    PROC_BLOCKED,
    PROC_TERMINATED
} proc_state_t;

/* Each PCB represents one kernel thread, with its own fixed-size stack. */
typedef struct {
    proc_pid_t pid;
    char name[PROC_NAME_MAX];
    proc_state_t state;
    proc_u32 priority;
    proc_u32 age_ticks;
    proc_u32 cpu_ticks;
    proc_u32 wait_ticks;
    void *wait_object;
    proc_u32 *stack_pointer;
    proc_thread_entry_t entry;
    void *argument;
    unsigned char stack[PROC_STACK_SIZE];
} pcb_t;

#endif

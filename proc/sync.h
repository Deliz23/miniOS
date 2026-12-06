#ifndef MINIOS_SYNC_H
#define MINIOS_SYNC_H

#include "pcb.h"

#define SYNC_OK 0
#define SYNC_ERR_INVALID -1
#define SYNC_ERR_BUSY -2
#define SYNC_ERR_FULL -3

typedef struct {
    volatile proc_u32 locked;
    proc_pid_t owner;
} mutex_t;

typedef struct {
    volatile proc_u32 count;
} semaphore_t;

int mutex_init(mutex_t *mutex);
void sync_init(void);
int mutex_lock(mutex_t *mutex);
int mutex_unlock(mutex_t *mutex);
int semaphore_init(semaphore_t *semaphore, proc_u32 initial_count);
int semaphore_wait(semaphore_t *semaphore);
int semaphore_post(semaphore_t *semaphore);
void sync_release_owned_by(proc_pid_t owner);

#endif

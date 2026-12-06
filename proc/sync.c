#include "sync.h"
#include "scheduler.h"
#include "deadlock.h"

#define SYNC_MAX_MUTEXES 32U

static mutex_t *mutex_registry[SYNC_MAX_MUTEXES];
static proc_u32 mutex_count;

static proc_u32 irq_save(void) {
    proc_u32 flags;
    __asm__ volatile("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static void irq_restore(proc_u32 flags) {
    __asm__ volatile("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

static int mutex_is_registered(const mutex_t *mutex) {
    proc_u32 index;
    for (index = 0U; index < mutex_count; ++index)
        if (mutex_registry[index] == mutex) return 1;
    return 0;
}

void sync_init(void) {
    proc_u32 index;
    proc_u32 flags = irq_save();
    for (index = 0U; index < SYNC_MAX_MUTEXES; ++index) mutex_registry[index] = 0;
    mutex_count = 0U;
    irq_restore(flags);
}

int mutex_init(mutex_t *mutex) {
    proc_u32 index;
    proc_u32 flags;
    if (mutex == 0) return SYNC_ERR_INVALID;
    flags = irq_save();
    for (index = 0U; index < mutex_count; ++index) {
        if (mutex_registry[index] == mutex) {
            irq_restore(flags);
            return SYNC_ERR_BUSY;
        }
    }
    if (mutex_count >= SYNC_MAX_MUTEXES) { irq_restore(flags); return SYNC_ERR_FULL; }
    mutex->locked = 0U;
    mutex->owner = 0U;
    mutex_registry[mutex_count++] = mutex;
    irq_restore(flags);
    return SYNC_OK;
}

int mutex_lock(mutex_t *mutex) {
    const pcb_t *current;
    proc_pid_t owner;
    proc_u32 flags;
    if (mutex == 0) return SYNC_ERR_INVALID;
    for (;;) {
        flags = irq_save();
        if (!mutex_is_registered(mutex)) {
            irq_restore(flags);
            return SYNC_ERR_INVALID;
        }
        current = scheduler_current();
        if (current == 0) { irq_restore(flags); return SYNC_ERR_INVALID; }
        if (mutex->locked == 0U) {
            mutex->locked = 1U;
            mutex->owner = current->pid;
            deadlock_end_wait(current->pid);
            irq_restore(flags);
            return SYNC_OK;
        }
        if (mutex->owner == current->pid) { irq_restore(flags); return SYNC_ERR_BUSY; }
        owner = mutex->owner;
        deadlock_begin_wait(current->pid, mutex, owner);
        if (scheduler_block_current(mutex) != 0) {
            deadlock_end_wait(current->pid);
            irq_restore(flags);
            return SYNC_ERR_BUSY;
        }
        irq_restore(flags);
    }
}

int mutex_unlock(mutex_t *mutex) {
    const pcb_t *current;
    proc_pid_t woken;
    proc_u32 flags;
    if (mutex == 0) return SYNC_ERR_INVALID;
    flags = irq_save();
    if (!mutex_is_registered(mutex)) {
        irq_restore(flags);
        return SYNC_ERR_INVALID;
    }
    current = scheduler_current();
    if (current == 0 || mutex->locked == 0U || mutex->owner != current->pid) {
        irq_restore(flags);
        return SYNC_ERR_INVALID;
    }
    mutex->locked = 0U;
    mutex->owner = 0U;
    woken = scheduler_wake_one(mutex);
    if (woken != 0U) deadlock_end_wait(woken);
    irq_restore(flags);
    return SYNC_OK;
}

int semaphore_init(semaphore_t *semaphore, proc_u32 initial_count) {
    proc_u32 flags;
    if (semaphore == 0) return SYNC_ERR_INVALID;
    flags = irq_save();
    semaphore->count = initial_count;
    irq_restore(flags);
    return SYNC_OK;
}

int semaphore_wait(semaphore_t *semaphore) {
    proc_u32 flags;
    if (semaphore == 0) return SYNC_ERR_INVALID;
    for (;;) {
        flags = irq_save();
        if (semaphore->count > 0U) {
            --semaphore->count;
            irq_restore(flags);
            return SYNC_OK;
        }
        if (scheduler_block_current(semaphore) != 0) {
            irq_restore(flags);
            return SYNC_ERR_BUSY;
        }
        irq_restore(flags);
    }
}

int semaphore_post(semaphore_t *semaphore) {
    proc_u32 flags;
    if (semaphore == 0) return SYNC_ERR_INVALID;
    flags = irq_save();
    if (semaphore->count == 0xFFFFFFFFU) { irq_restore(flags); return SYNC_ERR_FULL; }
    ++semaphore->count;
    (void)scheduler_wake_one(semaphore);
    irq_restore(flags);
    return SYNC_OK;
}

void sync_release_owned_by(proc_pid_t owner) {
    proc_u32 index;
    proc_u32 flags = irq_save();
    for (index = 0U; index < mutex_count; ++index) {
        mutex_t *mutex = mutex_registry[index];
        if (mutex != 0 && mutex->locked != 0U && mutex->owner == owner) {
            proc_pid_t woken;
            mutex->locked = 0U;
            mutex->owner = 0U;
            woken = scheduler_wake_one(mutex);
            if (woken != 0U) deadlock_end_wait(woken);
        }
    }
    irq_restore(flags);
}

#include "timer.h"
#include "ports.h"
#include "../proc/scheduler.h"

static volatile uint32_t system_ticks = 0;

void timer_irq_callback(void) {
    system_ticks++;
    outb(0x20, 0x20); // Enviar EOI al PIC antes del cambio de contexto
    scheduler_tick();
}

void timer_init(uint32_t frequency_hz) {
    if (frequency_hz == 0) frequency_hz = 100;
    uint32_t divisor = 1193180U / frequency_hz;

    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

uint32_t timer_get_ticks(void) {
    return system_ticks;
}

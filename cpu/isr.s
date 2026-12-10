bits 32

global isr_default
global irq0_handler
global irq1_handler

extern timer_irq_callback
extern keyboard_irq_callback

isr_default:
    iret

irq0_handler:
    pushad
    cld
    call timer_irq_callback
    popad
    iret

irq1_handler:
    pushad
    cld
    call keyboard_irq_callback
    popad
    iret

bits 32

global isr_default
global irq0_handler
global irq1_handler

extern timer_irq_callback
extern keyboard_irq_callback

isr_default:
    ; Never return from an unhandled exception: some faults push an error code,
    ; so a plain iret would corrupt the stack and may triple-fault the machine.
    cli
.halt:
    hlt
    jmp .halt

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

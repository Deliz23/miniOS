bits 32
section .text
global switch_context

; void switch_context(uint32_t **old_stack, uint32_t *new_stack)
; Saved stack order: edi, esi, ebx, ebp, eflags, return address.
switch_context:
    pushfd
    push ebp
    push ebx
    push esi
    push edi
    mov eax, [esp + 24]
    mov edx, [esp + 28]
    test eax, eax
    jz .load_next
    mov [eax], esp
.load_next:
    mov esp, edx
    pop edi
    pop esi
    pop ebx
    pop ebp
    popfd
    ret

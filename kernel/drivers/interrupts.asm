[bits 64]
extern keyboard_handler
extern timer_ticks
extern pic_eoi             ; Додамо функцію в Сі для скидання PIC
global timer_asm_handler
global keyboard_asm_handler
global common_stub_handler
extern mouse_handler
global mouse_asm_handler

timer_asm_handler:
    push rax
    inc dword [rel timer_ticks]
    mov al, 0x20
    out 0x20, al
    pop rax
    iretq

mouse_asm_handler:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    call mouse_handler
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq

keyboard_asm_handler:
    push rbp
    mov rbp, rsp
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11

    call keyboard_handler

    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    pop rbp
    iretq

common_stub_handler:
    push rax
    mov al, 0x20
    out 0x20, al        ; Посилаємо EOI в Master PIC
    out 0xA0, al        ; Посилаємо EOI в Slave PIC
    pop rax
    iretq

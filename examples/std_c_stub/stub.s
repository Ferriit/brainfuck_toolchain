global main

extern exit

extern c_bf_read_char       ; char* pos_ptr, int count -> void
extern c_bf_print_char      ; char* pos_ptr, int count -> void
extern c_bf_clamp_pos       ; int pos -> int

section .bss
tape resb 30000
character resb 2

section .text
bf_read_char:
    push rax
    push rbx
    push r12

    add r12, rax
    mov rdi, r12
    mov rsi, rbx
    call c_bf_read_char

    pop r12
    pop rbx
    pop rax
    ret

bf_print_char:
    push rax
    push rbx
    push r12

    add r12, rax
    mov rdi, r12
    mov rsi, rbx
    call c_bf_print_char

    pop r12
    pop rbx
    pop rax
    ret

bf_clamp_pos:
    push r12
    push rbx

    mov rdi, rax
    sub rsp, 8
    call c_bf_clamp_pos

    add rsp, 8
    pop rbx
    pop r12
    ret

bf_exit:
    xor edi, edi
    call exit

main:
    lea r12, [tape]
    xor eax, eax

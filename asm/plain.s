# A plain function of the game asked for like a script's (asm/calls.s): argument 0 = the function, 1 .. 3 = rdi rsi rdx.
        .intel_syntax noprefix
        .text
        .globl _start
_start: push rbx
        mov  rbx, qword ptr [rdi + 8]
        mov  rax, qword ptr [rdi]
        mov  rdi, qword ptr [rax + 8]
        mov  rsi, qword ptr [rax + 0x10]
        mov  rdx, qword ptr [rax + 0x18]
        call qword ptr [rax]
        mov  qword ptr [rbx], rax
        pop  rbx
        ret

# Memory for the shops' longer price list (payload/sticks.h): the ELF puts a jump here over SITE (vmovss xmm0, [SITE_READS],
# 8 bytes, once a frame), the game's malloc is called once, its answer goes to MEM, and the ELF takes the jump out again.
# All registers and flags are as before when the instruction itself is done here.
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        lea  rsp, [rsp - 128]           # the red zone
        pushfq
        push rax
        push rcx
        push rdx
        push rsi
        push rdi
        push r8
        push r9
        push r10
        push r11
        push rbx
        push rbp
        mov  rbp, rsp
        sub  rsp, 512
        and  rsp, -64
        fxsave64 [rsp]
        cld
        xor  eax, eax
        xchg qword ptr [rip + FN], rax  # once, whoever comes first
        test rax, rax
        jz   1f
        mov  edi, offset SIZE
        call rax
        mov  rbx, rax
        test rax, rax
        jz   2f
        mov  rdi, rax                   # touched here, so that the ELF can write there
        xor  eax, eax
        mov  ecx, offset SIZE
        rep  stosb
2:      mov  qword ptr [rip + MEM], rbx
        mov  dword ptr [rip + DONE], 1
1:      fxrstor64 [rsp]
        mov  rsp, rbp
        pop  rbp
        pop  rbx
        pop  r11
        pop  r10
        pop  r9
        pop  r8
        pop  rdi
        pop  rsi
        pop  rdx
        pop  rcx
        pop  rax
        popfq
        lea  rsp, [rsp + 128]
        vmovss xmm0, dword ptr [rip + SITE_READS]
        jmp  SITE8

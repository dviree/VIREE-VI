# Max Focus on the newer game update (payload/focus_meter.h). Two entries, both only used while the ELF has them in:
#  _start: called in place of REL in the relationship update (0x0434a7db, or the first instruction of the Max
#    Relationship cave, which makes the same call). When the ELF has asked (ASK), the game's own script functions are
#    called once on the game's thread: bits 0 / 1 = "skill level" of Lucia / Jason, bits 2 / 3 = the statistic behind it.
#  at 0x180: from the two places in the ability update where a meter was just recomputed (r15 = the meter). Focus is told
#    by its class; its address is noted for the ELF. Nothing else is changed here.
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        push rbp
        mov  rbp, rsp
        push rbx
        push r12
        sub  rsp, 0x50                  # 16-byte aligned from here
        call REL
        mov  rbx, rax
        xor  r12d, r12d
        cmp  dword ptr [rip + ASK], 0
        je   .Lout
        xchg dword ptr [rip + ASK], r12d
        mov  qword ptr [rsp + 0x08], 0
        lea  rax, [rsp + 0x20]
        mov  qword ptr [rsp], rax       # arguments
        lea  rax, [rsp + 0x18]
        mov  qword ptr [rsp + 0x08], rax # result
        mov  qword ptr [rsp + 0x10], 0
        mov  eax, 0x072b3ff4
        test r12d, 1
        jz   1f
        call .Lskill
1:      mov  eax, 0xd058819f
        test r12d, 2
        jz   1f
        call .Lskill
1:      mov  eax, 0x25350e5c
        test r12d, 4
        jz   1f
        call .Lstat
1:      mov  eax, 0xb3634b85
        test r12d, 8
        jz   1f
        call .Lstat
.ifdef FOCUS_EXTRA
        test r12d, 12
        jz 2f
        call .Lextra
2:
.endif
1:      lock inc dword ptr [rip + DONE]
.Lout:
        mov  rax, rbx
        add  rsp, 0x50
        pop  r12
        pop  rbx
        pop  rbp
        ret
.Lskill:                                # [rsp + 8 + n] = the caller's [rsp + n]
        mov  qword ptr [rsp + 0x28], rax
        mov  eax, 0xe391e9e5
        mov  qword ptr [rsp + 0x30], rax
        mov  qword ptr [rsp + 0x38], 3
        lea  rdi, [rsp + 0x08]
        sub  rsp, 8
        call SKILL
        add  rsp, 8
        ret
.Lstat:
        mov  dword ptr [rsp + 0x40], 0x29bf0dee
        mov  dword ptr [rsp + 0x44], 0xe391e9e5
        mov  dword ptr [rsp + 0x48], eax
        mov  dword ptr [rsp + 0x4c], -1
        lea  rax, [rsp + 0x40]
        mov  qword ptr [rsp + 0x28], rax
        mov  qword ptr [rsp + 0x30], 3
        lea  rdi, [rsp + 0x08]
        sub  rsp, 8
        call STAT
        add  rsp, 8
        ret
        .org 0x180, 0xcc
        call .Lmeter
        jmp  BACK1
        .org 0x190, 0xcc
        call .Lmeter
        jmp  BACK2
.Lmeter:
        push rax
        push rcx
        mov  rax, qword ptr [r15 + 0x10]
        test rax, rax
        jz   1f
        test al, 7
        jnz  1f
        lea  rcx, [rip + FCLASS]
        cmp  qword ptr [rax], rcx
        jne  1f
        mov  qword ptr [rip + METER], r15
1:      pop  rcx
        pop  rax
        mov  r13, qword ptr [rbp - 0x288]
        ret

# Optional matched 003 build. Called once after the statistic, never from
# the meter tick. No current-charge writes. See tools/focus_profile.py.
.ifdef FOCUS_EXTRA
.Lextra:
        push rbx
        push r12
        push r13
        sub rsp, 0x60
        mov rax, [rip + CHARTAB]
        test rax, rax
        jz .Lped
        mov rbx, [rax]
        test rbx, rbx
        jz .Lped
        mov r12d, [rax + 8]
        cmp r12d, 0x138
        jb .Lped
        cmp r12d, 0x10000
        ja .Lped
        mov r13d, 2
.Lplayer:
        cmp qword ptr [rbx+8], 0
        je .Lnext
        mov rdi, [rbx+0x40]
        call .L75
        mov rdi, [rbx+0x130]
        call .L75
.Lnext:
        add rbx, r12
        dec r13d
        jnz .Lplayer
.Lped:
        # Caminos native context: args, result, argc, padding.
        xor eax, eax
        mov rdi, rsp
        mov ecx, 12
        rep stosq
        lea rax, [rsp+32]
        mov [rsp], rax
        lea rax, [rsp+64]
        mov [rsp+8], rax
        mov rdi, rsp
        call GETPED
        mov rbx, [rsp+64]
        mov r12, [rsp+72]
        mov rax, rbx
        or rax, r12
        jz .Lfinish
        mov r13d, 0x211c1b03  # 3,27,28,33. Exclude shooting (35).
.Lrank:
        mov [rsp+32], rbx
        mov [rsp+40], r12
        movzx eax, r13b
        mov [rsp+48], rax
        mov qword ptr [rsp+56], 100
        mov qword ptr [rsp+16], 4
        mov rdi, rsp
        call SETRANK
        shr r13d, 8
        jnz .Lrank
.Lfinish:
        add rsp, 0x60
        pop r13
        pop r12
        pop rbx
        ret
.L75:
        test rdi, rdi
        jz .Lskip
        cmp dword ptr [rdi+0x2c], 75
        je .Lskip
        mov esi, 75
        jmp SETSTAT
.Lskip:
        ret
.endif

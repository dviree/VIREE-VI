# Max Focus on the newer game update (payload/focus_meter.h). Two entries, both only used while the ELF has them in:
#  _start: called in place of REL in the relationship update (0x0434a7db, or the first instruction of the Max
#    Relationship cave, which makes the same call). When the ELF has asked (ASK), the game's own script functions are
#    called once on the game's thread: bits 0 / 1 = "skill level" of Jason / Lucia, bits 2 / 3 = the statistic behind it,
#    bits 4 / 5 = attribute 33 (PA_SpecialAbilityMax) of the first / second character to VAL0 / VAL1 with the game's own
#    setter (it clamps to the attribute's limits). The object is looked up here, at that moment, and must say it is 33.
#  at 0x1c0: from the two places in the ability update where a meter was just recomputed (r15 = the meter). Focus is told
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
1:      test r12d, 16
        jz   1f
        xor  ecx, ecx
        mov  esi, dword ptr [rip + VAL0]
        call .Lattr
1:      test r12d, 32
        jz   1f
        push 1
        pop  rcx
        mov  esi, dword ptr [rip + VAL1]
        call .Lattr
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
.Lattr:                                 # ecx = which, esi = points; tail call keeps the stack as at any call
        mov  rax, qword ptr [rip + CHARTAB]
        test rax, rax
        jz   1f
        mov  edx, dword ptr [rax + 8]   # entry size
        imul rcx, rdx
        add  rcx, qword ptr [rax]
        cmp  qword ptr [rcx + 8], 0
        je   1f
        lea  rdx, [rcx + 0x130]
.Lread_attr:
        mov  rdi, qword ptr [rdx]
        test rdi, rdi
        jz   1f
        mov  rax, qword ptr [rdi + 0x10]
        test rax, rax
        jz   1f
        cmp  dword ptr [rax + 0x18], 33
        je   SETATTR
        cmp  dword ptr [rax + 0x18], 32
        jne  1f
        lea  rax, [rcx + 0x130]
        cmp  rax, rdx
        jne  1f
        add  rdx, 8
        jmp  .Lread_attr
1:      ret
        .org 0x1c0, 0xcc
        call .Lmeter
        jmp  BACK1
        .org 0x1d0, 0xcc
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

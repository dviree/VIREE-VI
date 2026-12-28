# The own driver's way into the game (payload/eyes.h). calls.s asks one thing a frame; a driver needs many, and a wheel that
# is held every frame. The jump that leads to calls.s comes here instead while the own driver is wanted, and goes on there first.
# All of it is in a block B that the game's malloc gave (BLOCK, a number in the code: the code cannot be read, v2.0.25):
#   +00 u32 magic   +04 u32 busy    +08 u32 state: 1 asked (the ELF), 2 running, 3 done   +0c u32 how many were asked
#   +10 u32 left: for so many more turns the hold list is run; when it gets to 0 the release list, once. The ELF sets it again
#           and again, so the wheel is let go when the ELF is gone   +14 u32 hold list   +18 u32 release list
#   +1c u32 clock ticks between two turns   +20 u64 when the last was   +28 u64 turns so far   +30 u64 ticks the last list took
#   +100 asked, +8000 hold, +9000 release: one call each 0x100 bytes
# A call: +00 u32 RVA, 0 = none   +04 u32 1 = a plain function (rdi rsi edx ecx xmm0 = +20 +28 +30 +38 +40), else a script's
#         +04 & 2: its first argument is the kept answer, and without one it is left out   & 4: its answer is kept
#         +10 the answer, 16 bytes   +20 arguments, 12 x 8   +80 room for what it writes
        .intel_syntax noprefix
        .text
        .globl _start
_start: push rbp
        mov  rbp, rsp
        push rbx
        push r12
        push r13
        push r14
        call CALLS                      # the game's unlock, and calls.s' own call
        .byte 0x48, 0xbb                # mov rbx, B
        .globl block
block:  .quad 0
        test rbx, rbx
        jz   9f
        rdtsc
        shl  rdx, 32
        or   rax, rdx
        mov  r12, rax                   # now
        cmp  dword ptr [rbx + 8], 1
        je   1f
        cmp  dword ptr [rbx + 0x10], 0
        je   9f
        sub  rax, qword ptr [rbx + 0x20]
        mov  ecx, dword ptr [rbx + 0x1c]
        cmp  rax, rcx
        jb   9f
1:      mov  ecx, 1
        xchg dword ptr [rbx + 4], ecx   # a call may come here itself
        test ecx, ecx
        jnz  9f
        mov  eax, 1
        mov  ecx, 2
        lock cmpxchg dword ptr [rbx + 8], ecx
        jne  2f
        lea  rdi, [rbx + 0x100]
        mov  esi, dword ptr [rbx + 0xc]
        call run
        rdtsc
        shl  rdx, 32
        or   rax, rdx
        sub  rax, r12
        mov  qword ptr [rbx + 0x30], rax
        mov  dword ptr [rbx + 8], 3
2:      mov  eax, dword ptr [rbx + 0x10]
        test eax, eax
        jz   8f
        mov  rax, r12
        sub  rax, qword ptr [rbx + 0x20]
        mov  ecx, dword ptr [rbx + 0x1c]
        cmp  rax, rcx
        jb   8f
        mov  qword ptr [rbx + 0x20], r12
        inc  qword ptr [rbx + 0x28]
        dec  dword ptr [rbx + 0x10]
        jz   3f
        lea  rdi, [rbx + 0x8000]
        mov  esi, dword ptr [rbx + 0x14]
        call run
        jmp  8f
3:      lea  rdi, [rbx + 0x9000]
        mov  esi, dword ptr [rbx + 0x18]
        call run
8:      mov  dword ptr [rbx + 4], 0
9:      pop  r14
        pop  r13
        pop  r12
        pop  rbx
        pop  rbp
        ret

# rdi = the first call, esi = how many
run:    push rbx
        push r12
        push r13
        sub  rsp, 0x20
        mov  rbx, rdi
        mov  r12d, esi
        xor  r13d, r13d                 # the kept answer
1:      dec  r12d
        js   9f
        mov  eax, dword ptr [rbx]
        test eax, eax
        jz   8f
        test byte ptr [rbx + 4], 2
        jz   2f
        test r13, r13
        jz   8f
        mov  qword ptr [rbx + 0x20], r13
2:      lea  r14, [rip + IMAGE]
        add  r14, rax
        test byte ptr [rbx + 4], 1
        jz   3f
        mov  rdi, qword ptr [rbx + 0x20]
        mov  rsi, qword ptr [rbx + 0x28]
        mov  edx, dword ptr [rbx + 0x30]
        mov  ecx, dword ptr [rbx + 0x38]
        movups xmm0, xmmword ptr [rbx + 0x40]
        call r14
        mov  qword ptr [rbx + 0x10], rax
        jmp  4f
3:      lea  rax, [rbx + 0x20]
        mov  qword ptr [rsp], rax
        lea  rax, [rbx + 0x10]
        mov  qword ptr [rsp + 8], rax
        mov  qword ptr [rsp + 0x10], 12
        mov  rdi, rsp
        call r14
4:      test byte ptr [rbx + 4], 4
        jz   8f
        mov  r13, qword ptr [rbx + 0x10]
8:      add  rbx, 0x100
        jmp  1b
9:      add  rsp, 0x20
        pop  r13
        pop  r12
        pop  rbx
        ret

# The game's malloc, asked for like a script function: argument 0 = malloc, 1 = how much. The answer is the first argument's place.
        .globl memory
        .org 0x190, 0xcc
memory: push rbx
        mov  rbx, qword ptr [rdi + 8]
        mov  rax, qword ptr [rdi]
        mov  rdi, qword ptr [rax + 8]
        call qword ptr [rax]
        mov  qword ptr [rbx], rax
        pop  rbx
        ret

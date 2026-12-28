# The own driver's way into the game (payload/eyes.h). calls.s asks one thing at a time; a driver needs many a frame. The jump
# that leads to calls.s comes here instead while the own driver is wanted, and goes on there first. There is next to no free place
# left in the game's code (FGNG has 0x08eca6c0 .. 0x08ecab85), so this is in two small pieces and leaves the rest to the ELF.
# All of it is in a block B that the game's malloc gave (BLOCK, a number in the code: the code cannot be read, v2.0.25):
#   +08 u32 state: 1 asked (the ELF), 2 running, 3 done   +0c u32 how many, counts down   +30 u32 clock ticks that they took
#   +100 the calls, 0x100 bytes each:
#        +00 u32 RVA, 0 = none   +04 u32 1 = a plain function (rdi rsi edx ecx xmm0 = +20 +28 +30 +38 +40; none without rdi), else a script's
#        +08 where its arguments are, +10 where its answer goes, +18 u32 12: what a script's function is given
#        +20 arguments, 12 x 8   +80 room for what it writes   +c0 the answer
        .intel_syntax noprefix
        .text
        .globl _start
_start: mov  rdi, qword ptr [rbp + 0x20]        # a plain function
        test rdi, rdi
        jz   next
        mov  rsi, qword ptr [rbp + 0x28]
        mov  edx, dword ptr [rbp + 0x30]
        mov  ecx, dword ptr [rbp + 0x38]
        movss xmm0, dword ptr [rbp + 0x40]
        call r11
        mov  rcx, qword ptr [rbp + 0x10]
        mov  qword ptr [rcx], rax
        jmp  next

        .org 0x230, 0xcc
main:   push rbx
        push rbp
        push rdx
        call CALLS                      # the game's unlock, and calls.s' own call
        .byte 0x48, 0xbb                # mov rbx, B
        .quad 0
        push 1
        pop  rax
        push 2
        pop  rcx
        lock cmpxchg dword ptr [rbx + 8], ecx   # a call may come here itself: not twice
        jne  9f
        rdtsc
        mov  dword ptr [rbx + 0x30], eax
        lea  rbp, [rbx + 0x100]
1:      mov  eax, dword ptr [rbp]
        lea  r11, [rip + IMAGE]
        add  r11, rax
        test byte ptr [rbp + 4], 1
        jnz  _start
        lea  rdi, [rbp + 8]
        test eax, eax
        jz   next
        call r11
next:   lea  rbp, [rbp + 0x100]
        dec  dword ptr [rbx + 0xc]
        jnz  1b
        rdtsc
        sub  eax, dword ptr [rbx + 0x30]
        mov  dword ptr [rbx + 0x30], eax
        inc  dword ptr [rbx + 8]
9:      pop  rdx
        pop  rbp
        pop  rbx
        ret

# The game's malloc, asked for like a script function: argument 0 = malloc, 1 = how much. Stands where main will be, before that one.
        .org 0x2f0, 0xcc
memory: push rbx
        mov  rbx, qword ptr [rdi + 8]
        mov  rax, qword ptr [rdi]
        mov  rdi, qword ptr [rax + 8]
        call qword ptr [rax]
        mov  qword ptr [rbx], rax
        pop  rbx
        ret

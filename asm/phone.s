# The way to draw in the game's phone (payload/phone.h, after gabeparra/gta6-phone-menu, MIT). The game calls this when a thread takes over
# the renderer for one of its movies (slot 8 of the render context's table): the one place where a movie may be changed. When it is the
# phone's own movie and the ELF has asked, a list of the game's own drawing calls is run, once. All of it is in a block B that the
# game's malloc gave (a number in the code: the code cannot be read, v2.0.25):
#   +00 u64 the phone's holder, 0 = no phone   +08 u64 its movie   +10 u32 how many calls: taken, 0 afterwards   +14 u32 lists done
#   +18 u64 what stood in the slot before us   +20 u32 the same number, counts down
#   +40 the calls, 0x40 bytes each: +00 the function, +08 .. +30 rdi rsi rdx rcx r8 r9; rsi is where to read it from: 0 there = left out
        .intel_syntax noprefix
        .text
        .globl _start
_start: push rbx
        push rbp
        push rdi
        .byte 0x48, 0xbb                # mov rbx, B
        .quad 0
        call qword ptr [rbx + 0x18]
        mov  rax, qword ptr [rsp]
        cmp  rax, qword ptr [rbx]
        jne  9f
        mov  rcx, qword ptr [rax + 0xc0]
        jrcxz 9f
        mov  rax, qword ptr [rcx + 0x18]
        cmp  rax, qword ptr [rbx + 8]
        jne  9f
        xor  eax, eax
        xchg eax, dword ptr [rbx + 0x10]
        test eax, eax
        jz   9f
        lea  rbp, [rbx + 0x40]
1:      mov  rdi, qword ptr [rbp + 0x08]
        mov  rsi, qword ptr [rbp + 0x10]
        mov  rdx, qword ptr [rbp + 0x18]
        mov  rcx, qword ptr [rbp + 0x20]
        mov  r8, qword ptr [rbp + 0x28]
        mov  r9, qword ptr [rbp + 0x30]
        mov  rsi, qword ptr [rsi]
        test rsi, rsi
        jz   2f
        call qword ptr [rbp]
2:      add  rbp, 0x40
        dec  dword ptr [rbx + 0x20]
        jnz  1b
        inc  dword ptr [rbx + 0x14]
9:      pop  rdi
        pop  rbp
        pop  rbx
        ret

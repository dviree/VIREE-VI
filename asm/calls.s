# The ELF's way to ask one of the game's own script functions something (payload/calls.h). The game's script thread runs
# it, at the end of GET_ENTITY_COORDS (which scripts call many times a frame): that function's last jump comes here.
#   CTL   +0 u16 state: 1 asked (the ELF), 2 running, 3 done (the game)   +2 u16 1: the stick or a trigger was pressed, 2: the stick; the buttons' own bits
#         +4 u32 the function's RVA, 0 = the vehicle's part list (0 when it has none)   +8 u64 PADR's own way on
#   ARGS  48 bytes: arguments +00 .. +30, the first 16 are the answer afterwards
#   TAIL  4 x u32: arguments +30, +38, +40, +48   (+50 is always 7.5 and +58 -1.0; with +30 = 8, the mission flee (payload/flee.h), -1.0 and 1)
#   PADBLK u32: buttons that the game does not get
# No numbers are read out of the code: the console cannot (v2.0.25).
        .intel_syntax noprefix
        .text
        .globl _start
_start: cmp  word ptr [rip + CTL], 1
        jne  UNLOCK
        push rbp
        mov  rbp, rsp
        call UNLOCK                     # what the game's jump did
        push 1
        pop  rax
        push 2
        pop  rcx
        lock cmpxchg word ptr [rip + CTL], cx
        jne  9f
        sub  rsp, 0x90                  # rbp-0x90 the call, -0x70 its arguments, -0x10 the answer
        lea  rsi, [rip + ARGS]
        lea  rdi, [rbp - 0x70]
        mov  ecx, 12
        rep movsd
        pmovzxdq xmm0, qword ptr [rip + TAIL]
        movups xmmword ptr [rbp - 0x40], xmm0
        pmovzxdq xmm0, qword ptr [rip + TAIL + 8]
        movups xmmword ptr [rbp - 0x30], xmm0
        mov  eax, 0x40f00000            # 7.5
        mov  ecx, 0xbf800000            # -1
        cmp  dword ptr [rip + TAIL], 8
        jne  7f
        mov  eax, ecx
        push 1
        pop  rcx
7:      mov  qword ptr [rbp - 0x20], rax
        mov  qword ptr [rbp - 0x18], rcx
        xorps xmm0, xmm0
        movups xmmword ptr [rbp - 0x10], xmm0
        lea  rdi, [rbp - 0x90]
        lea  rax, [rbp - 0x70]
        mov  qword ptr [rdi], rax
        lea  rax, [rbp - 0x10]
        mov  qword ptr [rdi + 8], rax
        mov  dword ptr [rdi + 0x10], 12
        mov  ecx, dword ptr [rip + FUNC]
        test ecx, ecx
        jz   5f
        lea  rax, [rip + IMAGE]
        add  rax, rcx
        call rax
        jmp  6f
5:      lea  rdi, [rip + GLOCK]
        call LOCK
        lea  rdi, [rbp - 0x70]
        call OBJECT
        test rax, rax
        jz   4f
        mov  edi, dword ptr [rax + 0x9c]
        call PARTS
4:      mov  qword ptr [rbp - 0x10], rax
        lea  rdi, [rip + GLOCK]
        call UNLOCK
6:      movups xmm0, xmmword ptr [rbp - 0x10]
        movups xmmword ptr [rip + ARGS], xmm0
        mov  word ptr [rip + CTL], 3
9:      leave
        ret

# scePadReadState while Auto Drive drives or the phone's menu is in: notes a stick or trigger that is really pressed (bit 0; bit 1: the stick) and the
# buttons. Keeps from the game only what PADBLK asks for (payload/phone.h: the buttons that are for the menu), else nothing is changed
        .globl padr
        .org 0x108, 0xcc
padr:   push rbx
        mov  rbx, rsi
        call qword ptr [rip + PADNEXT]
        test eax, eax
        jnz  2f
        mov  ecx, dword ptr [rbx]       # the buttons: R3 4, D-pad 0x10 .. 0x80, L2 0x100, R2 0x200, triangle 0x1000, circle 0x2000, cross 0x4000
        and  ecx, 0x73f4
        mov  edx, dword ptr [rbx + 4]   # the left stick: 64 .. 191 is at rest
        sub  dx, 0x4040
        test dx, 0x8080
        jz   1f
        or   cl, 3                      # 2 = the stick, 1 = that or a trigger
1:      test word ptr [rbx + 8], 0xc0c0 # L2, R2 from 64 on
        jz   3f
        or   cl, 1
3:      or   word ptr [rip + PADHIT], cx
        mov  ecx, dword ptr [rip + PADBLK]
        not  ecx
        and  dword ptr [rbx], ecx
2:      pop  rbx
        ret

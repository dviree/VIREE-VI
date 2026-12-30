# The speed beside the minimap (payload/speedo.h), after gta-vi-minimap-speedometer (nvianin, MIT): the game's own altimeter shows it while the
# player sits in something that is no aircraft. Comes in at HOOK in the game's update of the minimap, in place of
#   cmp byte ptr [rbx + 0x300], 1 (7 bytes), with the jne to OFF behind it. rbx = the minimap; r12 and r14 are free there; edx = [rbp - 0x80].
# Everything the ELF tells is in a block B that the game's malloc gave (a number in the code: the code cannot be read):
#   +00 u32 frames that it is still shown: the ELF writes it again and again, so it ends by itself   +04 u32 number of the text, never 0
#   +08 u32 number of the text that is shown, 0 = the altimeter is the game's   +0c u32 where a widget keeps its list of children, 0 = not known
#   +10 u32 which of them the arrow is   +14 u32 where a widget keeps its name   +18 u32 the arrow's   +20 text   +30 u64 the minimap, for the ELF
        .intel_syntax noprefix
        .text
        .globl _start
_start: .byte 0x49, 0xbc                # mov r12, B
        .quad 0
        mov  qword ptr [r12 + 0x30], rbx
        mov  eax, dword ptr [r12]
        test eax, eax
        jz   .Lback
        dec  dword ptr [r12]
        mov  rax, qword ptr [rip + VEHICLE]
        test rax, rax
        jz   .Lback
        movzx ecx, byte ptr [rax + 0xfa] # as the game asks it: 1, 5, 6 fly
        cmp  ecx, 6
        ja   1f
        mov  eax, 0x62
        bt   eax, ecx
        jc   .Lback
1:      mov  rdi, qword ptr [rbx + 0x2d8]
        test rdi, rdi
        jz   .Lback
        mov  eax, dword ptr [r12 + 4]
        cmp  eax, dword ptr [r12 + 8]
        je   2f
        mov  dword ptr [r12 + 8], eax
        lea  rsi, [r12 + 0x20]
        call SETTEXT
2:      xor  esi, esi
        call .Larrow
        mov  edx, dword ptr [rbp - 0x80]
        push 1
        pop  r14
        jmp  SHOW                       # with r14 = 1: shown, and those told that wait for it
.Lback: cmp  dword ptr [r12 + 8], 0
        je   3f
        and  dword ptr [r12 + 8], 0
        mov  byte ptr [rbx + 0x306], 1  # the height is written anew
        push 1
        pop  rsi
        call .Larrow
        mov  edx, dword ptr [rbp - 0x80]
3:      cmp  byte ptr [rbx + 0x300], 1
        jne  OFF
        jmp  BACK
.Larrow:                                # esi = shown or not
        mov  ecx, dword ptr [r12 + 0x0c]
        jrcxz 4f
        mov  rax, qword ptr [rbx + 0x2d8]
        test rax, rax
        jz   4f
        mov  rax, qword ptr [rax + 0x70]
        test rax, rax
        jz   4f
        mov  rax, qword ptr [rax + rcx]
        test rax, rax
        jz   4f
        mov  ecx, dword ptr [r12 + 0x10]
        mov  rdi, qword ptr [rax + rcx * 8]
        test rdi, rdi
        jz   4f
        mov  ecx, dword ptr [r12 + 0x14]
        mov  eax, dword ptr [r12 + 0x18]
        cmp  dword ptr [rdi + rcx], eax
        je   SETVIS
4:      ret

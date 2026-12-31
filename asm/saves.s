# One save of ours into a manual slot (payload/saves.h). Comes in at HOOK in the game's autosave job, in place of `mov r8d, 15` (6 bytes): the job has
# packed the game's state and is about to start the writing. rdi, rsi, rdx, rcx = what the slot's name is made with, eax = the save's title.
# Without a wish of the ELF it goes on as the game wrote it. With one it does what the game does when the player saves in the menu
# (operation 5, no autosave flag, the slot's own number), once.
# B, in memory that the game's malloc gave (a number in the code: the code cannot be read):
#   +00 u32 the slot that is wished for, 0 = none; taken back here   +04 u32 what came of it: the slot, or 0xff: it is not empty, an autosave was made instead
        .intel_syntax noprefix
        .text
        .globl _start
_start: .byte 0x49, 0xb9                # mov r9, B
        .quad 0
        mov  r8d, dword ptr [r9]
        lea  r10d, [r8 - 12]            # the last three manual slots, nothing else
        cmp  r10d, 2
        ja   .Lgame
        and  dword ptr [r9], 0
        mov  dword ptr [r9 + 4], 0xff
        imul r10d, r8d, 0x138
        lea  r11, [rip + FILES]
        cmp  byte ptr [r10 + r11 + 0x108], 0
        jne  .Lgame
        mov  dword ptr [r9 + 4], r8d
        mov  dword ptr [rip + SLOT], r8d
        mov  byte ptr [rip + AUTOFLAG], 0
        mov  dword ptr [rip + OPERATION], 5
        mov  dword ptr [rip + TITLE], eax
        xor  eax, eax
        mov  dword ptr [rip + C1], eax
        mov  dword ptr [rip + C2], eax
        mov  byte ptr [rip + C3], al
        mov  byte ptr [rip + NAME], al
        call PRINT
        mov  edi, dword ptr [rip + SLOT]
        call SELECT
        mov  eax, dword ptr [rip + SLOT]
        jmp  GO                         # state = 1, the second slot = eax
.Lgame: mov  r8d, 15
        jmp  BACK

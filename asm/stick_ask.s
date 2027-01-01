# Manifesticks in the shops (payload/sticks.h). Leonida Enhanced Edition (lowbit; no licence stated: THIRD_PARTY_NOTICES.md), src/asm/stick_ask.asm:
# may an item be shown (_start) and bought (0x30)? rdi = the table, esi = the item, edx = the flag, answer in al.
# The two sticks get a yes while they have a price of ours (PRICE: u32 Vitality, u32 Pure); all else is the game's.
        .intel_syntax noprefix
        .text
        .globl _start
        .macro ASK to
        mov  eax, dword ptr [rip + PRICE]
        cmp  esi, 0x06210773
        je   1f
        mov  eax, dword ptr [rip + PRICE4]
        cmp  esi, 0x38586be1
        jne  2f
1:      test eax, eax
        jz   2f
        mov  eax, 1
        ret
2:      jmp  \to
        .endm
_start: ASK  ASK_SCRIPT
        .org 0x30, 0xcc
        ASK  ASK_BUY

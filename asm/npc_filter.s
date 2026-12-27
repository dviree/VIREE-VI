# 003 only. Two fixed-size replacement ranges in Miami NPC 2.1.
.intel_syntax noprefix
.text
.global _start
_start:
    # The player's type predicate survives calls in the nonvolatile RBX.
    mov rbx, [rax]
    mov rbx, [rbx+0x10]
    .org 8, 0x90

scan:
    mov rcx, [rsp+0x28]
    mov eax, [rcx+r15*4]
    not eax
    test eax, 0x1ffff
    jnz NEXT_PED
    mov r12d, [rsp+0x30]
    imul r12, r15
    add r12, [rsp+0x20]
    cmp r12, [rsp+0x10]
skip_equal:
    je NEXT_PED
    mov rax, [r12]
    test rax, rax
    jz skip_equal
    cmp [rax+0x10], rbx
    jne NEXT_PED
    .org 8+0x1c5-0x182, 0x90

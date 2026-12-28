/* stand-in for the PS5 SDK's header, for tests/ptwalk_host.c */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#define KERNEL_OFFSET_PROC_P_VMSPACE 0x200
#define KERNEL_OFFSET_PROC_P_PID 0xbc
int kernel_copyout(intptr_t k, void *u, size_t n);
int kernel_copyin(const void *u, intptr_t k, size_t n);
intptr_t kernel_get_proc(pid_t p);

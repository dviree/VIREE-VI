/* SPDX-License-Identifier: GPL-3.0-only
 * DMAP physical write, ported from ps5debug-NG (see ptwalk.c). */
#pragma once
#include <stdint.h>

/* One thread at a time: the SDK's kernel_* and mdbg_* all go through one pipe, and mdbg_* lends this process other rights for a
 * moment. Two at once mix up each other's address and data (v2.0.65, the own driver's thread). Around every one of them; the same
 * thread may take it again. */
void kmem_lock(void);
void kmem_unlock(void);

#define PTWALK_OK              0
#define PTWALK_RESOLVE_FAILED  1
#define PTWALK_COPY_FAILED     2
#define PTWALK_VERIFY_FAILED   3

/* Write len bytes of src into process pid at virtual address va, through the
 * kernel direct map. Returns PTWALK_OK on success (bytes verified in physical
 * memory), or one of the PTWALK_* error codes. */
int ptwalk_write(uint32_t pid, uint64_t va, const void *src, uint64_t len);

/* Read len bytes from process pid at virtual address va via page-table walk +
 * kernel direct map. Returns PTWALK_RESOLVE_FAILED if any page is unmapped. */
int ptwalk_read(uint32_t pid, uint64_t va, void *out, uint64_t len);

/* The process's page tables (0 = none, e.g. it closed), and a read through them: for many reads in a row. Check that
 * ptwalk_space still gives the same value before using it. */
uint64_t ptwalk_space(uint32_t pid);
int ptwalk_read_in(uint64_t space, uint64_t va, void *out, uint64_t len);

/* The same for many small ones: the process is looked up once, and only checked before each (its pid, its vmspace, its page
 * tables), which takes a fraction of the time that mdbg_* does. */
int ptwalk_read_quick(uint32_t pid, uint64_t va, void *out, uint64_t len);
/* For hundreds of places in a row, looked at again and again: where their pages are is kept. ptwalk_book first, each time round (0 = the
 * process is gone, or it does not work: use another way); it forgets the pages when asked to, or when the process is another one. A page
 * that went elsewhere since then gives something else, so what is read has to be recognised. Only for reading. One thread. */
int ptwalk_book(uint32_t pid, int forget);
int ptwalk_read_book(uint64_t va, void *out, uint64_t len);
int ptwalk_write_quick(uint32_t pid, uint64_t va, const void *src, uint64_t len);

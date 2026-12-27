/* core/ptwalk.c on made-up page tables with 4 KB and 2 MB pages: a write lands where the tables say and nowhere else, and no
 * kernel_copyin is longer than 4 KB (a longer one can hang the console or take it down).
 * gcc -w -Itests/ptwalk_sdk -Ipayload/core tests/ptwalk_host.c -o /tmp/xp_ptw && /tmp/xp_ptw */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include "ps5/kernel.h"
#define RAM (12u << 20)
#define DM  0xffff900000000000ull  /* the direct map: page tables and memory */
#define VMS 0xffffa00000000000ull  /* a process' vmspace */
static uint8_t *ram, vms[0x1000];
static uint64_t next = 0x2000, longest, writes;
static int fails;
static uint8_t *at(uint64_t k, size_t n) {
    if (k >= DM && k - DM + n <= RAM) return ram + (k - DM);
    if (k >= VMS && k - VMS + n <= sizeof vms) return vms + (k - VMS);
    return 0;
}
int kernel_copyout(intptr_t k, void *u, size_t n) { uint8_t *p = at((uint64_t)k, n); if (!p) return -1; memcpy(u, p, n); return 0; }
int kernel_copyin(const void *u, intptr_t k, size_t n) { uint8_t *p = at((uint64_t)k, n); writes++; if (n > longest) longest = n; if (!p) return -1; memcpy(p, u, n); return 0; }
intptr_t kernel_get_proc(pid_t p) { (void)p; return (intptr_t)VMS; }
#include "ptwalk.c"
static void map(uint64_t va, uint64_t pa, int sh) {
    uint64_t t = 0x1000;
    for (int s = 39; s > sh; s -= 9) {
        uint64_t *e = (uint64_t *)(ram + t) + ((va >> s) & 511);
        if (!(*e & 1)) { *e = next | 7; next += 0x1000; }
        t = *e & 0x000ffffffffff000ull;
    }
    ((uint64_t *)(ram + t))[(va >> sh) & 511] = pa | 7 | (sh > 12 ? 0x80 : 0);
}
#define CHECK(c, m) do { int ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); fails += !ok_; } while (0)
static int run(uint64_t va, uint64_t pa, size_t n, int swap) {
    uint8_t *b = malloc(n), *was = malloc(RAM), *r = calloc(1, n);
    for (size_t i = 0; i < n; i++) b[i] = (uint8_t)(i * 31 + (i >> 9) + 1);
    memcpy(was, ram, RAM); longest = writes = 0;
    int ok = ptwalk_write(4, va, b, n) == PTWALK_OK && longest <= 0x1000;
    for (size_t i = 0; i < n; i++) was[pa + (swap ? ((va & 0xfff) + i) ^ 0x1000 : i)] = b[i];
    ok = ok && !memcmp(was, ram, RAM) && ptwalk_read(4, va, r, n) == PTWALK_OK && !memcmp(b, r, n);
    free(b); free(was); free(r);
    return ok;
}
int main(void) {
    ram = calloc(1, RAM);
    *(uint64_t *)(vms + KERNEL_OFFSET_PROC_P_VMSPACE) = VMS;
    *(uint64_t *)(vms + 0x300) = DM + 0x1000; *(uint64_t *)(vms + 0x308) = 0x1000;
    map((uint64_t)(uintptr_t)&g_ptw_gt, 0x100000, 12);          /* the word ptwalk.c knows the direct map by */
    *(uint64_t *)(ram + 0x100000 + ((uintptr_t)&g_ptw_gt & 0xfff)) = g_ptw_gt;
    map(0x10f4c00000ull, 0x600000, 21); map(0x10f4e00000ull, 0x800000, 21);
    for (uint64_t o = 0; o < 0x20000; o += 0x1000) map(0x200178000ull + o, 0x200000 + (o ^ 0x1000), 12);
    CHECK(ptwalk_space(4) == 0x1000, "ptwalk: the page tables are found");
    CHECK(run(0x10f4c00020ull, 0x600020, 0x10000, 0) && writes == 16, "ptwalk: 64 KB in a 2 MB page: 4 KB at a time");
    CHECK(run(0x10f4dff801ull, 0x7ff801, 0x10000, 0), "ptwalk: over the end of a 2 MB page");
    CHECK(run(0x10f4c00ff8ull, 0x600ff8, 0x1000, 0) && writes == 1, "ptwalk: 4 KB stays one write");
    CHECK(run(0x200178020ull, 0x200000, 0x10000, 1), "ptwalk: 4 KB pages, swapped in pairs");
    CHECK(ptwalk_write(4, 0x10f5000000ull, vms, 8) != PTWALK_OK && ptwalk_write(4, 0x5000, vms, 8) != PTWALK_OK, "ptwalk: nothing mapped: nothing written");
    printf("FAILS: %d\n", fails);
    return !!fails;
}

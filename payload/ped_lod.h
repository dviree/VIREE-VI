/* Experimental 003 draw distance. Independent of outfit patches. Look only at
 * existing script entities, 16 entries per tick. No model or save edits. */
#define PLD_GET 0x06a80460u
#define PLD_SET 0x06a81800u
struct pld_slot { struct ent e; uint64_t obj; uint32_t original, target; };
static struct {
    uint32_t pid, bucket, slot;
    int checked, active;
    unsigned long next;
    struct pld_slot tracked[6];
} pld;

static int pld_position(uint64_t obj, float p[3]) {
    uint8_t b[0x70];
    int16_t sq[2];
    uint32_t id;
    if (!obj || rd(sc.pid, obj + 0x30, b, sizeof b) || b[0] != 3) return 0;
    memcpy(&id, b + 0x6c, 4);
    memcpy(p, b + 0x40, 12);
    memcpy(sq, b + 0x4c, 4);
    p[0] += 32.f * sq[0]; p[1] += 32.f * sq[1];
    return (id & 0x3e0000) == 0x60000 && __builtin_isfinite(p[0]) &&
        __builtin_isfinite(p[1]) && __builtin_isfinite(p[2]);
}
static float pld_dist2(const float *a, const float *b) {
    float x=a[0]-b[0], y=a[1]-b[1], z=a[2]-b[2];
    return x*x+y*y+z*z;
}
static void pld_restore(struct pld_slot *s) {
    uint64_t r[2];
    if (!s->obj) return;
    if (ln_obj(s->e) == s->obj) {
        if (sc_ent(PLD_GET,s->e,0,r)) return;
        if ((uint32_t)r[0] == s->target && ln_obj(s->e) == s->obj) {
            if (sc_ent(PLD_SET,s->e,s->original,NULL) || sc_ent(PLD_GET,s->e,0,r) ||
                (uint32_t)r[0] == s->target) return;
        }
    }
    s->obj=0;
    pld.active--;
}
static void pld_apply(struct pld_slot *s, struct ent e, uint64_t obj) {
    uint64_t r[2];
    if (sc_ent(PLD_GET,e,0,r)) return;
    uint32_t before=(uint32_t)r[0];
    if (!before || before>500 || ln_obj(e)!=obj) return;
    *s=(struct pld_slot){e,obj,before,before*2};
    pld.active++;
    if (sc_ent(PLD_SET,e,s->target,NULL) || sc_ent(PLD_GET,e,0,r) ||
        (uint32_t)r[0]!=s->target || ln_obj(e)!=obj) {
        pld.checked=-1;
        logmsg("WARN","NPC LOD: could not verify distance, stopping");
        pld_restore(s);
        return;
    }
    logmsg("OK","NPC LOD: distance %u -> %u (read back)",before,s->target);
}
static void pld_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (pld.pid!=pid) { memset(&pld,0,sizeof pld); pld.pid=pid; pld.next=now+30000; }
    if (!B3 || (!g_ped_lod && !pld.active) || (long)(now-pld.next)<0) return;
    pld.next=now+400;
    if (pld.checked<0 && !pld.active) return;
    if (!pld.checked) {
        uint64_t a=0,b=0;
        if (rd(pid,base+PLD_GET+0xa1,&a,8) || a!=0xd56b797c20dbf2f3ull ||
            rd(pid,base+PLD_SET+0xab,&b,8) || b!=0x58378840a04bf80full || sc_open(pid,base)) {
            pld.checked=-1; logmsg("WARN","NPC LOD: 003 check failed"); return;
        }
        pld.checked=1;
    }
    if (sc.pid!=pid || sc.base!=base || sc_state()!=0) return;
    if (!g_ped_lod || pld.checked<0) {
        for (int i=0;i<6;i++) if (pld.tracked[i].obj) { pld_restore(&pld.tracked[i]); break; }
        return;
    }
    uint64_t player=0,table=0,k[50];
    uint32_t n=0;
    float me[3],pos[3];
    if (rd(pid,base+ST_PED,&player,8) || !pld_position(player,me)) return;
    struct pld_slot *s=&pld.tracked[pld.slot++%6];
    if (s->obj && (s->obj==player || ln_obj(s->e)!=s->obj ||
        !pld_position(s->obj,pos) || pld_dist2(me,pos)>30.f*30.f)) {
        pld_restore(s); return;
    }
    if (pld.active>=6 || ad.mode!=AD_OFF ||
        rd(pid,base+0xe674848,&n,4) || !n || n>65536 || (n&(n-1)) ||
        rd(pid,base+0xe674850,&table,8) || !table ||
        rd(pid,table+(pld.bucket++ % n)*sizeof k,k,sizeof k)) return;
    for (int i=0;i<16;i++) {
        struct ent e={k[2+i*3],k[3+i*3]};
        uint64_t obj=0, ptr=k[4+i*3];
        if (((uint8_t*)k)[i]>=128 || !e.a || !ptr || rd(pid,ptr+0x18,&obj,8) ||
            obj==player || !pld_position(obj,pos) || pld_dist2(me,pos)>20.f*20.f) continue;
        s=NULL;
        int j;
        for (j=0;j<6;j++) {
            if (pld.tracked[j].obj==obj) break;
            if (!pld.tracked[j].obj) s=&pld.tracked[j];
        }
        if (j==6 && s && ln_obj(e)==obj) { pld_apply(s,e,obj); return; }
    }
}
static void pld_off(uint32_t pid) {
    if (pld.pid==pid && sc.pid==pid && pld.active)
        for (int i=0;i<6;i++) if (!sc_state()) pld_restore(&pld.tracked[i]);
}

/* Host test of payload/main.c (config, patch apply, Markov weather) on fake memory.
 * gcc -w -Ipayload -Ipayload/core tests/payload_host.c -o /tmp/xp_host -lpthread && /tmp/xp_host   (must print FAILS: 0) */
#define HOST_TEST 1
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#define main xp_main
#define XP_POLICE_LOG "/tmp/xp_host_police.log"
#define XP_LOG_PATH "/tmp/xp_host_viree_vi.log"
#ifndef XP_CONFIG_PATH
#define PH_BY_HAND 1
#define SC_WAIT 3000000 /* usleep is a no-op here */
#define XP_CONFIG_PATH "/tmp/xp_host_config.txt"
#define XP_OWN_PATH "/tmp/xp_host_own.txt"
#define XP_COURSE_PATH "/tmp/xp_host_course_%d.bin"
#define EY_WAIT 100000
#endif
#define XP_ST_ANY_BASE 1
#define XP_WS_MARK_PATH "/tmp/xp_host_water_sun.mark"
static long long g_boot=1000000;
#define WS_BOOT() g_boot
#define XP_PLDMGR_PORT 18084
#define XP_RADIO_DIR "/tmp/xp_host_radio"
#define XP_RADIO_USB "/tmp/xp_host_nousb%d"
#define XP_LOADER_PORT 18021
#define XP_RADIO_CTL_PORT 18112
#define XP_RADIO_LOCK_PORT 18118
#define XP_WEB_PORT 18095
#define XP_TILE_OK "/tmp/xp_host_tile.txt"
#define XP_FOCUS_BK "/tmp/xp_host_focus_bk.txt"
#define XP_PARAM_ROOT "/tmp/xp_host_root"
#define XP_FG_MODE_DONE "/tmp/xp_host_fgmode.done"
#define XP_FG_HID "/tmp/xp_host_fghid.done"
#define XP_FOCUS_ATTR "/tmp/xp_host_focus_points.txt"
#define XP_FG_DIR "/tmp/xp_host_fgdir"
#define XP_FG_XML_DIR "/tmp/xp_host_fgng"
#define XP_SAVE_HOME "/tmp/xp_host_home"
#define XP_FG_BB "/tmp/xp_host_fgng_bb.txt"
#include <sys/wait.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
static uint8_t *MEM; static uint64_t MBASE=0, MSIZE=0x10000000;
/* plus a high region (heap above 4 GiB, as the game's snow tables) */
static uint8_t HI[0x10000];
#define HIB 0x100000000ull
/* the game's heap and script heap (max_focus_save) */
static uint8_t SH[0x40000], SG[0x200000];
#define SHB 0x1000000000ull
#define SGB 0xf000300000ull
static uint8_t *xp_at(uint64_t a, uint32_t n){ if(a>=MBASE&&a+n<=MBASE+MSIZE) return MEM+(a-MBASE); if(a>=HIB&&a+n<=HIB+sizeof HI) return HI+(a-HIB); if(a>=SHB&&a+n<=SHB+sizeof SH) return SH+(a-SHB); if(a>=SGB&&a+n<=SGB+sizeof SG) return SG+(a-SGB); return NULL; }
int proc_read(uint32_t pid, uint64_t a, uint8_t *o, uint32_t n){(void)pid; uint8_t *m=xp_at(a,n); if(!m) return -1; memcpy(o,m,n); return 0;}
int proc_write(uint32_t pid, uint64_t a, const uint8_t *d, uint32_t n){(void)pid; uint8_t *m=xp_at(a,n); if(!m) return -1; memcpy(m,d,n); return 0;}
int proc_write_rw(uint32_t p, uint64_t a, const void *d, uint32_t n){(void)p;(void)a;(void)d;(void)n;return -1;} /* refused on the console */
void logmsg(const char *l,const char *f,...){va_list ap;va_start(ap,f);printf("[%s] ",l);vprintf(f,ap);printf("\n");va_end(ap);}
int region_clean_or_matches(const uint8_t*a,const uint8_t*b,size_t n){(void)a;(void)b;(void)n;return 0;}
void ps5_sys_init_clock(void){} static unsigned long g_test_ms; unsigned long elapsed_ms(void){return g_test_ms++/64;} void ps5_log_open(const char*a,const char*b){(void)a;(void)b;} void ps5_sys_cleanup(void){}
void notify(const char*f,...){(void)f;} void notify_raw(const char*f,...){(void)f;}
int lock_instance(const char*a,uint16_t p,int*r){(void)a;(void)p;*r=0;return 0;}
void ps5_set_name(const char*n){(void)n;}
int eboot_base(uint32_t p,uint64_t*b){(void)p;*b=0;return 0;}
#include "core/ps5_sys.h"
#include "core/logrot.h"
int list_eboot_procs(struct eboot_proc o[MAX_EBOOTS],unsigned*c){(void)o;*c=0;return 0;}
int xp_malloc_of(uint32_t pid, uint64_t *fn){(void)pid; *fn=0x800005000ull; return 0;}
static int g_answer, g_asked;
#include <unistd.h>
#define usleep(us) 0
/* the game's GPU memory (water_sun.h): one mapped piece in each search range */
static uint8_t GPU[2][0x100000]; static const uint64_t GPUA[2]={0x1068400000ull,0x10a0000000ull};
static uint64_t g_space=0x1000; static int g_ptw_writes, g_space_after=-1; static uint64_t g_ptw_trail[2];
static uint8_t *gpu_at(uint64_t a,uint64_t n){ for(int i=0;i<2;i++) if(a>=GPUA[i]&&a+n<=GPUA[i]+sizeof GPU[i]) return GPU[i]+(a-GPUA[i]); return NULL; }
int ptwalk_book(uint32_t p,int f){(void)p;(void)f;return 0;} int ptwalk_read_book(uint64_t a,void*o,uint64_t n){(void)a;(void)o;(void)n;return 1;} int ptwalk_read_quick(uint32_t p,uint64_t a,void*o,uint64_t n){(void)p;(void)a;(void)o;(void)n;return 1;} int ptwalk_write_quick(uint32_t p,uint64_t a,const void*d,uint64_t n){(void)p;(void)a;(void)d;(void)n;return 1;} void kmem_lock(void){} void kmem_unlock(void){}
uint64_t ptwalk_space(uint32_t pid){(void)pid; if(g_space_after>=0&&!g_space_after--) g_space=0; return g_space;}
int ptwalk_read_in(uint64_t sp,uint64_t a,void*o,uint64_t n){ if(!g_space||sp!=g_space){printf("FAIL read through a closed game\n");exit(1);} uint8_t*m=gpu_at(a,n); if(!m) return 1; memcpy(o,m,n); return 0; }
int ptwalk_write(uint32_t pid,uint64_t a,const void*d,uint64_t n){(void)pid; uint8_t*m=gpu_at(a,n); if(!m||n!=4||!g_space) return 1; memcpy(m,d,n); g_ptw_trail[g_ptw_writes++&1]=a; return 0; }
#include "../payload/main.c"
#undef main
/* the own driver itself is tested in own_host.cpp; here: one that says what the test wants */
volatile int g_own_stop, g_own_state, g_own_turn; volatile uint32_t g_own_line, g_own_stick; volatile float g_own_chase, g_own_grip, g_own_dirt, g_own_stops; volatile uint32_t g_own_push; static volatile int ow_want, ow_runs, ow_starts, ow_asks; static struct own_trip ow_trip; static volatile int ow_feet;
/* and the nitrous in nitro_host.cpp; here: one that says what the test wants */
static volatile struct { int begins, slot, nitros, lit, nitro, away, told, tells; } wa; static struct as_in wa_in;
static int lc_n, lc_on, lc_ends; void lc_begin(void){ lc_on=1; } void lc_look(double now, int slot){ (void)now; lc_n+=slot==1; } void lc_end(void){ lc_on=0; lc_ends++; }
void as_begin(const struct own_trip *t, double now){ (void)now; if(t->id!=0x40002) printf("FAIL nitrous: which car\n"); wa.begins++; }
void as_look(double now, const float a[2], const float n[2], int slot){ (void)now; (void)a; (void)n; wa.slot=slot; }
static float wa_slows; static float hw_down; static int hw_dirt, hw_asked; float as_slows(void){ return wa_slows; }
int as_nitro(const struct as_in *i, int lit){ wa_in=*i; wa.lit=lit; wa.nitros++; return wa.nitro; }
const char *own_why(void){ return "why not"; }
void own_drive(const struct own_trip *t){ static struct own_op o[2]; struct own_op h[1]={{0}}; ow_trip=*t; ow_starts++; ow_runs=1; int held=0;
  while(!g_own_stop){ int w=ow_want; g_own_state=w; if(w>=OWN_GAVE_UP) break; if(w==OWN_DRIVES&&!held){ h[0].fn=0x6001000; h[0].a[0]=5; own_hold(h,1,h,1); own_values(0,6,0); held=1; }
    memset(o,0,sizeof o); o[0].fn=0x6002000; o[1].fn=0x6002000; o[1].a[3]=own_out(1,2); if(!own_ask(o,2)&&o[0].ret[0]==0x99&&o[1].out[2][0]==7.f) ow_asks++; ow_feet=own_feet(); g_own_line++; }
  if(held) own_release(); ow_runs=0; }

static void set_cycle(uint32_t cyc){
  /* chain: [0xd7970b8]=arr0, cnt0 @c0, idx0 @c8; e0 = arr0+idx0*24; arr1 @e0+8; cnt1 @e0+0x10; idx1 @cc; cyc @arr1+idx1*40 */
  uint64_t arr0=0x1000000, arr1=0x1100000;
  *(uint64_t*)(MEM+0xd7970b8)=arr0; *(uint16_t*)(MEM+0xd7970c0)=4; *(uint32_t*)(MEM+0xd7970c8)=1;
  *(uint32_t*)(MEM+0xd7970cc)=2; *(uint64_t*)(MEM+arr0+24+8)=arr1; *(uint16_t*)(MEM+arr0+24+0x10)=5;
  *(uint32_t*)(MEM+arr1+2*40)=cyc;
}
/* the station's code in the game, as far as sticks.h needs it: malloc once more */
static void answer_mem(void){ uint64_t *q=(uint64_t*)(MEM+SP_ASK); if(g_answer && q[0]){ if(*(uint32_t*)(q+2)!=SK_SIZE) printf("FAIL size\n"); q[0]=0; q[1]=0x0c000000; g_asked++; } }
#define CHECK(c,m) do{ if(c) printf("ok   %s\n",m); else {printf("FAIL %s\n",m); fails++;} }while(0)
static void set_hour(int h){ int32_t c[8]={3,14,6,2026,h,30,15,500}; memcpy(MEM+WX_CLOCK_RVA,c,sizeof c); }
#define U32(a) (*(uint32_t*)(MEM+(a)))
#define U64(a) (*(uint64_t*)(MEM+(a)))
/* calls.h: the game's side */
static struct { volatile int run, paused; volatile uint32_t dead; uint64_t car, seat; int parts, way, tank, fires, temp, coord; float speed, pos[4], to[4], wspeed, cruise, aggr, able, cspeed, cto[4];
  uint32_t slot[3], style, wflags, cflags, part_at; float racemod; int racing; int wgps, apno, vclear, autos,pt2; uint32_t astyle,pt2f, pop, wfl; int nodes, sea, noroad; float nrest; int nrclear, nrmax, nrpower, nrwarp, law; float nrcap, nrtop, mytop; volatile int stars; float mid[4], wide; float hx, hy; volatile int pf[2], sets; volatile uint64_t who; volatile int seen, flights; uint64_t fl[10]; int engine, starts, list, nears, straights, wanders; float sx, sy, sv; uint64_t sdrv; uint32_t amode; float aspeed,pt2v, ato[4]; uint64_t wander[4]; volatile int n; uint32_t fn[4096]; } cg;
/* k 99ths of a circle, without the math library */
static void round_at(int k, float *s, float *c){ double x=0,y=1; while(k-->0){ double n=x*0.997986676472+y*0.063423919657; y=y*0.997986676472-x*0.063423919657; x=n; } *s=(float)x; *c=(float)y; }
static float bf(uint64_t v){ float f; uint32_t u=(uint32_t)v; memcpy(&f,&u,4); return f; }
/* trip.h's functions: each at TS+i*0x100, by its own id */
#define TS 0x6f00000u
static struct { volatile int dark, still, road, loaded, beam, blink, clock; float at[4], head, ground, dx, dy, top, roof; volatile int car, n, door, raw;  int stuck, only; float ox; } tw;
static void travel_fn(int i, const uint64_t *a, uint64_t *r){ float f[4]; tw.n++;
  switch(i){ case TF_FADE: tw.dark=1; break; case TF_REVOKE: if(tw.stuck) tw.stuck--; else tw.dark=0; break; case TF_FADED: r[0]=tw.dark; break; case TF_FREEZE: tw.still=(int)a[2]; break;
    case TF_COORDS: case TF_PLACE: memcpy(tw.at,a+2,16); tw.car=i==TF_PLACE; memcpy(cg.pos,tw.at,16); tw.top=0; if(!tw.car){ float g=tw.at[2]; tw.at[2]=g+.9f; cg.pos[2]=tw.raw?g:g+1.03f; if(tw.roof>0&&cg.pos[2]+.8f>tw.roof) tw.top=tw.roof; } if(tw.door){ float x=tw.at[0]-tw.dx, y=tw.at[1]-tw.dy; if(x*x+y*y<(tw.door==9?900.f:.64f)){ cg.pos[2]+=1.03f; tw.top=tw.at[2]+1.76f; } } break; case TF_HEAD: tw.head=bf(a[2]); break; case TF_HEADING: memcpy(r,&tw.head,4); break;
    
    case TF_GROUND: r[0]=tw.loaded&&(!tw.only||(cg.pos[0]>tw.ox-3&&cg.pos[0]<tw.ox+3)); memcpy(f,a,16); memcpy(MEM+SC_ARGS+16,tw.top>0&&f[2]>tw.top?&tw.top:&tw.ground,4); break; case TF_CLOCK: tw.clock=(int)(a[0]*3600+a[1]*60+a[2]); break;
    case TF_LIGHT: if((uint32_t)a[2]==0xE3A0BAC9u&&a[3]) tw.beam++; break; case TF_BLINK: if(a[3]) tw.blink++; break; } }
/* helps.h's functions, at HFN+i*0x100, and what its thread asks in every frame */
#define CNF 0x6f07800u /* cine.h: at CNF+i*0x100 */
static struct { volatile int on, cam, off; } cw;
#define LEF 0x6ffa000u /* leon.h: at LEF+i*0x100 */
static struct { int drives, levels, has, takes, fit, gone; float speed, room, to[4]; uint32_t style; } lm;
#define QF 0x6f07000u /* siren.h: at QF+i*0x100 */
static struct { volatile int on, act, puts; } qw;
static volatile int g_half; /* another driver with the player's first half, as on the console */
#define SIN 0x6f06000u /* sprint.h's pace: at SIN+i*0x100 */
static volatile int sq_in, sq_set, sq_free; static volatile float sq_pace;
#define HFN 0x6f04000u
static struct { volatile int v[HF_N], n[HF_N], hand, hit, wet, up, pushes, powers; volatile float side, ahead, push, slow, shove, spin, power, gas, pedal, rpm, told[3]; volatile float fall, vz; volatile int tells, shoves, high, low, geared; int kind; } hw; static float hw_low;
#define GBOX 0xc610000u /* the car's gears */
static void helps_fn(int i, const uint64_t *a, uint64_t *r){ hw.n[i]++; if(i<=HF_TYRES){ if(a[1]!=1&&a[1]!=0x3F&&a[1]!=0) printf("FAIL helps: whom\n"); if(i==HF_BELT&&a[0]!=0x3E) printf("FAIL helps: whose belt\n"); if(i!=HF_BELT&&a[0]!=cg.car) printf("FAIL helps: which car\n"); hw.v[i]=(int)a[2]; }
  else if(i==HF_MODEL) r[0]=0x1234; else r[0]=a[0]==0x1234&&((i==HF_CAR&&hw.kind==1)||(i==HF_BIKE&&(hw.kind==2||hw.kind==3))||(i==HF_BICYCLE&&hw.kind==3)); }
static struct { int64_t have[2]; int adds, no, late, quiet; } mw; /* the game's inventory */
static int money_op(struct own_op *o, uint64_t at){
  if(o->fn!=MO_ADD&&o->fn!=MO_OF&&o->fn!=MO_BALANCE) return 0;
  if(o->flags!=1) printf("FAIL money: not as a plain function\n");
  if(o->fn==MO_OF){ if(o->a[0]!=0x60001) printf("FAIL money: whose inventory\n"); o->ret[0]=mw.quiet?0:0xc300000; U64(0xc300018)=0xc300100; return 1; }
  if(o->fn==MO_BALANCE){ if(o->a[0]!=0xc300100||o->a[1]!=0x7c407083) printf("FAIL money: balance of what\n"); o->ret[0]=(uint64_t)mw.have[o->a[2]==0x545aa73a]; return 1; }
  if(o->a[1]!=0xc300100||o->a[0]!=at+0xe0||o->a[2]!=at+0x80||o->a[2]&15) printf("FAIL money: arguments\n");
  uint64_t *d=(uint64_t*)(MEM+o->a[2]); uint32_t *w=(uint32_t*)(MEM+d[5]); int bank=w[0]==0x5a4bcfc9; float n; memcpy(&n,w+1,4);
  if(d[0]!=MO_CLASS||d[1]||d[2]!=0xbc9403c8||d[3]!=(bank?0x42b5aa6a:0xe9458527)||(uint32_t)d[4]!=1||d[4]>>32!=1||d[6]||d[7]||(!bank&&w[0]!=0x64c35a35)||w[2]) printf("FAIL money: the deposit\n");
  U32(o->a[0])=mw.no?7:41; mw.adds++; if(!mw.no&&!mw.late) mw.have[bank]+=(int64_t)n*(bank?2:1); return 1; }
static int helps_op(struct own_op *o){ float f[4]={0}; if(o->fn==HS_VELOCITY){ static double w0_; double t0_=own_now(), d0_=t0_-w0_; w0_=t0_; if(hw.fall!=0.f&&d0_<.1) hw.vz-=hw.fall*(float)d0_; f[0]=hw.ahead; f[1]=-hw.side; f[2]=hw.vz; } else if(o->fn==HS_FORWARD){ static double a_, w_; double t_=own_now(), d_=t_-w_; w_=t_; a_=hw.spin!=0.f&&d_<.1?a_+hw.spin*d_:0; f[0]=1-a_*a_/2; f[1]=a_; } else if(o->fn==SC_POS) memcpy(f,cg.pos,12); else if(o->fn==HS_GROUNDED){ o->ret[0]=hw.up?0:1; return 1; }
  else if(o->fn==HS_INPUT){ if(o->a[2]==OV_THROTTLE) f[0]=hw.gas; else if(o->a[2]==OV_BRAKES) f[0]=hw.pedal; else if(o->a[2]==HS_STEER) f[0]=.25f; else if(o->a[2]!=0x281E61A5u) printf("FAIL helps: which control\n"); else f[0]=hw.hand; memcpy(MEM+o->a[3],f,4); o->ret[0]=1; return 1; } else if(o->fn==HFN+HF_HIT*0x100){ o->ret[0]=hw.hit; return 1; } else if(o->fn==HFN+HF_RAIN*0x100) f[0]=hw.wet; else if(o->fn==HFN+HF_RPM*0x100) f[0]=hw.rpm;
  else if(o->fn==SC_SEAT){ o->ret[0]=wa.away?0:hs.me.a; o->ret[1]=wa.away?0:hs.me.b; if(o->a[2]!=0xffffffffu) printf("FAIL assist: which seat\n"); return 1; } else if(o->fn==HS_HASNITRO||o->fn==HS_NITROON){ o->ret[0]=1; return 1; } else if(o->fn==HS_SETINT){ if(o->a[2]!=HS_NITRO) printf("FAIL nitrous: which key\n"); wa.told=(int)o->a[3]; wa.tells++; return 1; }
  else if(o->fn==OV_CONTROLS){ if(o->flags!=5||o->a[0]!=0x40002) printf("FAIL launch: whose controls\n"); return 1; } else if(o->fn==OV_TELL){ uint32_t c=o->a[1]>>32; memcpy(f,&o->a[4],4); if(o->flags!=1||o->a[2]!=100||o->a[3]!=1) printf("FAIL launch: the telling\n"); hw.told[c==OV_BRAKES?0:c==OV_THROTTLE?2:1]=f[0]; hw.tells++; return 1; }
  else if(o->fn==HS_ONROAD){ o->ret[0]=!hw_dirt; hw_asked++; return 1; }
  else if(o->fn==HFN+HF_PUSH*0x100){ memcpy(f,&o->a[3],16); if(o->a[0]!=hs.car.a||o->a[2]||f[1]>0||f[2]>0||o->a[5]||o->a[6]!=1||o->a[7]!=1||o->a[8]!=1) printf("FAIL helps: the push's arguments\n"); hw.push=f[0]; hw.slow=f[1]; hw_down=f[2]; hw.pushes++; return 1; }
  else if(o->fn==HFN+HF_SHOVE*0x100){ float w[4]; uint64_t last; memcpy(f,&o->a[3],16); memcpy(w,&o->a[5],16); memcpy(&last,o->out[0],8); if((uint8_t*)o->out[0]!=(uint8_t*)&o->a[12]||last!=1) printf("FAIL slides: the thirteenth argument\n");
    if(o->a[0]!=hs.car.a||o->a[1]!=hs.car.b||o->a[2]||f[1]||f[2]||w[0]||w[1]!=-HS_AXLE||w[2]||o->a[7]||o->a[8]!=1||o->a[9]!=1||o->a[10]!=1||o->a[11]!=1) printf("FAIL slides: the arguments\n"); hw.shove=f[0]; hw.shoves++; return 1; }
  else if(o->fn==HS_GEARS){ if(o->a[0]!=hs.car.a||o->a[1]!=hs.car.b) printf("FAIL gearbox: which car\n"); hw.high=(int)(uint32_t)o->a[2]; hw.low=(int)(uint32_t)o->a[3]; hw.geared++; return 1; }
  else if(o->fn==NR_POWER){ memcpy(f,&o->a[2],4); hw.power=f[0]; hw.powers++; return 1; } else return 0;
  memcpy(o->ret,f,16); return 1; }
/* Sport, on a car of 7 places (0 reverse, 1 to 6): the game changes up at 4200 turns, the limiter is at 7000. at: the revs of the first changes up */
static int sport_sim(int on, float gas, float drag, float *at, int most){
  static const float ratio[7]={0,210,130,92,70,56,46}; struct ov_sport s={0}; struct ov_box b={1,1,7}; float v=4, rpm; int n=0, high=-1; double t=10;
  for(int i=0;i<60*60&&n<most;i++){ t+=1/60.; rpm=v*ratio[b.gear]+600; if(rpm>7000) { rpm=7000-(i%4)*40; v=(7000-600)/ratio[b.gear]; } else { float a=gas*ratio[b.gear]*.06f-drag*v*v*.001f; v+=a/60; }
    high=on?ov_sport(&s,&b,rpm,gas,v,t):-1; if(rpm>4200&&b.gear<6&&(high<0||b.gear<high)) { at[n++]=rpm; b.gear++; } }
  return n; }
/* catching slides, on a car of two wheels: 25 m/s in a bend, and from 1 to 2.2 s the back tyres hold only half (too much gas). The push comes a frame late, as in the game.
 * how far it slid at most, degrees; turned: rad/s in the bend before it; end: degrees at the end */
static float slide_sim(uint32_t level, float *turned, float *end){
  float vx=25, vy=0, r=0, p=0, most=0; const float lf=1.4f, lr=1.4f, k2=1.8f, dt=1/600.f;
  for(int i=0;i<600*5;i++){ float t=i*dt, mu=t>1&&t<2.2f?.5f:1.05f, af=.045f-(vy+lf*r)/vx, ar=-(vy-lr*r)/vx, F=9.81f*.5f, x;
    if(vx<3) break; x=12*af; float yf=1.0f*F*x/gw_len(1,x); x=14*ar; float yr=mu*F*x/gw_len(1,x);
    float a=-p; /* its left */ vy+=(yf+yr+a-vx*r)*dt; r+=(lf*yf-lr*yr-HS_AXLE*a)/k2*dt; if(i==590) *turned=r;
    float is=hs_deg(vy<0?-vy:vy,vx); if(is>most) most=is; *end=is; if(i%10==0) p=hs_tail(level,-vy,vx,r); }
  return most; }
static volatile int ow_released; static volatile uint64_t ow_held;
/* phone.h: the game's side: asm/phone.s and the movie's own functions; what was made is kept as it would be seen */
#define PHB 0xc200000u
static struct { int n, runs, refuse; struct { int kind, in, order, on, bg, ops; float num[7]; char html[200]; } o[64]; int order; float disc[8][4]; int discs, lines; } pw; /* kind 1 text, 2 shape, 3 its graphics, 9 root */
static float pg_num(uint64_t a){ double d; if(U32(a+0x18)!=5) printf("FAIL phone: a number expected\n"); memcpy(&d,MEM+a+0x20,8); return (float)d; }
static void pg_make(uint64_t v,int kind){ int i=++pw.n; memset(&pw.o[i],0,sizeof pw.o[i]); pw.o[i].kind=kind; U32(v+0x18)=0x4a; U64(v+0x20)=0xe100000+i*0x100; }
static void phone_game(void){ uint64_t obj=U64(PHB); if(!obj||U64(U64(obj+0xc0)+0x18)!=U64(PHB+8)) return; uint32_t n=U32(PHB+0x10); U32(PHB+0x10)=0; if(!n) return;
  if(n!=U32(PHB+0x20)||n>PH_NOPS) printf("FAIL phone: how many\n");
  for(uint32_t i=0;i<n;i++){ uint64_t *q=(uint64_t*)(MEM+PHB+PH_OPS+i*0x40), o=U64(q[2]); if(!o) continue; if(q[1]!=U64(PHB+8)) printf("FAIL phone: the movie\n");
    #define PGO pw.o[(o-0xe100000)/0x100]
    if(q[0]==PH_F_FIND){ if(strcmp((char*)MEM+q[3],"root")) printf("FAIL phone: root\n"); pg_make(o,9); U64(o+0x20)=0xe200000; }
    else if(q[0]==PH_F_NEW){ if(pw.refuse) continue; pg_make(o,!strcmp((char*)MEM+q[3],"flash.text.TextField")?1:!strcmp((char*)MEM+q[3],"flash.display.Shape")?2:99); }
    else if(q[0]==PH_F_GET){ if(PGO.kind!=2||strcmp((char*)MEM+q[3],"graphics")) printf("FAIL phone: graphics\n"); pg_make(q[4],3); }
    else if(q[0]==PH_F_SET){ const char *k=(char*)MEM+q[3]; uint64_t v=q[4]; int f=-1; for(int t=0;t<7;t++) if(!strcmp(k,PH_WORDS[t])) f=t; PGO.ops++;
      if(f>=0) PGO.num[f]=pg_num(v); else if(!strcmp(k,"visible")) PGO.on=(int)U64(v+0x20); else if(!strcmp(k,"background")) PGO.bg=(int)U64(v+0x20);
      else if(!strcmp(k,"htmlText")){ if(U32(v+0x18)!=6) printf("FAIL phone: text\n"); snprintf(PGO.html,200,"%s",(char*)MEM+U64(v+0x20)); } }
    else if(q[0]==PH_F_DO){ const char *k=(char*)MEM+q[4]; if(!strcmp(k,"addChild")||!strcmp(k,"removeChild")){ if(o!=0xe200000||q[6]!=1) printf("FAIL phone: child\n"); o=U64(q[5]+0x20); if(o){ PGO.in=k[0]=='a'; PGO.order=++pw.order; } }
      else if(PGO.kind!=3) printf("FAIL phone: %s on the wrong one\n",k);
      else if(!strcmp(k,"clear")) pw.discs=pw.lines=0; else if(!strcmp(k,"drawEllipse")){ if(q[6]!=4) printf("FAIL phone: ellipse\n"); for(int t=0;t<4;t++) pw.disc[pw.discs&7][t]=pg_num(q[5]+t*0x30); pw.discs++; }
      else if(!strcmp(k,"moveTo")||!strcmp(k,"lineTo")){ if(q[6]!=2) printf("FAIL phone: line\n"); pw.lines++; } }
    else printf("FAIL phone: function\n"); }
  U32(PHB+0x14)++; pw.runs++; }
static const char *pg_seen(const char *t){ for(int i=1;i<=pw.n;i++) if(pw.o[i].kind==1&&pw.o[i].in&&pw.o[i].on&&strstr(pw.o[i].html,t)) return pw.o[i].html; return NULL; }
static int pg_shown(void){ int n=0; for(int i=1;i<=pw.n;i++) n+=pw.o[i].kind==1&&pw.o[i].in&&pw.o[i].on; return n; }
static struct { int car, driver, takes; float to[4]; uint32_t style; } gt; /* Race AI: 1 the car keeps it, 2 the driver */
static struct { volatile int asked, no; } sw; /* saves.h */
static void *game_thread(void *x){ (void)x;
  while(cg.run){ if(!memcmp(MEM+EY_HOOKS[0].rva,EY_HOOKS[0].ours,5)&&!cg.paused){ uint64_t b=U64(EY_CAVE+EY_BLOCK); volatile uint32_t *e=(volatile uint32_t*)(MEM+b);
      if(__sync_bool_compare_and_swap(e+2,1,2)){ uint32_t n=e[3]; for(uint32_t i=0;i<n;i++){ struct own_op *o=(struct own_op*)(MEM+b+0x100+i*0x100); if(o->args!=b+0x120+i*0x100||o->back!=b+(o->flags&4?0x220:0x1c0)+i*0x100||o->many!=12) printf("FAIL own: the call's own places\n");
          if(money_op(o,b+0x100+i*0x100)) continue;
          if(helps_op(o)) continue;
          if(o->fn==0x6001000){ if(n==1) ow_released++; else ow_held=o->a[0]; } o->ret[0]=0x99; if(o->a[3]){ float f=7; memcpy(MEM+o->a[3],&f,4); } } e[3]=0; __sync_synchronize(); e[2]=3; } }
    volatile uint16_t *st=(volatile uint16_t*)(MEM+SC_CTL); if(*st!=1||cg.paused||(cg.dead&&cg.dead==U32(SC_CTL+4))||(memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].ours,5)&&memcmp(MEM+EY_HOOKS[0].rva,EY_HOOKS[0].ours,5))) continue;
    if(!__sync_bool_compare_and_swap(st,1,2)) continue;
    uint64_t a[12]={0}, r[2]={0,0}; uint32_t t[4], f=U32(SC_CTL+4); memcpy(a,MEM+SC_ARGS,48); memcpy(t,MEM+SC_TAIL,16); a[6]=t[0]; a[7]=t[1]; a[8]=t[2]; a[9]=t[3];
    if(cg.n<4096) cg.fn[cg.n++]=f;
    int s=-1; for(int i=0;i<3;i++) if((uint32_t)a[2]==VA[i].item||(uint32_t)a[2]==VA[i].slot) s=i;
    if(f>=TS&&f<TS+TF_N*0x100){ travel_fn((f-TS)/0x100,a,r); f=1; }
    if(f>=CNF&&f<CNF+CN_N*0x100){ switch((f-CNF)/0x100){ case CN_DRIVES: r[0]=cw.on; break; case CN_CAMERA: r[0]=cw.cam; break; case CN_MAY: r[0]=!cw.off; break; case CN_BLOCK: cw.off=(int)(((uint64_t*)(MEM+SC_ARGS))[0]); if(cw.off) cw.on=0; } f=1; }
    if(f>=QF&&f<QF+0x600){ int i=(f-QF)/0x100; if(a[0]!=0xCA) printf("FAIL quiet siren: whose\n"); if(i==QS_ISON) r[0]=qw.on; else { qw.act=(int)a[2]; qw.puts++; } f=1; }
    if(f>=SIN&&f<SIN+0x400){ int i=(f-SIN)/0x100; if(i!=SI_INSIDE&&a[1]!=0x3F) printf("FAIL sprint: whose pace\n"); if(i==SI_WHERE) r[0]=sq_in?77:0; else if(i==SI_INSIDE) r[0]=(uint32_t)a[0]==77; else if(i==SI_PACE){ sq_pace=bf(a[2]); sq_set++; } else sq_free++; f=1; }
    if(f>=HFN&&f<HFN+HF_N*0x100){ helps_fn((f-HFN)/0x100,a,r); f=1; }
    if(f>=LEF&&f<LEF+LE_N*0x100){ switch((f-LEF)/0x100){ case LE_DRIVE: lm.drives++; memcpy(lm.to,a+4,16); lm.speed=bf(a[6]); lm.style=(uint32_t)a[7]; if(a[0]!=0x3E||a[2]!=0xCA||a[8]!=1||bf(a[9])!=10.f) printf("FAIL leonida: arguments\n"); break;
      case LE_HAS: r[0]=lm.has||lm.room>0; break; case LE_LEVEL: lm.levels++; if(bf(a[2])!=1.f) printf("FAIL nitrous: level\n"); break; case LE_ROOM: lm.room=bf(a[2]); break; } f=1; }
    if(((f==SC_FIT||f==SC_REMOVE)&&(uint32_t)a[2]==NI_ITEM)||(f==SC_PART&&(uint32_t)a[2]==NI_SLOT)){ if(f==SC_FIT){ lm.fit++; if(lm.takes) lm.has=1; } else if(f==SC_REMOVE){ lm.gone++; lm.has=0; } else r[0]=lm.has?NI_ITEM:0; f=1; }
    switch(f){ case 1: break; case SC_ME: r[0]=cg.who?cg.who:0x3E; r[1]=0x3F; break; case SI_GET: case SI_SET: { int k=(uint32_t)a[2]==535?0:(uint32_t)a[2]==507?1:-1; if(k<0||a[1]!=0x3F) printf("FAIL sprint: arguments\n"); else if(f==SI_GET) r[0]=cg.pf[k]; else { cg.pf[k]=(int)a[3]; cg.sets++; } } break; case SC_VEH: r[0]=cg.car; r[1]=cg.car?1:0; break; case SC_SEAT: if(a[0]==0xCC){ r[0]=g_half?0x3E:0xDD; r[1]=2; } else if((int32_t)a[2]==-1){ r[0]=cg.seat; r[1]=cg.seat?0x3F:0; } break;
      case SC_PARTS: r[0]=cg.parts&&a[0]==cg.car?0x7777:0; break; case SC_PART: r[0]=s>=0?cg.slot[s]:0; break;
      case SC_FIT: for(int i=0;i<5;i++) if(U32(cg.part_at+i*0x80+0x1c)==(uint32_t)a[2]&&MEM[cg.part_at+i*0x80+0x19]==1) cg.slot[s]=(uint32_t)a[2]; break;
      case SC_REMOVE: if(s>=0) cg.slot[s]=0; break; case SC_TANK: cg.tank=(int)a[2]; break; case SC_FIRES: cg.fires=(int)a[2]; break;
      case SC_POS: memcpy(r,cg.pos,16); break; case SC_SPEED: memcpy(r,&cg.speed,4); break; case SC_WAY: r[0]=cg.way; break; case SC_WAYPOS: memcpy(r,cg.to,16); break;
      case SC_WANDER: if(a[0]==0xDD){ cg.wanders++; cg.wfl=(uint32_t)a[5]; break; } cg.wander[2]=a[2]; cg.wander[3]=a[0]; cg.wspeed=bf(a[4]); cg.wflags=(uint32_t)a[5]; cg.wgps=(int)a[6]; break;
      case SC_COORD: cg.coord++; memcpy(cg.cto,a+4,16); cg.cspeed=bf(a[6]); cg.cflags=(uint32_t)a[9]; break;
      case SC_DSPEED: cg.cruise=bf(a[2]); break; case SC_DSTYLE: cg.style=(uint32_t)a[2]; break; case SC_AGGR: cg.aggr=bf(a[2]); break; case SC_ABILITY: cg.able=bf(a[2]); break;
      case SC_RACE: if(a[0]==cg.car||!a[2]) cg.racing=(int)a[2]; break; case SC_RACEMOD: cg.racemod=bf(a[2]); break;
      case GR_CAR: gt.car++; if((uint32_t)a[2]||a[0]!=cg.car) printf("FAIL race AI: car arguments\n"); if(gt.takes&1) U32(0xd2130d0)=0x801df; else U32(0xd2130d0)=0x224; break;
      case GR_DRIVER: gt.driver++; gt.style=(uint32_t)a[6]; if((gt.style&&(gt.style|AD_GPS)!=AD_PT_FLAGS)||(uint32_t)a[7]||a[2]!=cg.car) printf("FAIL race AI: driver arguments\n"); memcpy(gt.to,a+4,16); U32(0xd2130d0)=gt.takes&2?0x801df:0x224; break;
      case SC_AUTO: cg.autos++; if((uint32_t)a[2]==2){ cg.pt2=cg.autos; cg.pt2f=(uint32_t)a[6]; cg.pt2v=bf(a[5]); } cg.amode=(uint32_t)a[2]; memcpy(cg.ato,a+3,16); cg.aspeed=bf(a[5]); cg.astyle=(uint32_t)a[6]; if(a[0]==cg.car&&!cg.apno){ U32(0xd2130d0)=0x3f9e2; U32(0xd213244)=U32(0xd213248)=cg.amode; } break;
      case 0x6a81230: cg.nears++; if(a[2]!=MBASE+SC_ARGS+16) printf("FAIL nearby cars: out pointer\n"); if(cg.list){ U64(SC_ARGS+16)=MBASE+cg.list; } else U64(SC_ARGS+16)=1; break; case 0x6a80100: r[0]=cg.pop; break; case 0x6a88f70: { float f[2]={cg.hx,cg.hy}; memcpy(r,f,8); } break;
      case 0x6adb5f0: if(a[0]!=0x3E) printf("FAIL police: whose stars\n"); r[0]=cg.stars; break; case 0x6adc020: r[0]=cg.seen?1:3; break; case 0x6c52000: cg.flights++; memcpy(cg.fl,a,80); break; case 0x6adfbd0: if(a[2]||a[3]) printf("FAIL police: incident arguments\n"); r[0]=cg.stars?41:(uint64_t)-1; break;
      case 0x6ae4da0: if((uint32_t)a[0]!=41||a[1]!=1) printf("FAIL police: place arguments\n"); memcpy(r,cg.mid,16); break; case 0x6ae4f80: { float w=cg.wide; if((uint32_t)a[0]!=41) printf("FAIL police: radius arguments\n"); memcpy(r,&w,4); } break;
      case 0x6bf7c70: { float p[4]; memcpy(p,a,16); cg.nodes++; if(a[2]!=MBASE+SC_ARGS+16||a[3]!=MBASE+SC_ARGS+32||a[4]!=1) printf("FAIL police: road arguments\n"); r[0]=!(cg.sea&&p[0]>cg.pos[0]+50)&&!cg.noroad; p[0]+=5; p[2]=7; if(r[0]) memcpy(MEM+SC_ARGS+16,p,16); } break; case 0x6cd0200: r[0]=!cg.engine; break; case 0x6cd0400: cg.starts++; if(a[2]!=1||a[3]!=1||a[4]) printf("FAIL engine: arguments\n"); cg.engine=0; break;
      case 0x6c50ad0: cg.straights++; cg.sdrv=a[0]; { float q[4]; memcpy(q,a+4,16); cg.sx=q[0]; cg.sy=q[1]; } cg.sv=bf(a[6]); if(bf(a[7])!=2.f||a[8]||a[9]||a[2]!=0xCC) printf("FAIL straight: arguments\n"); break;
      case EY_CAVE: if(memcmp(MEM+EY_CAVE,EY_MEMORY_CODE,sizeof EY_MEMORY_CODE)||a[0]!=0x800005000ull||a[1]!=EY_SIZE) printf("FAIL own: malloc arguments\n"); r[0]=0xc100000; break;
      case PH_CAVE: if(memcmp(MEM+PH_CAVE,EY_MEMORY_CODE,sizeof EY_MEMORY_CODE)||a[0]!=0x800005000ull||a[1]!=PH_SIZE) printf("FAIL phone: malloc arguments\n"); r[0]=0xc200000; break;
      case NR_CLEAR: cg.nrclear++; MEM[NR_ON]=0; break; case NR_MAX: if(a[0]!=0xCC) printf("FAIL fair: whose top speed\n"); cg.nrmax++; cg.nrcap=bf(a[2]); break; case NR_POWER: if(a[0]!=0xCC||bf(a[2])!=1.f) printf("FAIL fair: power\n"); cg.nrpower++; break;
      case NR_TOP: if(a[0]==0xCA) { cg.mytop=bf(a[2]); break; } if(a[0]!=0xCC) printf("FAIL fair: whose percent\n"); cg.nrtop=bf(a[2]); break; case NR_WARP: cg.nrwarp++; break; case NR_LAW: r[0]=cg.law; break; case NR_EST: { float w=cg.nrest>0?cg.nrest:60; memcpy(r,&w,4); } break;
      case SC_VCLEAR: cg.vclear++; U32(0xd2130d0)=0x3f000; break;
      case SV_REQUEST: sw.asked++; if(!sw.no){ r[0]=1; U32(U64(SV_JOB)+8)=1; } break;
      case SC_TEMP: cg.temp=(int)a[4]; break; case SC_CLEAR: break; default: printf("FAIL unknown call %x\n",f); }
    memcpy(MEM+SC_ARGS,r,16); __sync_synchronize(); *st=3; }
  return NULL; }

#define HF(a) (*(float*)(HI+((a)-HIB)))
#define HU(a) (*(uint32_t*)(HI+((a)-HIB)))
#define H64(a) (*(uint64_t*)(HI+((a)-HIB)))
static int station_tests(void){ int fails=0;
    /* ---- the station on the radio wheel (station.h), both builds ---- */
    { config_defaults(); CHECK(g_station==1, "station: on by default"); config_save(); cfg_update("radio_station=0\n"); config_load(); CHECK(g_station==0, "station: radio_station read back");
      { FILE *o=fopen(XP_CONFIG_PATH,"w"); fputs("# radio_station: 1 = your music as a station on the car radio's wheel (test; needs custom_radio=1, radio_mode is not used)\nradio_station=0\n",o); fclose(o); config_load(); CHECK(g_station==1, "station: turned off by an older version -> on again");
        g_station=0; config_load(); CHECK(g_station==1, "station: that is saved"); cfg_update("radio_station=0\n"); config_load(); CHECK(g_station==0, "station: turned off by the user after that -> stays off"); } }
    { uint8_t *pl=malloc(vi_radio_elf_len); memcpy(pl,vi_radio_elf,vi_radio_elf_len); int d=0;
      CHECK(!st_player3(pl,vi_radio_elf_len), "station: the player has the 22 known addresses"); for(size_t i=0;i<vi_radio_elf_len;i++) d+=pl[i]!=vi_radio_elf[i];
      CHECK(d>40 && d<=88 && st_player3(pl,vi_radio_elf_len), "station: only those are changed, and only once"); free(pl); }
    { g_build=2; g_station=1; g_radio=1; memset(&st,0,sizeof st); system("rm -rf /tmp/xp_host_radio"); g_attach_ms=0; unsigned long T=20000; int r=0;
      for(int q=0;q<15;q++) r|=st_tick(60,0,T+=1000); CHECK(!r && st.state==ST_OFF && !strcmp(st_text(),"nomusic"), "station: no songs: not put on the wheel");
      mkdir("/tmp/xp_host_radio",0777); FILE *mm=fopen("/tmp/xp_host_radio/s.mp3","w"); fputs("x",mm); fclose(mm);
      for(int q=0;q<11;q++) r+=st_tick(60,0,T+=1000); CHECK(r==1 && st.state==ST_WAIT, "station: songs uploaded while the game runs: goes on, player started once"); }
    for (int bb=2;bb<=3;bb++) {
      char tm[160]; 
      #define SAY(x) (snprintf(tm,sizeof tm,"station %d: %s",bb,x),tm)
      g_build=bb; int i3=bb==3; memset(&st,0,sizeof st); g_station=1; g_radio=1; memset(HI,0,sizeof HI);
      uint32_t pid=70+bb; unsigned long T=200000; g_attach_ms=T-20000;
      uint64_t ro=HIB+0x100, stn=HIB+0x2000, ast=HIB+0x4000, tab=HIB+0x6000; const uint32_t N=12, W=5, HID=9;
      U64(ST_RADIO)=ro; U64(ST_PED)=HIB+0x9000; HU(ro+0x840)=N; HU(ro+0x964)=W; H64(ro+8)=tab; *(uint16_t*)(HI+(ro+0x10-HIB))=4;
      for(uint32_t i=0;i<N;i++){ uint64_t s1=stn+i*0x700, a1=ast+0x3000+i*0x103+1; H64(ro+0x40+8*i)=s1; H64(s1+0x368)=a1; HU(a1+8)=0x1000+i; HU(a1+0xc)=(i+1)*100; HU(a1+0x2c)=~0u; HU(a1+1)=i<W?0:0x14; *(uint16_t*)(HI+(s1+8-HIB))=20+i; HF(s1+0x64c)=1; }
      uint64_t mst=stn+HID*0x700, mas=ast+0x3000+HID*0x103+1; HU(mas+8)=ST_HASH; HU(mas+0xc)=7; HU(mas+0x2c)=ST_FX; HU(mas+1)=0xabcd0014u; HU(mas+8)=ST_HASH;
      uint32_t fl0=HU(mas+1);
      HU(tab)=0x1000; HU(tab+0x18)=ST_HASH; H64(tab+0x20)=0x111; HU(tab+0x30)=ST_DONOR; H64(tab+0x38)=0x222;
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); memset(MEM+ST_RS,0,0x100);
      uint8_t og[4][8]; for(int h=0;h<4;h++){ st_hook_bytes(0,&ST_HOOKS[h],0,og[h]); memcpy(MEM+ST_HOOKS[h].at[i3],og[h],8); }
      #define ORIG() (!memcmp(MEM+ST_HOOKS[0].at[i3],og[0],8)&&!memcmp(MEM+ST_HOOKS[1].at[i3],og[1],8)&&!memcmp(MEM+ST_HOOKS[2].at[i3],og[2],7)&&!memcmp(MEM+ST_HOOKS[3].at[i3],og[3],8))
      #define RUN(n) do{ for(int q=0;q<(n);q++) st_tick(pid,0,T+=1000); }while(0)
      RUN(9); CHECK(ORIG() && HU(mas+1)==fl0 && !strcmp(st_text(),"waiting"), SAY("nothing written while the list is not known to be stable"));
      U64(ST_PED)=0; RUN(15); CHECK(ORIG(), SAY("nothing without a player character")); U64(ST_PED)=HIB+0x9000;
      RUN(12); CHECK(st.state==ST_ON && st.cave==ST_PLACE && st.in==15 && !strcmp(st_text(),"ready"), SAY("on, all four places"));
      CHECK(U64(ST_HOOKS[0].at[i3])==ST_PLACE+ST_AT_GEN && U64(ST_HOOKS[1].at[i3])==ST_PLACE+ST_AT_STAY && MEM[ST_HOOKS[3].at[i3]]==0xe9 && ST_HOOKS[3].at[i3]+5+*(int32_t*)(MEM+ST_HOOKS[3].at[i3]+1)==ST_PLACE+ST_AT_NAME && MEM[ST_HOOKS[2].at[i3]+7]==0, SAY("the places lead to our code"));
      CHECK((HU(mas+1)&0x3c)==0 && (HU(mas+1)&~0x3cu)==(fl0&~0x3cu) && HU(mas+0xc)==1500 && HU(mas+0x2c)==~0u && H64(tab+0x20)==0x222 && HI[ro+0x978-HIB]==1, SAY("station last on the wheel, stereo, with an icon"));
      CHECK(U64(ST_RS)==0x800005000ull && U32(ST_RS+0x2c)==ST_MAGIC && U64(ST_RS+0x78)==mst, SAY("state for the player written"));
      RUN(1); CHECK(U32(ST_RS+0x18)==20+HID, SAY("sound id set")); HF(mst+0x64c)=0; *(uint16_t*)(HI+(mst+8-HIB))=77; RUN(1); CHECK(HF(mst+0x64c)==1 && U32(ST_RS+0x18)==77, SAY("kept playable, new sound id followed"));
      HU(mas+1)|=0x10; HI[ro+0x978-HIB]=0; RUN(1); CHECK(!(HU(mas+1)&0x3c) && HI[ro+0x978-HIB]==1, SAY("hidden by the game: back on the wheel"));
      RUN(61); U32(ST_RS+0x48)=5; RUN(1); CHECK(st.heard && !strcmp(st_text(),"playing"), SAY("first song")); RUN(61);
      /* the game builds its list again, our station elsewhere in it */
      H64(ro+0x40+8*HID)=stn; RUN(1); CHECK(st.state==ST_WAIT && U32(ST_RS+0x18)==0xffff && U64(ST_RS+0x78)==0, SAY("station gone from the list: nothing points at it")); H64(ro+0x40+8*HID)=mst;
      RUN(12); CHECK(st.state==ST_ON && st.fl==fl0 && st.ord==7, SAY("set up again, the first values kept"));
      g_station=0; int ag=st_tick(pid,0,T+=1000); CHECK(ag==1 && ORIG() && HU(mas+1)==fl0 && HU(mas+0xc)==7 && HU(mas+0x2c)==ST_FX && H64(tab+0x20)==0x111 && U32(ST_RS+0x18)==0xffff && U64(ST_RS+0x78)==0, SAY("turned off: everything is back, player restarted"));
      g_station=1; RUN(13); CHECK(st.state==ST_ON && st.cave==ST_PLACE, SAY("on again in the same game, same place"));
      /* ELF closed hard: a new copy takes over */
      memset(&st,0,sizeof st); RUN(13); CHECK(st.state==ST_ON && st.cave==ST_PLACE && st.in==15, SAY("a new copy of the ELF takes the place over")); g_station=0; RUN(1); CHECK(ORIG() && (HU(mas+1)&0x30)==0x10, SAY("and can still take it out, station hidden"));
      /* other mods */
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); memset(MEM+ST_PLACE+0x20,0x90,0x40); MEM[ST_HOOKS[3].at[i3]]=0xe9; MEM[ST_PAD_LO+0x100]=1; memset(&st,0,sizeof st); g_station=1; RUN(13);
      CHECK(st.state==ST_ON && st.cave!=ST_PLACE && st.in==7 && st.cave>=ST_PAD_LO && st.cave+ST_CODE_LEN<=ST_PAD_HI && MEM[ST_PAD_LO+0x100]==1 && MEM[ST_PLACE+0x20]==0x90, SAY("place and name taken by another mod: another place, without the name")); 
      g_station=0; RUN(1); memcpy(MEM+ST_HOOKS[3].at[i3],og[3],8);
      MEM[ST_HOOKS[0].at[i3]]^=0x55; memset(&st,0,sizeof st); g_station=1; int r1=0; for(int q=0;q<13;q++) r1|=st_tick(pid,0,T+=1000); CHECK(r1==1 && st.state==ST_FAIL && !st_wanted() && !st.in && MEM[ST_HOOKS[1].at[i3]]==og[1][0], SAY("the wave player is another mod's: nothing written, usual player")); memcpy(MEM+ST_HOOKS[0].at[i3],og[0],8);
      memset(MEM+ST_PAD_LO,0x90,ST_PAD_HI-ST_PAD_LO); memset(&st,0,sizeof st); RUN(13); CHECK(st.state==ST_FAIL && ORIG(), SAY("no free place: nothing written"));
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO); HU(mas+8)=1; memset(&st,0,sizeof st); RUN(120); CHECK(st.state==ST_WAIT && ORIG(), SAY("not in the list yet after 2 min (long loading): still waiting")); HU(mas+8)=ST_HASH; RUN(12); CHECK(st.state==ST_ON, SAY("the list got complete: on")); g_station=0; RUN(1); g_station=1; HU(mas+8)=1; memset(&st,0,sizeof st); RUN(320); CHECK(st.state==ST_FAIL && ORIG(), SAY("no such station: given up after 5 min")); HU(mas+8)=ST_HASH;
      g_build=0; g_station=1; memset(&st,0,sizeof st); RUN(20); CHECK(ORIG(), SAY("unknown build: nothing")); g_station=0;
      memset(MEM+ST_PAD_LO,0,ST_PAD_HI-ST_PAD_LO);
    }
    g_build=2; memset(&st,0,sizeof st);
    { mkdir("/tmp/xp_host_radio",0777); g_station=1; g_radio_mode=0; rd_write_txt(); char r3[512]={0}; FILE *f3=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(r3,1,sizeof r3-1,f3); fclose(f3);
      CHECK(strstr(r3,"mode=always\n"), "station: the player always plays, the game decides where it is heard");
      FILE *tf2=fopen(XP_RADIO_TV,"w"); fputs("VIREE VI: x\n",tf2); fclose(tf2); FILE *mf2=fopen("/tmp/xp_host_radio/a.mp3","w"); fputs("x",mf2); fclose(mf2);
      rd_start("test"); CHECK(access(XP_RADIO_TV,F_OK) && !rdo.own_tv, "station: our tv.txt is taken away before the player starts"); g_station=0; rdo.t0=0; remove("/data/viree_vi/vi-radio.elf"); }
    return fails; }
#undef U32
#undef U64
#undef HF
#undef HU
#undef H64
int main(void){
  MEM=calloc(1,MSIZE); int fails=0;
  memcpy(MEM+0x151bf25, XP_WX_STOCK, 7);
  *(int32_t*)(MEM+0xd796d68)=-1; *(int32_t*)(MEM+0xd796d4c)=-1;
  set_cycle(0x12345678);
  remove(XP_CONFIG_PATH);
  config_defaults(); config_save();
  if(getenv("XP_PHONE")) goto cars;
  memset(g_on,0,sizeof g_on); g_markov=1; g_stuck=0;
  CHECK(config_load()==0 && g_markov==0 && g_stuck==1 && g_rain==1 && g_interval_min==10 , "config: saved defaults load back (Leonida's weather and rain fix on, markov off, 10 min");
  int on=0; for(unsigned i=0;i<XP_GROUP_COUNT;i++) on+=g_on[i];
  CHECK(on==12, "config: 12 patches on by default");
  int n=apply_all(1,0);
  CHECK(n==12, "apply: 12 patches applied on clean memory"); CHECK(g_close_wrote==1, "close fix: written by us is noted"); g_close_wrote=0;
  int g=group_index("skip_intro_logos");
  CHECK(!memcmp(MEM+XP_GROUPS[g].lines[0].rva, XP_GROUPS[g].lines[0].data, XP_GROUPS[g].lines[0].len), "apply: skip_intro_logos bytes written at its RVA");
  CHECK(apply_all(1,0)==12, "apply: second pass reports already-applied"); CHECK(g_close_wrote==0, "close fix: already in (FGNG) is no late write");
  { FILE *cf=fopen(XP_CONFIG_PATH,"r"); char buf[8192]={0}; fread(buf,1,sizeof buf-1,cf); fclose(cf);
    CHECK(!strstr(buf,"refresh_hz"), "config: no refresh_hz"); }
  { int fw=group_index("full_weather_fix_181_days"); char b[8192]={0};
    CHECK(group_index("weather_fix")<0 && group_index("weather_fix_classic")<0, "weather: VI-Patch's two fixes are gone");
    FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_markov=1\nweather_fix=1\nweather_fix_classic=0\nfull_weather_fix_181_days=0\nweather_lock=off\n",cf); fclose(cf); config_load();
    CHECK(g_stuck && !g_markov && !g_on[fw], "config: from before Leonida's weather fix -> it is on, markov off, Pouya's as it was");
    cf=fopen(XP_CONFIG_PATH,"r"); fread(b,1,sizeof b-1,cf); fclose(cf); CHECK(!strstr(b,"\nweather_fix") && strstr(b,"\nleonida_weather_fix=1\n") && strstr(b,"\nweather_markov=0\n"), "config: written again without the old keys");
    g_markov=1; g_stuck=0; config_save(); g_markov=0; config_load(); CHECK(g_markov && !g_stuck, "config: markov=1 and leonida_weather_fix=0 set after that are kept");
    config_defaults(); config_save(); }
  { FILE *cf=fopen(XP_CONFIG_PATH,"a"); fputs("refresh_hz=auto\nfps=60\nres_pct=55\nmax_stats=1\n",cf); fclose(cf); config_load();
    cf=fopen(XP_CONFIG_PATH,"r"); char buf[8192]={0}; fread(buf,1,sizeof buf-1,cf); fclose(cf);
    CHECK(!strstr(buf,"fps=") && !strstr(buf,"res_pct") && !strstr(buf,"max_stats") && !strstr(buf,"refresh_hz"), "config: old refresh_hz / fps / res_pct / max_stats lines are taken out of the file"); }
  /* the data folder's old name -> the new one */
  { system("rm -rf /tmp/xp_mv_old /tmp/xp_mv_new; mkdir /tmp/xp_mv_old; cd /tmp/xp_mv_old; echo keep > config.txt; echo log > xmlpatch.log; echo prev > xmlpatch-prev.log");
    CHECK(xp_move_old_data("/tmp/xp_mv_old","/tmp/xp_mv_new","/xmlpatch.log","/viree_vi.log")==1 && access("/tmp/xp_mv_old",F_OK) && !access("/tmp/xp_mv_new/config.txt",F_OK)
      && !access("/tmp/xp_mv_new/viree_vi.log",F_OK) && !access("/tmp/xp_mv_new/viree_vi-prev.log",F_OK), "rename: settings and logs move to the new folder");
    system("mkdir /tmp/xp_mv_old; echo other > /tmp/xp_mv_old/config.txt");
    CHECK(xp_move_old_data("/tmp/xp_mv_old","/tmp/xp_mv_new","/xmlpatch.log","/viree_vi.log")==0 && !system("grep -q keep /tmp/xp_mv_new/config.txt"), "rename: an existing new folder is never touched");
    system("rm -rf /tmp/xp_mv_old /tmp/xp_mv_new"); }
  /* exclusive; Pouya's weather fix goes in beside markov */
  g_on[group_index("sky_and_side_lighting_fix")]=1; g_on[group_index("no_dark_edges")]=1; g_on[group_index("full_weather_fix_181_days")]=1;
  apply_all(1,0);
  int nd=group_index("no_dark_edges"), fwf=group_index("full_weather_fix_181_days");
  CHECK(memcmp(MEM+XP_GROUPS[nd].lines[0].rva, XP_GROUPS[nd].lines[0].data, XP_GROUPS[nd].lines[0].len)!=0, "exclusive: no_dark_edges skipped while sky fix is on");
  CHECK(memcmp(MEM+0x151bf25, XP_WX_STOCK, 7)==0 && !memcmp(MEM+XP_GROUPS[fwf].lines[0].rva, XP_GROUPS[fwf].lines[0].data, XP_GROUPS[fwf].lines[0].len), "markov: full weather fix goes in beside it, weather hook still stock");
  g_on[nd]=0; g_on[fwf]=0;
  /* markov */
  g_markov=1; g_seed=7; set_hour(0);
  wx_tick(1,0,1000);
  CHECK(wx.hooked==1 && !memcmp(MEM+0x151bf25, XP_WX_HOOK, 7) && !memcmp(MEM+XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof XP_WX_CAVE), "markov: hook + cave installed");
  CHECK(*(uint32_t*)(MEM+XP_WX_MBOX_RVA)==0, "markov: no request before the first 30 s");
  wx_tick(1,0,31000);
  uint32_t *mb=(uint32_t*)(MEM+XP_WX_MBOX_RVA);
  CHECK(mb[0]==1 && mb[1]==WX[wx.state].set_h && mb[2]==WX[wx.state].cyc_h, "markov: after 30 s a request with the chosen cycle is posted");
  mb[0]=0; set_cycle(WX[wx.state].cyc_h);
  wx_tick(1,0,47000);
  CHECK(mb[0]==0, "markov: no new request while the game is on the target cycle");
  set_cycle(0x1); wx_tick(1,0,48000);
  CHECK(mb[0]==1 && wx.retries==2, "markov: game overrides -> re-assert (try 2)");
  mb[0]=0; wx_tick(1,0,64000); mb[0]=0; wx_tick(1,0,80000);
  CHECK(mb[0]==0 && wx.retries==3, "markov: stops after 3 tries");
  *(uint8_t*)(MEM+0xd796d50)=1; int st=wx.state; wx_tick(1,0,31000+600000+1000);
  CHECK(wx.state==st && mb[0]==0, "markov: mission weather override -> nothing changes");
  *(uint8_t*)(MEM+0xd796d50)=0;
  { unsigned long t=31000+600000+2000; int st0=wx.state;
    for(int h=1;h<=47;h++){ set_hour(h%24); t+=2000; mb[0]=0; wx_tick(1,0,t); }
    CHECK(wx.hours==47 && wx.state==st0, "markov: weather held for 47 game hours (game clock)");
    set_hour(0); t+=2000; wx_tick(1,0,t); t+=16000; mb[0]=0; set_cycle(0x1); wx_tick(1,0,t);
    CHECK(mb[0]==1 && wx.hours==0, "markov: after 48 game hours a new weather is requested"); }
  /* clock guard: an hour that stands still for 10 minutes -> real time counts, a moving hour takes over again */
  { memset(&wx,0,sizeof wx); unsigned long t=5000000; set_hour(5); wx_tick(1,0,t);
    for(int i=0;i<9;i++){ t+=60000; wx_tick(1,0,t); }
    CHECK(wx.clk==0 && wx.hours==0, "clock: still for 9 minutes -> nothing counted");
    t+=60000; wx_tick(1,0,t); CHECK(wx.clk==2 && wx.hours==1, "clock: still for 10 minutes -> fallback on");
    for(int i=0;i<10;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==6, "clock: fallback counts one hour per 2 minutes");
    set_hour(6); t+=60000; wx_tick(1,0,t); t+=60000; wx_tick(1,0,t);
    CHECK(wx.clk==1 && wx.hours==7, "clock: hour moves again -> back to the game clock");
    set_hour(99); for(int i=0;i<2;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==8, "clock: bad value -> real time counts at once");
    set_hour(7); *(int32_t*)(MEM+WX_CLOCK_RVA+12)=0; for(int i=0;i<2;i++){ t+=60000; wx_tick(1,0,t); } CHECK(wx.hours==9 && wx.last_hour==6, "clock: an hour without a valid date is not trusted");
    memset(&wx,0,sizeof wx); }
  /* distribution */
  int cnt[WX_N][WX_N]={{0}}; wx.rng=12345;
  for(int i=0;i<40000;i++){int a=i%WX_N; cnt[a][wx_next(a)]++;}
  int good=1; for(int a=0;a<WX_N;a++) for(int b=0;b<WX_N;b++){ double want=WX_P[a][b]/256.0*10000, got=cnt[a][b]; if(got<want*0.9||got>want*1.1) good=0; }
  CHECK(good, "markov: transition frequencies match the table (+-10%)");
  /* vicetuner present */
  memset(&wx,0,sizeof wx); memcpy(MEM+0x151bf25,"\xe9\x46\xf6\xa4\x07\xcc\xcc",7);
  wx_tick(2,0,1000);
  CHECK(wx.hooked==-1, "markov: hook not stock (ViceTuner) -> markov off, nothing written");
  /* ---- Real Snow ---- */
  #define F32(a) (*(float*)(MEM+(a)))
  #define U32(a) (*(uint32_t*)(MEM+(a)))
  #define U64(a) (*(uint64_t*)(MEM+(a)))
  #define HF(a) (*(float*)(HI+((a)-HIB)))
  { uint64_t tbl=0x0f000000, r=0x0f100000, gt=0x0f100100, t2=0x0f200000, sm=0x0f300000, pp=0x0f300800, tex=0x0f400000, wt=0x0f500000;
    uint64_t q=HIB+0x1000, capa=HIB+0x100+272+24;
    F32(SN_COVER)=-0.01f; *(int32_t*)(MEM+SN_PIDX)=-1; F32(SN_INT)=0; F32(SN_AC)=0;
    U32(SN_PCNT)=2; U64(SN_PTBL)=tbl;
    U32(tbl)=SN_H_ALT; MEM[tbl+4]=1; U32(tbl+0x240)=SN_H_SNOW; MEM[tbl+0x244]=1;
    U64(tbl+0x240+0x60)=r; *(uint16_t*)(MEM+tbl+0x240+0x68)=1; F32(r+16)=5.0f; F32(r+20)=6.0f;
    U64(tbl+0x240+0x1f0)=gt; *(uint16_t*)(MEM+tbl+0x240+0x1f8)=1; F32(gt+16)=1.0f;
    U64(SN_PTBL2)=t2; U64(t2+24)=HIB+0x100; HF(capa)=1.0f; HF(capa+4)=0.77f;
    U64(SN_MGR)=sm; MEM[sm+0x31f]=0; MEM[sm+0x320]=0; U32(sm+0x220)=1; MEM[sm+0x810]=0; U64(sm+0x840)=1; U64(sm+0x240)=1;
    U64(sm+0x2b0)=pp; U64(pp+0x18)=q; U64(SN_TEXSRC)=tex; U64(SN_TEXSLOT)=0;
    uint8_t g0[0x68]; for(int i=0;i<0x68;i++) g0[i]=(uint8_t)(i*7+1);
    { float f=482.0f; memcpy(g0+12,&f,4); f=0.45f; memcpy(g0+0x18,&f,4); f=1.0f; memcpy(g0+0x4c,&f,4); }
    memcpy(MEM+SN_GTPL,g0,0x68); memcpy(HI+(q-HIB),g0,0x68);
    U32(SN_WCNT)=4; U64(SN_WTBL)=wt; U64(SN_WOBJ)=0;
    *(int32_t*)(MEM+SN_WCUR0)=1; *(int32_t*)(MEM+SN_WCUR1)=-1; *(int32_t*)(MEM+SN_WCUR2)=2;
    for(int i=0;i<4;i++){ U32(wt+i*56+4)=0x1000+i; U32(wt+i*56+20)=0x2000+i; U64(wt+i*56+40)=0x0f600000+i*0x400; }
    sn_tick(1,0,1,2,0);
    CHECK(F32(SN_COVER)==1.0f && *(int32_t*)(MEM+SN_PIDX)==1 && F32(SN_INT)==28.0f && F32(SN_AC)==1.0f, "snow: snowfall on (cover 1.0, snow type, intensity 28)");
    CHECK(F32(r+16)==0.55f && F32(r+20)==1.05f && F32(gt+16)==0.2f && HF(capa)==0.25f, "snow: particle tuning level 2");
    { float c1; uint32_t b=0x3eaaaaabu; memcpy(&c1,&b,4); CHECK(HF(capa+4)==c1, "snow: cap pair (0.25, 0.3333)"); }
    float want18=1.0f; uint64_t mark=0x3f7d70a400000000ull;
    CHECK(sn.ground==3 && U32(sm+0x220)==2 && MEM[sm+0x810]==1 && U64(SN_TEXSLOT)==tex && !memcmp(HI+(q-HIB)+4,&mark,8) && !memcmp(HI+(q-HIB)+0x38,&mark,8) && !memcmp(HI+(q-HIB)+0x18,&want18,4), "snow: ground stages 1-3 (mode 2, texture, cover table)");
    CHECK(U32(wt+56+4)==SN_FX1 && U32(wt+56+20)==SN_FX2 && U32(wt+2*56+4)==SN_FX1 && U32(wt+4)==0x1000 && F32(0x0f600400+296)==0.4f && F32(0x0f600400+300)==0.9f && F32(0x0f600800+296)==0.4f, "snow: weather types 1 and 2 get snow FX and pair (0.4, 0.9)");
    sn_tick(1,0,1,3,0);
    CHECK(F32(SN_INT)==40.0f && F32(r+16)==1.1f && F32(0x0f600400+296)==0.6f, "snow: level 3 -> intensity 40, rate 1.1, pair 0.6");
    sn_tick(1,0,0,3,0);
    CHECK(F32(SN_COVER)==-0.01f && *(int32_t*)(MEM+SN_PIDX)==-1 && F32(SN_INT)==0.0f && F32(SN_AC)==0.0f, "snow off: snowfall values back");
    CHECK(F32(r+16)==5.0f && F32(r+20)==6.0f && F32(gt+16)==1.0f && HF(capa)==1.0f && HF(capa+4)==0.77f, "snow off: tuning back");
    CHECK(!memcmp(HI+(q-HIB),g0,0x68) && U64(SN_TEXSLOT)==0 && U32(sm+0x220)==1 && MEM[sm+0x810]==0, "snow off: ground back");
    CHECK(U32(wt+56+4)==0x1001 && U32(wt+56+20)==0x2001 && U32(wt+2*56+4)==0x1002 && F32(0x0f600400+296)==0.0f && F32(0x0f600800+300)==0.0f, "snow off: weather types back");
    /* 26 types as in the game: flakes that are seen and do not bounce, cover re-checks, fuller look */
    { uint64_t t=0x0f700000, rb=HIB+0x4000, R=rb+9*0x110, H=rb+4*0x110;
      static uint8_t e0[26*0x240], r0[26*0x110], look0[0x68];
      memset(&sn,0,sizeof sn);
      U32(SN_PCNT)=26; U64(SN_PTBL)=t;
      for(uint32_t i=0;i<26*0x240;i++) MEM[t+i]=(uint8_t)(i*13+i/0x240);
      for(int i=0;i<26;i++){ U32(t+i*0x240)=0x7000+i; MEM[t+i*0x240+4]=1; }
      U32(t+9*0x240)=SN_H_SNOW; U32(t+4*0x240)=SN_H_HAIL;
      U64(t+9*0x240+0x60)=r; *(uint16_t*)(MEM+t+9*0x240+0x68)=1; F32(r+16)=5.0f; F32(r+20)=6.0f;
      U64(t+9*0x240+0x1f0)=gt; *(uint16_t*)(MEM+t+9*0x240+0x1f8)=1; F32(gt+16)=1.0f;
      U64(t2+24)=rb; U32(t2+8)=26; U32(t2+12)=0x110;
      for(uint32_t i=0;i<26*0x110;i++) HI[rb-HIB+i]=(uint8_t)(i*7+i/0x110);
      *(uint32_t*)(HI+(H-HIB)+0xe4)=0x18; HF(H+0xfc)=0.15f; HF(H+0x100)=0.3f; HF(H+0x104)=0.36f; HF(R+24)=1.0f; HF(R+28)=0.5f;
      { float *l=(float*)look0; for(int i=0;i<26;i++) l[i]=1.0f; l[6]=0.45f; l[3]=482.0f; l[10]=1.168f; l[23]=1.168f; l[12]=l[25]=0.7f; }
      memcpy(MEM+SN_GTPL,look0,0x68); memcpy(HI+(q-HIB),look0,0x68);
      U32(sm+0x218)=0; F32(sm+0x3f0)=5.0f;
      memcpy(e0,MEM+t,sizeof e0); memcpy(r0,HI+(rb-HIB),sizeof r0);
      for(int i=0;i<5;i++) sn_tick(1,0,1,3,0);
      CHECK(!memcmp(MEM+t+9*0x240+8,e0+4*0x240+8,0x30) && U32(t+9*0x240+0x224)==*(uint32_t*)(e0+4*0x240+0x224) && U32(t+9*0x240)==SN_H_SNOW && U64(t+9*0x240+0x60)==r &&
            !memcmp(MEM+t,e0,9*0x240) && !memcmp(MEM+t+10*0x240,e0+10*0x240,16*0x240), "snow: flakes borrow the hail's pictures, only in the snow type's entry");
      CHECK(*(uint32_t*)(HI+(R-HIB)+0xe4)==8 && *(uint32_t*)(HI+(R-HIB))==0xffffffffu && !memcmp(HI+(R-HIB)+0x24,r0+9*0x110+0x24,4) && !memcmp(HI+(R-HIB)+0x40,r0+9*0x110+0x40,4) &&
            !memcmp(HI+(R-HIB)+0x98,r0+4*0x110+0x98,0x4c) && HF(R+24)!=1.0f && !memcmp(HI+(rb-HIB),r0,9*0x110) && !memcmp(HI+(R-HIB)+0x110,r0+10*0x110,16*0x110),
            "snow: flakes do not bounce, own depth and life kept, hail itself untouched");
      { float l[26]; memcpy(l,HI+(q-HIB),0x68); CHECK(l[5]==-0.25f && l[6]>2.66f && l[10]>5.3f && l[12]==0.075f && l[19]==1.0f && l[23]==4.0f && l[25]==0.075f && l[1]==0.0f && l[3]==482.0f, "snow: fuller ground cover"); }
      CHECK(sn.rechecks==2 && F32(sm+0x3f0)==200.0f && !sn.built, "snow: cover not built -> asked for again each second");
      U32(sm+0x218)=1; for(int i=0;i<4;i++) sn_tick(1,0,1,3,0);
      CHECK(sn.built && sn.rechecks==2, "snow: cover built -> no more re-checks");
      sn_tick(1,0,0,3,0);
      CHECK(!memcmp(MEM+t,e0,sizeof e0) && !memcmp(HI+(rb-HIB),r0,sizeof r0) && !memcmp(HI+(q-HIB),look0,0x68), "snow off: flakes, settings and cover back to the byte");
      /* the game made its buffers anew while snow was on: nothing old is written over them */
      sn_tick(1,0,1,3,0); memset(HI+(q-HIB),0x5a,0x68); U64(SN_MGR)=sm+0x1000; U64(sm+0x1000+0x840)=0; U32(sm+0x1000+0x220)=0;
      sn_tick(1,0,1,3,0); sn_tick(1,0,0,3,0);
      CHECK(HI[q-HIB]==0x5a && U32(sm+0x1000+0x220)==0 && sn.ground==0, "snow off: a new SnowManager and look are left alone");
      U64(SN_MGR)=sm;
      /* hail that is not the known one */
      HF(H+0xfc)=0.5f; memset(&sn,0,sizeof sn); sn_tick(1,0,1,3,0);
      CHECK(!memcmp(MEM+t+9*0x240+8,e0+9*0x240+8,0x30) && *(uint32_t*)(HI+(R-HIB))==*(uint32_t*)(r0+9*0x110) && !sn.fl_rec, "snow: hail not as known -> flakes untouched");
      sn_tick(1,0,0,3,0); }
    /* read failure -> nothing written */
    memset(&sn,0,sizeof sn); U64(SN_PTBL)=0x7f0000000000ull; U64(SN_MGR)=0; U64(SN_WTBL)=0; F32(SN_COVER)=-0.01f;
    sn_tick(2,0,1,2,0);
    CHECK(*(int32_t*)(MEM+SN_PIDX)==-1 && sn.ground==0, "snow: game not loaded (bad pointers) -> no type/ground written");
    sn_tick(2,0,0,2,0);
    /* stale override from an earlier run */
    memset(&sn,0,sizeof sn); F32(SN_COVER)=1.0f; F32(SN_INT)=28.0f; *(int32_t*)(MEM+SN_PIDX)=1;
    sn_tick(3,0,0,2,0);
    CHECK(F32(SN_COVER)==-0.01f && F32(SN_INT)==0.0f && *(int32_t*)(MEM+SN_PIDX)==-1, "snow: stale snow from an earlier run cleared when off");
    *(int32_t*)(MEM+SN_WCUR2)=-1; }
  /* config keys */
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_snow=0\nsnow_intensity=9\n",cf); fclose(cf); config_load();
    CHECK(g_snow==0 && g_snow_lv==2, "config: weather_snow=0 read, bad snow_intensity -> 2");
    config_defaults(); CHECK(g_snow==1 && g_snow_lv==3, "config: snow on, level 3 by default"); config_save(); }
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("rain_fix=0\nwater_sun_fix=1\n",cf); fclose(cf); config_load();
    CHECK(!g_rain && g_water, "config: rain_fix / water_sun_fix read"); config_defaults(); CHECK(g_rain && !g_water, "config: rain fix on, water sun fix off by default"); config_save(); }
  /* rain fix, both builds */
  for (int b=2;b<=3;b++) { g_build=b; memset(&rf,0,sizeof rf); memset(&sn,0,sizeof sn); g_snow_live=0; unsigned long T=1000;
    uint64_t tt=0x0fd00000, cc=0x0fd01000, nn=0x0fd02000, dd=0x0fd03000, oo=0x0fd04000, vv=0x0fd05000; memset(MEM+tt,0,0x6000);
#define U32(a) (*(uint32_t*)(MEM+(a)))
#define U64(a) (*(uint64_t*)(MEM+(a)))
#define CL(i) U64(tt+(i)*0x38+0x28)
    U32(RF_BLK)=6; U32(RF_BLK+4)=3; U64(RF_TYPES)=tt; U64(RF_RECS)=cc;
    U32(cc)=0x147a144fu; U32(cc+0x170)=RF_RAIN_CLOUD; U32(cc+0x2e0)=0x6c98f28e;
    uint32_t tm[6]={0,100,100,101,0,555}; uint64_t tc[6]={cc,cc+0x170,cc+0x2e0,cc+0x2e0,cc+0x2e0,cc+0x2e0};
    for(int i=0;i<6;i++){ U32(tt+i*0x38)=11+i; U32(tt+i*0x38+12)=tm[i]; CL(i)=tc[i]; }
    U32(RF_REMAP)=2; *(uint64_t*)(MEM+RF_REMAP+4)=nn; U32(nn)=0xbb898d2du; U32(nn+4)=11; U32(nn+8)=RF_RAIN_NAME; U32(nn+12)=12;
    U64(RF_DICT)=dd; U32(RF_DICT+8)=2; U32(RF_MOD_N)=1; U32(RF_MOD_MAP)=101; U32(RF_MOD_MAP+4)=102;
    for(int i=0;i<2;i++){ U32(dd+i*16)=100+i*2; U64(dd+i*16+8)=oo+i*256; U32(oo+i*256+4)=1; U64(oo+i*256+8)=vv+i*256;
      U32(vv+i*256)= b==3?500:504; *(float*)(MEM+vv+i*256+4)= i?0.4f:1.0f; }
    rain_tick(4,0,1,T); rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0 && !rf.on, "rain: the other build's rain variable: nothing written");
    U32(vv)=U32(vv+256)=RF_RAIN_VAR; U32(cc+0x170)=0x147a144fu; rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0, "rain: RAIN with the wrong clouds: nothing written");
    U32(cc+0x170)=RF_RAIN_CLOUD; g_snow_live=1; *(int32_t*)(MEM+SN_WCUR0)=2; *(int32_t*)(MEM+SN_WCUR1)=0; *(int32_t*)(MEM+SN_WCUR2)=-1;
    rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x2e0 && CL(3)==cc+0x170, "rain: under snow the type in use waits, the others are changed");
    g_snow_live=0; rain_tick(4,0,1,T+=16000);
    CHECK(rf.on && CL(2)==cc+0x170 && CL(3)==cc+0x170 && CL(4)==cc+0x2e0 && CL(5)==cc+0x2e0 && CL(0)==cc, "rain: heavy and light -> the dark RAIN clouds, dry / unknown / overcast untouched");
    CL(2)=cc+0x2e0; rain_tick(4,0,1,T+=5000); CHECK(CL(2)==cc+0x170 && rf.nundo==2, "rain: written again after a save load");
    sn.pid=4; sn.vs[0].ent=tt+3*0x38; sn.vs[0].has_p40=1; sn.vs[0].p40=cc+0x170; CL(3)=0x1234;
    rain_tick(4,0,0,T+=5000); CHECK(CL(2)==cc+0x2e0 && CL(3)==0x1234 && sn.vs[0].p40==cc+0x2e0 && !rf.on, "rain: off puts back, also what snow saved");
    memset(MEM+tt,0,0x6000); U32(RF_BLK)=U32(RF_BLK+4)=0; U64(RF_TYPES)=U64(RF_RECS)=0; *(int32_t*)(MEM+SN_WCUR0)=*(int32_t*)(MEM+SN_WCUR1)=0; memset(&sn,0,sizeof sn); memset(&rf,0,sizeof rf);
    rain_tick(4,0,1,T+=5000); rain_tick(4,0,1,T+=5000); CHECK(!rf.on, "rain: no tables: waits"); memset(&rf,0,sizeof rf); }
  /* max_focus_save: Focus in the story script's records, both builds */
  for(int fb=2;fb<=3;fb++){ int kb=g_build; g_build=fb; unsigned long t=1000; uint64_t q; uint32_t u; int on=1; static uint8_t keep[0x200000]; remove(XP_FOCUS_BK); remove(XP_FOCUS_BK ".old"); memset(&fs_bk,0,sizeof fs_bk);
    #define P64(m,o,v) do{ q=(v); memcpy((m)+(o),&q,8);}while(0)
    #define P32(m,o,v) do{ u=(v); memcpy((m)+(o),&u,4);}while(0)
    #define REC(o,ch,a,b,c) do{ P64(SG,o,0x080012345678ull); P32(SG,(o)+8,ch); P32(SG,(o)+0x1c,a); P32(SG,(o)+0x20,55); P32(SG,(o)+0x28,b); P32(SG,(o)+0x2c,56); P32(SG,(o)+0x34,c); P32(SG,(o)+0x38,57); P32(SG,(o)+0x3c,2); \
      for(int k=0;k<6;k++) P64(SG,(o)+0x48+k*8,SGB+0x5000+k*0x18); }while(0)
    #define LV(o) (*(uint32_t*)(SG+(o)+0x34))
    #define RUN(ms) do{ unsigned long e=t+(ms); for(;t<e;t+=200) focus_tick(9,0,on,t);}while(0)
    #define NEWGAME() memset(&fs,0,sizeof fs)
    #define LU 0xfff0
    #define JA 0x106ab0
    memset(SH,0,sizeof SH); memset(SG,0,sizeof SG); NEWGAME(); RUN(70000); CHECK(fs.said==1, "focus save: story not loaded -> waits");
    P32(MEM,FS_CAP_RVA,8); P64(MEM,FS_CAP_RVA+8,SHB+0x100); P32(SH,0x100+3*16,77); P64(SH,0x100+3*16+8,SHB+0x1000);
    P32(SH,0x1000+0x2b8,FS_STORY); P64(SH,0x1000+0x2c0,SHB+0x2000); P64(SH,0x2000+0x40,SGB+0x5000); P64(SH,0x2000+50160,SGB+0x100000+0x88);
    REC(LU,0x072b3ff4u,0,1,0); REC(JA,0xd058819fu,2,0,1); P32(SG,0x20008,0x072b3ff4u); /* the hash alone is no record */
    memcpy(keep,SG,sizeof SG); on=0; RUN(60000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: off: nothing written");
    on=1; RUN(90000); int d=0; for(unsigned i=0;i<sizeof SG;i++) if(SG[i]!=keep[i]&&!((i>=LU+0x34&&i<LU+0x40)||(i>=JA+0x34&&i<JA+0x40))) d++;
    CHECK(LV(LU)==3 && LV(JA)==3 && !d && fs.top[0] && fs.top[1], "focus save: both 4/4 (a record across a chunk edge too), Strength, Cardio and the rest untouched");
    on=0; RUN(90000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: off while playing -> every byte as before");
    on=1; RUN(90000); on=0; RUN(90000); CHECK(!memcmp(keep,SG,sizeof SG), "focus save: on and off a second time -> as before again");
    on=1; RUN(90000); P32(SG,LU+0x34,1); RUN(90000); CHECK(LV(LU)==3 && fs_bk.lv[0][0]==1, "focus save: another save loaded -> raised, the higher own level kept");
    P32(SG,LU+0x34,0); RUN(90000); CHECK(LV(LU)==3 && fs_bk.lv[0][0]==1, "focus save: a lower one does not replace it");
    on=0; NEWGAME(); memset(&fs_bk,0,sizeof fs_bk); RUN(150000); CHECK(LV(LU)==1 && LV(JA)==1 && *(uint32_t*)(SG+JA+0x38)==57 && *(uint32_t*)(SG+JA+0x3c)==2, "focus save: off at a later game start -> own levels from the file");
    P32(SG,JA+0x34,3); RUN(90000); CHECK(LV(JA)==3, "focus save: a level earned after the undo is left alone");
    NEWGAME(); RUN(150000); CHECK(LV(JA)==1, "focus save: closed without saving -> undone again at the next start");
    NEWGAME(); RUN(480000); { FILE *bf=fopen(XP_FOCUS_BK,"r"); CHECK(!bf && !fs_bk.have[0] && !fs_bk.have[1], "focus save: save has own levels -> undo finished"); if(bf) fclose(bf); }
    P32(SG,JA+0x34,3); NEWGAME(); RUN(150000); CHECK(LV(JA)==3, "focus save: 4/4 earned by playing later is never lowered");
    /* a save that is still loading, and a quick exit */
    memcpy(SG,keep,sizeof SG); remove(XP_FOCUS_BK); memset(&fs_bk,0,sizeof fs_bk); on=1; NEWGAME(); RUN(62000);
    for(int k=0;k<8;k++){ P32(SG,LU+0x20,100+k); P32(SG,JA+0x20,200+k); RUN(15000); }
    CHECK(LV(LU)==0 && LV(JA)==1 && !fs.wrote, "focus save: record still changing (a save loads) -> nothing written");
    RUN(90000); CHECK(LV(LU)==3 && LV(JA)==3, "focus save: calm for 30 s -> written");
    { uint32_t was[9], v[3]={0,0,0}; fs_record(9,fs.at[0],0,was); P32(SG,LU+0x2c,99); CHECK(fs_put(9,0,was,v,t)==1 && LV(LU)==3, "focus save: changed between look and write -> not written"); }
    fs.wrote=t; focus_gone(9,t+42000);
    P32(SG,LU+0x34,1); NEWGAME(); RUN(200000);
    CHECK(on && LV(LU)==3 && !fs.stop, "focus save: quick exit does not require toggling Max Focus on next start");
    memcpy(SG,keep,sizeof SG); remove(XP_FOCUS_BK); memset(&fs_bk,0,sizeof fs_bk);
    memcpy(SG,keep,sizeof SG); mkdir(XP_FOCUS_BK ".tmp",0755); on=1; NEWGAME(); RUN(150000); CHECK(!memcmp(keep,SG,sizeof SG) && fs.stop, "focus save: own level cannot be kept -> nothing changed"); rmdir(XP_FOCUS_BK ".tmp");
    memset(&fs_bk,0,sizeof fs_bk); REC(0x30000,0x072b3ff4u,0,0,0); NEWGAME(); RUN(150000); CHECK(LV(LU)==0 && LV(0x30000)==0 && LV(JA)==3, "focus save: two records for one character -> that one is not written");
    REC(LU,0x072b3ff4u,9,0,0); REC(JA,0xd058819fu,0,0,0); P32(SG,0x30000+8,1); memcpy(keep,SG,sizeof SG); NEWGAME(); RUN(150000); CHECK(!memcmp(keep,SG,0x30000), "focus save: a record that does not fit is not written");
    P32(MEM,FS_CAP_RVA,0); P64(MEM,FS_CAP_RVA+8,0); remove(XP_FOCUS_BK); remove(XP_FOCUS_BK ".old"); memset(&fs_bk,0,sizeof fs_bk); NEWGAME(); g_build=kb; }
  g_focus=1; config_save(); g_focus=0; CHECK(config_load()==0 && g_focus==1, "config: max_focus_save saved and read"); config_defaults(); CHECK(!g_focus, "config: max_focus_save off by default"); config_save();
  /* Leonida's weather fix, both builds; the tables at odd addresses, as the game packs some of its own */
  for (int b=2;b<=3;b++) { g_build=b; memset(&wf,0,sizeof wf); unsigned long T=1000; char SV[]=XP_SAVE_HOME "/1/savedata_prospero/PPSA38500/sdimg_SAVEDATASARC0";
    static uint8_t keepw[0x800]; memcpy(keepw,MEM+WX_TCNT_RVA,0x800); uint8_t keepf[16]; memcpy(keepf,MEM+WF_FLAGS,16); uint8_t keepc[32]; memcpy(keepc,MEM+WF_CLOCK,32);
    uint64_t ss=0x0fd00001, cy=0x0fd01003, fl=0x0fd02005; memset(MEM+0x0fd00000,0,0x6000);
#define I32(a) (*(int32_t*)(MEM+(a)))
#define CLK(d,h,m) ({ int32_t c_[8]={1,d,5,2026,h,m,0,0}; memcpy(MEM+WF_CLOCK,c_,32); })
#define SAVE(t) ({ system("mkdir -p " XP_SAVE_HOME "/1/savedata_prospero/PPSA38500"); FILE*f_=fopen(SV,"w"); fclose(f_); struct timeval tv_[2]={{t,0},{t,0}}; utimes(SV,tv_); })
#define TK() stuck_tick(5,0,1,T+=3000)
    U32(WF_TYPES)=100; I32(WF_TARGET)=I32(WF_PINNED)=-1; I32(WF_HOLD)=0; I32(WF_DAYOFS)=0; U32(WF_DAYOFS+4)=0; *(uint16_t*)(MEM+WF_SETS-8)=50; U64(WF_SETS)=ss; *(uint16_t*)(MEM+WF_SETS+8)=4;
    U32(WF_ACTIVE)=0; U32(WF_ACTIVE+4)=0;
    uint32_t sn_[4]={0x3eac282a,0x6a4fdbc9,0x91f6d955,0x6c51f409}, cn_[4][2]={{1,0xd74c17e3},{0x011cfbc6,0x6f9d6d8a},{0xe402eeea,2},{0xb0f34e0c,3}};
    for(int i=0;i<4;i++){ U32(ss+i*24)=sn_[i]; U64(ss+i*24+8)=cy+i*80; *(uint16_t*)(MEM+ss+i*24+16)=2; for(int j=0;j<2;j++){ U32(cy+i*80+j*40)=cn_[i][j]; U64(cy+i*80+j*40+8)=0x20000; *(uint16_t*)(MEM+cy+i*80+j*40+16)=30; } }
    U32(WF_FLAGS)=16; U64(WF_FLAGS+8)=fl; U32(fl+(0x01612dbb&15)*12)=0x01612dbb; { uint32_t q=0x35c1167e&15; while(U32(fl+q*12)) q=(q+1)&15; U32(fl+q*12)=0x35c1167e; }
    SAVE(1000);
    CLK(1,10,0); stuck_tick(5,0,0,T); CHECK(!wf.on && U32(WF_ACTIVE)==0, "stuck: off: nothing");
    TK(); CHECK(wf.on && wf.s.prev.step==2 && wf.s.prev.want.set==1 && wf.s.prev.want.cycle==1, "stuck: furthest story flag -> spring, second half");
    TK(); CHECK(U32(WF_ACTIVE)==0, "stuck: the clock stands still: waits");
    CLK(1,10,2); TK(); CHECK(U32(WF_ACTIVE)==1 && U32(WF_ACTIVE+4)==1, "stuck: season set after a game minute");
    U32(WF_ACTIVE)=2; U32(WF_ACTIVE+4)=0; CLK(1,10,4); TK(); CLK(1,10,8); TK(); CHECK(U32(WF_ACTIVE)==2, "stuck: a season the game chose later is left alone");
    I32(WF_PINNED)=7; CLK(1,10,10); TK(); CLK(1,10,22); TK(); CHECK(I32(WF_PINNED)==7, "stuck: locked weather without a save is kept (a mission)");
    SAVE(2000); CLK(1,10,24); TK(); CHECK(I32(WF_PINNED)==7, "stuck: right after the save not yet");
    I32(WF_TARGET)=3; CLK(1,10,26); TK(); I32(WF_TARGET)=-1; CLK(1,10,38); TK(); CHECK(I32(WF_PINNED)==7, "stuck: a script changing the weather starts the wait again");
    CLK(1,10,40); TK(); SAVE(3000); CLK(1,10,42); TK(); CLK(1,10,53); TK(); CHECK(I32(WF_PINNED)==-1, "stuck: 10 game minutes after a save the lock is let go");
    I32(WF_PINNED)=9; for(int m=0;m<=25*60;m+=10){ CLK(2+m/1440,(m/60)%24,m%60); TK(); if(m==23*60) CHECK(I32(WF_PINNED)==9, "stuck: 23 game hours: kept"); }
    CHECK(I32(WF_PINNED)==-1, "stuck: let go after a whole game day");
    struct wf_clock now_; CLK(4,1,0); memcpy(&now_,MEM+WF_CLOCK,32); I32(WF_HOLD)=(int32_t)wf_seconds(&now_)+60; TK(); TK(); CHECK(I32(WF_HOLD)!=0, "stuck: timed weather runs its time");
    CLK(4,1,2); TK(); CLK(4,1,4); TK(); CHECK(I32(WF_HOLD)==0, "stuck: timed weather that is over is cleared");
    I32(WF_PINNED)=100; TK(); CHECK(!wf.on && I32(WF_PINNED)==100, "stuck: a value outside the weather table: nothing written"); I32(WF_PINNED)=-1;
    U32(ss)=0x777; U32(WF_ACTIVE)=0; TK(); CLK(4,1,9); TK(); CLK(4,1,12); TK(); CHECK(!wf.on && U32(WF_ACTIVE)==0, "stuck: unknown season table: nothing written");
    memset(MEM+0x0fd00000,0,0x6000); memcpy(MEM+WX_TCNT_RVA,keepw,0x800); memcpy(MEM+WF_FLAGS,keepf,16); memcpy(MEM+WF_CLOCK,keepc,32); memset(&wf,0,sizeof wf); system("rm -rf " XP_SAVE_HOME); }
  g_build=2;
  /* water sun fix */
  { static const uint64_t at[4]={0x1068400010ull,0x1068440000ull-12,0x1068480040ull,0x10a0050000ull}; unsigned long T=0;
#define PLANT(k,a) memcpy(gpu_at(a,32),WS_DEF[k].sig,32)
#define WRUN(ms) for(unsigned long e_=T+(ms);T<e_;T+=200) ws_tick(4,T)
#define WON() ({int n_=0; for(int k=0;k<4;k++) n_+=ws_form(k,gpu_at(at[k]+16,8))==1; n_;})
    remove(XP_WS_MARK_PATH); memset(&ws,0,sizeof ws); g_water=0;
    for(int k=0;k<3;k++) PLANT(k,at[k]);
    WRUN(60000); CHECK(!g_ptw_writes && !ws.tries, "water: off: not even a search");
    g_water=1; WRUN(60000); CHECK(!g_ptw_writes && ws.tries && !ws.done, "water: three of four shaders: nothing written");
    PLANT(3,at[3]); while(!ws.done && T<900000){ ws_tick(4,T); T+=200; }
    CHECK(ws.done && WON()==4 && g_ptw_writes==8 && g_ptw_trail[0]==g_ptw_trail[1]+4, "water: all four patched, second half first");
    CHECK(!access(XP_WS_MARK_PATH,F_OK),"water: noted that shaders may be patched");
    WRUN(61000);
    memcpy(gpu_at(at[2]+16,8),WS_DEF[2].sig+16,8); WRUN(16000); CHECK(WON()==4,"water: a shader the game loaded again is patched again");
    g_water=0; ws_tick(4,T); CHECK(!WON() && !memcmp(gpu_at(at[1],32),WS_DEF[1].sig,32) && g_ptw_trail[1]==g_ptw_trail[0]+4,"water: off puts the game's bytes back at once, first half first");
    for(int i=0;i<20000&&ws.mark;i++){ ws_tick(4,T); T+=200; } CHECK(!ws.mark && access(XP_WS_MARK_PATH,F_OK),"water: off: done after a clean search");
    g_water=1; while(!ws.done){ ws_tick(4,T); T+=200; } memset(&ws,0,sizeof ws); g_water=0;
    ws_tick(4,T); T+=31000; for(int i=0;i<40000&&ws.mark;i++){ ws_tick(4,T); T+=200; } CHECK(!WON() && !ws.mark,"water: ELF restarted with the fix off: cleaned up");
    g_water=1; while(!ws.done){ ws_tick(4,T); T+=200; } config_save();
    ws_tick(5,T); CHECK(g_water && access(XP_WS_MARK_PATH,F_OK),"water: the game went down right after it: stays on"); config_load(); CHECK(g_water,"water: in config.txt too");
    { FILE*f=fopen(XP_WS_MARK_PATH,"w"); fputs("4 2 5\n",f); fclose(f); memset(&ws,0,sizeof ws); ws_tick(4,T); CHECK(g_water && !ws.mark,"water: an old version's mark and a console that went down: stays on"); }
    for(int n=0;n<200;n+=n<30?1:17){ memset(&ws,0,sizeof ws); remove(XP_WS_MARK_PATH); for(int k=0;k<4;k++) PLANT(k,at[k]); g_space=0x1000; g_space_after=-1; g_water=1; T=0; ws_tick(4,T); T=31000; g_space_after=n;
      for(int i=0;i<3000&&g_space&&!ws.done;i++){ ws_tick(4,T); T+=200; } }
    CHECK(1,"water: game closing at any point: nothing read after it");
    g_space=0x1000; g_space_after=-1; remove(XP_WS_MARK_PATH); memset(&ws,0,sizeof ws); memset(GPU,0,sizeof GPU); config_defaults(); config_save(); }
  /* markov waits while snow is on */
  { memset(&wx,0,sizeof wx); memcpy(MEM+0x151bf25, XP_WX_STOCK, 7); g_markov=1; g_snow_live=1;
    wx_tick(5,0,1000); CHECK(wx.pid==0 && !memcmp(MEM+0x151bf25, XP_WX_STOCK, 7), "markov: paused while snow is on (nothing written)");
    g_snow_live=0; wx_tick(5,0,1000); CHECK(wx.pid==5, "markov: runs again when snow is off"); }
  /* weather_lock */
  { FILE *cf=fopen(XP_CONFIG_PATH,"w"); fputs("weather_lock=storm\n",cf); fclose(cf); config_load();
    CHECK(g_wx_lock==WXP_THUNDERSTORM+1, "config: weather_lock=storm read (= thunderstorm)");
    memset(&wx,0,sizeof wx); memcpy(MEM+XP_WX_HOOK_RVA, XP_WX_HOOK, sizeof XP_WX_HOOK); memcpy(MEM+XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof XP_WX_CAVE); g_snow_live=0; g_markov=1;
    *(uint8_t*)(MEM+0xd796d50)=0; *(int32_t*)(MEM+0xd796d68)=-1; *(int32_t*)(MEM+0xd796d4c)=-1; set_cycle(0x1);
    wx_tick(7,0,1000); wx_tick(7,0,32000);
    uint32_t *mb=(uint32_t*)(MEM+XP_WX_MBOX_RVA);
    CHECK(wx.cur==WXP_THUNDERSTORM && mb[1]==WX[WX_STORM].set_h, "weather_lock: Storm requested (mailbox fallback)");
    mb[0]=0; wx_tick(7,0,32000+600000+1000);
    CHECK(wx.cur==WXP_THUNDERSTORM, "weather_lock: still Storm after the interval");
    config_defaults(); config_save(); g_wx_lock=0; }
  /* direct method: weather-type table found -> hold {idx, idx, 0.0} and clear overrides */
  { CHECK(wx_lock_parse(" hurricane\r\n")==12 && wx_lock_parse("thunder")==10 && wx_lock_parse("dark_overcast")==4 &&
          wx_lock_parse("overcast")==3 && wx_lock_parse("Fog")==6 && wx_lock_parse("bogus")==0 && !strcmp(wx_lock_name(12),"hurricane"),
          "weather_lock: all 13 names parsed exactly");
    uint64_t t=0x0fe00000; memset(MEM+t,0,20*56);
    for(int i=0;i<WXP_N;i++) *(uint32_t*)(MEM+t+(uint64_t)(i+3)*56)=WXP[i].hash;   /* types 3..15 */
    *(uint32_t*)(MEM+0xd796a00)=20; *(uint64_t*)(MEM+0xd796a38)=t;
    *(int32_t*)(MEM+0xd796d68)=7; *(int32_t*)(MEM+0xd796d30)=2; *(int32_t*)(MEM+0xd796d4c)=5; *(int32_t*)(MEM+0xd796f98)=1;
    *(uint8_t*)(MEM+0xd796d50)=0; memset(MEM+0xd796d10,0,12);
    memcpy(MEM+XP_WX_HOOK_RVA, XP_WX_STOCK, 7); memset(MEM+XP_WX_CAVE_RVA,0,sizeof XP_WX_CAVE);
    memset(&wx,0,sizeof wx); g_markov=1; g_wx_lock=12; g_snow_live=0;
    wx_tick(9,0,1000);
    CHECK(wx.res==1 && wx.tidx[11]==14 && !memcmp(MEM+XP_WX_HOOK_RVA, XP_WX_STOCK, 7), "direct: table resolved, no mailbox hook");
    CHECK(*(int32_t*)(MEM+0xd796d10)==0, "direct: nothing set before the first 30 s");
    wx_tick(9,0,32000);
    int32_t *c=(int32_t*)(MEM+0xd796d10); float *ff=(float*)(MEM+0xd796d70);
    CHECK(c[0]==14 && c[1]==14 && *(float*)(MEM+0xd796d18)==0.0f, "direct: hurricane held as {14, 14, 0.0}");
    CHECK(*(int32_t*)(MEM+0xd796d68)==-1 && *(int32_t*)(MEM+0xd796d6c)==-1 && ff[0]==0.0f && ff[1]==45.0f &&
          *(int32_t*)(MEM+0xd796d30)==-1 && *(int32_t*)(MEM+0xd796d4c)==-1 && *(int32_t*)(MEM+0xd796f98)==-1 &&
          MEM[0xd796d50]==1, "direct: forced/script/transition weather cleared, override flag 1");
    c[0]=3; c[1]=4; wx_tick(9,0,33000);
    CHECK(c[0]==14 && c[1]==14 && wx.fights==1, "direct: game changes it back -> set again next second");
    g_wx_lock=0; wx.cur=WXP_FOG; wx_tick(9,0,34000);
    CHECK(c[0]==8 && c[1]==8, "direct: Markov Fog -> type 8");
    *(uint32_t*)(MEM+0xd796a00)=0; *(uint64_t*)(MEM+0xd796a38)=0; memset(&wx,0,sizeof wx); }
  /* ---- auto update through Payload Manager (fake manager on port 18084) ---- */
  { const char *js="{\"ok\":true,\"installed\": true,\"slots\":[{\"latest_version\":\"v1.0.5\",\"update_available\" : true,\"updatable\":true}]}";
    char v[32]; pm_str(js,"latest_version",v,sizeof v);
    CHECK(pm_true(js,"installed") && pm_true(js,"update_available") && !pm_true(js,"stale") && !strcmp(v,"v1.0.5"), "update: JSON fields parsed (spaces allowed)");
    CHECK(!pm_true("{\"update_available\":false}","update_available"), "update: false is false");
    CHECK(pm_self_update()==0, "update: no Payload Manager -> nothing happens");
    int ls=socket(AF_INET,SOCK_STREAM,0), one=1; setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in sa={0}; sa.sin_family=AF_INET; sa.sin_port=htons(18084); sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    bind(ls,(struct sockaddr*)&sa,sizeof sa); listen(ls,8);
    pid_t ch=fork();
    if(ch==0){ /* fake Payload Manager: info, status, update, launch; checks the header */
      for(int i=0;i<14;i++){ int c=accept(ls,0,0); if(i==4) js="{\"ok\":true,\"installed\":true,\"slots\":[{\"installed_version\":\"v2.0.10\",\"latest_version\":\"v2.0.10\",\"update_available\":false}]}"; char rq[1024]={0}; read(c,rq,sizeof rq-1); const char *body;
        if(!strstr(rq,"X-PLDMGR-Request: 1")) body="{\"ok\":false,\"error\":\"forbidden\"}";
        else if(!strncmp(rq,"GET /api/v1/info ",17)) body="{\"ok\":true,\"version\":\"0.6.5\",\"api\":1,\"enabled\":true}";
        else if(!strncmp(rq,"GET /api/v1/status?id=viree-vi&refresh=1 ",41)) body=js;
        else if(!strncmp(rq,"POST /api/v1/update?id=viree-vi ",32)) body="{\"ok\":true,\"updated\":true,\"previous_version\":\"v1.0.4\",\"version\":\"v1.0.5\"}";
        else if(!strncmp(rq,"POST /api/v1/launch?id=viree-vi ",32)) body="{\"ok\":true,\"version\":\"v1.0.5\"}";
        else body="{\"ok\":false,\"error\":\"not_found\"}";
        char out[2048]; int n=snprintf(out,sizeof out,"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s",strlen(body),body);
        write(c,out,n); close(c); }
      _exit(0); }
    close(ls);
    CHECK(pm_self_update()==1, "update: info -> status -> update -> launch, new copy started");
    CHECK(pm_newer("v2.0.10","2.0.9")&&!pm_newer("v2.0.9","2.0.10")&&!pm_newer("v2.0.9","2.0.9")&&!pm_newer("v2.0.9","dev")&&!pm_newer("","2.0.9"), "update: which version is newer");
    CHECK(pm_self_update_from("2.0.10")==0, "update: the same version runs: nothing"); g_upd_game=1; CHECK(pm_self_update_from("2.0.9")==0, "update: installed, but the game runs: waits"); g_upd_game=0;
    CHECK(pm_self_update_from("2.0.9")==1, "update: installed already, an older copy runs: the new one is started");
    pm_check(); for(int i=0;i<500&&g_upd_run;i++) poll(0,0,10); CHECK(!g_upd_run&&g_upd_new==pm_newer("2.0.10",XP_VERSION), "update: the check in its own thread"); if(!g_upd_new) kill(ch,9); g_upd_new=0;
    waitpid(ch,0,0); }
  /* ---- radio + web UI ---- */
  { config_defaults(); config_save(); g_radio_mode=1; g_radio_vol=40; config_save(); config_load();
    CHECK(g_radio==1 && g_radio_vol==40 && g_radio_mode==1 && g_web==1, "config: custom_radio / radio_volume / radio_mode / web_ui saved and read");
    config_defaults(); config_save();
    CHECK(cfg_update("weather_lock=hurricane\nradio_volume=55\nbogus=1\nfps=45\nsnow_intensity=;2\n")==3, "web: config keys changed (unknown key ignored)");
    config_load(); CHECK(g_wx_lock==12 && g_radio_vol==55 && g_snow_lv==2, "web: changed config reads back (value sanitized)");
    CHECK(cfg_update("weather_lock=hurricane\n")==0, "web: same value = nothing changed");
    char v[64]; web_q("x=1&folder=Jul%20s%C3%A5nger&name=a+b.mp3","folder",v,sizeof v);
    CHECK(!strcmp(v,"Jul s\xc3\xa5nger"), "web: query value URL-decoded");
    CHECK(web_file_ok("a b.mp3") && web_file_ok("cover.jpg") && !web_file_ok("../x.mp3") && !web_file_ok("a/b.mp3") &&
          !web_file_ok("x.txt") && !web_file_ok(".x.mp3"), "web: only plain music / cover names");
    system("rm -rf /tmp/xp_host_radio");
    CHECK(rd_start("test")==-1, "radio: no music -> not started");
    mkdir("/tmp/xp_host_radio",0777); mkdir("/tmp/xp_host_radio/Jul",0777);
    FILE *mf=fopen("/tmp/xp_host_radio/Jul/a.mp3","w"); fputs("x",mf); fclose(mf);
    CHECK(rd_music()==1, "radio: song in a subfolder counted");
    int ls=socket(AF_INET,SOCK_STREAM,0), one=1; setsockopt(ls,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in sa={0}; sa.sin_family=AF_INET; sa.sin_port=htons(18021); sa.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    bind(ls,(struct sockaddr*)&sa,sizeof sa); listen(ls,2);
    pid_t ch=fork();
    if(ch==0){ int c=accept(ls,0,0); static char b[1<<20]; long t=0; ssize_t r;
      while((r=read(c,b,sizeof b))>0) t+=r;
      FILE *o=fopen("/tmp/xp_host_loader.txt","w"); fprintf(o,"%ld %d",t,b[1]=='E'); fclose(o); _exit(0); }
    close(ls);
    g_radio_vol=70; g_radio_mode=0; g_station=0; /* the usual way, not as a station */
    CHECK(rd_start("test")==0, "radio: player sent to the loader");
    waitpid(ch,0,0);
    long got=0; int elf=0; FILE *lf=fopen("/tmp/xp_host_loader.txt","r"); fscanf(lf,"%ld %d",&got,&elf); fclose(lf);
    CHECK(got==(long)vi_radio_elf_len && got==559144, "radio: the whole vi-radio.elf (559144 bytes) reached the loader");
    char rt[512]={0}; FILE *tf=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(rt,1,sizeof rt-1,tf); fclose(tf);
    CHECK(strstr(rt,"mode=car\n") && strstr(rt,"volume=70\n") && strstr(rt,"autostart=1\n") && strstr(rt,"shuffle=1\n"), "radio: radio.txt written (car, 70, autostart, shuffle)");
    CHECK(!access(XP_RADIO_TV,F_OK) && rdo.own_tv && rdo.t0, "radio: tv.txt there while the player starts (speaker service, not VI-Patch's code in the game)");
    { FILE *lf=fopen("/tmp/xp_host_radio/radio.log","w"); for(int i=0;i<20;i++) fprintf(lf,"line %d\n",i); fclose(lf);
      unsigned long t=rdo.t0; uint32_t sp=rdo.pid; rdo.started=1; radio_tick(sp,0,t+29000); CHECK(!access(XP_RADIO_TV,F_OK), "radio: tv.txt kept for 30 s");
      radio_tick(sp,0,t+30000); CHECK(access(XP_RADIO_TV,F_OK) && !rdo.t0 && !rdo.own_tv, "radio: then radio.log shown and our tv.txt removed");
      FILE *uf=fopen(XP_RADIO_TV,"w"); fclose(uf); rdo.t0=1; rd_report(); CHECK(!access(XP_RADIO_TV,F_OK), "radio: the user's own tv.txt is kept"); remove(XP_RADIO_TV); rdo.t0=0; rdo.started=0;
      int gb=g_build; g_build=3; rd_write_txt(); char r3[512]={0}; FILE *f3=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(r3,1,sizeof r3-1,f3); fclose(f3); g_build=gb;
      CHECK(strstr(r3,"mode=always\n") && !strstr(r3,"mode=car"), "radio: newer build plays everywhere (no vehicle detection in the player)"); rd_write_txt(); }
    /* web server */
    g_running=1; CHECK(web_start()==0, "web: server started");
    #define HTTP(req, out) do{ int c=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in w={0}; w.sin_family=AF_INET; w.sin_port=htons(18095); \
      w.sin_addr.s_addr=htonl(INADDR_LOOPBACK); connect(c,(struct sockaddr*)&w,sizeof w); write(c,req,strlen(req)); \
      int k=0,r; while((r=read(c,out+k,sizeof(out)-1-k))>0) k+=r; out[k]=0; close(c);}while(0)
    static char out[300000];
    HTTP("GET / HTTP/1.1\r\nHost: x\r\n\r\n", out);
    CHECK(strstr(out,"200 OK") && strstr(out,"<!DOCTYPE html>") && strstr(out,"Custom radio"), "web: page served");
    HTTP("GET /icon-180.png HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"image/png") && strstr(out,"\r\n\r\n\x89PNG"), "web: home screen icon served");
    { char pv[256]; xp_log_prev_path(XP_LOG_PATH, pv, sizeof pv); FILE *f=fopen(XP_LOG_PATH,"w"), *g=fopen(pv,"w"); int had=f&&g;
      if(f){ for(int i=0;i<6000;i++) fprintf(f,"line %05d of this run\n",i); fclose(f); } if(g){ fprintf(g,"the old one\n"); fclose(g); }
      HTTP("GET /api/log HTTP/1.1\r\n\r\n", out); size_t few=strlen(out);
      CHECK(had && few<33500 && strstr(out,"line 05999") && !strstr(out,"line 00000") && !strstr(out,"the old one"), "web: the end of the log");
      HTTP("GET /api/log?all=1 HTTP/1.1\r\n\r\n", out);
      CHECK(strlen(out)>120000 && strstr(out,"\r\n\r\n== the run before ==\nthe old one\n\n== this run ==\nline ") && strstr(out,"line 05999"), "web: all of the logs, for the copy button");
      remove(pv); remove(XP_LOG_PATH); }
    HTTP("GET /manifest.json HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"display\":\"standalone\""), "web: manifest served");
    HTTP("GET /api/status HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"songs\":1") && strstr(out,"\"radio_on\":1"), "web: status JSON");
    { uint32_t kp=g_st_pid; int kb=g_build; g_st_pid=0; HTTP("POST /api/car?c=way HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"400") && !g_ad_ask, "web: Auto Drive without a game is refused");
      g_st_pid=5; g_build=3; HTTP("POST /api/car?c=way&type=partner&speed=500 HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"200 OK") && g_ad_ask==1 && g_ad_type==AD_PARTNER && g_ad_kmh==200, "web: Auto Drive: type, speed (at most 200), start");
      HTTP("POST /api/car?c=armour HTTP/1.1\r\n\r\n", out); CHECK(g_va_ask==1, "web: armour"); HTTP("POST /api/car?c=set&type=nope HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"400") && g_ad_type==AD_PARTNER, "web: an unknown type is refused"); HTTP("POST /api/car?c=set&type=aggressive HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"400") && g_ad_type==AD_PARTNER, "web: only the two types");
      { uint32_t k_=g_brakes; HTTP("POST /api/car?c=set&help=110101011100501000 HTTP/1.1\r\n\r\n", out); CHECK(g_brakes==5 && !g_gear, "web: the helps of an app without the gearbox"); HTTP("POST /api/car?c=set&help=1101010111000010001 HTTP/1.1\r\n\r\n", out); CHECK(!g_brakes && g_gear==1, "web: with it"); g_va_ask=0; HTTP("POST /api/car?c=set&help=1101510111000010001341 HTTP/1.1\r\n\r\n", out); CHECK(g_power==5 && g_grip==3 && g_topup==4 && g_max==1 && g_va_ask==1, "web: the car's own, and Max Performance with the armour"); g_power=g_grip=g_topup=g_max=0; g_va_ask=0; HTTP("POST /api/car?c=set&help=11010101110000100002 HTTP/1.1\r\n\r\n", out); CHECK(!g_gear, "web: of a newer app: what this one knows"); HTTP("POST /api/car?c=set&help=11 HTTP/1.1\r\n\r\n", out); g_brakes=k_; for(int i=0;i<HP_N;i++) cfg_set(HP_CFG[i].key,"0"); config_load(); }
      HTTP("GET /api/car?c=stop HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"404") && g_ad_ask==1, "web: only by POST"); g_va_ask=g_ad_ask=0; g_ad_type=0; g_ad_kmh=90; g_st_pid=kp; g_build=kb; }
    { char v[16]; const char *pp="/tmp/xp_host_root/user/appmeta/PPSA38500/param.json", *pm="/tmp/xp_host_root/mnt/sandbox/PPSA38500_001/app0/sce_sys/param.json";
      #define PJ(path,ver) do{ FILE *f=fopen(path,"w"); fprintf(f,"{\n \"masterVersion\": \"01.00\",\n \"contentVersion\" : \"%s\",\n \"titleId\": \"PPSA38500\"}",ver); fclose(f);}while(0)
      system("rm -rf /tmp/xp_host_root; mkdir -p /tmp/xp_host_root/user/appmeta/PPSA38500 /tmp/xp_host_root/mnt/sandbox/PPSA38500_001/app0/sce_sys");
      xp_game_version(2,v); CHECK(!v[0], "game version: no param.json -> empty");
      PJ(pp,"01.002.001"); xp_game_version(2,v); CHECK(!strcmp(v,"01.002.001"), "game version: read in full");
      xp_game_version(3,v); CHECK(!v[0], "game version: file of another build is not shown");
      PJ(pm,"01.003.001"); xp_game_version(3,v); CHECK(!strcmp(v,"01.003.001"), "game version: the mounted game's file");
      xp_game_version(2,v); CHECK(!strcmp(v,"01.002.001"), "game version: the file that fits the build wins");
      PJ(pm,"01.2\",\"x"); xp_game_version(0,v); CHECK(!strcmp(v,"01.002.001"), "game version: bad text skipped");
      strcpy(g_game_ver,"01.002.001"); }
    { int kb=g_build; uint32_t kp=g_st_pid; char want[64];
      for(int v=0;v<=3;v++){ if(v==1) continue; g_build=v; g_st_pid=77; HTTP("GET /api/status HTTP/1.1\r\n\r\n", out);
        snprintf(want,sizeof want,"\"game\":1,\"build\":%d,\"game_version\":\"01.0",v); CHECK(strstr(out,want), v==3?"web: status shows build 3":v==2?"web: status shows build 2":"web: status shows an unknown build"); }
      g_st_pid=0; HTTP("GET /api/status HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"\"game\":0,\"build\":0,"), "web: no game -> no build");
      g_build=kb; g_st_pid=kp; }
    /* what became of each patch */
    { int kb=g_build,km=g_markov,kp3=g_pro_auto; uint32_t kp=g_st_pid; uint8_t kon[XP_GROUP_COUNT]; struct patch_state kps[XP_GROUP_COUNT];
      memcpy(kon,g_on,sizeof kon); memcpy(kps,g_ps,sizeof kps); memset(g_on,0,sizeof g_on); g_markov=1; g_pro_auto=0;
      #define PST(w) ({ config_save(); HTTP("GET /api/patches HTTP/1.1\r\n\r\n", out); strstr(out,w)!=NULL; })
      int si=group_index("skip_intro_logos"), nd=group_index("no_dark_edges"), sk=group_index("sky_and_side_lighting_fix"), as=-1;
      for(uint32_t i=0;i<XP_GROUP_COUNT;i++) if(strstr(XP_GROUPS[i].key,"autosave")) as=i;
      g_on[si]=g_on[nd]=g_on[sk]=1; g_st_pid=0;
      CHECK(PST("\"leonida_weather_fix\":[\"skip\",\"conflict\",\"weather_markov\"]"), "status: Leonida's weather fix rests beside markov"); uint32_t kl=g_wx_lock; g_wx_lock=1; g_markov=0; CHECK(PST("\"leonida_weather_fix\":[\"skip\",\"conflict\",\"weather_lock\"]"), "status: and beside a locked weather"); g_wx_lock=0; CHECK(PST("\"leonida_weather_fix\":[\"wait\",\"\",\"\"]"), "status: and waits for the game without them"); g_markov=1; g_wx_lock=kl;
      CHECK(PST("\"skip_intro_logos\":[\"wait\",\"\",\"\"]") && PST("\"first_person\":[\"off\""), "status: no game -> waiting / off");
      CHECK(PST("\"no_dark_edges\":[\"skip\",\"conflict\",\"sky_and_side_lighting_fix\"]"), "status: conflicts named before the game starts");
      uint32_t hr=0; for(uint32_t l=0;l<XP_GROUPS[as].count;l++) if(XP_GROUPS[as].lines[l].rva>=XP_CAVE_LO&&XP_GROUPS[as].lines[l].rva<XP_CAVE_HI) hr=XP_GROUPS[as].lines[l].rva;
      uint8_t ks[64]; memcpy(ks,MEM+hr,64); memset(MEM+hr,0x5a,64); g_on[as]=1; g_build=2; apply_all(1,0); g_st_pid=77; memcpy(MEM+hr,ks,64);
      CHECK(PST("\"skip_intro_logos\":[\"on\"") && PST("autosave") && PST(":[\"skip\",\"busy\",\"\"]"), "status: applied, skipped (place in use)");
      HTTP("POST /api/config HTTP/1.1\r\nContent-Length: 35\r\n\r\nskip_intro_logos=0\nno_vignette=1\n\n\n", out);
      #undef PST
      #define PST(w) ({ HTTP("GET /api/patches HTTP/1.1\r\n\r\n", out); strstr(out,w)!=NULL; })
      CHECK(g_on[si] && PST("\"skip_intro_logos\":[\"stays\"") && PST("\"no_vignette\":[\"restart\""), "status: changed after the start -> restart the game");
      g_build=0; CHECK(PST("\"no_vignette\":[\"skip\",\"build\""), "status: unknown game version");
      { const char *b=strstr(out,"\r\n\r\n")+4; size_t L=strlen(b); int d=0; for(size_t i=0;i<L;i++) d+=b[i]=='{'?1:b[i]=='}'?-1:0; CHECK(d==0 && b[L-1]=='}' && !strstr(b,",}"), "status: whole JSON"); }
      memcpy(g_on,kon,sizeof kon); memcpy(g_ps,kps,sizeof kps); g_build=kb; g_markov=km; g_pro_auto=kp3; g_st_pid=kp; config_save(); }
    HTTP("POST /api/upload?folder=Jul&name=b%20c.mp3 HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", out);
    struct stat st; CHECK(strstr(out,"200 OK") && !stat("/tmp/xp_host_radio/Jul/b c.mp3",&st) && st.st_size==5, "web: song uploaded into the folder");
    HTTP("POST /api/upload?folder=Jul&name=..%2Fx.mp3 HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello", out);
    CHECK(strstr(out,"400"), "web: path in a name refused");
    HTTP("GET /api/songs HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"\"folder\":\"Jul\",\"name\":\"b c.mp3\""), "web: song list");
    HTTP("POST /api/delete?folder=Jul&name=b%20c.mp3 HTTP/1.1\r\n\r\n", out);
    CHECK(strstr(out,"200 OK") && stat("/tmp/xp_host_radio/Jul/b c.mp3",&st), "web: song deleted");
    HTTP("POST /api/config HTTP/1.1\r\nContent-Length: 19\r\n\r\nweather_lock=sunny\n", out);
    config_load(); CHECK(strstr(out,"200 OK") && g_wx_lock==1, "web: config saved through POST");
    { /* playlists and shuffle */ remove("/tmp/xp_host_radio/folders.txt"); HTTP("GET /api/lists HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"\r\n\r\n[]"), "radio: no playlists before the player has started");
      FILE *lf=fopen("/tmp/xp_host_radio/folders.txt","w"); fputs("4\n0|0|0|Custom\n1|3|1|Jul\n2|12|0|Rock \"n\" Roll\n3|1|0|Jazz\n",lf); fclose(lf);
      HTTP("GET /api/lists HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"[[\"Jul\",3],[\"Rock \\\"n\\\" Roll\",12],[\"Jazz\",1]]"), "radio: the playlists that have songs");
      struct rd_list l[RD_LISTS]; int n=rd_lists(l); rdo.list=0; CHECK(n==3 && rd_list_now(l,n)==0 && l[0].k==1, "radio: the player starts in the first of them"); rdo.list=4; CHECK(rd_list_now(l,n)==2, "radio: the chosen one");
      HTTP("GET /api/status HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"\"playlists\":3,\"playlist\":\"Jazz\",\"list\":2,"), "radio: in the status");
      int pl_=socket(AF_INET,SOCK_DGRAM,0); struct sockaddr_in pa_; rd_addr(&pa_,XP_RADIO_LOCK_PORT); CHECK(!bind(pl_,(struct sockaddr*)&pa_,sizeof pa_) && rd_running(), "radio: a player runs"); rdo.list=0; HTTP("POST /api/radio?c=prevlist HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"200 OK") && rdo.list==4, "radio: the one before the first is the last"); HTTP("POST /api/radio?c=nextlist HTTP/1.1\r\n\r\n", out); CHECK(rdo.list==2, "radio: and round");
      HTTP("POST /api/radio?list=1 HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"200 OK") && rdo.list==3, "radio: by its number"); HTTP("POST /api/radio?list=9 HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"400") && rdo.list==3, "radio: not one that is not there"); close(pl_);
      HTTP("POST /api/radio?c=nextlist HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"400"), "radio: no player: says so"); rdo.list=0; remove("/tmp/xp_host_radio/folders.txt");
      HTTP("POST /api/radio?shuffle=0 HTTP/1.1\r\n\r\n", out); g_shuffle=1; config_load(); CHECK(strstr(out,"200 OK") && !g_shuffle, "radio: shuffle off, saved"); { char rt_[600]={0}; rd_write_txt(); FILE *q=fopen("/tmp/xp_host_radio/radio.txt","r"); fread(rt_,1,sizeof rt_-1,q); fclose(q); CHECK(strstr(rt_,"shuffle=0\n") && !strstr(rt_,"shuffle=1") && !rd_had_shuffle(), "radio: and given to the player"); }
      HTTP("POST /api/radio?shuffle=1 HTTP/1.1\r\n\r\n", out); CHECK(g_shuffle==1, "radio: on again"); rd_write_txt(); }
    HTTP("POST /api/radio?vol=33 HTTP/1.1\r\n\r\n", out);
    config_load(); CHECK(strstr(out,"200 OK") && g_radio_vol==33, "web: radio volume set and saved");
    xp_test_fgng_running=0; fg_look(); CHECK(g_fg_on==0, "FGNG not running -> not with it");
    xp_test_fgng_running=1; fg_look(); CHECK(g_fg_on==1, "ps5-fg-ng.elf running -> with it");
    { int st=group_index("smooth_steering"); const struct xp_line *L=&XP_GROUPS[st].lines[0]; uint8_t keep[600];
      memcpy(keep,MEM+L->rva,L->len); memset(MEM+L->rva,0,L->len); g_on[st]=1; xp_test_fgng_running=1; fg_look(); apply_all(1,0);
      CHECK(!memcmp(MEM+L->rva,L->data,L->len), "with FGNG: our cave patch written by us (no hand-over)");
      memset(MEM+L->rva,0x5a,L->len); apply_all(1,0);
      CHECK(all_byte(MEM+L->rva,L->len,0x5a), "with FGNG: a cave FGNG holds is skipped, not written over");
      memcpy(MEM+L->rva,keep,L->len); xp_test_fgng_running=0; fg_look(); }
    system("rm -rf /tmp/xp_host_fgdir; mkdir -p /tmp/xp_host_fgdir/state");
    { FILE *c=fopen("/tmp/xp_host_fgdir/state/console.txt","w"); fprintf(c,"pro\n"); fclose(c);
      xp_test_direct_mem=1ll<<30; CHECK(xp_is_pro()==1, "Pro from FGNG's console.txt before a game runs"); xp_test_direct_mem=12438ll<<20; }
    xp_test_direct_mem=13654ll<<20; CHECK(xp_is_pro()==1, "PS5 Pro told apart (13654 MiB)");
    xp_test_direct_mem=12438ll<<20; CHECK(xp_is_pro()==0, "base PS5 told apart (12438 MiB)");
    { int sk=group_index("pssr_sky_flash_fix_ps5_pro"); const struct xp_line *L=&XP_GROUPS[sk].lines[0];
      memset(MEM+L->rva,0,L->len); g_on[sk]=0; g_pro_auto=1; xp_test_direct_mem=12438ll<<20; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)!=0, "pro_auto: base PS5 -> PSSR sky flash fix not applied");
      xp_test_direct_mem=13654ll<<20; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)==0, "pro_auto: PS5 Pro -> PSSR sky flash fix applied");
      memset(MEM+L->rva,0,L->len); g_pro_auto=0; apply_all(1,0);
      CHECK(memcmp(MEM+L->rva,L->data,L->len)!=0, "pro_auto=0: not applied on a Pro"); g_pro_auto=1; xp_test_direct_mem=12438ll<<20; }
    { /* the hand-over to FGNG */
      #define RDF(p) ({ static char rb[65536]; memset(rb,0,sizeof rb); FILE *rf=fopen(p,"r"); if(rf){ fread(rb,1,sizeof rb-1,rf); fclose(rf);} rb; })
      #define PUT(p,t) do { FILE *pf=fopen(p,"w"); fputs(t,pf); fclose(pf); } while(0)
      system("rm -rf " XP_FG_DIR " " XP_FG_XML_DIR " " XP_PARAM_ROOT "/user/appmeta; mkdir -p " XP_FG_DIR "/state " XP_FG_XML_DIR " " XP_PARAM_ROOT "/user/appmeta/" XP_TITLE);
      struct stat xs; config_defaults(); g_fg_hide=0; PUT(XP_FG_XML_OLD,"<Patch/>\n");
      xp_test_fgng_running=0; fg_look(); PUT(XP_FG_XML,"x"); CHECK(fg_hand()==0 && stat(XP_FG_XML,&xs) && stat(XP_FG_XML_OLD,&xs), "hand-over: without FGNG no file (old ones removed)");
      xp_test_fgng_running=1; fg_look(); CHECK(fg_hand()>5 && !stat(XP_FG_XML,&xs) && strstr(RDF(XP_FG_XML),"AppVer=\"01.003.001\"") && strstr(RDF(XP_FG_XML),"AppVer=\"01.002.001\""), "hand-over: game version not known: both updates' patches are there all the same");
      PUT(XP_PARAM_ROOT "/user/appmeta/" XP_TITLE "/param.json","{\"contentVersion\": \"01.002.002\"}"); PUT(XP_FG_SET,"mode=2\nxml_patches=0\nfov=1\n");
      int hn=fg_hand(); char *x=RDF(XP_FG_XML); CHECK(hn==12 && strstr(x,"<ID>PPSA38500</ID>") && strstr(x,"Close game fix") && strstr(x,"Address=\"0x069743b2\" Value=\"01\"") && strstr(x,"</Patch>") && !strstr(x,"Mandy"), "hand-over: the 12 default patches");
      { int all=0, named=0; for(char *m=x;(m=strstr(m,"<Metadata "));m++) { char *e=strchr(m,'>'), *v=strstr(m,"AppVer=\"01.00"); all++; named += v && v<e; } CHECK(all>20 && named==all, "hand-over: every patch names its game update (FGNG 1.0.2 takes no other)"); }
      CHECK(!strcmp(RDF(XP_FG_SET),"mode=2\nxml_patches=1\nfov=1\n"), "hand-over: FGNG's xml_patches 0 -> 1, the rest of its settings kept");
      system("cp " XP_FG_XML " /tmp/xp_host_hand.xml");
      PUT(XP_FG_SET,"xml_patches=2\n"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"xml_patches=2\n"), "hand-over: xml_patches=2 kept");
      PUT(XP_FG_SET,"mode=1"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"mode=1\nxml_patches=1\n"), "hand-over: the setting added when it is not there");
      { remove(XP_FG_MODE_DONE); PUT(XP_FG_SET,"#mode=1\n mode = 1\nmode_now=1\nfov=1\n");
        CHECK(fg_mode_back()==1 && !strcmp(RDF(XP_FG_SET),"#mode=1\nmode=0\nmode_now=1\nfov=1\n"), "fg: our old 40 to 120 set back, the rest kept");
        PUT(XP_FG_SET,"mode=1\n"); CHECK(fg_mode_back()==0 && !strcmp(RDF(XP_FG_SET),"mode=1\n"), "fg: only once: the player's own later choice stays"); remove(XP_FG_MODE_DONE); }
      { /* fgng_hidden */ remove(XP_FG_HID); PUT(XP_FG_SET,"web_qr=1\n"); CHECK(!fg_hide() && !strcmp(RDF(XP_FG_SET),"web_qr=1\n"), "fg hidden: off: its settings are its own"); g_fg_hide=1; PUT(XP_FG_SET,"#web_qr=1\n web_qr = 1\nmode=0\nweb_qr_panel=1"); CHECK(fg_hide()==1 && !strcmp(RDF(XP_FG_SET),"#web_qr=1\nweb_qr=0\nmode=0\nweb_qr_panel=1\ngame_menu=0\n"), "fg hidden: no QR code, no tabs, the rest kept"); CHECK(fg_hide()==0, "fg hidden: once");
        PUT(XP_FG_SET,"web_qr=0\ngame_menu=1\nxml_patches=1\n"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"web_qr=0\ngame_menu=0\nxml_patches=1\n"), "fg hidden: seen to before every game"); g_fg_hide=0; CHECK(fg_hide()==1 && !strcmp(RDF(XP_FG_SET),"web_qr=1\ngame_menu=1\nxml_patches=1\n") && !fg_hide(), "fg hidden: off again: back, once"); g_fg_hide=1; remove(XP_FG_SET); CHECK(fg_hide()==-1, "fg hidden: no settings yet"); g_fg_hide=0; config_save(); g_fg_hide=1; config_load(); CHECK(!g_fg_hide, "fg hidden: kept in config.txt"); g_fg_hide=0; }
      PUT(XP_FG_SET,"xml_patches=0\n"); PUT(XP_FG_XML_DIR "/mine.xml","<Patch/>"); fg_hand(); CHECK(!strcmp(RDF(XP_FG_SET),"xml_patches=0\n"), "hand-over: the player's own XML files are not switched on"); remove(XP_FG_XML_DIR "/mine.xml");
      PUT(XP_PARAM_ROOT "/user/appmeta/" XP_TITLE "/param.json","{\"contentVersion\": \"01.003.001\"}"); fg_hand(); x=RDF(XP_FG_XML); { char *old=strstr(x,"AppVer=\"01.002.001\""); CHECK(old && strstr(old,"0x069743b2"), "hand-over: the older update's part has its own addresses"); while(old>x && *old!='<') old--; *old=0; } CHECK(!strstr(x,"01.002.001") && strstr(x,"Skip intro logos"), "hand-over: the newer update's part stands alone");
      CHECK(strstr(x,"Smooth") && !strstr(x,"0x068892d0") && !strstr(x,"0x04e84d03") && !strstr(x,"0x06fc8b1a") && strstr(x,"0x087f26a4"), "hand-over: the late patches are not given to FGNG, the region patch is");
      CHECK(strstr(x,"Address=\"0x068885d2\" Value=\"01\"") && !strstr(x,"0x069743b2"), "hand-over: the newer build's own addresses, none of the older one's");
      system("rm -rf " XP_PARAM_ROOT "/user/appmeta"); xp_test_fgng_running=0; fg_look(); fg_hand(); config_defaults(); config_save(); }
    { FILE *l=fopen("/tmp/xp_host_rot.log","w"); fprintf(l,"a\nb\nlast line before the crash\n"); fclose(l);
      char tl[XP_LOG_TAIL_LINES][256], sm[300]; int nt=0; int r=xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm);
      struct stat rs; CHECK(r==0 && nt==3 && !strcmp(tl[2],"last line before the crash") && strstr(sm,"NOT end cleanly") && !stat("/tmp/xp_host_rot-prev.log",&rs) && stat("/tmp/xp_host_rot.log",&rs)!=0, "log: last run without end line -> kept as -prev.log, its last lines carried over");
      l=fopen("/tmp/xp_host_rot.log","w"); fprintf(l,"x\n%s\n",XP_LOG_END); fclose(l);
      r=xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm); CHECK(r==1 && nt==0 && strstr(sm,"ended cleanly"), "log: clean end seen");
      CHECK(xp_log_rotate("/tmp/xp_host_rot.log",tl,&nt,sm,sizeof sm)==-1, "log: no earlier log"); }
    { FILE *b=fopen(XP_FG_BB,"w"); fprintf(b,"1 ms 2026-12-21 10:00:00 old line\n"); fclose(b); g_fg_bb_off=-1; fg_bb_tick();
      b=fopen(XP_FG_BB,"a"); fprintf(b,"596574 ms 2026-12-21 10:41:00 launch: stopped; console PS5 Pro\n"); fclose(b);
      fflush(stdout); int fd=dup(1); FILE *cap=freopen("/tmp/xp_host_bbout.txt","w",stdout); fg_bb_tick(); fflush(stdout); dup2(fd,1); close(fd); (void)cap; stdout=fdopen(1,"w");
      char ob[512]={0}; FILE *o=fopen("/tmp/xp_host_bbout.txt","r"); fread(ob,1,sizeof ob-1,o); fclose(o);
      CHECK(strstr(ob,"[FGNG] launch: stopped; console PS5 Pro") && !strstr(ob,"old line") && !strstr(ob," ms 2026"), "log: FGNG's new black box lines mirrored (head cut, old lines not)"); }
    CHECK(fg_left_pid("launch ended: code 11, pid 241, hooked 0, Auto-Launch is Off: FGNG is off for this start only, and Auto-Launch is On again for the next start")==241, "FGNG: a start it leaves alone is seen in its log");
    CHECK(!fg_left_pid("launch ended: code 0, pid 241, hooked 1, ok") && !fg_left_pid("launch ended: code 11, pid 241, hooked 0, ps5-mvfg runs") && !fg_left_pid("launch ended: code 7, pid 241, hooked 0, x") && !fg_left_pid("launch: stopped"), "FGNG: every other start keeps the 45 s wait");
    unlink(XP_TILE_OK); CHECK(tile_setup(0)==1 && !access(XP_TILE_OK,F_OK), "tile: noted once the PS5 took it"); unlink(XP_TILE_OK);
    CHECK(tile_setup(0)==1, "tile: Media tab tile would be registered (param.json + icon0.png)");
    HTTP("GET /nope HTTP/1.1\r\n\r\n", out); CHECK(strstr(out,"404"), "web: unknown path 404");

    fails+=station_tests();
    config_defaults(); config_save(); system("rm -rf /tmp/xp_host_radio /tmp/xp_host_loader.txt"); }
  { /* game build detection and the newer build's table */
    uint8_t keep[4*1024]; memset(keep,0,sizeof keep);
    memset(MEM+0x04477f50u,0,16); memset(MEM+0x062e6fb5u,0,sizeof XP_SITE);
    CHECK(xp_build_detect(1,0)==0, "build: no known code -> not known (nothing written)");
    memcpy(MEM+0x061f5ad5u, XP_SITE, sizeof XP_SITE);
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memcpy(MEM+XP_SIG3[i].rva, XP_SIG3[i].b, 16);
    CHECK(xp_build_detect(1,0)==3, "build: newer update detected");
    MEM[0x061f5ad5u+14]=0x03; CHECK(xp_build_detect(1,0)==3, "build: newer update detected with the PSSR fix in");
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memset(MEM+XP_SIG3[i].rva, 0, 16);
    memset(MEM+0x061f5ad5u,0,sizeof XP_SITE);
    memcpy(MEM+0x062e6fb5u, XP_SITE, sizeof XP_SITE); CHECK(xp_build_detect(1,0)==2, "build: older build detected (PSSR site)");
    memset(MEM+0x062e6fb5u,0,sizeof XP_SITE); memcpy(MEM+0x04477f50u, XP_SIG2_PATCH, 16);
    CHECK(xp_build_detect(1,0)==2, "build: older build detected (Skip intro place, patched)");
    for (unsigned i=0;i<sizeof XP_SIG3/sizeof XP_SIG3[0];i++) memcpy(MEM+XP_SIG3[i].rva, XP_SIG3[i].b, 16);
    memset(MEM+0x062e6fb5u,0,sizeof XP_SITE); memset(MEM+0x04477f50u,0,16);
    g_build=3;
    for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0;
    int cg=group_index("close_game_fix"), as=group_index("autosave_every_5_minutes"), ss=group_index("smooth_steering"), fp=group_index("first_person");
    const struct xp3_group *g3=xp3_find("close_game_fix"); const struct xp3_group *s3=xp3_find("smooth_steering");
    MEM[g3->lines[0].rva]=g3->lines[0].orig[0]; memcpy(MEM+s3->lines[1].rva, s3->lines[1].orig, s3->lines[1].len);
    int npc=group_index("no_clothing_nearby_npcs");
    g_on[npc]=1;
    g_on[cg]=g_on[as]=g_on[ss]=g_on[fp]=1;
    uint8_t as_keep[8]; memcpy(as_keep, MEM+XP_GROUPS[as].lines[1].rva, 8);
    apply_all(1,0);
    CHECK(MEM[g3->lines[0].rva]==g3->lines[0].patch[0], "newer build: close game fix written at its own place");
    CHECK(!memcmp(MEM+s3->lines[0].rva, s3->lines[0].patch, s3->lines[0].len) && !memcmp(MEM+s3->lines[1].rva, s3->lines[1].patch, 5), "newer build: smooth steering cave + hook written");
    CHECK(!memcmp(MEM+XP_GROUPS[as].lines[1].rva, as_keep, 8) && MEM[xp3_find("autosave_every_5_minutes")->lines[0].rva]==0, "newer build: autosave without the expected code -> nothing written, also not at the older build's place");
    CHECK(g_ps[npc].st==PS_SKIP, "003 NPCs: unexpected hook skipped");
    for (int i=0;i<XP_GROUP_COUNT;i++) CHECK(xp3_find(XP_GROUPS[i].key)!=NULL, XP_GROUPS[i].key);
    {
        const struct xp3_group *ng=xp3_find("no_clothing_nearby_npcs");
        const struct xp3_line *c=ng->lines, *h=c+1;
        memcpy(MEM+h->rva,h->orig,5);
        memset(MEM+c->rva,0,c->len);
        MEM[0xdba3240]=1;
        CHECK(!apply_group3(1,0,ng) && !memcmp(MEM+h->rva,h->orig,5), "003 NPCs: occupied list skipped");
        memset(MEM+0xdba3240,0,0xa8);
        MEM[c->rva+0x2c0]=1;
        CHECK(!apply_group3(1,0,ng) && !memcmp(MEM+h->rva,h->orig,5), "003 NPCs: FGNG conflict skipped");
        MEM[c->rva+0x2c0]=0;
        CHECK(apply_group3(1,0,ng)==1 && !memcmp(MEM+h->rva,h->patch,5), "003 NPCs: install");
        MEM[0xdba3240]=2;
        CHECK(apply_group3(1,0,ng)==2 && MEM[0xdba3240]==2, "003 NPCs: preserve active list");
        MEM[0xdba3240]=0;
        memcpy(MEM+h->rva,h->orig,5);
        memset(MEM+c->rva,0x55,c->len);
        const struct xp3_line *fgc=npc_fg.lines;
        for(unsigned i=0;i+1<npc_fg.count;i++) memset(MEM+fgc[i].rva,0,fgc[i].len);
        MEM[0x08ec9c00]=0x42;
        for(unsigned j=0;j+1<npc_fg.count;j++) {
            CHECK(fgc[j].rva>=0x08ecac00 && fgc[j].rva+fgc[j].len<=0x08ecc000, "NPCs keep out of FGNG launch and menu space");
            MEM[fgc[j].rva]=0x77;
            CHECK(!apply_group3(1,0,&npc_fg) && !memcmp(MEM+h->rva,h->orig,5), "NPCs skip occupied block before installing hook");
            MEM[fgc[j].rva]=0;
        }
        MEM[fgc[1].rva]=1;
        CHECK(!apply_group3(1,0,&npc_fg) && !MEM[fgc->rva] && !memcmp(MEM+h->rva,h->orig,5), "NPC split: second region busy leaves first and hook intact");
        MEM[fgc[1].rva]=0;
        MEM[fgc->rva]=1;
        CHECK(!apply_group3(1,0,&npc_fg) && !memcmp(MEM+h->rva,h->orig,5), "NPC split: occupied entry skipped");
        MEM[fgc->rva]=0;
        g_fg_on=1;
        g_ps[npc].st=PS_SKIP; g_ps[npc].why="later";
        apply_late(1,0);
        CHECK(xp3_late(ng->key) && g_ps[npc].st==PS_ON && !memcmp(MEM+h->rva,fgc[npc_fg.count-1].patch,5) && MEM[c->rva]==0x55 && MEM[0x08ec9c00]==0x42, "NPC split: delayed installation preserves FGNG");
        MEM[0x08ec9c00]=0;
        g_fg_on=0;
        for(unsigned i=0;i<npc_fg.count;i++) memcpy(MEM+fgc[i].rva,fgc[i].orig,fgc[i].len);
        memset(MEM+c->rva,0,c->len);
        g_on[npc]=0;
    }
    CHECK(SN_COVER==0x0d6b29c8u && SN_PTBL==0x0d347600u && SN_WCNT==WX_TCNT_RVA && SN_WTBL==WX_TTBL_RVA && SN_WCUR0==WX_TCUR_RVA, "newer build: snow addresses switched, agree with the weather block");
    { __auto_type fw=xp3_find("full_weather_fix_181_days"); CHECK(fw->count==3 && fw->lines[2].rva==0x0529beb0u, "newer build: full weather fix has the forecast skip"); }
    const struct xp3_group *f3=xp3_find("first_person");
    CHECK(!memcmp(MEM+f3->lines[1].rva, keep, f3->lines[1].len) || MEM[f3->lines[1].rva]==0, "newer build: hook site not holding the expected code -> nothing written");
    CHECK(WX_TCUR_RVA==0x0d6b2750u, "newer build: weather addresses switched");
    CHECK(WX_CLOCK_RVA==0x0dc08a20u, "newer build: game clock address switched");
    { const char *ks[]={"remove_regional_censorship","full_weather_fix_181_days","no_clothing","mandy_replaces_lucia","max_criminal_profile","autosave_every_5_minutes"};
      g_markov=0; g_wx_lock=0; for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0;
      for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); g_on[group_index(ks[q])]=1;
        for (uint32_t j=0;j<k->count;j++) memcpy(MEM+k->lines[j].rva,k->lines[j].orig,k->lines[j].len); }
      int na=apply_all(1,0), ok=1;
      for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) ok&=!memcmp(MEM+k->lines[j].rva,k->lines[j].patch,k->lines[j].len); }
      { /* those that wait 45 s: the region patch is not one of them */
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) memcpy(MEM+k->lines[j].rva,k->lines[j].orig,k->lines[j].len); }
        g_late_hold=1; int n1=apply_all(1,0), c1=1, c2=1; g_late_hold=0;
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) c1&=!memcmp(MEM+k->lines[j].rva,xp3_late(ks[q])?k->lines[j].orig:k->lines[j].patch,k->lines[j].len); }
        CHECK(n1==4 && g_late_n==2 && c1 && g_ps[group_index("autosave_every_5_minutes")].st==PS_SKIP, "late patches: untouched at the start, the others in");
        int n2=apply_late(1,0);
        for (int q=0;q<6;q++) { const struct xp3_group *k=xp3_find(ks[q]); for (uint32_t j=0;j<k->count;j++) c2&=!memcmp(MEM+k->lines[j].rva,k->lines[j].patch,k->lines[j].len); }
        CHECK(n2==2 && !g_late_n && c2 && g_ps[group_index("autosave_every_5_minutes")].st==PS_ON && apply_late(1,0)==0, "late patches: in 45 s later, once"); }
      CHECK(na==6 && ok, "newer build: censorship, full weather fix, No clothing 2.2, Mandy 1.1, criminal profile and autosave written together"); }
    { const struct xp3_group *k3=xp3_find("sky_and_side_lighting_fix"); int sk=group_index("sky_and_side_lighting_fix"), ok=1;
      for (uint32_t j=0;j<k3->count;j++) memcpy(MEM+k3->lines[j].rva,k3->lines[j].orig,k3->lines[j].len);
      for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0; g_on[sk]=1; apply_all(1,0);
      for (uint32_t j=0;j<k3->count;j++) ok&=!memcmp(MEM+k3->lines[j].rva,k3->lines[j].patch,k3->lines[j].len);
      CHECK(ok, "newer build: sky and side-lighting fix written"); }
    g_build=0; for (uint32_t i=0;i<XP_GROUP_COUNT;i++) g_on[i]=0; config_defaults();
  }
  { g_build=3; uint8_t kp[8], kb[0x20]; memcpy(kp,MEM+0x0c282b30u,8); memcpy(kb,MEM+0x5000178u,0x20);
    *(uint64_t*)(MEM+0x0c282b30u)=0x5000000; int32_t *q=(int32_t*)(MEM+0x500017cu); q[0]=70; q[3]=80; q[5]=0x100; q[6]=2;
    relation_tick(5,0,1000); CHECK(rl.score==-1, "relationship log: waits for the game to load");
    relation_tick(5,0,70000); CHECK(rl.score==70 && rl.top==80 && rl.state==0x100 && q[0]==70, "relationship log: score, ceiling and lock read, nothing written");
    memcpy(MEM+0x0c282b30u,kp,8); memcpy(MEM+0x5000178u,kb,0x20); g_build=0; }
  { /* Max Focus in play (focus_meter.h) */
    g_build=3; unsigned long t=1000; int on=1, top[2]={0,0}; static uint8_t kc[0x400], k1[16], k2[16], k3[16], k4[16], ks[32], ko[0x3000], kt[8];
    const uint32_t S1=FM_BACK1-7u, S2=FM_BACK2-7u, OB=0x05000000u, ST=OB+0x100u, AR=OB+0x200u, PT=OB+0x400u, EN=OB+0x500u, STR=0x200, DF=OB+0xa00u, LS=OB+0xb00u, TH=OB+0xc00u, AT=OB+0x1000u;
    memcpy(kc,MEM+FM_CAVE,sizeof kc); memcpy(k1,MEM+S1,16); memcpy(k2,MEM+S2,16); memcpy(k3,MEM+FM_SITE,16); memcpy(k4,MEM+FM_RELCAVE,16); memcpy(ks,MEM+FM_METER,32); memcpy(ko,MEM+OB,sizeof ko); memcpy(kt,MEM+FM_CHARTAB,8);
    memset(MEM+FM_CAVE,0,sizeof kc); memcpy(MEM+S1,FM_HOOK_OLD,7); memcpy(MEM+S2,FM_HOOK_OLD,7); for(unsigned i=0;i<4;i++) memcpy(MEM+FM_LOOK[i].at,FM_LOOK[i].is,12);
    memcpy(MEM+FM_SITE,"\xe8\x30\x54\x43\xfd",5); remove(XP_FOCUS_ATTR); memset(MEM+OB,0,sizeof ko);
    #define FENC(o,k,v,r,s) do{ uint32_t kk=fm_ror(k,r),vv; float ff=(v); memcpy(&vv,&ff,4); *(uint32_t*)(MEM+AR+(o)+4)=(k); *(uint32_t*)(MEM+AR+(o))=fm_ror(fm_ror(~vv,16),(kk&15)+(s))^kk; }while(0)
    #define METER(c,v) do{ FENC(4,0x9e3779b9u,v,18,2); FENC(0xc,0x12345677u,c,18,3); FENC(0x14,0x31415927u,c,17,4); FENC(0x1c,0x27182818u,1.f,17,5); while(fm_nolimit((uint32_t*)(MEM+AR))) MEM[AR+0x3e]++; \
      *(uint32_t*)(MEM+ST+4)=1; *(uint64_t*)(MEM+ST+8)=AR; *(uint64_t*)(MEM+ST+0x10)=OB; *(uint64_t*)(MEM+OB)=FM_FCLASS; *(float*)(MEM+ST+0x44)=(c); *(float*)(MEM+ST+0x48)=(c); *(float*)(MEM+ST+0x50)=(v); *(uint64_t*)(MEM+FM_METER)=ST; }while(0)
    static const uint8_t AN[5]={33,3,27,28,35};
    #define AO(w,k) (AT+(w)*0x400u+(k)*0x80u)
    #define PT_(w,k) (*(uint32_t*)(MEM+AO(w,k)+0x2c))
    *(uint64_t*)(MEM+FM_CHARTAB)=PT; *(uint64_t*)(MEM+PT)=EN; *(uint32_t*)(MEM+PT+8)=STR; *(uint64_t*)(MEM+LS+8)=TH; *(uint16_t*)(MEM+LS+0x10)=101; for(int i=0;i<101;i++) ((uint32_t*)(MEM+TH))[i]=(uint32_t)i;
    for(int k=0;k<5;k++){ *(uint64_t*)(MEM+DF+k*0x20+0x10)=LS; *(uint32_t*)(MEM+DF+k*0x20+0x18)=AN[k]; }
    #define CHARS(p0,p1) do{ for(uint32_t w=0;w<2;w++){ *(uint64_t*)(MEM+EN+w*STR+8)=1; for(uint32_t k=0;k<5;k++){ *(uint64_t*)(MEM+EN+w*STR+0x30+8*AN[k])=AO(w,k); *(uint64_t*)(MEM+AO(w,k)+0x10)=DF+k*0x20; *(uint32_t*)(MEM+AO(w,k)+0x28)=100; PT_(w,k)=k?7+k:w?(p1):(p0); } } }while(0)
    /* the game passing our place: what asm/focus.s does (tests/emulate_focus.py runs that) */
    #define CALLED() (*(uint32_t*)(MEM+FM_SITE+1)==FM_CAVE-(FM_SITE+5u))
    unsigned seen=0; int deaf=0;
    #define GAME() do{ uint32_t *q=(uint32_t*)(MEM+FM_ASK); if(CALLED()&&*q){ seen|=*q; if(!deaf) for(int w=0;w<2;w++) if(*q&(16u<<w)) PT_(w,0)=q[2+w]; *q=0; q[1]=1; } }while(0)
    #define FRUN(ms) do{ unsigned long e=t+(ms); for(;t<e;t+=200) fm_tick(77,0,on,top,t);}while(0)
    #define PLAY(ms) do{ unsigned long e=t+(ms); for(;t<e;t+=200){ fm_tick(77,0,on,top,t); GAME(); } }while(0)
    CHARS(53,75); METER(15.f,5.f); static uint8_t own[0x400]; memcpy(own,MEM+OB,sizeof own);
    memset(&fm,0,sizeof fm); memset(&fm_bk,0,sizeof fm_bk); on=0; PLAY(70000); CHECK(!memcmp(MEM+S1,FM_HOOK_OLD,7) && !MEM[FM_CAVE], "max focus: off: nothing in the game");
    on=1; PLAY(5000); CHECK(!memcmp(MEM+FM_CAVE,FM_CODE,sizeof FM_CODE) && MEM[S1]==0xe9 && *(uint32_t*)(MEM+S1+1)==FM_CAVE+0x1c0u-(S1+5u) && *(uint32_t*)(MEM+S2+1)==FM_CAVE+0x1d0u-(S2+5u), "max focus: on: code in, both meter places lead to it");
    CHECK(!seen && PT_(0,0)==53, "max focus: nothing asked before the story's data is at 4/4");
    METER(15.f,5.f); top[1]=1; FRUN(1200); CHECK(CALLED() && *(uint32_t*)(MEM+FM_ASK)==2, "max focus: Lucia's level asked for first");
    GAME(); FRUN(1400); CHECK(!CALLED() && !memcmp(MEM+FM_SITE,"\xe8\x30\x54\x43\xfd",5) && fm.phase==2, "max focus: call done: the game's own code back");
    seen=0; PLAY(11200); CHECK(seen==8 && PT_(0,0)==53, "max focus: then the statistic"); PLAY(6000);
    CHECK(seen==(8|48) && PT_(0,0)==100 && PT_(1,0)==100, "max focus: then attribute 33 of both to its limit, 100");
    { int same=1; for(int w=0;w<2;w++) for(int k=1;k<5;k++) same&=PT_(w,k)==7u+k; CHECK(same, "max focus: what is left, regeneration, #28 and shooting are not touched"); }
    CHECK(!memcmp(own,MEM+OB,0x100) && !memcmp(own+0x200,MEM+AR,0x44), "max focus: the meter itself is never written");
    { char b2[300]={0}; FILE *f=fopen(XP_FOCUS_ATTR,"r"); if(f){ fread(b2,1,299,f); fclose(f); } CHECK(strstr(b2,"\n1 53\n2 75\n")!=NULL, "max focus: own points kept in the file first"); }
    seen=0; METER(20.f,5.f); PLAY(300000); CHECK(!seen, "max focus: at the limit: nothing more is asked for, for 5 minutes");
    PT_(0,0)=53; PLAY(7000); CHECK(seen==16 && PT_(0,0)==100, "max focus: a save loaded or a new character: raised again"); seen=0; PT_(0,0)=53; PLAY(20000); CHECK(!seen, "max focus: at most once a minute"); PLAY(45000); CHECK(seen==16 && PT_(0,0)==100, "max focus: then again");
    *(uint64_t*)(MEM+EN+8)=0; PLAY(5000); *(uint64_t*)(MEM+EN+8)=1; PLAY(5000); CHECK(PT_(0,0)==100, "max focus: a character away for a while is fine");
    PLAY(60000); seen=0; on=0; PLAY(8000); CHECK(seen==48 && PT_(0,0)==53 && PT_(1,0)==75, "max focus: off: both get their own points back"); seen=0; PLAY(120000); CHECK(!seen, "max focus: off: once");
    memset(&fm,0,sizeof fm); PT_(1,0)=100; PLAY(75000); CHECK(seen==32 && PT_(1,0)==75 && PT_(0,0)==53, "max focus: off, next start, not saved before: put back then");
    memset(&fm,0,sizeof fm); on=1; deaf=1; seen=0; PLAY(400000); CHECK(fm.a[0].bad==3 && PT_(0,0)==53, "max focus: the game does not take it: three tries, then left alone"); deaf=0;
    memset(&fm,0,sizeof fm); *(uint32_t*)(MEM+DF+0x18)=32; seen=0; PLAY(300000); CHECK(!(seen&48) && fm.blind<0 && PT_(0,0)==53, "max focus: the table says another attribute: nothing asked"); *(uint32_t*)(MEM+DF+0x18)=33;
    memset(&fm,0,sizeof fm); seen=0; PT_(1,0)=100; on=1; PLAY(200000);
    CHECK(PT_(0,0)==100 && PT_(1,0)==100, "max focus: automatic retry on new game without toggling");
    memcpy(MEM+FM_SITE,"\xe9\x40\x05\xb8\x04",5); MEM[FM_RELCAVE]=0xe8; put32(MEM+FM_RELCAVE+1,FM_REL-(FM_RELCAVE+5u)); memcpy(own,MEM+FM_RELCAVE,16); memset(&fm,0,sizeof fm); FRUN(63000);
    CHECK(*(uint32_t*)(MEM+FM_RELCAVE+1)==FM_CAVE-(FM_RELCAVE+5u) && MEM[FM_SITE]==0xe9, "max focus: beside Max Relationship: its first call is used"); FRUN(300200); CHECK(!memcmp(own,MEM+FM_RELCAVE,16) && fm.phase==4, "max focus: never passed there: given back after 5 minutes");
    memcpy(MEM+FM_SITE,"\xe8\x30\x54\x43\xfd",5); MEM[S1]=0x90; memset(&fm,0,sizeof fm); PT_(0,0)=53; PLAY(90000); CHECK(!fm.stop && fm.meter_off && MEM[S1]==0x90 && PT_(0,0)==100, "max focus: other code at the meter: only the log is without it");
    MEM[FM_SITE]=0x90; memset(&fm,0,sizeof fm); PT_(0,0)=53; PLAY(90000); CHECK(fm.stop && PT_(0,0)==53, "max focus: other code at the call: left alone"); memcpy(MEM+FM_SITE,"\xe8\x30\x54\x43\xfd",5);
    MEM[FM_SETATTR+20]^=1; memset(&fm,0,sizeof fm); PLAY(90000); CHECK(fm.stop && PT_(0,0)==53, "max focus: another setter: left alone");
    memcpy(MEM+FM_LOOK[2].at,FM_LOOK[2].is,12); ((uint32_t*)(MEM+TH))[100]=35000; memset(&fm,0,sizeof fm); PT_(0,0)=5300; PLAY(90000); CHECK(PT_(0,0)==35000, "max focus: points in thousands are fine too"); ((uint32_t*)(MEM+TH))[100]=100;
    g_build=2; memset(&fm,0,sizeof fm); seen=0; PLAY(90000); CHECK(!seen && !fm.in, "max focus: older build: story data only, as before");
    fs.wrote=0; memset(&fm,0,sizeof fm); g_build=0; remove(XP_FOCUS_ATTR);
    memcpy(MEM+FM_CAVE,kc,sizeof kc); memcpy(MEM+S1,k1,16); memcpy(MEM+S2,k2,16); memcpy(MEM+FM_SITE,k3,16); memcpy(MEM+FM_RELCAVE,k4,16); memcpy(MEM+FM_METER,ks,32); memcpy(MEM+OB,ko,sizeof ko); memcpy(MEM+FM_CHARTAB,kt,8); }
  { /* ---- extras.h: Coke Baggie, Manifesticks, heavier thunder (newer game update) ---- */
    int keep_b=g_build, keep_snow=g_snow_live; g_build=3; g_snow_live=0; g_wx_lock=0; g_markov=0;
    #define LXT(p,b,r,t) do{ lx_tick(p,b,r,t); answer_mem(); }while(0)
    memset(MEM+ST_RS,0,0xa0); *(uint32_t*)(MEM+ST_RS+0x2c)=ST_MAGIC;
    memset(&lx,0,sizeof lx); memset(&g_sp,0,sizeof g_sp); memset(&rf,0,sizeof rf); memset(&wx,0,sizeof wx);
    #define PUTO(h) for(unsigned i=0;i<sizeof h/sizeof h[0];i++) memcpy(MEM+h[i].rva,h[i].orig,h[i].len)
    #define ISO(h) ({int o=1; for(unsigned i=0;i<sizeof h/sizeof h[0];i++) o&=!memcmp(MEM+h[i].rva,h[i].orig,h[i].len); o;})
    #define ISI(h) ({int o=1; for(unsigned i=0;i<sizeof h/sizeof h[0];i++) o&=!memcmp(MEM+h[i].rva,h[i].ours,h[i].len); o;})
    PUTO(BG_HOOKS); PUTO(SK_HOOKS);
    memset(MEM+BG_CAVE,0,0x200); memset(MEM+0xe6e2928,0,0x398); memset(MEM+0xe6e2f60,0,0xa0); memset(MEM+0xe6e1db0,0xf6,0xb78); memset(MEM+0xe6e3000,0xf6,0x1000); memset(MEM+0xc000000,0x55,SK_SIZE); memset(MEM+0xe6e2e00,0,0x160); *(uint32_t*)(MEM+ST_RS+0x2c)=ST_MAGIC;
    /* a small shop world: nodes, lists, prices */
    uint64_t W=0x0b800000; memset(MEM+W,0,0x100000);
    #define P64(a) (*(uint64_t*)(MEM+(a)))
    #define P32(a) (*(uint32_t*)(MEM+(a)))
    #define P16(a) (*(uint16_t*)(MEM+(a)))
    #define LST(a,to,k) do{P64(a)=(to);P16((a)+8)=(k);P16((a)+10)=(k);}while(0)
    uint64_t sh=W, pr=W+0x100, ty=W+0x200, so=W+0x400, nd=W+0x600, it=W+0x800, sl=W+0xa00, tb=W+0x10000, ac=W+0x1000, co=W+0x1100, ks=W+0x1200;
    LST(sh+0x10,ty,1); LST(sh+0x30,so,2); P32(ty)=0x2F2D35E0u; LST(ty+8,ks,1); P64(ks)=nd; LST(nd+0x28,it,2);
    P32(it)=0x111; P32(it+0x18)=SP_VAPE; P32(it+0x18+4)=0x77;
    P32(so)=1; P32(so+4)=0x2F2D35E0u; LST(so+8,sl,2); P32(sl)=SP_VAPE; P32(sl+4)=9; P32(sl+8)=0x111;
    P32(so+0x28)=2; P32(so+0x2c)=0x999; LST(so+0x30,sl,2);           /* another kind of shop: untouched */
    for(uint32_t i=0;i<2000;i++){ P32(tb+i*0x28)=P32(tb+i*0x28+0x10)=i<1000?i+1:0x40000000u+i; }
    P32(tb+999*0x28)=P32(tb+999*0x28+0x10)=SP_VIT; LST(tb+999*0x28+0x18,ac,1); P32(ac)=SP_BUY; LST(ac+0x10,co,1); P32(co)=SP_CASH; P32(co+4)=9;
    LST(pr+0x30,tb,2000);
    P64(SP_SHOPS)=sh; P64(SP_SHOPS-8)=1; P64(SP_PRICES)=pr; P64(SP_PRICES-8)=1;
    uint8_t *shot=malloc(0x100000); memcpy(shot,MEM+W,0x100000);
    P32(LX_REGION)=0x41210; g_answer=1;
    unsigned long T=100000; int had_fg=g_fg_on; g_fg_on=1; system("rm -f /tmp/xp_host_*.trying"); LXT(77,0,1,T); CHECK(ISO(BG_HOOKS)&&ISO(SK_HOOKS), "extras: nothing in the first 10 s");
    LXT(77,0,1,T+=11000);
    CHECK(ISO(BG_HOOKS)&&ISO(SK_HOOKS)&&lx.needs_said&&!g_asked, "items hidden (region patch came too late): baggie and sticks stay out");
    P32(LX_REGION)=0x1010; for(int i=0;i<8;i++) LXT(77,0,1,T+=1000);
    CHECK(ISI(BG_HOOKS)&&ISO(SK_HOOKS)&&access("/tmp/xp_host_coke_baggie.trying",F_OK), "coke_baggie: in, no guard file; the sticks wait for the station");
    for(int i=0;i<20;i++) LXT(77,0,1,T+=1000); CHECK(ISO(SK_HOOKS)&&!g_asked, "manifesticks: no station yet: nothing asked");
    P64(ST_RS+8)=0x0a000000; for(int i=0;i<40;i++) LXT(77,0,1,T+=1000);
    CHECK(ISI(BG_HOOKS)&&P32(BG_STATE)==LX_KEY, "coke_baggie: in, with the smelling salts' key");
    CHECK(g_asked==1&&!P64(SP_ASK), "manifesticks: memory asked for once, through the station");
    CHECK(ISI(SK_HOOKS)&&P32(SK_STATE+0x20)==5&&P32(SK_STATE+0x24)==5, "manifesticks: on sale for $5 each");
    uint64_t np=P64(pr+0x30); int nn=P16(pr+0x38), sorted=1, seenp=0; uint32_t c1=0,c2=0;
    for(int i=1;i<nn;i++) sorted&=P32(np+i*0x28)>P32(np+(i-1)*0x28);
    for(int i=0;i<nn;i++){ uint32_t w=P32(np+i*0x28); if(w==SP_PURE||w==SP_VIT){ uint64_t a=P64(np+i*0x28+0x18), c=P64(a+0x10); if(w==SP_PURE)c1=P32(c+4); else c2=P32(c+4); seenp+=P32(c)==SP_CASH&&P32(a)==SP_BUY; } }
    CHECK(np==0xc000000&&nn==2001&&sorted&&seenp==2&&c1==5&&c2==5, "manifesticks: price list sorted, both with a price in cash");
    CHECK(P16(nd+0x30)==4&&P32(P64(nd+0x28)+0x30)==SP_VIT&&P32(P64(nd+0x28)+0x34)==0x77&&P32(P64(nd+0x28)+0x48)==SP_PURE, "manifesticks: menu has the game's things first, then both at the vape's place");
    CHECK(P16(so+0x10)==4&&P32(P64(so+8)+16)==SP_VIT&&P32(P64(so+8)+24)==SP_PURE&&P16(so+0x38)==2&&P64(so+0x30)==sl, "manifesticks: the kiosk's list too, another kind of shop is untouched");
    memset(&lx,0,sizeof lx); memset(&g_sp,0,sizeof g_sp); LXT(77,0,1,T); for(int i=0;i<60;i++) LXT(77,0,1,T+=1000);
    CHECK(g_asked==1&&P16(pr+0x38)==2001&&ISI(SK_HOOKS), "extras: this ELF started again: all found as it was, no second memory");
    g_sticks=0; g_baggie=0; LXT(77,0,1,T+=1000);
    CHECK(!memcmp(shot,MEM+W,0x100000)&&!P32(SK_STATE+0x20), "manifesticks: off: every list of the game back to the byte");
    CHECK(ISO(BG_HOOKS), "coke_baggie: off: the game's own code back");
    g_sticks=1; g_baggie=1; for(int i=0;i<60;i++) LXT(77,0,1,T+=1000);
    CHECK(ISI(BG_HOOKS)&&P16(pr+0x38)==2001&&P32(SK_STATE+0x24)==5, "extras: on again");
    /* something else in the way */
    memset(&lx,0,sizeof lx); memset(&g_sp,0,sizeof g_sp); PUTO(BG_HOOKS); PUTO(SK_HOOKS); memcpy(MEM+W,shot,0x100000);
    memset(MEM+BG_CAVE,0x90,0x200); memset(MEM+SK_STATE,7,SK_LEN); g_asked=0;
    LXT(77,0,1,T); for(int i=0;i<60;i++) LXT(77,0,1,T+=1000);
    CHECK(ISO(BG_HOOKS)&&ISO(SK_HOOKS)&&!g_asked&&!memcmp(shot,MEM+W,0x100000)&&MEM[SK_STATE]==7&&MEM[BG_CAVE]==0x90, "extras: places used by another mod: nothing written");
    /* heavier thunder: types 0 hurricane, 1 tropical, 2 thunderstorm */
    memset(&lx,0,sizeof lx); memset(MEM+SK_STATE,0,SK_LEN); g_sticks=g_baggie=0; memset(MEM+W,0,0x4000);
    uint64_t tt=W, rr=W+0x800; P32(WX_B)=3; P32(WX_B+4)=2; P64(WX_B+0x38)=tt; P64(WX_B+0x18)=rr;
    P32(tt)=LX_HURRICANE; P64(tt+0x28)=rr; P32(tt+56)=LX_TROPICAL; P64(tt+56+0x28)=rr+0x170; P32(tt+112)=LX_THUNDER; P64(tt+112+0x28)=rr+0x170;
    memset(MEM+rr,0x21,0x170); memset(MEM+rr+0x170,0x42,0x170); P32(rr+LX_MAPS)=LX_MAP[0]; P32(rr+LX_MAPS+4)=LX_MAP[1];
    wx.pid=77; wx.res=1; wx.storm=1; wx.applied=WXP_THUNDERSTORM; g_wx_lock=12;
    LXT(77,0,1,T); for(int i=0;i<30;i++) LXT(77,0,1,T+=1000);
    CHECK(P64(tt+56+0x28)==LX_SKY&&P32(LX_SKY+LX_MAPS)==LX_MAP[0]&&MEM[LX_SKY]==0x42&&P64(tt+112+0x28)==rr+0x170, "heavy_thunder: the storm's type has the closed sky, the others their own");
    wx.applied=WXP_RAIN; LXT(77,0,1,T+=1000);
    CHECK(P64(tt+56+0x28)==rr+0x170, "heavy_thunder: another weather: its own sky back");
    wx.applied=WXP_THUNDERSTORM; LXT(77,0,1,T+=1000); lx_off(77,0);
    CHECK(P64(tt+56+0x28)==rr+0x170, "heavy_thunder: at the end of this ELF: its own sky back");
    { uint8_t k[0x170]; P32(LX_NOTE+12)=0; memset(MEM+LX_SKY,0xf6,0x170); memcpy(k,MEM+LX_SKY,0x170); LXT(77,0,1,T+=1000);
      CHECK(P64(tt+56+0x28)==rr+0x170&&!memcmp(k,MEM+LX_SKY,0x170)&&lx.sky_bad, "heavy_thunder: its place is used by another mod: nothing written"); lx.sky_bad=0; memset(MEM+LX_SKY,0,0x170); memset(MEM+LX_NOTE,0,16); }
    { /* the game goes down right after the baggie went in */
      memset(&lx,0,sizeof lx); memset(MEM+BG_CAVE,0,0x200); memset(MEM+BG_STATE,0,BG_STATE_LEN); g_baggie=1; g_thunder=0; LXT(88,0,1,T); LXT(88,0,1,T+=11000); int in1=ISI(BG_HOOKS);
      PUTO(BG_HOOKS); LXT(89,0,1,T+=1000); for(int i=0;i<30;i++) LXT(89,0,1,T+=1000);
      CHECK(in1&&ISI(BG_HOOKS), "coke_baggie: the game went down right after it: in again at the next start");
      g_baggie=0; LXT(89,0,1,T+=1000); g_baggie=1; for(int i=0;i<20;i++) LXT(89,0,1,T+=1000);
      CHECK(ISI(BG_HOOKS), "coke_baggie: switched off and on"); g_baggie=0; g_thunder=1; lx.pid=77; for(int i=0;i<40;i++) LXT(77,0,1,T+=1000); lx_off(77,0); }
    { /* no guard on the thunder: files of the old one change nothing, it is in at the first look, and it leaves no file */
      fclose(fopen("/tmp/xp_host_heavy_thunder.trying","w")); fclose(fopen("/tmp/xp_host_heavy_thunder_sky.trying","w")); lx_off(77,0); memset(&lx,0,sizeof lx); wx.pid=77;
      LXT(77,0,1,T); LXT(77,0,1,T+=11000); CHECK(P64(tt+56+0x28)==LX_SKY, "heavy_thunder: never rests: in at the first look");
      unlink("/tmp/xp_host_heavy_thunder.trying"); unlink("/tmp/xp_host_heavy_thunder_sky.trying"); LXT(77,0,1,T+=1000);
      CHECK(access("/tmp/xp_host_heavy_thunder.trying",F_OK)&&access("/tmp/xp_host_heavy_thunder_sky.trying",F_OK), "heavy_thunder: writes no guard file"); lx_off(77,0); lx.rain_said=0; }
    P32(rr+LX_MAPS)=5; LXT(77,0,1,T+=1000); CHECK(P64(tt+56+0x28)==rr+0x170&&lx.sky_bad, "heavy_thunder: unknown cloud records: nothing written");
    { /* no patch of ours for this game keeps anything in FGNG's block (all of the page but +0xf00 .. +0xf90) */
      int in=0; for(uint32_t i=0;i<XP3_GROUP_COUNT;i++) for(uint32_t j=0;j<XP3_GROUPS[i].count;j++){ const struct xp3_line *l=&XP3_GROUPS[i].lines[j]; if(l->rva<0x8ec9000||l->rva>=0x8ecc000) continue;
        for(uint32_t o=0;o+4<=l->len;o++){ int32_t q; memcpy(&q,l->patch+o,4); for(int e=4;e<=8;e+=(e==4?1:3)){ uint32_t at=l->rva+o+e+q; if((at>=0xe6e3000&&at<0xe6e3f00)||(at>=0xe6e3f90&&at<0xe6e4000)){ in++; printf("     %s +%x -> %x\n",XP3_GROUPS[i].key,o,at);} } } }
      CHECK(!in, "newer build: no patch code refers to FGNG's shared block"); }
    CHECK(all_byte(MEM+0xe6e3000,0xf60,0xf6)&&all_byte(MEM+0xe6e3f90,0x70,0xf6)&&all_byte(MEM+0xe6e1db0,0xb78,0xf6), "extras: not a byte of FGNG's block or its Settings tab was touched");
    P32(WX_B)=0; P64(WX_B+0x38)=0; P32(LX_REGION)=0; free(shot);
    { FILE *f=fopen(XP_CONFIG_PATH,"a"); fputs("no_yellow_tint=1\n",f); fclose(f); config_load(); char b[256]; int k=0; f=fopen(XP_CONFIG_PATH,"r"); while(fgets(b,sizeof b,f)) k+=!!strstr(b,"yellow"); fclose(f); CHECK(!k, "config: the old no_yellow_tint key is taken out"); } memset(MEM+ST_RS,0,0xa0); g_answer=0;
    /* the region patch at the start */
    int g=group_index("remove_regional_censorship"), was=g_on[g]; g_on[g]=1;
    CHECK(!xp3_late("remove_regional_censorship")&&xp3_late("first_person"), "region patch: goes in at the start");
    CHECK(!xp3_late("remove_regional_censorship"), "region: in at the start, whatever happened before");
    g_on[g]=was; g_wx_lock=0; g_fg_on=had_fg; g_build=keep_b; g_snow_live=keep_snow; config_defaults(); }
 cars:;
  { /* ---- calls.h: Vehicle Armour and Auto Drive. A thread plays the game: it takes a call as asm/calls.s does ---- */
    unsigned long T=5000000; int kb=g_build; g_build=3; memset(MEM+SC_CAVE,0,sizeof SC_CODE); memset(MEM+SC_CTL,0,16); memset(MEM+SC_TAIL,0,16); memset(MEM+SC_ARGS,0,48);
    memcpy(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].orig,5); U64(SC_PAD_SLOT)=0x123456789aull;
    const uint32_t L=0xd000000, D=0xd100000; uint32_t ids[5]={0x06F8B9A9,0x587B20F4,0x814A5969,0xB8F23806,0xF0000000};
    U64(SC_CATALOGUE)=L; U64(SC_DATA)=D; U32(L+0x14)=5; U64(L+0x18)=L+0x100; MEM[L+0x20]=MEM[L+0x21]=1;
    for(int i=0;i<5;i++){ U32(L+0x100+i*4)=0x40+i*0x80; U32(D+0x40+i*0x80+0x1c)=ids[i]; MEM[D+0x40+i*0x80+0x19]=i!=3; }
    U64(0x6a88f70+0x9d)=GW_ID_AHEAD; { static const uint32_t f_[6]={0x6adb5f0+0x102,0x6adc020+0x1b8,0x6adfbd0+0x1cb,0x6ae4da0+0xc5,0x6ae4f80+0xf9,0x6bf7c70+0x257}; static const uint64_t i_[6]={0xf6740262543acd06ull,0x336ff3b161b9577aull,0xc6083b9eaaa46238ull,0x0ad17d3feacc4526ull,0xcb05e36a4c6a877full,0x34dbccabdc3002b3ull}; for(int i=0;i<6;i++) U64(f_[i])=i_[i]; } cg.hy=1;
    { static const uint32_t ea[2]={0x6cd0200,0x6cd0400}; static const uint64_t ei[2]={0xd33613cfe552cf8aull,0x3465d18749b305ebull}; for(int i=0;i<2;i++){ memset(MEM+ea[i]-16,0xcc,0x100); memcpy(MEM+ea[i],"\x55\x48\x89\xe5",4); MEM[ea[i]+0x40]=0x48; MEM[ea[i]+0x41]=0xb9; U64(ea[i]+0x42)=ei[i]; } }
    memset(&cg,0,sizeof cg); cg.car=0xCA; cg.seat=0x3E; cg.parts=1; cg.pos[0]=1000; cg.run=1; cg.part_at=D+0x40; pthread_t th; pthread_create(&th,NULL,game_thread,NULL);
    #define DRV(ms) do{ for(unsigned long e=T+(ms);T<e;) calls_tick(77,0,T+=200); }while(0)
    if(getenv("XP_PHONE")) goto phone; /* that part alone */
    #define ASKED(f) ({ int n=0; for(int i=0;i<cg.n;i++) n+=cg.fn[i]==(f); n; })
    DRV(2000); CHECK(!cg.n && !memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].orig,5) && all_byte(MEM+SC_CAVE,sizeof SC_CODE,0) && U64(SC_PAD_SLOT)==0x123456789aull, "cars: nothing in the game before a button is pressed");
    g_va_ask=1; DRV(200); CHECK(!memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].ours,5) && !memcmp(MEM+SC_CAVE,SC_CODE,sizeof SC_CODE), "armour: the way in is there");
    CHECK(cg.slot[0]==0xB8F23806 && cg.slot[1]==0x814A5969 && cg.slot[2]==0x06F8B9A9 && cg.tank==1 && cg.fires==1 && !strcmp(g_va_say,"on 3 3"), "armour: glass, tyres, body and tank");
    CHECK(MEM[D+0x40+3*0x80+0x19]==0 && MEM[D+0x40+0x19]==1, "armour: the list of parts as it was");
    g_va_ask=2; DRV(200); CHECK(cg.slot[0] && !cg.slot[1] && !cg.slot[2] && !cg.tank && !cg.fires, "armour off: tyres, body and tank; the glass stays");
    cg.parts=0; cg.n=0; g_va_ask=1; DRV(200); CHECK(!ASKED(SC_FIT) && strstr(g_va_say,"no parts"), "armour: a vehicle without a part list is left alone"); cg.parts=1;
    cg.car=0; g_va_ask=1; DRV(200); CHECK(!ASKED(SC_FIT) && strstr(g_va_say,"get in"), "armour: on foot");
    g_ad_ask=1; DRV(200); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"get in") && U64(SC_PAD_SLOT)==0x123456789aull, "autodrive: on foot"); cg.car=0xCA;
    cg.seat=0; g_ad_ask=1; DRV(200); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"driver"), "autodrive: as a passenger"); cg.seat=0x3E;
    g_ad_ask=1; DRV(200); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"waypoint"), "autodrive: no waypoint");
    cg.way=1; cg.to[0]=0; cg.speed=20; g_ad_type=0; g_ad_kmh=90; g_ad_ask=1; DRV(200);
    CHECK(ad.mode==AD_WAY && cg.wander[3]==0x3E && cg.wander[2]==0xCA && cg.wflags==(786603u|0x4000000u) && cg.wgps==1 && cg.wspeed==25.f && cg.style==(786603u|0x4000000u) && cg.cruise==25.f && cg.aggr==0.f && cg.able==1.f, "autodrive: calm, along the GPS route, 90 km/h");
    CHECK(U64(SC_PAD_SLOT)==SC_PADR && U64(SC_CTL+8)==0x123456789aull, "autodrive: the controller is watched, the one before stays behind it");
    *(uint16_t*)(MEM+SC_CTL+2)=1; DRV(400); CHECK(ad.mode==AD_WAY, "autodrive: a finger from before the start does not count");
    for(int i=0;i<4;i++) if(i!=2) CHECK((AD[i].flags&3)==3 && !!(AD[i].flags&128)==(i==0) && (i==0||(AD[i].flags&12)==12), "autodrive: every type brakes for cars and people, only calm for red lights");
    #define KMH(k) (cg.cruise*3.6f>(k)-.6f && cg.cruise*3.6f<(k)+.6f)
    static const uint32_t want[4]={786603u,786468u|65536|1048576|27,0x402c0325u,786468u|65536|1048576|27|256|512|2097152|4194304};
    for(uint32_t t=1;t<4;t++){ cg.coord=0; g_ad_type=t; g_ad_kmh=60+t*10; g_ad_ask=4; DRV(200); float v=t==2?200.f:432.f; /* aggressive: the most Kerosene has */
      CHECK(cg.style==(want[t]|(t<3?0x4000000u:0)) && KMH(v) && (t<3 ? !cg.coord : cg.coord==1 && cg.cflags==want[3] && cg.cspeed==cg.cruise && cg.cto[0]==0.f), "autodrive: another type and speed while it drives"); }
    g_ad_type=0; g_ad_kmh=90; g_ad_ask=4; DRV(2000); cg.n=0; *(uint16_t*)(MEM+SC_CTL+2)=1; DRV(200);
    CHECK(ad.mode==AD_OFF && ASKED(SC_CLEAR)==1 && U64(SC_PAD_SLOT)==0x123456789aull && strstr(g_ad_say,"you are driving"), "autodrive: a stick or trigger takes over, the controller's way is back");
    g_ad_ask=1; DRV(2000); cg.pos[0]=70; DRV(400); CHECK(ad.slow && cg.cruise>11.f && cg.cruise<11.2f, "autodrive: 40 km/h on the last stretch");
    cg.pos[0]=10; DRV(400); CHECK(ad.mode==AD_STOPPING && cg.temp==1, "autodrive: brakes at the waypoint"); cg.speed=0; cg.n=0; DRV(400); CHECK(ad.mode==AD_OFF && ASKED(SC_CLEAR)==1 && !strcmp(g_ad_say,"you are there"), "autodrive: there");
    cg.pos[0]=1000; cg.speed=20; g_ad_ask=1; DRV(2000); cg.way=0; DRV(400); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"gone"), "autodrive: the waypoint taken away"); cg.way=1;
    g_ad_ask=1; DRV(50000); CHECK(ad.straight && cg.coord && ad.mode==AD_WAY, "autodrive: 45 s without getting closer: straight to the point"); 
    cg.to[0]=5000; DRV(400); CHECK(!ad.straight && ad.to[0]==5000.f, "autodrive: a new waypoint");
    g_ad_ask=2; cg.wgps=9; DRV(200); CHECK(ad.mode==AD_AROUND && cg.wgps==0 && cg.wflags==786603u, "autodrive: around");
    cg.speed=0; g_ad_type=1; g_ad_ask=4; cg.temp=0; DRV(75000); CHECK(ad.mode==AD_OFF && cg.temp==3 && strstr(g_ad_say,"anywhere"), "autodrive: stuck: backs up, then gives up"); cg.speed=20;
    g_ad_type=2; g_ad_kmh=120; g_ad_ask=1; DRV(2000); CHECK(cg.aggr==1.f && cg.able==1.f && cg.wflags==(want[2]|0x4000000u) && KMH(200), "autodrive, aggressive: Kerosene's own");
    cg.speed=50; DRV(800); cg.speed=43; DRV(400); cg.speed=1; cg.n=0; DRV(3000); CHECK(cg.style==(want[2]|0x4000000u) && KMH(200) && !ASKED(SC_DSTYLE) && !cg.racing, "autodrive, aggressive: nothing of ours on top"); cg.speed=20; DRV(400);
    g_ad_type=5; g_ad_ask=4; DRV(800); CHECK(cg.racing==1,"autodrive, follow: racing"); cg.speed=5; DRV(400); CHECK(cg.racing==1,"autodrive, racing: still at 18 km/h"); cg.speed=3; DRV(400); CHECK(!cg.racing,"autodrive, racing: not at a crawl"); cg.speed=5; DRV(400); CHECK(!cg.racing,"autodrive, racing: not before 25 km/h"); cg.speed=20; DRV(400); cg.n=0; DRV(2000); CHECK(cg.racing==1&&!ASKED(SC_RACE),"autodrive, racing: asked for once");
    g_ad_type=1; g_ad_ask=4; DRV(800); CHECK(!cg.racing,"autodrive: another type: not racing any more"); g_ad_type=5; g_ad_ask=4; DRV(800); CHECK(cg.racing==1,"autodrive: and back");
    cg.paused=1; g_ad_ask=3; DRV(400); CHECK(cg.racing==1&&ad.clear,"autodrive, racing: stopped in a pause"); cg.paused=0; DRV(800); CHECK(!cg.racing&&!ad.clear,"autodrive, racing: off after it"); g_ad_ask=1; DRV(2000); cg.car=0; DRV(400); CHECK(!cg.racing&&ad.mode==AD_OFF,"autodrive, racing: off out of the car"); cg.car=0xCA; g_ad_ask=1; DRV(2000);
    g_ad_type=5; g_ad_kmh=120; g_ad_ask=4; cg.n=0; DRV(800); CHECK(!strcmp(ad_key(ad_type("follow")),"follow")&&cg.style==(0x51b7bu|0x4000000u)&&cg.racing==1&&cg.racemod==0.f&&KMH(432)&&!ASKED(SC_AGGR)&&!ASKED(SC_ABILITY),"autodrive, follow: Jason's flags, the car races, no limit"); g_ad_type=1; g_ad_ask=4; DRV(800);
    cg.speed=55; DRV(1600); cg.speed=51; DRV(400); CHECK(KMH(51*.85f*3.6f), "autodrive: hard braking is no crash, but a bend: slower"); DRV(1600); CHECK(KMH(432), "autodrive: and on"); for(float v=51;v>43;v-=7.5f){ cg.speed=v; DRV(400); } CHECK(!ad.hit, "autodrive: 19 m/s2 is the brakes, no crash"); cg.speed=51; DRV(2000); cg.speed=20; DRV(400); CHECK(ad.hit, "autodrive: a crash"); DRV(4000);
    { float x=1000, y=0, dx=1, dy=0; cg.speed=20; cg.to[0]=9000; DRV(400); for(int i=0;i<6;i++){ x+=8; cg.pos[0]=x; DRV(400); } CHECK(KMH(432), "autodrive: straight on: nothing"); float lo=99;
      for(int i=0;i<7;i++){ float c=.9689f,s=.2474f,q=dx*c-dy*s; dy=dx*s+dy*c; dx=q; x+=dx*8; y+=dy*8; cg.pos[0]=x; cg.pos[1]=y; DRV(400); if(cg.cruise<lo) lo=cg.cruise; if(cg.speed>lo) cg.speed=cg.speed-lo>3?cg.speed-3:lo; } CHECK(lo>=8.f && lo<13.f, "autodrive: a bend of 90 degrees: under 47 km/h");
      for(int i=0;i<5;i++){ x+=dx*8; y+=dy*8; cg.pos[0]=x; cg.pos[1]=y; DRV(400); } CHECK(KMH(432), "autodrive: straight again: full speed"); cg.pos[0]=1000; cg.pos[1]=0; cg.to[0]=0; cg.speed=20; }
    g_ad_kmh=120; g_ad_ask=4; DRV(400);
    g_ad_type=1; g_ad_ask=4; DRV(400); cg.speed=0; DRV(4000); CHECK(cg.style&1, "autodrive, fast: waits in a queue"); cg.speed=20; g_ad_kmh=90;
    g_ad_ask=2; DRV(200); cg.car=0; DRV(400); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"left the car"), "autodrive: out of the car"); cg.car=0xCA;
    g_ad_ask=2; DRV(200); cg.paused=1; DRV(1000); CHECK(ad.mode==AD_AROUND && *(uint16_t*)(MEM+SC_CTL)==0, "autodrive: the game is paused: waits, no call is left behind"); cg.paused=0; DRV(1000); CHECK(ad.mode==AD_AROUND, "autodrive: and goes on");
    /* dead = this one function gets no answer */
    { /* the game's own driver: entity table, vehicle and ped blocks, a task */
      const uint32_t TB=0xd200000, VO=0xd210000, PO=0xd210100, IX=0xd210200, ST=0xd210400, AI=0xd211000, MG=0xd212000, TK=0xd213000, PB=0xd214000; struct ent ev={0xCA,1}, ep={0x51,0x3F};
      U32(0x0e674848)=4; U64(0x0e674850)=TB; for(int g=0;g<4;g++) memset(MEM+TB+g*0x190,0x80,16);
      struct ent es[2]={ev,ep}; uint32_t ob[2]={VO,PO}; for(int i=0;i<2;i++){ uint32_t h=ln_hash(es[i]), t=TB+(h>>7&3)*0x190; int k=3+i; MEM[t+k]=h&127; U64(t+16+k*24)=es[i].a; U64(t+24+k*24)=es[i].b; U64(t+32+k*24)=IX+0x100+i*0x40; U64(IX+0x100+i*0x40+0x18)=ob[i]; }
      U32(VO+0x9c)=0x40002; U32(PO+0x9c)=0x60001; U32(0x0dbf7fc4)=1; U64(0x0dbf7fd0)=IX; U64(0x0dbf7fe0)=ST; *(uint16_t*)(MEM+IX+2*(2+0x2c))=1; U64(ST+0x2c0)=AI-0x100; U64(ST+0x2c8)=0x100;
      U32(0x0dc0927c)=1; U64(0x0dc09288)=IX+0x80; U64(0x0dc09298)=ST+0x400; *(uint16_t*)(MEM+IX+0x80+2*(1+0x47))=0; U64(ST+0x400+0x470)=PB; U64(ST+0x400+0x478)=0x1000; F32(PB+0xb20)=.9f; F32(PB+0xb24)=.25f;
      U64(AI+0x78)=MG; U32(MG+0x10)=1; U64(MG+0x28)=TK; U32(TK+0x140)=0x440c0025; F32(TK+0x1d4)=15.f;
      CHECK(ln_obj(ev)==VO && ln_obj(ep)==PO && !ln_obj((struct ent){0xCB,1}), "driver: an entity to its object");
      int kt=g_ad_type; g_ad_ask=3; DRV(800); g_ad_type=4; g_tx_flags=0; cg.n=0; g_ad_ask=1; DRV(200); CHECK(ad.mode==AD_OFF && !cg.n && strstr(g_ad_say,"learn from"), "driver: nothing learned yet: does not start");
      cg.car=0; g_ad_ask=5; DRV(2000); CHECK(ln.on && !ln.got, "driver: waits for the ride"); cg.car=0xCA; DRV(2000); CHECK(!ln.got, "driver: at the wheel yourself: nothing to learn"); cg.seat=0x51; cg.n=0; DRV(2000);
      CHECK(ln.got && g_tx_flags==0x40c0025 && g_tx_kmh==54 && !ASKED(SC_DSTYLE) && !ASKED(SC_DSPEED) && !ASKED(SC_CLEAR), "driver: read, and nothing changed");
      F32(TK+0x1d4)=50.f; U32(TK+0x140)=0x114083; DRV(1500); CHECK(g_tx_kmh==54 && ln.calm, "driver: the road's speed is not hurried"); F32(TK+0x1d4)=35.f; U32(TK+0x140)=0xc0027; DRV(1500); CHECK(g_tx_kmh==126 && g_tx_flags==0xc0027, "driver: speed it up"); { int l=ln.lines; cg.speed=20; DRV(6000); CHECK(ln.lines==l, "driver: nothing changed: nothing in the log"); F32(TK+0x200)=1.5f; for(int i=0;i<12;i++){ F32(TK+0x204)=i; DRV(600); } CHECK(ln.lines==l+1, "driver: one word changed for good: one line; one that always moves: none"); cg.speed=0; F32(TK+0x208)=3; DRV(6000); CHECK(ln.lines==l+1, "driver: nothing at a stop"); cg.speed=20; }
      F32(TK+0x1d4)=5.f; U32(TK+0x140)=0x3; DRV(1500); CHECK(g_tx_kmh==126 && g_tx_flags==0xc0027, "driver: the fastest stays");
      F32(TK+0x1d4)=1e30f; DRV(1500); U32(MG+0x10)=99; DRV(1500); U64(AI+0x78)=0; DRV(1500); CHECK(g_tx_kmh==126, "driver: no task, or nonsense: ignored"); cg.car=0; DRV(1000); CHECK(!ln.on && !strcmp(g_ad_say,"learned"), "driver: out of the car: done");
      cg.car=0xCA; cg.seat=0x3E; cg.way=1; cg.pos[0]=1000; cg.to[0]=0; cg.speed=20; U64(AI+0x78)=MG; U32(MG+0x10)=1; cg.to[0]=0; cg.to[1]=7; cg.n=0; cg.wflags=0; g_ad_ask=1; DRV(400);
      CHECK(ad.mode==AD_WAY && ad.ap==1 && cg.amode==3 && cg.astyle==0xc0027u && cg.aspeed==120.f && cg.ato[0]==0.f && cg.ato[1]==7.f && !ASKED(SC_WANDER) && !ASKED(SC_AGGR) && !ASKED(SC_ABILITY), "driver: RydeMe's own driving, in a hurry");
      DRV(3000); CHECK(ad.ap==2 && ad.pace==3 && cg.autos==1, "driver: seen in the car"); cg.to[0]=300; DRV(400); CHECK(cg.autos==2 && cg.ato[0]==300.f, "driver: another waypoint: the same task, another place"); for(int v=16;v>0;v-=2){ cg.speed=v; DRV(400); } cg.speed=0; DRV(3600); CHECK(ad.ap==2, "driver: waits in the traffic"); cg.speed=20; DRV(6000);
      cg.pos[0]=370; DRV(400); CHECK(ad.slow && cg.autos==2 && cg.cruise<11.2f && cg.cruise>11.f, "driver: 40 km/h on the last stretch"); cg.vclear=0; cg.n=0; g_ad_ask=3; DRV(200); CHECK(cg.vclear==1 && ASKED(SC_CLEAR)==1 && ad.mode==AD_OFF, "driver: stopped: the car's own task goes too");
      cg.pos[0]=1000; cg.to[0]=0; g_ad_ask=1; DRV(2000); cg.vclear=0; cg.car=0; DRV(400); CHECK(ad.mode==AD_OFF && cg.vclear==1, "driver: out of the car: it does not drive on alone"); cg.car=0xCA;
      g_ad_ask=1; DRV(2000); cg.vclear=0; cg.paused=1; g_ad_ask=3; DRV(400); CHECK(ad.clear && !cg.vclear, "driver: stopped in a pause"); cg.paused=0; DRV(800); CHECK(!ad.clear && cg.vclear==1, "driver: and let go after it");
      g_ad_ask=1; DRV(2000); cg.vclear=0; g_ad_type=1; g_ad_ask=4; DRV(200); CHECK(cg.vclear==1 && !ad.ap && cg.style==(want[1]|0x4000000u), "driver: another type: its task out first"); g_ad_type=4; g_ad_ask=3; DRV(200);
      cg.apno=1; g_ad_ask=1; cg.wflags=0; DRV(4000); CHECK(ad.mode==AD_WAY && ad.ap==-1 && cg.wflags==(0xc0027u|0x4000000u), "driver: the game does not take it: the cruise task"); g_ad_ask=3; DRV(200); cg.apno=0;
      cg.speed=0; g_ad_ask=1; cg.vclear=0; cg.wflags=0; DRV(8000); CHECK(ad.ap==-1 && cg.vclear==1 && cg.wflags==(0xc0027u|0x4000000u), "driver: it does not move the car: the cruise task"); cg.speed=20; g_ad_ask=3; DRV(200);
      g_ad_ask=2; cg.autos=0; DRV(400); CHECK(!cg.autos && cg.wflags==0xc0027u, "driver: around: the cruise task"); g_ad_ask=3; DRV(200);
      g_ad_type=7; cg.autos=0; cg.n=0; cg.pos[0]=1000; cg.speed=20; g_ad_ask=1; DRV(400); CHECK(cg.autos==2 && cg.pt2==1 && cg.pt2f==0x04199003u && cg.pt2v==35.f && cg.amode==3 && cg.astyle==0x44180014u && cg.aspeed==120.f && !ASKED(SC_WANDER) && !ASKED(SC_AGGR), "partner: the usual pace, then the hurried one, as the game does");
      DRV(3000); CHECK(ad.ap==2 && ad.pace==3 && cg.autos==2, "partner: seen in the car"); cg.pos[0]=260; DRV(400); CHECK(!ad.slow, "partner: 260 m at 72 km/h: not yet"); cg.speed=50; cg.pos[0]=230; DRV(400); CHECK(ad.slow && cg.autos==2 && cg.cruise<11.2f, "partner: faster: brakes earlier, the same task"); g_ad_ask=3; cg.vclear=0; DRV(200); CHECK(cg.vclear==1 && ad.mode==AD_OFF, "partner: off"); cg.speed=20; cg.pos[0]=1000;
      cg.apno=1; g_ad_ask=1; DRV(4000); CHECK(ad.ap==-1 && cg.wflags==0x04180014u, "partner: the game does not take it: the cruise task"); cg.apno=0; g_ad_ask=3; DRV(200); { int b=g_ad_type; config_save(); g_ad_type=0; config_load(); CHECK(g_ad_type==(uint32_t)b, "partner: kept in config.txt"); }
      g_ad_type=8; config_save(); g_ad_type=0; config_load(); CHECK(g_ad_type==AD_RACING, "max: an old config.txt: AutoDrive 2.0"); g_ad_type=8; cg.autos=0; cg.pos[0]=1000; cg.speed=20; g_ad_ask=1; DRV(3000); CHECK(cg.autos==2 && cg.pt2==1 && cg.pt2v==35.f && cg.amode==3 && cg.astyle==0x44180014u && cg.aspeed==120.f && ad.ap==2, "max: the partner's driving, asked for 432 km/h");
      cg.speed=110; cg.pos[0]=420; DRV(400); CHECK(!ad.slow, "max: 420 m: not yet"); cg.pos[0]=380; DRV(400); CHECK(ad.slow && cg.cruise<11.2f, "max: brakes from 400 m at that speed"); g_ad_ask=3; DRV(200); cg.speed=20; cg.pos[0]=1000; g_ad_type=7;
      { /* leon.h: Leonida Menu's drive, and Unlimited Nitrous */
        { /* the driving type Race AI */ uint32_t t_=g_ad_type; uint64_t k1=U64(GR_CAR+0x23a), k2=U64(GR_DRIVER+0x349); U64(GR_CAR+0x23a)=0x1f53806e0a62c08eull; U64(GR_DRIVER+0x349)=0xcab5b4fc7cb24446ull;
          #define RIVAL(n) memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); gt.takes=n; cg.autos=0; cg.to[0]=0; cg.pos[0]=3000; cg.speed=30; g_ad_ask=1
          g_ad_type=AD_RIVAL; RIVAL(2); DRV(4000); CHECK(ad.mode==AD_WAY && ad.rival && gt.driver==1 && !gt.car && gt.style==AD_PT_FLAGS && gt.to[1]==7.f && !cg.autos && ad.ap==2 && gr.held && !strcmp(ad_who(),"Race AI"), "rival road: the one with a goal, to the waypoint, and it holds");
          for(int k=0;k<20;k++){ cg.pos[0]-=40; DRV(1600); } CHECK(gt.driver==1 && !ad.rlost && !cg.autos, "rival road: left alone while it gets closer");
          cg.pos[0]=120; DRV(800); CHECK(ad.slow && cg.autos && !gr_on(), "rival road: near it: Jason's driver brakes for it"); cg.pos[0]=10; DRV(400); CHECK(ad.mode==AD_STOPPING, "rival road: there"); DRV(6000);
          RIVAL(2); DRV(24000); CHECK(ad.rlost==1 && gt.driver==2 && gt.style==0 && !cg.autos, "rival road: no closer in 20 s: the rivals' own style"); DRV(24000); CHECK(ad.rlost==2 && cg.autos && !gr_on() && ad.mode==AD_WAY && !strcmp(ad_who(),AD[AD_PARTNER].name), "rival road: nor with that: Jason"); { int n_=gt.driver; DRV(4000); CHECK(gt.driver==n_, "rival road: and it stays with him"); } g_ad_ask=3; DRV(400);
          RIVAL(0); DRV(8000); CHECK(gt.driver==2 && ad.rlost==2 && cg.autos && ad.mode==AD_WAY, "rival road: the car does not take it: Jason after two"); g_ad_ask=3; DRV(400);
          RIVAL(2); DRV(3000); { uint16_t one=1; memcpy(MEM+SC_CTL+2,&one,2); } DRV(400); CHECK(ad.mode==AD_OFF, "rival road: a stick: yours at once"); memset(MEM+SC_CTL+2,0,2);
          RIVAL(2); g_ad_ask=2; DRV(1400); CHECK(ad.mode==AD_AROUND && !gt.driver, "rival road: around: Jason's"); g_ad_ask=3; DRV(400);
          U64(GR_DRIVER+0x349)=0; RIVAL(2); DRV(2000); CHECK(!gt.driver && cg.autos, "rival road: another build of the game: Jason"); g_ad_ask=3; DRV(400);
          CHECK(ad_type("rival")==AD_RIVAL && ad_pick(AD_RIVAL)==AD_RIVAL && !strcmp(ad_key(AD_RIVAL),"rival"), "rival road: its name"); config_save(); g_ad_type=0; config_load(); CHECK(g_ad_type==AD_RIVAL, "rival road: kept in config.txt"); g_ad_type=t_; config_save(); U64(GR_CAR+0x23a)=k1; U64(GR_DRIVER+0x349)=k2; memset(&gr,0,sizeof gr); }
        g_ad_type=AD_LEON; cg.to[0]=0; cg.pos[0]=1000; cg.speed=20; cg.wflags=0; g_ad_ask=1; DRV(400); CHECK(ad.mode==AD_WAY && !le.fn[0] && cg.wflags==(LE_STYLE|0x4000000u) && cg.wgps==1, "leonida: not in this game: the usual way, the same style"); g_ad_ask=3; DRV(200);
        for(int i=0;i<LE_N;i++){ uint32_t q=LEF+i*0x100; memset(MEM+q-16,0xcc,0x110); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=(uint64_t[]){0xEBCABA7C80DBE5F2ull,0xCAC43A3DF62352DDull,0xF8608BD96BB7A1E7ull,0x20040CD6E8318D64ull}[i]; }
        memset(&le,0,sizeof le); memset(&lm,0,sizeof lm); cg.wflags=0; cg.autos=0; g_ad_ask=1; DRV(400); CHECK(lm.drives==1 && lm.style==0x104083u && lm.speed==50.f && lm.to[1]==7.f && !cg.wflags && !cg.autos && !ad.wants, "leonida: its own call, 180 km/h");
        DRV(4000); CHECK(lm.drives==1 && ad.mode==AD_WAY, "leonida: asked once"); g_le_kmh=120; DRV(600); CHECK(lm.drives==2 && lm.speed>33.2f && lm.speed<33.4f, "leonida: another speed: at once"); g_le_style=2; DRV(600); CHECK(lm.drives==3 && !(lm.style&(1u|128u|0x44000000u)), "leonida: another style: at once"); g_le_style=0; DRV(600); g_le_kmh=180; DRV(600);
        { int n_=lm.drives; cg.speed=0; for(int k=0;k<400&&cg.wflags==0&&ad.mode==AD_WAY;k++) DRV(400); CHECK(ad.mode==AD_WAY && lm.drives>n_ && cg.wflags==(LE_STYLE|0x4000000u), "leonida: stuck: helped loose, then the usual way"); cg.speed=20; DRV(2000); }
        cg.pos[0]=10; DRV(400); CHECK(ad.mode==AD_STOPPING && cg.temp==1, "leonida: there: brakes"); cg.n=0; *(uint16_t*)(MEM+SC_CTL+2)|=1; DRV(200); CHECK(ad.mode==AD_OFF && ASKED(SC_CLEAR), "leonida: the player takes over while it brakes: off at once");
        cg.pos[0]=1000; g_ad_ask=2; cg.wflags=0; DRV(400); CHECK(ad.mode==AD_AROUND && cg.wflags==LE_STYLE && cg.wspeed==50.f, "leonida: around, with its style"); g_ad_ask=3; DRV(200);
        { int s_=g_le_style; g_le_style=2; config_save(); g_ad_type=0; g_le_style=0; config_load(); CHECK(g_ad_type==AD_LEON && g_le_style==2 && g_le_kmh==180, "leonida: kept in config.txt"); g_le_style=s_; config_save(); }
        CHECK(!lm.levels && !lm.fit, "nitrous: off: nothing"); memset(&ni,0,sizeof ni); g_nitrous=1; lm.takes=1; DRV(34000); CHECK(lm.fit==1 && lm.has && lm.levels && lm.room==0.f && ni.fitted, "nitrous: fitted and kept full"); { int n_=lm.levels; DRV(6000); CHECK(lm.levels>n_+2 && lm.fit==1, "nitrous: again and again"); }
        g_nitrous=0; DRV(2000); CHECK(lm.gone==1 && !lm.has && !ni.car.a, "nitrous: off: taken out again"); g_nitrous=1; lm.takes=0; DRV(6000); CHECK(lm.fit==2 && lm.room==100.f, "nitrous: no part took: room in the car"); g_nitrous=0; DRV(2000); CHECK(lm.room==0.f && !ni.car.a, "nitrous: and that back");
        { /* handling.h */
          uint32_t vo=(uint32_t)(ln_obj((struct ent){cg.car,1})-MBASE), id=U32(vo+0x9c), k1=U32(0xdbf7fc4); uint64_t k2=U64(0xdbf7fd0), k3=U64(0xdbf7fe0), v0=0; const uint32_t TB=0xc612000, ST=0xc614000, BL=0xc616000, RC=0xc617000, TY=0xc617400; (void)v0;
          CHECK(ln_obj((struct ent){cg.car,1}), "handling: the car is found"); U32(vo+0x9c)=0x40002; U32(0xdbf7fc4)=0x40; U64(0xdbf7fd0)=MBASE+TB; U64(0xdbf7fe0)=MBASE+ST; memset(MEM+TB+2*2*0x40,0xff,0x80); *(uint16_t*)(MEM+TB+2*(2*0x40+0x10))=1; U64(ST+0x100)=MBASE+BL+0x300; U64(ST+0x108)=0x200; *(uint16_t*)(MEM+TB+2*(2*0x40+0x13))=3; U64(ST+0x130)=MBASE+BL-3*0x200; U64(ST+0x138)=0x200; ha_block=0;
          memset(MEM+BL,0,0x800); memset(MEM+RC,0,0x800); U32(BL+0x24)=3; U64(BL+0x28)=MBASE+BL+0x80; U64(BL+0x80)=0; U64(BL+0x88)=MBASE+RC+0x300; U64(RC+0x300)=MBASE+0xa20e530; U64(BL+0x90)=MBASE+RC; U64(RC)=MBASE+HA_KIND; F32(RC+8)=.6f; F32(RC+12)=1.f/.6f; U64(RC+0x1f8)=MBASE+TY; *(uint16_t*)(MEM+RC+0x200)=2; F32(TY+0x28)=2.f; F32(TY+0x34+0x28)=2.2f; F32(TY+0x68+0x28)=9.f;
          #define NEAR(a,b) (F32(a)>(b)-.001f&&F32(a)<(b)+.001f)
          memset(&ha,0,sizeof ha); { uint32_t a_=g_ai_slide; g_ai_slide=0; DRV(33000); CHECK(NEAR(RC+8,.6f)&&!ha.car.a, "handling: off: nothing"); g_ai_slide=1; DRV(1400); CHECK(F32(TY+0x28)==3.f&&F32(RC+8)==.6f, "handling: slides less: for the player too"); CHECK(ha_block==0x14, "handling: found among all of the car's blocks"); (void)a_; g_ai_slide=0; DRV(1400); } g_lock=2; g_slide=2; DRV(33000); CHECK(NEAR(RC+8,.75f)&&NEAR(RC+12,1/.75f)&&NEAR(TY+0x28,3.f)&&NEAR(TY+0x5c,3.3f)&&F32(TY+0x90)==9.f, "handling: the lock with its other half, and the tyres that there are");
          g_lock=1; g_slide=0; DRV(1400); CHECK(NEAR(RC+8,.45f)&&F32(TY+0x28)==2.f&&F32(TY+0x5c)==2.2f, "handling: another strength, from what was built"); F32(RC+8)=1.f; F32(RC+12)=1.f; g_lock=0; DRV(1400); CHECK(F32(RC+8)==1.f, "handling: off: what somebody else changed stays"); F32(RC+8)=.6f; F32(RC+12)=1.f/.6f;
          g_lock=3; DRV(2400); CHECK(NEAR(RC+8,.9f), "handling: x1.5"); g_ai_slide=1; g_ad_ask=2; DRV(1600); CHECK(ad.mode==AD_AROUND&&F32(RC+8)==.6f&&NEAR(RC+12,1/.6f)&&NEAR(TY+0x28,3.f), "handling: Auto Drive has the car: the lock as built, and it slides less"); g_ai_slide=0; DRV(1600); CHECK(F32(TY+0x28)==2.f, "handling: unless that is off"); g_ad_ask=3; DRV(2400); CHECK(NEAR(RC+8,.9f)&&F32(TY+0x28)==2.f, "handling: yours again");
          g_lock=0; DRV(1400); CHECK(F32(RC+8)==.6f&&!ha.car.a, "handling: off: as built"); F32(RC+12)=5.f; *(uint16_t*)(MEM+RC+0x200)=9; g_lock=3; g_slide=3; DRV(2400); CHECK(F32(RC+8)==.6f&&F32(TY+0x28)==2.f, "handling: numbers that make no sense: left alone");
          g_lock=g_slide=0; DRV(1400); U64(RC)=0; g_lock=3; DRV(2400); CHECK(F32(RC+8)==.6f, "handling: no such record: nothing"); g_lock=0; DRV(1400); U32(vo+0x9c)=id; U32(0xdbf7fc4)=k1; U64(0xdbf7fd0)=k2; U64(0xdbf7fe0)=k3; config_save(); }
        lm.has=1; g_nitrous=1; DRV(4000); g_nitrous=0; DRV(2000); CHECK(lm.has && lm.fit==2 && lm.gone==1, "nitrous: a car with its own keeps it"); config_save(); }
      cg.to[1]=0; U64(AI+0x78)=0;
      g_ad_ask=5; DRV(200); g_ad_ask=5; DRV(200); CHECK(!ln.on && !strcmp(g_ad_say,"nothing learned") && g_tx_kmh==126, "driver: pressed twice: off, what it knew stays"); g_ad_type=kt; }
    { /* how the police drive: another car, its task, and a pursuer */
      const uint32_t IX=0xd210200, ST=0xd210400, AI=0xd211000, OB=0xd216000, MG=0xd216400, TK=0xd216800, RC=0xd217000; int kf=cg.n;
      *(uint16_t*)(MEM+IX+2*(3+0x11))=1; U64(ST+0x110)=RC; U64(ST+0x118)=0x20; U32(RC+0x20+0x10)=0x20000; U32(OB+0x9c)=0x40003;
      U64(AI+0x100+8)=OB; U64(AI+0x100+0x78)=MG; U32(MG+0x10)=0; U64(MG+0x20)=TK; U64(TK+0x10)=OB; U32(TK+0xd0)=0xc0123; U32(TK+0x140)=0x40114083; F32(TK+0x1d4)=15.f;
      { FILE *f=fopen(XP_POLICE_LOG,"w"); fputs("2026-01-01 00:00:00 an earlier reading\n",f); fclose(f); }
      cg.n=0; g_ad_ask=6; DRV(3000); (void)kf; CHECK(pl.on && pl.n==1 && pl.t[0].type==0x123 && pl.t[0].style==0x114083 && pl.t[0].race==1 && pl.t[0].seen>1 && !pl.t[0].you && !ASKED(SC_DSTYLE) && !ASKED(SC_CLEAR), "police: a car in the traffic: read, not after anybody");
      U32(TK+0x140)=0x51b7b; F32(TK+0x1d4)=60.f; U64(TK+0x300)=0xd210000; DRV(3000); CHECK(pl.n==2 && pl.t[1].you>1 && pl.t[1].hi==60.f && pl.dumps==1, "police: one with the player's car in its task: after you");
      U64(TK+0x10)=1; { uint32_t n=pl.t[1].seen; DRV(3000); CHECK(pl.t[1].seen==n && pl.n==2, "police: a block that is not in use any more: left out"); }
      g_pl_flags=g_pl_kmh=g_pl_race=0; config_save(); config_load(); CHECK(g_pl_flags==0x170214 && g_pl_kmh==250 && g_pl_race==1,"police: a file without them: as measured on the console"); g_pl_flags=0; { int kt=g_ad_type; g_ad_type=6; g_ad_ask=1; cg.n=0; DRV(200); CHECK(ad.mode==AD_OFF && !strcmp(g_ad_say,"read the police first"), "police: does not start before");
      g_ad_ask=6; DRV(200); CHECK(!pl.on && !strcmp(g_ad_say,"police read") && g_pl_flags==0x51b7b && g_pl_kmh==216 && g_pl_race==1, "police: learned from the one after you, not from the traffic");
      { static char l[200000]; HTTP("GET /api/log?police=1 HTTP/1.1\r\n\r\n", l); CHECK(strstr(l,"an earlier reading\n") && strstr(l,"== start: reading") && strstr(l,"after you: type 0x123, style 0x00051b7b") && strstr(l,"dump task") && strstr(l,"== end: police read =="), "police: all of it in its own log, after the earlier ones"); HTTP("GET /api/log?all=1 HTTP/1.1\r\n\r\n", l); CHECK(strstr(l,"\n== police.log ==\n2026-01-01 00:00:00 an earlier"), "police: among all of the logs"); remove(XP_POLICE_LOG); HTTP("GET /api/log?police=1 HTTP/1.1\r\n\r\n", l); CHECK(strstr(l,"Nothing yet"), "police: no reading yet: says so"); g_ad_ask=0; HTTP("POST /api/car?c=learn HTTP/1.1\r\n\r\n", l); CHECK(strstr(l,"400") && !g_ad_ask, "web: learn from the driver is gone"); }
      g_pl_flags=g_pl_kmh=g_pl_race=0; config_load(); CHECK(g_pl_flags==0x51b7b && g_pl_kmh==216 && g_pl_race==1, "police: kept in config.txt"); g_ad_type=6; cg.car=0xCA; cg.seat=0x3E; cg.speed=20; g_ad_ask=2; DRV(2000);
      CHECK(ad.mode==AD_AROUND && cg.style==0x51b7b && cg.cruise==120.f && cg.racing==1 && cg.racemod==0.f, "police: drives like that"); g_ad_ask=3; DRV(400); CHECK(!cg.racing && ad.mode==AD_OFF, "police: off");
      g_ad_ask=6; DRV(400); g_ad_ask=6; DRV(400); CHECK(g_pl_flags==0x51b7b && !strcmp(g_ad_say,"nobody was after you"), "police: nobody: what it knew stays"); { uint64_t o=U64(TK+0x10), y=U64(TK+0x300); U64(TK+0x10)=U64(AI+0x100+8); U64(TK+0x300)=0; U32(TK+0x140)=0x170214; F32(TK+0x1d4)=69.4f; g_ad_ask=6; DRV(9000); g_ad_ask=6; DRV(400); CHECK(g_pl_flags==0x170214 && g_pl_kmh==250 && g_pl_race==1 && !strcmp(g_ad_say,"police read"), "police: after you, without you in their task: learned"); U32(TK+0x140)=0x114083; g_ad_ask=6; DRV(9000); g_ad_ask=6; DRV(400); CHECK(!strcmp(g_ad_say,"nobody was after you"), "police: the traffic is not taken for them"); U64(TK+0x10)=o; U64(TK+0x300)=y; } g_ad_type=kt; g_pl_flags=g_pl_kmh=g_pl_race=0; config_save(); } U64(AI+0x178)=0; }
    { /* sprint.h */
      #define SPR(ms) do{ for(unsigned long e=T+(ms);T<e;) sprint_tick(77,0,T+=200); }while(0)
      uint32_t ks=g_sprint; g_sprint=1; memset(&si,0,sizeof si); cg.pf[0]=0; cg.pf[1]=1; cg.sets=0; U64(0x06b5a986)=0; SPR(40000); CHECK(si.in==-1 && !cg.sets, "sprint: another game: nothing asked");
      memset(&si,0,sizeof si); U64(0x06b5a986)=0x376d4aec811acee7ull; U64(0x06b5beb2)=0x40be3b9ce6ec01b3ull; SPR(28000); CHECK(!cg.sets, "sprint: waits for the game's start"); SPR(4000); CHECK(cg.pf[0]==1 && cg.pf[1]==0 && cg.sets==2 && si.said, "sprint: may run indoors, no slow walk in shops");
      SPR(5000); CHECK(cg.sets==2, "sprint: as it should be: only looks"); cg.pf[0]=0; SPR(1000); CHECK(cg.pf[0]==1, "sprint: a script took it: given back");
      cg.who=0x4E; cg.pf[0]=0; cg.pf[1]=0; SPR(1000); CHECK(cg.pf[0]==1 && !si.own[0] && !si.own[1] && si.me.a==0x4E, "sprint: the other of the two"); g_sprint=0; SPR(1000); CHECK(!cg.pf[0] && !cg.pf[1] && !si.had, "sprint: off: their own flags back"); { int n=cg.sets; SPR(3000); CHECK(cg.sets==n, "sprint: off"); }
      { uint64_t kc=cg.car; cg.car=0; for(int i=0;i<SI_N;i++){ uint32_t q=SIN+i*0x100; memset(MEM+q-16,0xcc,0x100); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=SI_ID[i]; } CHECK(!sq_set, "sprint: no pace without its functions");
        g_sprint=1; si.found=0; SPR(2000); CHECK(si.found==1&&!sq_set&&!sq_free, "sprint: outside: the pace left alone"); sq_in=1; SPR(1600); CHECK(sq_set&&sq_pace==3.f&&si.held, "sprint: inside: a sprint"); { int n=sq_set; SPR(2000); CHECK(sq_set>=n+4, "sprint: inside: again and again"); }
        sq_in=0; SPR(1600); CHECK(sq_free==1&&!si.held, "sprint: outside again: let go, once"); sq_in=1; SPR(1600); cg.car=kc?kc:0xCA; SPR(1600); CHECK(sq_free==2&&!si.held, "sprint: in a vehicle: let go"); cg.car=0; SPR(1600); g_sprint=0; SPR(1000); CHECK(sq_free==3&&!si.held, "sprint: turned off: let go"); sq_in=0; cg.car=kc; si.found=-1; }
      g_sprint=0; config_save(); g_sprint=1; config_load(); CHECK(!g_sprint, "sprint: kept in config.txt"); config_defaults(); CHECK(g_sprint==1, "sprint: on unless turned off"); g_sprint=ks; config_save(); config_load(); cg.who=0; memset(&si,0,sizeof si); }
    { /* trip.h: hotels and Skip Trip */
      for(int i=0;i<TF_N;i++){ uint32_t q=TS+i*0x100; memset(MEM+q-16,0xcc,0x100); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=TF[i].id; }
      #define TRP(ms) do{ for(unsigned long e=T+(ms);T<e;) calls_tick(77,0,T+=200); }while(0)
      uint64_t kc=cg.car; int kw=cg.way; float kp[4], kt[4]; memcpy(kp,cg.pos,16); memcpy(kt,cg.to,16); int kh=g_hotel, kg=g_way; g_hotel=1; g_way=0; g_ad_ask=3; TRP(1000); memset(&ht,0,sizeof ht); memset(&tf,0,sizeof tf);
      #define AT(x,y,z,h) do{ cg.pos[0]=(x); cg.pos[1]=(y); cg.pos[2]=(z); tw.head=(h); }while(0)
      #define PRESS(b) do{ *(uint16_t*)(MEM+SC_CTL+2)|=(b); }while(0)
      { uint32_t q=0x06ff8000, g=0; uint64_t id=0x1122334455667788ull; uint8_t kb[0x300]; memcpy(kb,MEM+q,0x300); memset(MEM+q,0xcc,0x300); /* as in the game: the id on the side, then a jump back */
        memcpy(MEM+q+0x40,"\x55\x48\x89\xe5",4); MEM[q+0x250]=0x48; MEM[q+0x251]=0xb9; U64(q+0x252)=id; memcpy(MEM+q+0x25a,"\x48\x89\x08\xe9",4); U32(q+0x25e)=(uint32_t)(0x6d-0x262);
        gw_find(&id,&g,1); CHECK(g==q+0x40, "ids: the function that the code jumps back into"); U32(q+0x25e)=(uint32_t)(0x146-0x262); gw_find(&id,&g,1); CHECK(!g, "ids: never the one before it"); 
        MEM[q+0x25d]=0xeb; MEM[q+0x25e]=(uint8_t)(0x1f0-0x25f); memcpy(MEM+q+0x1d0,"\x55\x48\x89\xe5",4); gw_find(&id,&g,1); CHECK(g==q+0x1d0, "ids: a short jump"); memcpy(MEM+q,kb,0x300); }
      cg.car=0; tw.loaded=1; AT(-467,1250,3.85f,1.5f); TRP(40000); CHECK(tf.in==1 && !ht.on && tf.fn[TF_BLINK]==TS+TF_BLINK*0x100, "travel: the game's functions found by their ids");
      AT(-467.5f,1232,3.85f,4.6f); TRP(2000); CHECK(!ht.on, "hotel: back turned to the door: nothing");
      AT(-467.5f,1232,3.85f,1.4f); TRP(1000); CHECK(ht.on==1 && !strcmp(ht.what[0],"Room") && !ht.what[1] && !ht.what[2] && ad.pad, "hotel: turned to it: the choice, and the controller is read");
      PRESS(1); TRP(1000); CHECK(ht.on && !tv.step, "hotel: the stick is no choice"); PRESS(0x10); TRP(600); CHECK(ht.on && !tv.step, "hotel: a direction that is no choice"); tw.ground=7.f; PRESS(0x40); TRP(1200);
      CHECK(tw.dark && tw.still && !tw.car && tw.at[0]==-476.02f && tw.at[2]>8.04f && tw.at[2]<8.06f && tw.head>5.44f && tw.head<5.45f && !ht.on && ad.pad && U32(SC_PADBLK)==0x40, "hotel: D-pad Down: dark, held still, in the room with the back to its door"); CHECK(sc.lost==0, "hotel: every call answered");
      TRP(1200); CHECK(!tw.still && tw.dark, "hotel: let go while it is still dark"); TRP(2400); CHECK(!tw.dark && tv.step==0 && !strcmp(g_tv_say,"there"), "hotel: and light again"); TRP(3000); CHECK(!ht.on, "hotel: on arrival nothing is offered");
      AT(-476,1240,8.05f,2.3f); TRP(1000); AT(-476,1231,8.05f,2.3f); TRP(1000); CHECK(ht.on && !strcmp(ht.what[0],"Parking lot") && !strcmp(ht.what[2],"Lobby"), "hotel: at the room's door: two ways"); CHECK(U32(SC_PADBLK)==0x50, "hotel: the choice's buttons are not the game's: Up would open the phone");
      { ph.in=1; ph.pid=sc.pid; ph.obj=1; ht_tick(77,0,T); CHECK(ht.on && !U32(SC_PADBLK), "hotel: the phone is up: they are the phone's"); ht_go(2,T); CHECK(!tv.step && strstr(g_tv_say,"phone away"), "hotel: no trip while the phone is up"); memset(&ph,0,sizeof ph); TRP(200); CHECK(U32(SC_PADBLK)==0x50, "hotel: put away: ours again"); }
      PRESS(0x1000); TRP(400); CHECK(!U32(SC_PADBLK), "hotel: declined: they are the game's again"); CHECK(!ht.on, "hotel: triangle is the game's own elevator"); AT(-476,1240,8.05f,2.3f); TRP(1000); AT(-476,1231,8.05f,2.3f); TRP(1000); CHECK(!ht.on, "hotel: quiet for a while after it"); TRP(20000); AT(-476,1240,8.05f,2.3f); TRP(1000); AT(-476,1231,8.05f,2.3f); TRP(1000);
      { float w[3]={cg.pos[0],cg.pos[1],cg.pos[2]}; tw.ground=2.9f; g_tv_ask=2; TRP(14000); CHECK(lt.back&&!lt.looks&&!tv.step&&(cg.pos[0]!=w[0]||cg.pos[1]!=w[1]), "back: a trip leaves a way back"); tw.ground=w[2]-1; g_tv_ask=6; TRP(6000); CHECK(!tv.step&&!lt.back&&cg.pos[0]==w[0]&&cg.pos[1]==w[1]&&!tw.dark&&!tw.still, "back: at the door it began at"); tw.at[0]=0; g_tv_ask=6; TRP(2000); CHECK(!tv.step&&tw.at[0]==0&&strstr(g_tv_say,"no trip"), "back: once");
        AT(-476,1240,8.05f,2.3f); TRP(1500); AT(-476,1231,8.05f,2.3f); TRP(1500); }
      { AT(-476,1240,8.05f,2.3f); TRP(25000); AT(-476,1231,8.05f,2.3f); TRP(1000); CHECK(ht.on, "hotel: up: the choice"); tw.stuck=2; tw.ground=3.f; PRESS(0x10); TRP(200); CHECK(tv.step && U32(SC_PADBLK)==0x50, "hotel: D-pad Up: goes, and the game does not see it");
        while(tv.step) TRP(200); PRESS(0x10); TRP(200); CHECK(U32(SC_PADBLK)==0x50 && ad.pad, "hotel: Up is still held: still not the game's"); TRP(400); CHECK(!U32(SC_PADBLK) && !ad.pad && !ht.kept, "hotel: let go: the game's again");
        CHECK(tw.dark, "hotel: a screen that stays dark"); TRP(6000); CHECK(!tw.dark && !li.looks, "hotel: is made light again"); }
      tw.ground=3.f; g_tv_ask=2+2; TRP(6000); CHECK(tw.at[0]==-465.72f && tw.head==4.680f && !tw.dark, "hotel: a choice from the web page"); AT(-5.07f,-952.36f,164.36f,1.5f); TRP(3000); CHECK(ht.on==3 && ht.what[0] && ht.what[1] && ht.what[2] && !strcmp(ht.what[3],"Lobby"), "hotel: the sky garage: three floors and the lobby"); tw.loaded=0; PRESS(0x20); TRP(3000); CHECK(tw.at[2]>189.15f && tw.at[2]<189.17f && tw.still && tw.dark, "hotel: the floor is not there yet: held"); tw.loaded=1; tw.ground=188.2f; TRP(3000); CHECK(!tw.still && !tw.dark, "hotel: then let go");
      { /* The Y Hotel's corridor, 2.70 m high; then something in the way: whoever is put within .8 m of it hangs in it */
        tw.roof=27.48f; tw.ground=24.78f; ht.on=0; AT(1960.37f,1580,4.54f,6.1f); TRP(3000); AT(1960.37f,1573,4.54f,6.1f); TRP(1500); CHECK(ht.on==2, "hotel: The Y Hotel"); PRESS(0x40); TRP(8000);
        CHECK(!tv.step && !tw.dark && !tw.still && !tv.alt && tw.at[1]==1585.73f && cg.pos[2]-24.78f>.95f && cg.pos[2]-24.78f<1.15f && !strcmp(g_tv_say,"there"), "hotel: The Y Hotel: the feet on the floor, the head not in the ceiling"); tw.roof=0;
        tw.raw=1; AT(1960.37f,1580,4.54f,6.1f); TRP(3000); AT(1960.37f,1573,4.54f,6.1f); TRP(1500); PRESS(0x40); TRP(9000); CHECK(!tv.step && !tw.dark && !tw.still && tv.plain && cg.pos[2]>25.7f && cg.pos[2]<25.74f, "hotel: a game that takes the height as given: not under the floor"); tw.raw=0;
        tw.door=1; tw.dx=1999.44f;
        tw.dy=1585.8f; AT(1960.37f,1580,4.54f,6.1f); TRP(3000); AT(1960.37f,1573,4.54f,6.1f); TRP(1500); CHECK(ht.on==2, "hotel: once more"); PRESS(0x40); TRP(9000);
        CHECK(!tv.step && !tw.dark && tw.at[1]<1584.6f && tw.at[1]>1584.4f && tw.at[0]>1999.4f && tw.at[0]<1999.6f, "hotel: put into something: beside it, away from the door");
        tw.door=9; AT(1960.37f,1580,4.54f,6.1f); TRP(3000); AT(1960.37f,1573,4.54f,6.1f); TRP(1500); PRESS(0x40); TRP(16000); CHECK(!tv.step && !tw.dark && !tw.still && tw.at[1]==1573.f && strstr(g_tv_say,"no room"), "hotel: no room anywhere: back where the trip began");
        tw.door=0; AT(1960.37f,1580,4.54f,6.1f); TRP(3000); AT(1960.37f,1573,4.54f,6.1f); TRP(1500); PRESS(0x40); TRP(3600); while(tv.step) TRP(200); cg.pos[2]=26.75f; tw.top=27.48f; TRP(1000); tw.top=0; TRP(14000); CHECK(tw.at[1]==1573.f && !tv.step && !tw.dark, "hotel: the door comes afterwards: back by itself"); tw.ground=188.2f; }
      AT(-5.07f,-952.36f,164.36f,1.5f); TRP(3000); AT(-5.07f,-940,164.36f,1.5f); TRP(1000); AT(-5.07f,-952.36f,164.36f,1.5f); TRP(1000); CHECK(ht.on, "hotel: again"); PRESS(0x40); TRP(400); cg.paused=1; TRP(60000); CHECK(tv.step==TV_END && tw.dark, "hotel: paused on the way: it is not left like that"); cg.paused=0; TRP(3000); CHECK(!tv.step && !tw.dark && !tw.still, "hotel: after the pause light again, and not held"); g_hotel=0; AT(-476,1231,8.05f,2.3f); TRP(3000); CHECK(!ht.on, "hotel: turned off");
      fl.pid=sc.pid; fl.in=1; fl.stars=0; cg.car=0xCA; cg.seat=0x3E; cg.way=0; AT(1000,0,9,1); g_tv_ask=1; TRP(400); CHECK(!tv.step && strstr(g_tv_say,"put a waypoint"), "skip: no waypoint"); cg.way=1; cg.to[0]=950; cg.to[1]=0; g_tv_ask=1; TRP(400); CHECK(!tv.step && strstr(g_tv_say,"already there"), "skip: too near");
      cg.to[0]=-2000; cg.to[1]=500; tw.loaded=0; g_tv_ask=1; TRP(3000); CHECK(tw.dark && tw.still && tw.car && cg.pos[0]==-2000.f && cg.pos[1]==500.f && tv.step==TV_LOAD, "skip: dark, there and held still while the game loads"); tw.loaded=1; tw.ground=7.2f; TRP(400); CHECK(tw.car && tw.at[0]==-1995.f && tw.at[1]==500.f && tw.at[2]>7.9f && tw.at[2]<8.1f && !tw.still, "skip: on the road by the waypoint"); TRP(2000); CHECK(!tw.dark && !tv.step && tw.clock>4000 && tw.clock<5200, "skip: light again, the clock as after the trip"); cg.pos[2]=-60; tw.loaded=0; TRP(3000); CHECK(cg.pos[2]==-60.f && cl.looks, "skip: fell through the road, no ground yet: waits"); tw.loaded=1; TRP(2500); CHECK(cl.again==1 && cg.pos[2]>7.9f && cg.pos[2]<8.1f && !tw.still, "skip: and is put on it again"); TRP(9000); CHECK(!cl.looks && cl.again==1, "skip: once");
      AT(1000,0,9,1); tw.loaded=0; g_tv_ask=1; TRP(17500); CHECK(tv.step==TV_END && tw.still && tw.dark && cg.pos[0]==1000.f, "skip: back, held until the ground is there again"); TRP(9000); CHECK(!tv.step && !tw.dark && !tw.still && cg.pos[0]==1000.f && strstr(g_tv_say,"no road"), "skip: nothing there: still where you were"); tw.loaded=1;
      { const uint32_t GM_=0xd214000, SL_=0xd300000; uint64_t w0=U64(RC_ROUTES), w1=U64(GM_+0x30); U64(RC_ROUTES)=GM_; U64(GM_+0x30)=SL_; U32(SL_+0x10)=3; float L_[3][3]={{1000,0,5},{-1900,400,5},{-1900,440,7}}; for(int i=0;i<3;i++) memcpy(MEM+SL_+0xa0+16*i,L_[i],12);
        AT(1000,0,9,1); cg.noroad=1; g_tv_ask=1; TRP(4500); CHECK(tv.step==TV_LOAD && tv.ends==1 && cg.pos[0]==-2000.f, "skip: no road known near the waypoint: waits a little"); TRP(4500); CHECK(tw.at[0]==-1900.f && tw.at[1]==440.f && !tw.still && tw.head>-.01f && tw.head<.01f, "skip: then the end of the GPS line, the way it goes"); TRP(3000); CHECK(!tv.step && !tw.dark, "skip: and is over"); cg.noroad=0;
        AT(1000,0,9,1); tw.only=1; tw.ox=-1995; g_tv_ask=1; TRP(6500); CHECK(!tv.step && !tw.dark && !tw.still && tw.at[0]==-1995.f, "skip: a road whose ground comes only when you are there"); AT(1000,0,9,1); tw.ox=-1900; g_tv_ask=1; TRP(13500); CHECK(!tv.step && !tw.still && tw.at[0]==-1900.f, "skip: no ground at that road: the end of the GPS line"); tw.only=0; U64(RC_ROUTES)=w0; U64(GM_+0x30)=w1; }
      { int ka=g_ad_type; g_ad_type=2; cg.speed=20; g_ad_ask=1; TRP(3000); CHECK(ad.mode==AD_WAY, "skip: on the way"); PRESS(0x40); TRP(1000); PRESS(0x40); TRP(1000); PRESS(0x80); TRP(1000); PRESS(4); TRP(1000); CHECK(ad.mode==AD_WAY && !tv.step, "skip: D-pad Down, or Left or R3 alone: the game's own"); PRESS(0x80); TRP(300); PRESS(4); TRP(600); CHECK(tv.step && ad.mode==AD_OFF, "skip: Left and R3, not quite at once: skips"); TRP(6000); CHECK(!tv.step && !tw.dark && tw.at[0]==-1995.f, "skip: there"); g_ad_type=ka;
        cg.pos[0]=1000; cg.pos[1]=500; cg.speed=20; int gf=g_flee; g_flee=1; g_ad_ask=1; TRP(1600); cg.stars=5; for(int i=0;i<40&&ad.mode!=AD_FLEE;i++) TRP(400); CHECK(ad.mode==AD_FLEE, "skip: the police are after you"); PRESS(0x84); TRP(600); CHECK(tv.step && ad.mode==AD_OFF, "skip: also while it flees from them"); TRP(8000); CHECK(!tv.step && !tw.dark, "skip: and is over"); cg.stars=0; g_flee=gf; }
      { int f=g_flash; struct ent e={0xCA,1}; tw.beam=tw.blink=0; memset(&fp,0,sizeof fp); g_flash=2; fp_flash(e,T); TRP(2000); CHECK(tw.beam==3 && tw.blink==6 && !fp.n, "flash: three times, the indicators too"); fp_flash(e,T); TRP(400); CHECK(tw.beam==3, "flash: not again at once"); T+=5000; g_flash=1; fp_flash(e,T); TRP(2000); CHECK(tw.beam==6 && tw.blink==6, "flash: only the headlights"); T+=5000; g_flash=0; fp_flash(e,T); TRP(1000); CHECK(tw.beam==6, "flash: off"); g_flash=f; }
      g_hotel=0; g_flash=1; config_save(); g_hotel=1; g_flash=2; config_load(); CHECK(!g_hotel && g_flash==1, "travel: kept in config.txt"); config_defaults(); CHECK(g_hotel==1 && g_flash==2, "travel: on unless turned off");
      cg.car=kc; cg.way=kw; memcpy(cg.pos,kp,16); memcpy(cg.to,kt,16); g_way=kg; g_hotel=0; g_flash=2; config_save(); config_load(); (void)kh; }
    { /* give_way.h: my car, one ahead of it; places move as the cars drive */
      const uint32_t IX=0xd210200, ST=0xd210400, AI=0xd211000, VO=0xd210000, OB=0xd216000, MG=0xd216400, TK=0xd216800, TB=0xd200000, LS=0xd217800; int kt=g_ad_type, kw=g_way; float my=0, oy=60, ox=0, ov=10;
      static const uint32_t fa[3]={0x6a81230,0x6a80100,0x6c50ad0}, fi[3]={0x90,0x62,0x72}; static const uint64_t id[3]={GW_ID_NEAR,GW_ID_POP,GW_ID_STRAIGHT};
      for(int i=0;i<3;i++){ memset(MEM+fa[i]-16,0xcc,0x100); memcpy(MEM+fa[i],"\x55\x48\x89\xe5",4); MEM[fa[i]+fi[i]]=0x48; MEM[fa[i]+fi[i]+1]=0xb9; U64(fa[i]+fi[i]+2)=id[i]; }
      { struct ent e={0xCC,5}; uint32_t h=ln_hash(e), t=TB+(h>>7&3)*0x190; int k=6; MEM[t+k]=h&127; U64(t+16+k*24)=e.a; U64(t+24+k*24)=e.b; U64(t+32+k*24)=LS+0x80; U64(LS+0x80+0x18)=OB; U64(OB+0x10)=LS; U64(LS)=LS+0x40; U64(LS+8)=LS+0x10; U64(LS+0x40+8)=0x99; U64(LS+0x10)=LS+0x60; U64(LS+0x18)=0; U64(LS+0x60+8)=e.a; U64(LS+0x60+16)=e.b; }
      MEM[VO+0x30]=MEM[OB+0x30]=2; U32(VO+0x9c)=0x40002; U32(OB+0x9c)=0x40003; U64(AI+0x100+8)=OB; U64(AI+0x100+0x78)=MG; U32(MG+0x10)=0; U64(MG+0x20)=TK; memset(MEM+TK,0,0x400); U64(TK+0x10)=OB; U32(TK+0x140)=0x114083;
      #define SQ(o,x,y) do{ int a_=(int)__builtin_floorf(((x)+16)/32), b_=(int)__builtin_floorf(((y)+16)/32); F32((o)+0x70)=(x)-32*a_; F32((o)+0x74)=(y)-32*b_; U32((o)+0x7c)=(uint32_t)(a_&0xffff)|(uint32_t)b_<<16; }while(0)
      { uint32_t id; float p[3]; SQ(VO,-1234.5f,4321.25f); CHECK(!gw_place(sc.base+VO,&id,p) && p[0]==-1234.5f && p[1]==4321.25f && F32(VO+0x70)>=-16.f && F32(VO+0x70)<16.f, "traffic: a place is a square of 32 m and the metres in it"); }
      #define GO(ms) do{ for(int q_=0;q_<(ms);q_+=200){ my+=cg.speed*.2f; oy+=ov*.2f; SQ(VO,0,my); SQ(OB,ox,oy); DRV(200); } }while(0)
      cg.car=0xCA; cg.seat=0x3E; cg.speed=25; cg.pop=6; memset(&gw,0,sizeof gw); g_way=1; g_ad_type=7; g_ad_ask=2; GO(2200);
      CHECK(gw.in==1 && gw.near==0x6a81230 && gw.pop==0x6a80100, "traffic: the game's functions found by their ids"); CHECK(cg.straights>=1 && cg.sdrv==0xDD && cg.sv==GW_FAST && cg.sx>2.4f && cg.sx<2.6f && cg.sy>oy+5 && gw.on==1, "traffic: the one ahead: 2.5 m to the right, flat out"); CHECK(tw.beam>6, "traffic: and is flashed at");
      ox=2; GO(1200); CHECK(cg.straights>1 && gw.room==1 && !cg.wanders && cg.sx>2.4f && cg.sx<2.6f && cg.sv>9.5f && cg.sv<10.5f, "traffic: aside: it goes on beside its old line, at its own speed"); for(int i=0;i<30&&!cg.wanders;i++) GO(200); CHECK(cg.wanders==1 && cg.wfl==0x104083 && my>oy+7.9f && !gw.on, "traffic: passed: back into the traffic");
      #define AGAIN(dx,v0) do{ g_ad_ask=3; GO(1000); my=0; oy=60; ox=(dx); ov=(v0); cg.straights=cg.wanders=0; T+=20000; g_ad_ask=2; GO(2200); }while(0)
      AGAIN(-3,10); CHECK(cg.straights>=1 && cg.sx<-5.4f && cg.sx>-5.6f, "traffic: one to the left goes left"); g_ad_ask=3; GO(1000); CHECK(cg.wanders==1 && !gw.on && ad.mode==AD_OFF, "traffic: Auto Drive off: sent back at once");
      AGAIN(0,-10); CHECK(cg.straights==1 && cg.sx<-2.4f && cg.sv<3.1f, "traffic: oncoming in the way: to its own right, slower");
      g_half=1; AGAIN(0,10); CHECK(cg.straights && !gw.mine2, "traffic: a driver with the same first half as you is another one"); g_half=0;
      { uint64_t l=U64(OB+0x10); U64(OB+0x10)=0; AGAIN(0,10); CHECK(!cg.straights && gw.shy, "traffic: one without an id cannot be asked, and is counted");
        cg.list=0xd2a0000; memset(MEM+cg.list,0,0x300); U32(cg.list+8)=0x200002; U32(cg.list+16)=16; U64(cg.list+0x28)=0xDEAD; U64(cg.list+0x38)=0xCC; U64(cg.list+0x40)=5; AGAIN(0,10); CHECK(cg.straights>=1 && gw.listed==1, "traffic: its id is in the game's own list of the cars around");
        U32(cg.list+16)=8; gw.listed=0; AGAIN(0,10); CHECK(!cg.straights, "traffic: a list that is something else is not read"); cg.list=0; U64(OB+0x10)=l; }
      cg.pop=3; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: a patrol too"); cg.pop=8; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: a delivery too"); cg.pop=7; AGAIN(0,10); CHECK(!cg.straights && gw.no, "traffic: a car of the story is left alone"); cg.pop=6;
      U32(TK+0x140)=0x51b7b; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: the police too"); U32(TK+0x140)=0x114083; U64(TK+0x300)=VO; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: one after you too"); U64(TK+0x300)=0;
      AGAIN(-7,-10); CHECK(cg.straights>=1, "traffic: oncoming in its own lane too");
      F32(OB+0x50)=0.8f; F32(OB+0x54)=0.6f; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: one that changes lanes too"); ov=0; F32(OB+0x50)=1; F32(OB+0x54)=0; AGAIN(0,0); CHECK(!cg.straights && gw.cross, "traffic: one across the road is left alone, and counted");
      F32(OB+0x50)=-1; F32(OB+0x54)=0; cg.temp=0; AGAIN(20,0); CHECK(cg.temp==27 && !cg.straights && gw.on==1, "traffic: one about to cross your way brakes"); for(int i=0;i<20&&!cg.wanders;i++) GO(200); CHECK(cg.wanders==1 && my>oy+2.9f && !gw.on, "traffic: and drives on when you are through");
      F32(OB+0x50)=1; cg.temp=0; AGAIN(20,0); CHECK(cg.temp!=27 && !gw.on, "traffic: one on its way from yours is left alone");
      F32(OB+0x50)=0; F32(OB+0x54)=1; memset(gw.c,0,sizeof gw.c); AGAIN(0,0); CHECK(cg.straights>=1, "traffic: one that was never seen moving: by its nose"); AGAIN(0,40); CHECK(cg.straights>=1, "traffic: a faster one too"); F32(OB+0x54)=0;
      AGAIN(12,10); CHECK(!cg.straights, "traffic: another road: left alone"); cg.hx=0; cg.hy=1; AGAIN(0,0); CHECK(cg.straights>=1 && cg.sx>2.4f && cg.sv==GW_FAST, "traffic: one that stands still too"); g_way=0; AGAIN(0,10); CHECK(!cg.straights, "traffic: turned off"); g_way=1; g_ad_type=0; AGAIN(0,10); CHECK(!cg.straights, "traffic: not for calm"); g_ad_type=7;
      #define FAR(oy0,v0) do{ g_ad_ask=3; GO(1000); my=0; oy=(oy0); ox=0; ov=(v0); cg.straights=cg.wanders=0; T+=20000; g_ad_ask=2; GO(1600); }while(0)
      FAR(150,25); CHECK(!cg.straights, "traffic: 150 m ahead at 90 km/h: not yet"); FAR(118,25); CHECK(cg.straights>=1, "traffic: 118 m ahead at 90 km/h: asked (5 s)");
      cg.speed=50; FAR(178,50); CHECK(!cg.straights, "traffic: never over 170 m"); FAR(160,50); CHECK(cg.straights>=1, "traffic: 160 m ahead at 180 km/h: asked"); cg.speed=25;
      AGAIN(0,10); CHECK(gw.on==1,"traffic: asked"); ov=10; cg.speed=0; GO(6000); CHECK(!gw.on && cg.wanders==1, "traffic: not passed in time: back"); cg.speed=25;
      AGAIN(0,10); CHECK(gw.on==1, "traffic: before the mission"); MEM[GW_MISSION]=1; cg.wanders=0; GO(600); CHECK(!gw.on && cg.wanders==1 && gw.rest, "traffic: a mission: sent back"); AGAIN(0,10); CHECK(!cg.straights && !gw.on, "traffic: a mission: none is asked"); MEM[GW_MISSION]=7; AGAIN(0,10); CHECK(cg.straights>=1, "traffic: another value is no mission"); MEM[GW_MISSION]=0; AGAIN(0,10); CHECK(cg.straights>=1 && !gw.rest, "traffic: after the mission: asked again");
      AGAIN(0,10); cg.paused=1; g_ad_ask=3; GO(1000); CHECK(gw.on==1, "traffic: stopped in a pause: still to be sent back"); cg.paused=0; GO(1600); CHECK(!gw.on && cg.wanders==1, "traffic: and sent back after it");
      g_ad_ask=3; GO(1000); g_way=1; cg.straights=0; my=0; oy=60; T+=20000; GO(3000); CHECK(!cg.straights, "traffic: your own driving: only when chosen"); g_way=2; my=0; oy=60; T+=20000; GO(3400); CHECK(cg.straights>=1, "traffic: your own driving"); cg.car=0; GO(4000); CHECK(!gw.on, "traffic: out of the car: back"); cg.car=0xCA;
      { int w=g_way; g_way=0; g_ad_ask=3; GO(1000); U64(0xd211078)=0xd212000; U32(0xd212010)=1; U64(0xd212028)=0xd213000; cg.way=1; cg.pos[0]=1000; cg.to[0]=cg.to[1]=0; cg.speed=30; cg.temp=0;
      cg.hx=0; cg.hy=1; SQ(VO,0,100); SQ(OB,0,200); g_ad_type=7; g_ad_ask=1; DRV(3000); CHECK(ad.ap==2 && !ad.hit, "crash: drives");
      cg.autos=0; cg.vclear=0; cg.engine=1; cg.speed=0; DRV(1600); CHECK(ad.hit && ad.backing && cg.temp==3 && cg.vclear==1 && cg.starts==1, "crash: backs up within 1.6 s, the engine on again"); DRV(1400); CHECK(!ad.hit==0 && cg.autos>=2 && cg.amode==3, "crash: and drives on the same way"); cg.speed=20; DRV(3000); CHECK(ad.ap==2 && !ad.hit && !ad.tries, "crash: over");
      cg.temp=0; for(int v=16;v>0;v-=2){ cg.speed=v; DRV(400); } cg.speed=0; DRV(3600); CHECK(!cg.temp && !ad.hit && !ad.near, "crash: an ordinary stop is none: waits"); cg.speed=20; DRV(1200); for(int v=16;v>0;v-=4){ cg.speed=v; DRV(400); } cg.speed=0; cg.style=0; U32(0xd213140)=0x44180014; DRV(1200); CHECK(!cg.temp && ad.near && ad.push && cg.style==0x44180010 && cg.cruise==10.f, "round: braked hard, stands: no more waiting for the car ahead"); DRV(1600); CHECK(!cg.temp, "round: gets its time"); DRV(1800); CHECK(cg.temp==3 && !ad.hit, "round: did not help: backs up, without a crash"); cg.speed=20; DRV(3000); CHECK(!ad.near && !ad.tries, "near: over");
      cg.temp=0; for(int v=16;v>0;v-=4){ cg.speed=v; DRV(400); } cg.speed=0; DRV(1200); CHECK(ad.push, "round: again"); cg.speed=9; DRV(3000); CHECK(ad.push && !cg.temp, "round: on the way round"); DRV(2400); CHECK(!ad.push && cg.style==0x44180014 && cg.cruise>79.f, "round: after 5 s its own style and speed again"); cg.speed=20; DRV(2000);
      cg.temp=0; SQ(OB,.5f,94); cg.speed=30; DRV(800); cg.speed=0; DRV(12000); CHECK(ad.hit && ad.blocked && !cg.temp && !ad.backing && ad.mode==AD_WAY, "behind: a car stands there: does not back up"); SQ(OB,4,94); DRV(3400); CHECK(cg.temp==3, "behind: beside is not behind: backs up"); cg.speed=20; DRV(4000); CHECK(!ad.blocked && !ad.tries, "behind: over");
      { struct ent e={0xCA,1}; uint64_t me=ln_obj(e); CHECK(me==VO && !gw_behind(e,1200), "behind: nobody"); SQ(OB,0,94); CHECK(gw_behind(e,1200), "behind: from the drivers' list"); SQ(OB,0,91); CHECK(!gw_behind(e,1200) && gw_behind(e,2800), "behind: as far as it would go"); SQ(OB,0,106); CHECK(!gw_behind(e,2800), "behind: ahead is not behind"); cg.hy=-1; CHECK(gw_behind(e,2800), "behind: by the car's own direction"); cg.hy=1;
        const uint32_t PO=0xd21a000, ST2=0xd21c000; U64(GW_POOLS+16)=PO; U64(PO)=ST2; U32(PO+8)=0x100; U32(PO+12)=8; memcpy(MEM+ST2+0x200,MEM+VO,0x100); MEM[ST2+0x630]=2; U32(ST2+0x69c)=0x40006; SQ(ST2+0x600,0,94);
        uint32_t L=0; for(uint32_t k=0xd200000;k<0xd220000;k+=8) if(U64(k)==VO && k!=0xd211078) { L=k; } CHECK(L, "behind: the car's own entry"); uint64_t was=U64(L); U64(L)=ST2+0x200; SQ(OB,0,200); CHECK(ln_obj(e)!=ST2+0x200 || gw_behind(e,1200), "behind: a parked one, from the game's list of vehicles"); U64(L)=was; U64(GW_POOLS+16)=0; } cg.speed=30; DRV(800); cg.speed=0; DRV(30000); CHECK(ad.mode==AD_WAY, "crash: keeps trying"); DRV(60000); CHECK(ad.mode==AD_OFF, "crash: but not for ever"); cg.speed=20; g_way=w; U64(0xd211078)=0; }
      { /* race.h: a round course of 1 km, 100 points, the car on its line */ int kw=g_way, kt=g_ad_type; const uint32_t GM=0xd21e000; const uint64_t SL=0xc000000; float kp[4]; memcpy(kp,cg.pos,16); g_way=0; g_flee=1; cg.stars=2;
        #define RP(i,x,y) do{ float q_[4]={(x),(y),9,0}; memcpy(MEM+SL+RC_SLOT+0xa0+16*(i),q_,16); }while(0)
        #define CIRC(i,rev) do{ float s_,c_; round_at((rev)?99-(i):(i),&s_,&c_); RP(i,2000+160*s_,3000-160*c_); }while(0)
        #define ONIT(k) do{ float s_,c_; round_at(k,&s_,&c_); cg.pos[0]=2000+160*s_; cg.pos[1]=3000-160*c_; }while(0)
        U64(0xd211078)=0xd212000; U32(0xd212010)=1; U64(0xd212028)=0xd213000; cg.apno=0; g_ad_type=1; ad_racer=0; g_ad_ask=3; DRV(1000); g_ad_ask=8; DRV(1000); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"no race"), "race: no course: says so");
        U64(RC_ROUTES)=GM; U64(GM+0x30)=SL; U32(SL+RC_SLOT+0x10)=100; MEM[SL+RC_SLOT+RC_KIND]=3; for(int i=0;i<100;i++) CIRC(i,0); ONIT(0); cg.hx=1; cg.hy=0; cg.speed=0; cg.temp=0; cg.autos=0;
        g_ad_ask=8; DRV(600); CHECK(ad.mode==AD_RACE && ad.type==AD_PARTNER && !rc.back && rc.kind==3 && cg.autos==2 && ad.to[0]>2100 && ad.to[1]<3080 && ad.to[2]==9.f && !(cg.astyle&AD_GPS), "race: 200 m ahead on the course");
        DRV(14000); CHECK(ad.mode==AD_RACE && !cg.temp && !ad.tries && ad.ap>0 && cg.autos>=8, "race: on the grid: neither backs up nor gives up, asked again");
        { memset(&nr,0,sizeof nr); nr.pid=sc.pid; nr.n=1; nr.c[0].obj=OB; nr.c[0].state=1; nr.told=1; SQ(OB,1000,500); DRV(2000); CHECK(!rc.moved, "race: on the grid: the others stand too"); SQ(OB,1500,500); DRV(1600); CHECK(!rc.moved, "race: one put in its place is no start");
          float x_=1500; for(int k=0;k<5;k++){ x_+=8; SQ(OB,x_,500); DRV(400); } CHECK(rc.moved && ad.ap<=0 && ad.mode==AD_RACE, "race: the others are off: the cruise task, no grid any more"); cg.temp=0; DRV(9000); CHECK(cg.temp==3||ad.push||ad.backing||ad.ap<0, "race: and if it still stands: another way"); memset(&nr,0,sizeof nr); cg.temp=0; g_ad_ask=3; DRV(1000); g_ad_ask=8; DRV(1000); CHECK(ad.mode==AD_RACE && !rc.moved, "race: from the grid once more"); }
        { int bad=0, sent=rc.turns; float lx=ad.to[0], ly=ad.to[1]; cg.speed=50; for(int k=0;k<96;k+=2){ ONIT(k); DRV(400); if(ad.mode!=AD_RACE) bad++; if(rc.at<k-6||rc.at>k+2) bad++; }
          CHECK(!bad && rc.turns>sent+1 && (ad.to[0]!=lx||ad.to[1]!=ly), "race: once round: always at its place, also where start and finish meet"); CHECK(rc.round && rc.goal>=100 && ad.to[0]>2000, "race: where start and finish meet: on into the next lap");
          bad=0; for(int k=96;k<230;k+=2){ ONIT(k%100); DRV(400); if(ad.mode!=AD_RACE||rc.off||rc.at>=100) bad++; int b_=(k%100)-rc.at; if(b_<0) b_+=100; if(b_>6) bad++; } CHECK(!bad && rc.laps==2, "race: lap after lap, never beside the course");
          for(int i=0;i<100;i++) RP(i,2000,3000+10*i); cg.hx=0; cg.hy=1; cg.pos[0]=2000; cg.pos[1]=3000; DRV(1600); CHECK(!rc.round, "race: from one place to another: not round"); for(int k=0;k<96;k+=4){ cg.pos[1]=3000+10*k; DRV(800); }
          CHECK(ad.to[0]==rc.p[99][0] && ad.to[1]==rc.p[99][1], "race: the last stretch: to the finish"); sent=rc.turns; cg.pos[1]=3980; DRV(3000); CHECK(rc.turns==sent, "race: and no further"); cg.hy=0; }
        CHECK(ad.race==3 && cg.racemod==1.f && ad.mode==AD_RACE, "race: the driver races; the police are no reason to leave it");
        for(int i=0;i<100;i++) CIRC(99-i,1); ONIT(0); cg.hx=1; DRV(1600); CHECK(ad.mode==AD_RACE && rc.back && ad.to[0]>2050, "race: the next course, stored backwards: the way the car points"); for(int i=0;i<100;i++) CIRC(99-i,0); U32(SL+RC_SLOT+0x10)=99; ONIT(3); DRV(1600); CHECK(!rc.back && rc.n==99 && ad.to[0]>2050, "race: and one stored forwards again");
        cg.temp=0; cg.speed=0; DRV(9000); CHECK(cg.temp==3||ad.push||ad.backing, "race: stuck once it has started: gets loose"); { ONIT(40); float at_[4]; memcpy(at_,cg.pos,12); rc_go(at_,rc.look); int m_=rc.moved; ONIT(2); memcpy(at_,cg.pos,12); rc_go(at_,rc.look); CHECK(m_&&!rc.moved, "race: taken over in the middle of the course: not a grid"); rc.moved=1; } cg.speed=50; DRV(3000);
        U32(SL+RC_SLOT+0x10)=0; DRV(2400); CHECK(ad.mode==AD_RACE, "race: the course gone for a moment"); cg.temp=0; DRV(3600); CHECK(cg.temp==1 && ad.mode==AD_STOPPING, "race: over: stops"); DRV(5000); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"race is over") && !ad.race, "race: and says so");
        { /* rubber.h */ static const struct { uint32_t at; uint64_t id; } nid[6]={{NR_CLEAR+0x16b,0xfddb022b453e91adull},{NR_MAX+0xbe,0xd264ee6c33562751ull},{NR_TOP+0xe4,0x8b353295ca526c73ull},{NR_POWER+0x123,0xad41e5e73182066bull},{NR_WARP+0x471,0x52d51748927c61ddull},{NR_LAW+0x157,0x1a222320871fded3ull}};
          uint32_t was=U32(OB+0xe8); const uint32_t NP=0xd21a000; uint64_t pw=U64(GW_POOLS+16), blk=U64(AI+0x100+8); U64(AI+0x100+8)=0; U64(GW_POOLS+16)=NP; U64(NP)=VO-2*0x6000; U32(NP+8)=0x6000; U32(NP+12)=700; SQ(VO,1000,500); SQ(OB,1100,500); for(int i=0;i<6;i++) U64(nid[i].at)=nid[i].id; memset(&nr,0,sizeof nr); U32(OB+0xe8)=0x180000; DRV(3000); CHECK(!nr.on && !cg.nrmax, "fair: no race: nothing is touched");
          U32(SL+RC_SLOT+0x10)=100; g_rival=3; g_fair=0; MEM[NR_ON]=1; DRV(3000); CHECK(!nr.on && !cg.nrmax && !cg.nrclear, "fair: turned off: nothing"); g_fair=1;
          DRV(2000); CHECK(nr.on && cg.nrclear==1 && !MEM[NR_ON], "fair: the help for all is turned off"); CHECK(cg.nrmax==1 && cg.nrcap>62.9f && cg.nrcap<63.1f && cg.nrwarp==1 && cg.nrtop==0.f && cg.nrpower==1 && nr.n==1, "fair: a car of the race: held to what it can do");
          MEM[NR_ON]=1; DRV(9000); CHECK(cg.nrclear==2 && cg.nrpower>=3 && cg.nrmax==1, "fair: again and again, the top speed once");
          g_rival=1; DRV(3600); CHECK(cg.nrmax==2 && cg.nrcap>37.1f && cg.nrcap<37.3f && cg.nrtop==-15.f, "difficulty: easy, in the middle of a race"); g_rival=4; DRV(3600); CHECK(cg.nrcap>68.9f && cg.nrcap<69.1f && cg.nrtop==10.f, "difficulty: hard"); g_rival=3; DRV(3600); CHECK(cg.nrcap>62.9f && cg.nrcap<63.1f && !cg.nrtop, "difficulty: normal again"); cg.nrmax=1;
          { float x_=F32(OB+0x70); (void)x_; nr_gone(); nr_gone(); CHECK(!nr_gone(), "grid: nobody is off yet"); }
          U32(SL+RC_SLOT+0x10)=0; DRV(3000); CHECK(nr.on && cg.nrmax==1, "fair: the course gone for a moment"); DRV(5000); CHECK(!nr.on && cg.nrmax==2 && cg.nrcap==0.f, "fair: over: its own again");
          U32(SL+RC_SLOT+0x10)=100; U32(OB+0xe8)=0x100000; cg.nrpower=0; DRV(4000); CHECK(nr.on && !nr.n && cg.nrmax==2, "fair: the ordinary traffic is left alone"); U32(OB+0xe8)=0x180000; cg.law=1; DRV(4000); CHECK(nr.n==1 && cg.nrmax==2 && !cg.nrpower, "fair: so are the police"); cg.law=0;
          memset(&nr,0,sizeof nr); cg.nrest=31; DRV(2000); CHECK(cg.nrmax==3 && cg.nrcap>60.8f && cg.nrcap<61.f, "fair: held once more; the game says 113 km/h: at least 209"); cg.nrest=0; g_fair=0; DRV(1600); CHECK(cg.nrmax==4 && cg.nrcap==0.f && !nr.on, "fair: turned off in the middle: let go at once");
          g_rival=1; DRV(4000); CHECK(nr.on && cg.nrcap>37.1f && cg.nrcap<37.3f, "difficulty: easy without Fair Races too"); g_rival=3; DRV(1600); CHECK(!nr.on && cg.nrcap==0.f && !cg.nrtop, "difficulty: let go");
          g_rival=4; config_save(); g_fair=1; g_rival=0; config_load(); CHECK(!g_fair && g_rival==4, "fair: kept in config.txt"); config_defaults(); CHECK(g_fair==1 && g_rival==1, "fair: on unless turned off, the rivals easy"); config_save(); config_load();
          U32(NR_CLEAR+0x16b)=0; memset(&nr,0,sizeof nr); cg.nrmax=0; DRV(3000); CHECK(nr.in<0 && !cg.nrmax, "fair: another game: left alone"); U32(SL+RC_SLOT+0x10)=0; U32(OB+0xe8)=was; U64(AI+0x100+8)=blk; U64(GW_POOLS+16)=pw; memset(&nr,0,sizeof nr); T+=10000; }
        cg.stars=0; cg.hx=0; cg.hy=1; U64(RC_ROUTES)=0; memcpy(cg.pos,kp,16); g_way=kw; g_ad_type=kt; U64(0xd211078)=0; cg.speed=20; T+=20000; }
      { /* flee.h */ int kw=g_way, kt=g_ad_type; g_way=0; g_ad_ask=3; DRV(1000); U64(0xd211078)=0xd212000; U32(0xd212010)=1; U64(0xd212028)=0xd213000; cg.apno=0; T+=20000;
        /* models: the car ahead's one is the police's */
        const uint32_t ML=0xd21d000, MI=0xd21d400, MP=0xd21d800; U64(FL_MODELS)=ML; U32(FL_MODELS+8)=16; U64(OB+0x20)=MI; U32(MI+0x5c)=0xffc00003; U64(ML+3*16)=MP; MEM[MP+0x407]=4;
        #define COP(x,y) SQ(OB,cg.pos[0]+(x),cg.pos[1]+(y))
        float kp[4]; memcpy(kp,cg.pos,16); cg.pos[0]=1000; cg.pos[1]=500; cg.pos[2]=3; cg.way=1; cg.to[0]=cg.to[1]=0; cg.speed=20; SQ(VO,1000,500); COP(0,100); cg.stars=0; g_flee=1; g_ad_type=1;
        CHECK(fl_law(OB) && (MEM[MP+0x407]=0, !fl_law(OB)) && (MEM[MP+0x407]=4, U32(MI+0x5c)=0x3fffff, !fl_law(OB)), "police: a police car by its model"); U32(MI+0x5c)=3;
        g_ad_ask=7; DRV(1000); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"not after you"), "police: no stars: nothing to flee from");
        g_ad_ask=1; DRV(5000); CHECK(ad.mode==AD_WAY && ad.type==1 && fl.in==1, "police: no stars: to the waypoint as ever");
        memcpy(cg.mid,((float[4]){1000,700,0,0}),16); cg.wide=200; cg.stars=3; cg.autos=0; cg.nodes=0; DRV(3000);
        CHECK(ad.mode==AD_FLEE && ad.type==AD_PARTNER && cg.nodes==1 && fl.ncop==1 && fl.known && fl.wide==200.f, "police: stars: away from them first");
        CHECK(cg.autos>=2 && cg.ato[1]<-99.f && cg.ato[2]==7.f && !(cg.astyle&AD_GPS) && !(cg.pt2f&AD_GPS) && (cg.astyle&4), "police: the other way than the police car, to a road, without the map's route");
        { int n=cg.nodes; DRV(5000); CHECK(cg.nodes==n, "police: keeps to that road"); cg.pos[1]=460; COP(0,-60); DRV(5000); CHECK(cg.nodes>n && cg.ato[1]>-139.f, "police: one in the way: another road"); n=cg.nodes; memcpy(cg.pos,ad.to,8); cg.pos[0]-=100; DRV(1600); CHECK(cg.nodes>n && ad.mode==AD_FLEE, "police: almost there: on to the next road"); }
        g_ad_ask=4; g_ad_type=2; DRV(400); CHECK(ad.mode==AD_FLEE && ad.type==AD_PARTNER && fl.type==2, "police: another type meanwhile: for afterwards"); g_ad_type=1; g_ad_ask=4; DRV(400);
        cg.stars=0; DRV(1200); cg.stars=2; DRV(2400); CHECK(ad.mode==AD_FLEE, "police: gone for one look only: goes on"); cg.stars=0; cg.vclear=0; cg.wgps=0; DRV(6000);
        CHECK(ad.mode==AD_WAY && ad.type==1 && ad.to[0]==0.f && cg.wgps==1 && cg.vclear>=1, "police: gone: on to the waypoint, as before");
        g_flee=0; cg.stars=4; DRV(6000); CHECK(ad.mode==AD_WAY, "police: turned off: takes no notice"); g_ad_ask=3; DRV(1000);
        g_ad_ask=7; DRV(1000); CHECK(ad.mode==AD_FLEE, "police: the button works all the same"); g_ad_ask=7; DRV(400); CHECK(ad.mode==AD_FLEE && fl.then==AD_OFF, "police: twice is once");
        cg.sea=1; memcpy(cg.mid,((float[4]){cg.pos[0]-300,cg.pos[1],0,0}),16); COP(-90,0); fl.picked-=40000; { int n=cg.nodes; DRV(1200); CHECK(cg.nodes>n+1 && ad.to[0]<cg.pos[0]+51, "police: no road there (water): the next best"); } cg.sea=0;
        cg.paused=1; DRV(3000); cg.paused=0; DRV(1500); CHECK(ad.mode==AD_FLEE, "police: paused: waits"); cg.stars=0; cg.temp=0; DRV(4800); CHECK(cg.temp==1, "police: gone, nowhere to go: stops"); DRV(5000); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"police are gone"), "police: and says so");
        /* the game's own flight */ memset(MEM+0x6c52000-16,0xcc,0x100); memcpy(MEM+0x6c52000,"\x55\x48\x89\xe5",4); MEM[0x6c52072]=0x48; MEM[0x6c52073]=0xb9; U64(0x6c52074)=FL_ID_MISSION;
        #define FLY (cg.fl[0]==0x3E&&cg.fl[2]==0xCA&&cg.fl[4]==0xDD&&cg.fl[6]==8&&bf(cg.fl[7])==45.f&&cg.fl[8]==0x18033c&&bf(cg.fl[9])==100000.f)
        { uint64_t ol=U64(OB+0x10); U64(OB+0x10)=0xd217800; COP(0,-60); cg.speed=20; cg.seen=1; cg.stars=2; cg.autos=0; cg.flights=0; g_ad_ask=7; DRV(2000); CHECK(ad.mode==AD_FLEE && fl.mis==1 && cg.flights==1 && FLY && !cg.autos && cg.able==1.f && cg.aggr==1.f, "flight: they see you: the game's own, from the driver of the nearest");
          DRV(12000); CHECK(cg.flights==1 && fl.mis==1 && !cg.autos, "flight: asked once, nobody else drives"); cg.speed=0; DRV(5000); CHECK(cg.temp==3 || cg.flights>1, "flight: stands still: tries again"); cg.speed=20; DRV(1600); CHECK(cg.flights>1 && fl.mis==1, "flight: the same way"); cg.speed=20; DRV(3000);
          cg.seen=0; cg.nodes=0; cg.autos=0; DRV(6000); CHECK(!fl.mis && cg.nodes>=1 && cg.autos>=1, "flight: they have lost you: by our own roads"); int n=cg.flights; cg.vclear=0; cg.seen=1; DRV(3000); CHECK(fl.mis==1 && cg.flights==n+1 && cg.vclear, "flight: seen again: the game's own again");
          cg.speed=0; DRV(60000); CHECK(fl.mis!=1 && cg.autos, "flight: gets nowhere: by our own roads"); cg.speed=20; DRV(2000); if(ad.mode!=AD_FLEE){ cg.stars=0; g_ad_ask=3; DRV(1000); cg.stars=2; g_ad_ask=7; DRV(2000); } U64(OB+0x10)=0; cg.seen=0; DRV(6000); cg.seen=1; n=cg.flights; DRV(4000); CHECK(ad.mode==AD_FLEE && cg.flights==n && !fl.mis, "flight: a police car that scripts do not know: by our own roads");
          U64(OB+0x10)=ol; DRV(3000); CHECK(fl.mis==1, "flight: until it is known"); cg.stars=0; DRV(4800); CHECK(!fl.mis && ad.mode!=AD_FLEE, "flight: no stars: over"); DRV(6000); cg.seen=0; g_ad_ask=3; DRV(1000); }
        { /* away with the Race AI */ uint64_t ol=U64(OB+0x10), k1=U64(GR_CAR+0x23a), k2=U64(GR_DRIVER+0x349); int kt_=g_ad_type; U64(OB+0x10)=0xd217800; U64(GR_CAR+0x23a)=0x1f53806e0a62c08eull; U64(GR_DRIVER+0x349)=0xcab5b4fc7cb24446ull;
          #define FLEE(n) cg.stars=0; g_ad_ask=3; DRV(1000); memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); gt.takes=n; COP(0,-60); cg.speed=30; cg.seen=1; cg.stars=2; cg.autos=0; cg.flights=0; cg.nodes=0; g_ad_ask=7
          FLEE(2); DRV(3000); CHECK(ad.mode==AD_FLEE && gt.driver==1 && !gt.car && gt.style==(AD_PT_FLAGS&~AD_GPS) && gt.to[1]>cg.pos[1]+50 && !cg.flights && !cg.autos && cg.able==1.f && ad.ap==2 && !strcmp(ad_who(),"Race AI"), "flee: Race AI, away from the police car, without the map's route");
          { int n=gt.driver; DRV(5000); CHECK(gt.driver==n && !cg.flights, "flee: left alone on its way"); memcpy(cg.pos,ad.to,8); cg.pos[1]-=100; COP(0,-60); DRV(1600); CHECK(gt.driver>n && !cg.flights && !ad.rlost, "flee: almost there: the next road, Race AI still"); n=gt.driver; cg.seen=0; memcpy(cg.pos,ad.to,8); cg.pos[1]-=100; DRV(6000); CHECK(gt.driver>n && !cg.autos && !cg.flights, "flee: out of their sight: Race AI too"); }
          FLEE(2); DRV(40000); CHECK(ad.rlost==1 && gt.style==0 && !cg.flights, "flee: does not get away: the rivals' own style"); DRV(34000); CHECK(!ad.rlost && gr_on() && !cg.flights && !cg.autos && gt.style==(AD_PT_FLAGS&~AD_GPS), "flee: nor with that: Race AI all the same");
          FLEE(0); DRV(12000); CHECK(gt.driver==2 && ad.rlost==2 && cg.flights && fl.mis==1 && ad.mode==AD_FLEE, "flee: the car does not take it: the game's own flight");
          FLEE(2); DRV(2000); CHECK(!ad.rlost && gt.driver==1, "flee: the next time: tried again");
          cg.stars=0; g_ad_ask=3; DRV(1000); g_ad_type=AD_RIVAL; cg.way=1; g_flee=1; cg.stars=0; g_ad_ask=1; DRV(2000); cg.stars=2; DRV(4000); CHECK(ad.mode==AD_FLEE && fl.type==AD_RIVAL, "flee: from a drive with the Race AI"); cg.stars=0; DRV(6000); CHECK(ad.mode==AD_WAY && ad.rival, "flee: gone: on with it");
          g_ad_ask=3; DRV(1000); g_ad_type=kt_; cg.seen=0; U64(OB+0x10)=ol; U64(GR_CAR+0x23a)=k1; U64(GR_DRIVER+0x349)=k2; memset(&gr,0,sizeof gr); }
        cg.stars=1; g_flee=1; g_ad_ask=2; DRV(4000); CHECK(ad.mode==AD_FLEE && fl.then==AD_AROUND, "police: cruising: away too"); g_ad_ask=3; DRV(1000); CHECK(ad.mode==AD_OFF, "police: stop is stop");
        { uint64_t k=U64(0x6ae4da0+0xc5); U64(0x6ae4da0+0xc5)=1; memset(&fl,0,sizeof fl); g_ad_ask=2; DRV(4000); CHECK(ad.mode==AD_AROUND && fl.in==-1, "police: another game: not used"); U64(0x6ae4da0+0xc5)=k; memset(&fl,0,sizeof fl); g_ad_ask=3; DRV(1000); }
        g_flee=1; config_save(); config_load(); CHECK(!g_flee, "police: a 1 in an old config.txt does nothing"); g_flee=1; config_defaults(); CHECK(!g_flee, "police: Auto Drive never flees by itself"); cg.stars=4; cg.way=1; g_ad_ask=1; DRV(8000); CHECK(ad.mode==AD_WAY, "police: stars: on to the waypoint"); g_ad_ask=3; DRV(1000); cg.stars=0; config_save(); config_load();
        cg.stars=0; memcpy(cg.pos,kp,16); g_way=kw; g_ad_type=kt; U64(0xd211078)=0; }
      { /* eyes.h: the own driver */ int kw=g_way, kt=g_ad_type; float kp[4]; memcpy(kp,cg.pos,16); g_way=0; g_flee=1; cg.stars=0; g_ad_ask=3; DRV(1000); T+=20000;
        #define SEE(n) do{ int a_=ow_asks; for(int i_=0;i_<2000&&ow_asks<a_+(n);i_++) (usleep)(1000); }while(0)
        U64(0xd211078)=0xd212000; U32(0xd212010)=1; U64(0xd212028)=0xd213000; cg.apno=0; cg.way=1; cg.pos[0]=1000; cg.pos[1]=500; cg.to[0]=cg.to[1]=0; cg.speed=20; SQ(VO,1000,500);
        CHECK(ad_type("own")==AD_OWN && !strcmp(ad_key(AD_OWN),"own") && !strcmp(ad_key(15),"calm") && ad_type("leonida")==AD_LEON && ad_pick(AD_LEON)==AD_LEON && ad_type("racer")==AD_RACER && ad_pick(AD_RACER)==AD_RACING && AD_FAST(AD_RACER) && !strcmp(ad_key(AD_RACER),"racer") && ad_type("five")==AD_FIVE && ad_pick(AD_FIVE)==AD_RACING && ad_pick(AD_FOLLOW)==AD_RACING && !strcmp(ad_key(AD_FIVE),"five") && ad_type("racing")==AD_RACING && !strcmp(ad_key(AD_RACING),"racing"), "own: the type");
        ow_starts=0; g_ad_type=AD_OWN; ow_want=OWN_IDLE; cg.autos=0; g_ad_ask=1; DRV(1000); SEE(3);
        CHECK(ad.mode==AD_WAY && ad.type==AD_PARTNER && ad.wants && ad.own==1 && ow_runs && cg.autos>=1, "own: the game's driver begins, ours looks");
        CHECK(!memcmp(MEM+EY_HOOKS[0].rva,EY_HOOKS[0].ours,5) && !memcmp(MEM+EY_PLAIN,EY_PLAIN_CODE,sizeof EY_PLAIN_CODE) && U64(EY_CAVE+EY_BLOCK)==0xc100000 && U32(0xc100000)==EY_MAGIC && ow_asks>=3, "own: its questions are answered");
        CHECK(!ow_trip.race && !ow_trip.slot && ow_trip.car[0]==cg.car && ow_trip.me[0]==0x3E && ow_trip.id==U32(VO+0x9c) && ow_trip.to[0]==0.f, "own: it knows the way and the car");
        ow_want=OWN_NEEDS; SEE(2); cg.autos=0; DRV(800); CHECK(cg.autos && cg.aspeed<16.8f && cg.aspeed>16.6f, "own: the test: 60 km/h until it is done"); int n=cg.autos; DRV(2000); CHECK(cg.autos==n, "own: asked once");
        { int m=ad.mode; ad.mode=AD_RACE; CHECK(ad_speed()>16.6f && ad_speed()<16.7f, "own: in a race too"); ad.mode=m; } ow_want=OWN_IDLE; SEE(2); DRV(800); CHECK(cg.aspeed==120.f, "own: no test needed: full speed");
        ow_want=OWN_DRIVES; SEE(2); DRV(800); cg.autos=0; cg.temp=0; cg.cruise=0; n=cg.vclear; cg.speed=0; DRV(40000); CHECK(ad.own==2 && ad.mode==AD_WAY && !cg.autos && !cg.temp && !cg.cruise && ow_held==6, "own: drives: nobody else touches the car, not even when it stands"); cg.speed=20;
        cg.to[0]=300; DRV(800); CHECK(ad.own==2 && ey.t.to[0]==300.f && ow_starts==1, "own: the waypoint moved: goes on to the new one"); cg.to[0]=0; DRV(800);
        { /* where its wheels are: the block's list, without one that is broken off */
          const uint32_t WT=0xc618000, WS=0xc61a000, WL=0xc61c000, WH=0xc620000; uint32_t id=U32(VO+0x9c), k1=U32(0xdbf7fc4); uint64_t k2=U64(0xdbf7fd0), k3=U64(0xdbf7fe0), at[8]; uint64_t me_[2]={ey.t.car[0],ey.t.car[1]};
          U32(VO+0x9c)=0x40002; U32(0xdbf7fc4)=0x40; U64(0xdbf7fd0)=WT; U64(0xdbf7fe0)=WS; *(uint16_t*)(MEM+WT+2*(2*0x40+0x32))=2; U64(WS+0x320)=WL-2*0x328; U64(WS+0x328)=0x328;
          U32(WL+0x94)=4; U64(WL+0x98)=WL+0x400; for(int i=0;i<4;i++){ U64(WL+0x400+8*i)=WH+0x1400*i; U32(WH+0x1400*i+0x1194)=i==2?0x40:0; }
          int n=own_wheels(me_,at,8); CHECK(n==3&&at[0]==WH&&at[1]==WH+0x1400&&at[2]==WH+0x3c00, "own: its wheels, but not the one that is off"); U32(WL+0x94)=99; CHECK(!own_wheels(me_,at,8), "own: no wheels where the block makes no sense");
          U32(VO+0x9c)=id; U32(0xdbf7fc4)=k1; U64(0xdbf7fd0)=k2; U64(0xdbf7fe0)=k3; }
        { struct own_car c; char b[8]="abcdefg", r[16]={0}; CHECK(own_me(&c)&&c.obj==VO, "own: only itself"); remove("/tmp/xp_host_course_5.bin");
          CHECK(own_course(5,r,16,0)==-1&&own_course(5,b,8,1)==8&&own_course(5,r,16,0)==8&&!strcmp(r,"abcdefg"), "own: a course's file"); remove("/tmp/xp_host_course_5.bin"); }
        { uint64_t e[2]; struct own_car c[4]; int k=own_cars(c,4); CHECK(k>=1 && c[0].obj==VO && c[0].at[0]>990 && c[0].at[0]<1010, "own: sees itself among the cars"); CHECK(own_kind(ow_trip.car)==2 && !own_kind((uint64_t[2]){0x123,0}), "own: what a thing is"); CHECK(own_entity(OB,e)==0 && e[0]==0xCC, "own: and its name"); }
        cg.stars=2; n=ow_released; DRV(3000); CHECK(ad.mode==AD_FLEE && !ad.own && !ow_runs && ow_released>n, "own: the police: lets go, the game's driver flees"); cg.stars=0; DRV(6000); SEE(1); DRV(800); CHECK(ad.mode==AD_WAY && ad.own==2 && ow_starts==2, "own: gone: ours again");
        ow_want=OWN_IDLE; SEE(2); cg.autos=0; DRV(800); CHECK(ad.own==1 && cg.autos, "own: lets go: the game's driver takes over"); ow_want=OWN_DRIVES; SEE(2); DRV(800);
        g_ad_type=AD_RACING; g_ad_ask=4; ow_want=OWN_NEEDS; DRV(1200); SEE(2); DRV(1200); CHECK(ad.wants==AD_RACING && ad.type==AD_PARTNER && ad.own==1 && ad.test && cg.autos && cg.aspeed>16.5f && cg.aspeed<16.8f, "racing: like Jason, at 60 km/h until the test is done"); CHECK(!(cg.astyle&18)&&!(cg.pt2f&18)&&(cg.astyle&4)&&(cg.pt2f&1)&&ow_trip.over, "racing: not for people on foot, for cars it does"); n=ow_starts; g_ad_ask=4; DRV(800); CHECK(ow_starts==n, "racing: chosen again: goes on");
        ow_want=OWN_DRIVES; SEE(2); DRV(800); cg.cruise=0; cg.temp=0; cg.autos=0; for(int v=20;v<60;v+=4){ cg.speed=v; DRV(400); } cg.speed=48; DRV(400); cg.speed=40; DRV(4000); CHECK(ad.own==2 && cg.cruise==0 && !cg.temp && !cg.autos, "racing: our own driver has the car, and nobody else touches it"); cg.speed=20;
        g_ad_type=AD_OWN; ow_starts=1; g_ad_ask=4; DRV(1200); SEE(2); DRV(800); CHECK(ad.wants==AD_OWN && ad.type==AD_PARTNER && ad.own==2 && ow_starts==2, "racing: back to own"); CHECK(!ow_trip.over, "own: people count");
        ow_want=OWN_GAVE_UP; for(int i=0;i<2000&&ow_runs;i++) (usleep)(1000); cg.autos=0; DRV(4000); CHECK(ad.mode==AD_WAY && ad.gave && !ad.own && cg.autos && cg.aspeed>79.f && ow_starts==2, "own: gives up: the game's driver, at its own speed");
        ow_want=OWN_DRIVES; g_ad_ask=4; DRV(1200); SEE(1); DRV(800); CHECK(ad.own==2 && ow_starts==3, "own: chosen again: tries again"); g_ad_ask=4; g_ad_type=1; DRV(800); CHECK(!ad.own && ad.type==1 && !ow_runs && ad.mode==AD_WAY, "own: another type"); g_ad_type=AD_OWN; g_ad_ask=4; DRV(1200); SEE(1); DRV(800);
        cg.temp=0; cg.pos[0]=10; cg.pos[1]=0; DRV(800); CHECK(ad.mode==AD_STOPPING && cg.temp==1 && !ow_runs, "own: there: lets go and brakes"); cg.speed=0; DRV(5000); CHECK(ad.mode==AD_OFF, "own: done"); cg.speed=20; cg.pos[0]=1000; cg.pos[1]=500;
        { /* helps.h */
          uint64_t kc=cg.car; float ks=cg.speed; for(int i=0;i<HF_N;i++){ uint32_t q=HFN+i*0x100; memset(MEM+q-16,0xcc,0x100); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=HF[i]; }
          for(int i=0;i<TF_N;i++) if(TF[i].id==HF[HF_MODEL]) U64(TS+i*0x100+0x22)=0; U64(NR_POWER+0x123)=0xad41e5e73182066bull;
          #define HLP(ms) do{ for(unsigned long e=T+(ms);T<e;) calls_tick(77,0,T+=200); (usleep)(80000); }while(0)
          #define FRESH do{ hs_stop(0); memset(&hp,0,sizeof hp); hp.pid=77; }while(0)
          CHECK(hs_assist(1,0,1,5)<-1.499f&&hs_assist(1,0,1,5)>-1.501f&&hs_assist(2,0,1,5)<-2.99f&&hs_assist(2,0,1,14)==0&&hs_assist(0,1,1,30)<-.599f&&hs_assist(0,1,1,30)>-.601f&&hs_assist(1,0,-1,5)>1.499f&&hs_assist(2,2,15,30)==0&&hs_assist(2,2,6,5)==0&&hs_assist(2,2,2,-5)==0&&hs_assist(2,2,0.f/0.f,20)==0, "helps: the source's own numbers");
          for(int wide=0;wide<2;wide++){ float high[3], land[3]; const double L=wide?25:14; for(unsigned l=0;l<3;l++){ struct st_car s={0}; double x=-60,hp_=2.5/(1+(60/L)*(60/L)),z=hp_,vz=0,t=100,dt=1/30.; float press=0; int on=1; high[l]=land[l]=0; while(x<500){ x+=50*dt; double h=2.5/(1+(x/L)*(x/L)),g=(h-hp_)/dt; hp_=h; vz-=(9.81+press)*dt; double z1=z+vz*dt; if(z1<=h){ if(!on&&g-vz>land[l]) land[l]=g-vz; z1=h; vz=g; on=1; } else if(z1>h+.05) on=0; z=z1; if(z-h>high[l]) high[l]=z-h; t+=dt; press=st_press(&s,l,on,50,vz,t); } }
            if(!wide) CHECK(high[0]>2&&high[1]<.7f*high[0]&&high[2]<.5f*high[0]&&land[1]<land[0]&&land[2]<land[1], "stick: over a sharp crest at 180 km/h: two thirds as high with Light, half with Strong, and a softer landing");
            else CHECK(high[0]>.5f&&high[1]<.1f&&high[2]<.05f, "stick: over a wide one it stays on the road"); }
          hs.more=1; CHECK(hs_takes(0,0)==1&&hs_takes(9,0)==0&&hs_takes(0,7)==0&&hs_takes(6,0)==.5f, "helps: what the tyres take of the added power");
          CHECK(hs_deg(1,1)>44.98f&&hs_deg(1,1)<45.02f&&hs_deg(3,1)>71.5f&&hs_deg(3,1)<71.6f&&hs_deg(0,0)==0, "helps: angles");
          config_defaults(); CHECK(!g_strong, "helps: strength is off from the start"); g_strong=1; FRESH; memset((void*)&hw,0,sizeof hw); hw.kind=1; hw.ahead=30; hw.side=1; g_hotel=0; g_stick=0; g_sprint=0; HLP(3000); for(int i=0;i<300&&!hw.pushes;i++) (usleep)(1000);
          CHECK(hp.in==1&&hw.v[HF_BELT]==1&&hw.v[HF_AXLES]==1&&hw.n[HF_WHEELS]&&!hw.v[HF_WHEELS]&&hw.n[HF_ENGINE]&&!hw.v[HF_ENGINE]&&!hw.n[HF_TYRES], "helps: belt as in the source, sturdy when it is on, the tyres left alone");
          CHECK(hs.runs&&hw.pushes&&hw.push<-.59f&&hw.push>-.61f&&!hw.powers, "helps: a slide to the right is pushed to the left; no power asked for");
          #define NONE(m) do{ (usleep)(60000); int p_=hw.pushes; (usleep)(120000); CHECK(hw.pushes==p_,m); }while(0)
          hw.hand=1; NONE("helps: the handbrake: the slide is yours"); hw.hand=0; hw.up=1; NONE("helps: in the air: nothing"); hw.up=0; hw.side=20; NONE("helps: a spin: nothing"); hw.side=1; hw.hit=1; NONE("helps: it hit something: nothing"); hw.hit=0; (usleep)(700000); CHECK(hw.push<-.59f, "helps: and again");
          hw.wet=1; (usleep)(1300000); CHECK(hw.push<-.89f&&hw.push>-.91f, "helps: half as much again in the rain"); hw.wet=0; hs.mine=0; NONE("helps: Auto Drive has the car: nothing"); hs.mine=1;
          { /* bends.h */
            #include "beach_blast.h"
            hs_stop(0); /* the helps' own thread uses the same table */
            static float r[1200][4]; int n=0, nb=(int)(sizeof BEACH/sizeof*BEACH); float v[2]={50,0};
            for(int i=0;i<=50;i++){ r[n][0]=6*i; r[n++][1]=0; } for(int i=1;i<=50;i++){ r[n][0]=300; r[n++][1]=6*i; }
            CHECK(bn_look(r,n,62,1,v,50,1)>60 && bn.may[0]>50 && bn.may[79]<14 && bn.may[79]>8, "bends: a right angle 300 m ahead"); CHECK(!bn_push(0,50) && bn_push(230,50)==BN_PUSH && !bn_push(230,8), "bends: only when it is too fast for it");
            float w[2]={0,50}; CHECK(!bn_look(r,n,2,1,w,50,1) && !bn_look(r,n,2,30,v,50,1), "bends: across the way, or beside it: nothing"); v[0]=-50; CHECK(bn_look(r,20,60,1,v,50,1)>8 && bn.may[0]>900, "bends: the other way along it");
            for(int lv=1;lv<=2;lv++){ /* floored all the way round Beach Blast */ float at=0, sp=40, top=0, over=0, most=0, len[400], all=0, slow=99; int laps=0, bad=0; for(int i=0;i<nb;i++){ r[i][0]=BEACH[i][0]; r[i][1]=BEACH[i][1]; } r[nb][0]=r[0][0]; r[nb][1]=r[0][1]; for(int i=0;i<=nb;i++){ len[i]=all; if(i<nb) all+=gw_len(r[i+1][0]-r[i][0],r[i+1][1]-r[i][1]); }
              float gone=0; for(int k=0;k<200*60;k++){ int i=0; while(i<nb-1&&len[i+1]<=at) i++; float dx=r[i+1][0]-r[i][0], dy=r[i+1][1]-r[i][1], l=gw_len(dx,dy), q=(at-len[i])/l, d[2]={dx/l*sp,dy/l*sp};
                if(k%24==0){ if(!bn_look(r,nb+1,r[i][0]+dx*q,r[i][1]+dy*q,d,sp,lv)) bad++; gone=0; } float b=bn_push(gone,sp), o=k>120?sp-bn.may[(int)(gone/3+.5f)]:0; if(o>over){ over=o; } if(b>most) most=b; if(sp>top) top=sp; if(sp<slow) slow=sp;
                sp+=((sp<65?4:0)-b)/60.f; at+=sp/60; gone+=sp/60; if(at>=all){ at-=all; laps++; } }
              printf("     bends %d: %d laps in 200 s, %.0f-%.0f km/h, %.1f m/s over at most\n",lv,laps,slow*3.6,top*3.6,over); CHECK(!bad && laps>=1 && over<3.2f && top>45 && slow>BN_LEAST-1, "bends: floored round Beach Blast: slow enough in each bend"); }
            const uint32_t GM=0xd21e000; const uint64_t SL=0xc000000; float kp[4]; memcpy(kp,cg.pos,16); U64(RC_ROUTES)=GM; U64(GM+0x30)=SL; U32(SL+RC_SLOT+0x10)=60; for(int i=0;i<60;i++){ float q_[4]={1000+(i<30?6*i:174),2000+(i<30?0:6*(i-29)),9,0}; memcpy(MEM+SL+RC_SLOT+0xa0+16*i,q_,16); }
            HLP(1400); cg.pos[0]=1090; cg.pos[1]=2001; hw.ahead=50; hw.side=0; (usleep)(1500000); CHECK(hw.slow<-11.9f&&hw.slow>-12.1f&&hw.push==0, "bends: 85 m before a right angle at 180 km/h: brakes"); hw.hand=1; NONE("bends: the handbrake: nothing"); hw.hand=0; g_bend=0; NONE("bends: turned off: nothing"); g_bend=1; hw.ahead=9; (usleep)(600000); NONE("bends: slow enough: nothing");
            U32(SL+RC_SLOT+0x10)=0; U64(RC_ROUTES)=0; memcpy(cg.pos,kp,16); hw.ahead=30; hw.side=1; hw.slow=0; (usleep)(800000); CHECK(hw.push<-.59f&&hw.slow==0, "bends: no way known: only the steadying"); }
          { /* overhaul.h */
            CHECK(ov_power(0,0,1,1,40,1)==1&&ov_power(1,0,1,30,0,-1)==1&&ov_power(1,0,1,30,0,1)<.251f&&ov_power(1,0,1,30,0,0)>.849f&&ov_power(2,0,1,30,0,1)>.599f&&ov_power(1,0,1,5,0,-1)<.401f&&ov_power(2,0,1,5,0,-1)>.749f&&ov_power(1,0,.2f,5,0,1)==1, "overhaul: traction control: the source's cuts");
            CHECK(ov_power(0,1,1,30,4,-1)==1&&ov_power(0,1,0,30,17,-1)<.451f&&ov_power(0,1,0,30,11,-1)>.72f&&ov_power(0,2,1,30,8,-1)==1&&ov_power(0,2,1,30,21,-1)>.69f&&ov_power(0,1,1,3,40,-1)==1, "overhaul: stability control: the source's cuts");
            CHECK(!ov_brake(0,1,30)&&!ov_brake(5,0,30)&&!ov_brake(5,1,1)&&ov_brake(3,.5f,20)<22.1f, "overhaul: stronger brakes"); for(int l=1;l<5;l++) CHECK(ov_brake(l+1,1,40)>ov_brake(l,1,40)+20, "overhaul: each step of it is felt, at speed too");
            { struct ov_slip s={0}; float bad=-1; for(int i=0;i<120;i++) bad=ov_spins(&s,3000+10*i,20+20/300.f*i,1,i/60.); CHECK(bad<0, "overhaul: engine and car speed up alike: no wheelspin"); for(int i=0;i<60;i++) bad=ov_spins(&s,4200+40*i,28,1,2+i/60.); CHECK(bad>.5f, "overhaul: only the engine does: wheelspin"); CHECK(ov_spins(&s,4000,28,1,3.1)<0, "overhaul: a gear change is none"); }
            CHECK(ov_launch(0,1,1,1)==OV_HOLDS&&ov_launch(OV_HOLDS,1,1,1)==OV_HOLDS&&ov_launch(OV_HOLDS,1,0,1)==OV_GOES&&ov_launch(OV_HOLDS,0,1,1)==OV_CANCELLED&&ov_launch(OV_CANCELLED,1,1,1)==OV_CANCELLED&&ov_launch(OV_CANCELLED,1,0,1)==OV_IDLE&&ov_launch(OV_GOES,1,0,15)==OV_GOES&&ov_launch(OV_GOES,1,0,17)==OV_IDLE&&ov_launch(OV_GOES,0,0,9)==OV_IDLE&&ov_launch(0,1,1,20)==OV_IDLE, "overhaul: launch control's steps");
            { struct ov_run a={0}, b={0}; char s[128]; int got=0; for(int i=0;i<900&&!got;i++) got=ov_goes(&a,i==0,1,i/60.f*8,i/60.,s,128); CHECK(got&&!strcmp(s,"0-100 km/h in 3.48 s, 100-200 in 3.47 s, 214 m"), "overhaul: a launch, timed"); if(got) printf("     %s\n",s); got=0; for(int i=0;i<900&&!got;i++){ float v=30-i/60.f*10; got=ov_stops(&b,1,v>0?v:0,i/60.,s,128); } CHECK(got&&strstr(s,"108-0 km/h in 4"), "overhaul: a stop, timed"); if(got) printf("     %s\n",s); b.on=0; ov_stops(&b,1,30,0,s,128); CHECK(b.on&&!ov_stops(&b,0,20,1,s,128)&&!b.on, "overhaul: let go of the brakes: not timed"); }
            { float n0,n1,n2,e0,e1,e2, a0=slide_sim(0,&n0,&e0), a1=slide_sim(1,&n1,&e1), a2=slide_sim(2,&n2,&e2); printf("     slides: %.0f degrees without, %.0f light, %.0f strong; at the end %.0f, %.0f, %.0f; in the bend before %.3f %.3f %.3f rad/s\n",a0,a1,a2,e0,e1,e2,n0,n1,n2);
              CHECK(a0>40&&a1<.6f*a0&&a2<15&&a2<=a1&&e2<4, "slides: caught, and strong is stronger"); CHECK(n1>.98f*n0&&n1<1.02f*n0&&n2>.98f*n0&&n2<1.02f*n0, "slides: a bend that holds is left alone"); }
            CHECK(hs_tail(2,5,20,0)<0&&hs_tail(2,-5,20,0)>0&&hs_tail(2,0,20,4)<0&&!hs_tail(2,0,20,1.5f)&&hs_tail(2,-2.1f,20,1.5f)==0&&!hs_tail(2,5,3,0)&&!hs_tail(0,5,20,0)&&!hs_tail(2,20,1,0)&&!hs_tail(2,__builtin_nanf(""),20,0), "slides: which way, and when not");
            { float w_=0; for(int i=0;i<20;i++) hs_yours(&w_,.5f,.4f,1,20); float into=hs_yours(&w_,.8f,.8f,15,20), let=hs_yours(&w_,0,.8f,15,20), against=hs_yours(&w_,-.6f,.8f,15,20), far=hs_yours(&w_,.8f,.8f,40,20); CHECK(into<.3f&&let==1.f&&against==1.f&&far==1.f, "slides: your own turn is left to you, a slide is caught");
              w_=0; for(int i=0;i<20;i++) hs_yours(&w_,-.5f,.4f,1,20); CHECK(hs_yours(&w_,-.8f,.8f,15,20)<.3f&&hs_yours(&w_,.8f,.8f,15,20)==1.f, "slides: also with a wheel that reads the other way"); }
            { uint32_t c_=g_corner; float s_=hw.side, a_=hw.ahead; g_corner=0; hw.side=13; hw.ahead=20; g_tail=2; hw.shoves=0; (usleep)(300000); CHECK(hw.shoves&&hw.shove<-8.9f&&hw.shove>-9.1f, "slides: the back out to the right is pushed to the left"); hw.side=5; g_corner=2; (usleep)(100000); hw.push=0; (usleep)(300000); CHECK(hw.shove<0&&hw.push==0.f, "slides: instead of Steady in corners, not on top of it"); g_corner=0; hw.side=0; hw.spin=5; (usleep)(400000); CHECK(hw.shove<-2.f, "slides: turning too fast to the left: pushed to the left too"); hw.spin=0; (usleep)(300000);
              #define NOSHOVE(m) do{ (usleep)(60000); int q_=hw.shoves; (usleep)(120000); CHECK(hw.shoves==q_,m); }while(0)
              NOSHOVE("slides: straight on: nothing"); hw.side=4; hw.hand=1; NOSHOVE("slides: the handbrake: yours"); hw.hand=0; hs.mine=0; NOSHOVE("slides: Auto Drive has the car: nothing"); hs.mine=1; g_tail=0; NOSHOVE("slides: off: nothing"); g_corner=c_; hw.side=s_; hw.ahead=a_; }
            hw.slow=0; hw.side=0; hw.ahead=20; hw.pedal=1; hw.rpm=3000; g_brakes=3; (usleep)(300000); CHECK(hw.slow<-43.9f&&hw.slow>-44.1f, "overhaul: brakes x2 at 72 km/h"); { uint32_t l_=g_launch, k_=g_corner; g_launch=g_corner=0; hw.side=4; (usleep)(300000); CHECK(hw.slow<-43.8f&&hw.slow>-44.2f&&hw.push<-8.6f&&hw.push>-9.f, "overhaul: the brakes in a slide: against the way it goes, the slide does not grow"); g_launch=l_; g_corner=k_; hw.side=0; (usleep)(200000); } hw.hand=1; NONE("overhaul: the handbrake: nothing"); hw.hand=0; hw.pedal=0; NONE("overhaul: no brakes: nothing"); hw.pedal=1; hw.ahead=-10; NONE("overhaul: backwards: nothing"); g_back=2; (usleep)(200000); CHECK(hw.slow<-7.9f&&hw.slow>-8.1f, "reverse: L2 read as the brakes: pulled backwards"); hw.pedal=0; hw.gas=-1; (usleep)(200000); CHECK(hw.slow<-7.9f, "reverse: L2 read as less than no gas: the same"); hw.gas=1; NONE("reverse: you give gas to stop: nothing"); hw.gas=0; NONE("reverse: L2 let go: nothing"); hw.pedal=1; hw.ahead=-26; NONE("reverse: fast enough: nothing"); g_back=0; hw.pedal=0; hw.ahead=30;
            { int p=hw.powers; NONE("overhaul: straight on"); CHECK(hw.powers==p, "overhaul: full power is not asked for"); } g_sc=1; g_launch=g_corner=0; hw.side=10; (usleep)(500000); CHECK(hw.power<.5f&&hw.power>.4f, "overhaul: a slide of 18 degrees: less power"); hw.hand=1; (usleep)(300000); CHECK(hw.power==1.f, "overhaul: the handbrake: all of it at once"); { int p=hw.powers; (usleep)(100000); CHECK(p==hw.powers, "overhaul: given back once"); } hw.hand=0; (usleep)(400000); CHECK(hw.power<.5f, "overhaul: and again"); g_power=2; HLP(1400); (usleep)(400000); CHECK(hw.power>.4f&&hw.power<.5f, "overhaul: and nothing of the added power in a slide"); g_power=0; HLP(1400); (usleep)(300000); CHECK(hw.power<.5f, "overhaul: and of the car's own"); hs_stop(0); CHECK(hw.power==1.f, "overhaul: ends in the middle of it: as built");
            g_sc=0; g_lc=1; hw.side=0; hw.ahead=0; hw.rpm=1000; HLP(3400); (usleep)(300000); CHECK(hs.runs&&ov_pad&&hs.id==0x40002, "launch: it reads the triggers"); 
            #define TRIG(bits,ms) do{ for(int t_=0;t_<(ms);t_+=5){ __sync_fetch_and_or((uint16_t*)(MEM+SC_CTL+2),(uint16_t)(bits)); (usleep)(5000); } }while(0)
            hw.tells=0; TRIG(0x200,200); CHECK(!hw.tells, "launch: the throttle alone: nothing"); hw.rpm=1000; TRIG(0x300,300); CHECK(hw.tells&&hw.told[0]==1&&hw.told[1]==1&&hw.told[2]==1, "launch: both: the brakes hold, the revs go up"); hw.rpm=4000; TRIG(0x300,200); CHECK(hw.told[0]==1&&hw.told[2]==0, "launch: enough revs"); TRIG(0x200,250); CHECK(hw.told[0]==0&&hw.told[1]==0&&hw.told[2]==1, "launch: the brake let go: off"); hw.ahead=20; TRIG(0x200,150); { int n=hw.tells; TRIG(0x200,200); CHECK(n==hw.tells, "launch: over at 58 km/h: the car is yours"); }
            hw.ahead=0; TRIG(0x300,200); (usleep)(200000); { int n=hw.tells; (usleep)(150000); CHECK(n==hw.tells, "launch: both let go: nothing holds the car"); } g_lc=g_brakes=0; g_launch=g_corner=1; hw.ahead=30; hw.side=1; HLP(1400); hs_stop(0); CHECK(!ov_pad, "launch: the triggers are left alone again"); HLP(1400); (usleep)(200000); }
          { /* the speed beside the minimap */
            static const uint8_t S1[16]={0x55,0x48,0x89,0xe5,0x53,0x50,0x48,0x89,0xfb,0xe8,0x42,0,0,0,0x84,0xc0}, S2[16]={0x55,0x48,0x89,0xe5,0x41,0x56,0x53,0x48,0x81,0xec,0xf0,0,0,0,0x48,0x8b};
            const uint32_t HK=SM_HOOKS[0].rva, MP=0xc640000, TX=0xc641000, PA=0xc642000, LI=0xc643000, AR=0xc644000; uint64_t kc=cg.car; uint32_t no; struct sm_box *bx;
            memcpy(MEM+HK,SM_HOOKS[0].orig,7); hw.ahead=30; hw.side=0; g_speedo=0; sm_gone(); HLP(1400); CHECK(!sm.in&&!memcmp(MEM+HK,SM_HOOKS[0].orig,7), "speedometer: turned off: not in");
            g_speedo=1; HLP(2400); CHECK(sm.in==-1&&!memcmp(MEM+HK,SM_HOOKS[0].orig,7), "speedometer: another game's code: nothing written"); sm_gone();
            memcpy(MEM+SM_SETTEXT,S1,16); memcpy(MEM+SM_SETVIS,S2,16); U32(SM_METRIC)=1; HLP(3400); (usleep)(300000);
            CHECK(sm.in==1&&sm.runs&&!memcmp(MEM+HK,SM_HOOKS[0].ours,7)&&U64(SM_CAVE+SM_BLOCK)==sm.at&&sm.at==ey.b+SM_AT, "speedometer: in, with the place of its memory");
            bx=(struct sm_box*)(MEM+sm.at); CHECK(bx->no&&bx->left>100&&!strcmp(bx->text,"108 km/h"), "speedometer: 30 m/s is 108 km/h"); no=bx->no;
            (usleep)(300000); CHECK(bx->no==no, "speedometer: the same speed: the same text"); U32(SM_METRIC)=0; hw.ahead=20; HLP(2400); (usleep)(300000); CHECK(!strcmp(bx->text,"72 km/h")&&bx->no!=no, "speedometer: km/h where the game shows miles too");
            { int h_=hs.runs; hs_stop(0); g_sp_at=0; hw.ahead=.1f; hw.side=0; (usleep)(500000); CHECK(h_&&!strcmp(bx->text,"0 km/h"), "speedometer: without the driving helps it asks itself; standing is 0"); }
            CHECK(!sm.said, "speedometer: says nothing before the game shows it"); bx->map=MP; U64(MP+SM_ALT)=TX; U64(TX+0x70)=PA; bx->shown=bx->no; HLP(2400); CHECK(sm.said&&!bx->list, "speedometer: shown; no arrow there");
            U64(PA+0x80)=0xc645000; U64(PA+0x188)=LI; U64(LI)=0xc646000; U64(LI+8)=TX; U64(LI+16)=AR; U32(AR+0x138)=0xd1258796; sm.looks=0; HLP(2400); CHECK(bx->list==0x188&&bx->which==2&&bx->name==0x138&&bx->is==0xd1258796&&sm.looks==-1, "speedometer: the arrow is found, and only looked for once");
            cg.car=0; HLP(2400); (usleep)(300000); CHECK(!g_sp_sits&&!bx->left, "speedometer: on foot: the altimeter is the game's"); cg.car=kc; hw.ahead=20; HLP(2400); (usleep)(300000); CHECK(bx->left>100&&!strcmp(bx->text,"72 km/h"), "speedometer: back in the car");
            g_speedo=0; HLP(1400); CHECK(!sm.in&&!sm.runs&&!bx->left&&!memcmp(MEM+HK,SM_HOOKS[0].orig,7), "speedometer: turned off: the game's code as it was"); no=bx->no;
            g_speedo=1; HLP(2400); (usleep)(300000); CHECK(sm.in==1&&!strcmp(bx->text,"72 km/h")&&bx->no, "speedometer: on again"); bx->map=MP; bx->shown=no=bx->no; HLP(2400); CHECK(bx->list==0x188&&sm.looks==-1, "speedometer: on again: the arrow too"); bx->which=2; sm_gone(); HLP(2400); (usleep)(300000); CHECK(sm.in==1&&bx->no>no&&bx->left>100&&bx->which==2, "speedometer: an ELF after this one goes on with it");
            g_speedo=0; HLP(1400); g_speedo=1; config_save(); g_speedo=0; config_load(); CHECK(g_speedo==1, "speedometer: kept in config.txt"); g_speedo=0; config_save(); config_load(); CHECK(!g_speedo, "speedometer: turned off: stays off"); { FILE *f_=fopen(XP_CONFIG_PATH,"w"); fputs("speedometer=0\n",f_); fclose(f_); config_load(); CHECK(g_speedo==1, "speedometer: an older config.txt: on"); } g_speedo=0; config_save(); sm_gone(); hw.ahead=20; HLP(1400); (usleep)(200000); }
          { /* a race: its course is learned, whoever drives and whatever helps are on */
            const uint32_t GM=0xc630000, SL=0xc631000; uint64_t was=U64(RC_ROUTES); uint32_t w1=U32(SL+RC_SLOT+0x10); int n;
            MEM[SL+RC_SLOT+RC_KIND]=0; HLP(1400); (usleep)(300000); lc_n=0; (usleep)(200000); CHECK(!lc_n, "course: no race, nothing to learn"); U64(RC_ROUTES)=GM; U64(GM+0x30)=SL; U32(SL+RC_SLOT+0x10)=100; MEM[SL+RC_SLOT+RC_KIND]=3; HLP(1400); (usleep)(500000);
            printf("     %d looks\n",lc_n); CHECK(lc_on&&lc_n>=3, "course: in a race: looked at some times a second"); n=lc_ends; MEM[SL+RC_SLOT+RC_KIND]=0; HLP(1400); (usleep)(300000); CHECK(!lc_on&&lc_ends==n+1, "course: the race is over: kept");
            U64(RC_ROUTES)=was; U32(SL+RC_SLOT+0x10)=w1; }
          { /* the gearbox in Sport */
            float a_[6]={0}, b_[6]={0}, c_[6]={0}; int na=sport_sim(0,1,.3f,a_,5), nb=sport_sim(1,1,.3f,b_,5), nc=sport_sim(1,.4f,.3f,c_,5);
            printf("sport: changes up at %.0f %.0f %.0f %.0f %.0f; as built %.0f; at 40 %% throttle %.0f %.0f %.0f %.0f %.0f\n", b_[0],b_[1],b_[2],b_[3],b_[4],a_[0],c_[0],c_[1],c_[2],c_[3],c_[4]);
            CHECK(na==5&&nb==5&&a_[0]<4400&&b_[0]>6500&&b_[1]>6400&&b_[2]>6400&&b_[3]>6400, "sport: each gear up to near the top"); CHECK(nc>=4&&c_[0]<5000&&c_[0]>4200, "sport: with little throttle it never gets stuck in a gear");
            { struct ov_sport s_={0}; struct ov_box x_={2,1,7}; s_.top=7000; CHECK(ov_sport(&s_,&x_,3000,1,20,1)==2&&ov_sport(&s_,&x_,5000,1,20,1.1)==2&&ov_sport(&s_,&x_,5400,.4f,20,1.2)==-1, "sport: less throttle, earlier"); s_.free=0; CHECK(ov_sport(&s_,&x_,3000,0,20,1.3)==-1, "sport: no throttle: the game's"); x_.gear=0; CHECK(ov_sport(&s_,&x_,3000,1,20,1.4)==-1, "sport: reverse: the game's"); x_.gear=6; CHECK(ov_sport(&s_,&x_,3000,1,20,1.5)==-1, "sport: the last gear: nothing to hold"); x_.gear=0; x_.count=1; CHECK(ov_sport(&s_,&x_,3000,1,20,1.6)==-1, "sport: one gear only: nothing"); }
            uint32_t k1=U32(0xdbf7fc4); uint64_t k2=U64(0xdbf7fd0), k3=U64(0xdbf7fe0); const uint32_t TB=0xc612000, ST=0xc614000;
            hs_stop(0); g_gear=1; hw.geared=0; hw.rpm=3000; hw.gas=1; hw.ahead=20; hw.side=0; HLP(1400); (usleep)(300000); CHECK(hs.runs&&!hw.geared, "gearbox: the game's function is not there: nothing"); hs_stop(0);
            U64(HS_GEARS+0x10d)=HS_GEARS_ID; U32(0xdbf7fc4)=0x40; U64(0xdbf7fd0)=TB; U64(0xdbf7fe0)=ST; *(uint16_t*)(MEM+TB+2*(2*0x40+0x10))=3; U64(ST+0x100)=GBOX-3*0x200; U64(ST+0x108)=0x200;
            U32(GBOX+0xd4)=2; U32(GBOX+0xdc)=2; U32(GBOX+0xe4)=7; U32(GBOX+0xe8)=6; U32(GBOX+0xec)=0; U32(GBOX+0xf4)=0; U32(GBOX+0xf8)=1;
            HLP(1400); (usleep)(200000); CHECK(hs.runs&&hw.geared&&hw.high==2&&hw.low==0, "gearbox: sport: second is held"); hw.rpm=3400; (usleep)(200000); hw.rpm=3800; (usleep)(200000); CHECK(hw.high==2, "gearbox: while the revs rise"); (usleep)(500000); CHECK(hw.high==-1, "gearbox: they do not any more: let up");
            U32(GBOX+0xd4)=3; hw.rpm=2000; for(int i=0;i<100&&hw.high!=3;i++){ hw.rpm+=12; (usleep)(30000); } CHECK(hw.high==3, "gearbox: then third is held"); hw.gas=0; (usleep)(400000); CHECK(hw.high==-1, "gearbox: the throttle let go: the game's"); { int n=hw.geared; (usleep)(150000); CHECK(n==hw.geared, "gearbox: said once"); }
            hw.gas=1; hw.rpm=2000; for(int i=0;i<100&&hw.high!=3;i++){ hw.rpm+=12; (usleep)(30000); } CHECK(hw.high==3, "gearbox: held again"); hs.mine=0; (usleep)(400000); CHECK(hw.high==-1, "gearbox: Auto Drive has the car: the game's"); hs.mine=1; hw.rpm=2000; for(int i=0;i<100&&hw.high!=3;i++){ hw.rpm+=12; (usleep)(30000); } CHECK(hw.high==3, "gearbox: yours again"); U32(GBOX+0xd4)=99; (usleep)(400000); CHECK(hw.high==-1, "gearbox: a gear that is none: nothing is held"); U32(GBOX+0xd4)=3; hw.rpm=2000; for(int i=0;i<100&&hw.high!=3;i++){ hw.rpm+=12; (usleep)(30000); } CHECK(hw.high==3, "gearbox: and again");
            hs_stop(0); CHECK(hw.high==-1, "gearbox: out of the car: all its gears again"); g_gear=0; U64(HS_GEARS+0x10d)=0; U32(0xdbf7fc4)=k1; U64(0xdbf7fd0)=k2; U64(0xdbf7fe0)=k3; hw.gas=0; hw.ahead=30; hw.side=1; HLP(1400); (usleep)(200000); }
          { const uint32_t SL=0xc600000; uint64_t rr=U64(RC_ROUTES); hw.ahead=30; hw.side=0; hw.pedal=0; hw.gas=0; HLP(1400);
            U64(RC_ROUTES)=0xc5f0000; U64(0xc5f0030)=SL; U32(SL+RC_SLOT+0x10)=100; MEM[SL+RC_SLOT+RC_KIND]=3;
            /* nitrous with Jason */
            hs.mine=0; hs.jason=1; wa.nitro=1; wa.tells=0; (usleep)(500000); CHECK(wa.nitros&&wa.lit&&wa.told==2&&wa.slot==0, "nitrous: Jason: held"); wa.nitro=0; (usleep)(150000); { int n=wa.tells; CHECK(!wa.told, "nitrous: let go"); (usleep)(150000); CHECK(n==wa.tells, "nitrous: said once"); } wa.nitro=1; (usleep)(200000); hs.jason=0; (usleep)(200000); CHECK(!wa.told, "nitrous: the drive is over: off"); hs.jason=1; wa.away=1; (usleep)(200000); CHECK(!wa.told, "nitrous: somebody else in the seat: off"); wa.away=0; hs.jason=0;
            hs.mine=1; U32(SL+RC_SLOT+0x10)=0; U64(RC_ROUTES)=rr; hw.side=1; HLP(1400); (usleep)(300000); }
          { int b=hw.n[HF_BELT]; HLP(3400); CHECK(hw.n[HF_BELT]>b, "helps: sent again now and then"); }
          g_power=2; HLP(1400); (usleep)(300000); CHECK(hw.power==1.5f&&hw.powers>1, "helps: power x1.5 every frame"); { float s_=hw.side; hw.side=5; (usleep)(500000); CHECK(hw.power<1.02f&&hw.power>=1.f, "helps: a slide: none of the added power"); hw.side=0; hw.spin=.4f; (usleep)(700000); CHECK(hw.power<1.05f, "helps: a fast bend: none either"); hw.spin=0; (usleep)(3500000); CHECK(hw.power==1.5f, "helps: straight on: all of it again"); hw.side=s_; (usleep)(200000); } g_power=0; HLP(1400); CHECK(hw.power==1.f&&!ey.power.fn&&hs.runs, "helps: and back to the game's own"); { int p=hw.powers; (usleep)(100000); CHECK(p==hw.powers, "helps: then left alone"); }
          g_launch=g_corner=g_bend=g_stick=0; HLP(1400); CHECK(!hs.runs, "helps: no steadying, no power: no thread"); g_power=1; HLP(1400); CHECK(hs.runs&&hw.power==1.25f, "helps: only the power"); cg.car=0; HLP(1400); CHECK(!hs.runs&&hw.power==1.f&&!ey.power.fn, "helps: out of the car: its power back"); cg.car=kc; g_power=0; g_launch=g_corner=g_bend=1;
          hw.kind=2; HLP(1400); NONE("helps: a motorcycle: left alone"); g_bikes=1; HLP(1400); (usleep)(1300000); CHECK(hw.push<-.29f&&hw.push>-.31f, "helps: half of it when wanted"); cg.car=0; HLP(1400); cg.car=kc; hw.kind=3; g_power=0; HLP(1400); CHECK(!hs.runs&&hp.kind==0, "helps: a bicycle: never");
          g_tyres=1; HLP(1400); CHECK(hw.n[HF_TYRES]&&!hw.v[HF_TYRES], "helps: tyres hold"); g_tyres=g_belt=g_strong=0; HLP(1400); CHECK(hw.v[HF_TYRES]==1&&hw.v[HF_BELT]==0&&hw.v[HF_AXLES]==0&&hw.v[HF_WHEELS]==1&&hw.v[HF_ENGINE]==1, "helps: turned off: all given back"); { int b=hw.n[HF_BELT]; HLP(5000); CHECK(b==hw.n[HF_BELT], "helps: once"); }
          cg.car=0; HLP(1400); cg.car=kc; hw.kind=1; g_power=3; HLP(1400); CHECK(hw.power==2.f, "helps: x2"); g_ad_type=AD_OWN; ow_want=OWN_DRIVES; cg.pos[0]=1000; cg.pos[1]=500; g_ad_ask=1; DRV(1400); SEE(1); DRV(800); hw.power=0; SEE(3); CHECK(ad.own==2&&!hs.runs&&hw.power==2.f, "helps: the own driver has the car, with the same power, and nothing of ours pushes");
          { memset(&tf,0,sizeof tf); tw.blink=0; memset(&fp,0,sizeof fp); g_own_turn=1; DRV(600); CHECK(hp.ind==1&&tw.blink==1, "helps: the indicators: left"); DRV(1000); CHECK(tw.blink==1, "helps: said once"); g_own_turn=-1; DRV(400); CHECK(hp.ind==-1&&tw.blink==2, "helps: right"); g_own_turn=0; DRV(400); CHECK(!hp.ind, "helps: off"); g_own_turn=1; DRV(400); g_ad_ask=3; DRV(800); CHECK(!hp.ind&&ad.mode==AD_OFF, "helps: Auto Drive ends: off"); g_own_turn=0; }
          HLP(1400); CHECK(hs.runs, "helps: ours again afterwards"); cg.paused=1; HLP(2000); CHECK(hs.runs, "helps: paused: waits"); cg.paused=0; HLP(4000); CHECK(hw.power==2.f, "helps: goes on"); helps_gone(); CHECK(!hs.runs&&!ey.power.fn, "helps: the game was closed: nothing of it goes on"); HLP(2400); CHECK(hs.runs&&hw.power==2.f, "helps: and in the next one again");
          g_launch=2; g_bikes=0; g_ind=0; config_save(); config_defaults(); CHECK(g_launch==1&&g_corner==1&&!g_bikes&&g_wet&&!g_power&&!g_strong&&!g_tyres&&g_belt&&g_ind, "helps: as in the source unless changed, the cheats off"); config_load(); CHECK(g_launch==2&&!g_ind&&g_power==3&&!g_belt, "helps: kept in config.txt"); CHECK(help_key("steady_launch",9)&&g_launch==1&&!help_key("nobelt",1), "helps: a number that is none");
          { static char t[40000]; size_t n; char *m; uint32_t k_=g_nitrous; g_power=5; g_topup=4; g_strong=g_tyres=g_nitrous=1; g_launch=2; config_save(); config_load(); CHECK(g_power==5&&g_topup==4&&g_strong&&g_nitrous, "cheats: what you turned on stays on");
            FILE *f=fopen(XP_CONFIG_PATH,"r"); n=fread(t,1,sizeof t-1,f); fclose(f); t[n]=0; m=strstr(t,CHEATS_LINE); CHECK(m!=NULL, "cheats: the file says so"); if(m) memset(m+1,'x',5); f=fopen(XP_CONFIG_PATH,"w"); fputs(t,f); fclose(f);
            config_load(); CHECK(!g_power&&!g_topup&&!g_strong&&!g_tyres&&!g_nitrous&&!g_grip&&!g_dirt&&!g_brakes&&g_launch==2, "cheats: a file from before: all off, the rest as it was"); g_power=2; cfg_set("engine_power","2"); config_load(); CHECK(g_power==2&&!g_strong, "cheats: once: what is turned on afterwards stays"); g_launch=1; g_power=3; g_nitrous=k_; config_save(); }
          { static char o_[4000]; uint32_t k_[9], l_=g_launch, m_=g_stick; int on=0; for(int i=0;i<9;i++) k_[i]=*CHEATS[i], *CHEATS[i]=1; g_launch=2; g_stick=1; config_save(); config_load(); for(int i=0;i<9;i++) on+=*CHEATS[i]!=0; CHECK(on==9&&sizeof CHEATS/sizeof *CHEATS==9, "remove all cheats: all on before");
            HTTP("POST /api/car?c=nocheats HTTP/1.1\r\n\r\n", o_); on=0; for(int i=0;i<9;i++) on+=*CHEATS[i]!=0; CHECK(strstr(o_,"All car cheats are off")&&!on&&g_launch==2&&g_stick==1, "remove all cheats: all off, the helps as they were"); for(int i=0;i<9;i++) *CHEATS[i]=1; config_load(); on=0; for(int i=0;i<9;i++) on+=*CHEATS[i]!=0; CHECK(!on&&g_launch==2, "remove all cheats: off in config.txt too");
            { uint32_t p_=g_st_pid; g_st_pid=0; HTTP("POST /api/car?c=nocheats HTTP/1.1\r\n\r\n", o_); g_st_pid=p_; CHECK(strstr(o_,"No car cheat was on"), "remove all cheats: without a game too"); } for(int i=0;i<9;i++) *CHEATS[i]=k_[i]; g_launch=l_; g_stick=m_; config_save(); }
          { uint32_t keep[HP_N]; for(int i=0;i<HP_N;i++) keep[i]=*HP_CFG[i].v; uint64_t t_=U64(NR_TOP+0xe4); U64(NR_TOP+0xe4)=0x8b353295ca526c73ull; hp.topin=0; cg.mytop=0; hw.side=0; hw.ahead=30; hw.up=hw.hand=hw.hit=0; hw.gas=0;
            g_power=0; g_brakes=2; HLP(1400); (usleep)(600000); HLP(400); hp_said[0]=0; g_brakes=5; HLP(400); (usleep)(600000); HLP(400); CHECK(!strcmp(hp_said,"Brakes Max"), "car: the notification says what is new"); hp_said[0]=0; HLP(400); CHECK(!hp_said[0], "car: once");
            CHECK(hs_down(1,30)==0 && hs_down(3,20)>19.6f && hs_down(3,20)<19.7f && hs_down(3,40)==hs_down(3,20) && hs_down(3,10)<5 && !hs_down(3,.5f), "car: grip: Kerosene's numbers");
            g_grip=2; HLP(1400); (usleep)(400000); CHECK(hw_down<-9.7f&&hw_down>-9.9f, "car: grip x2 presses it down"); hw.up=1; NONE("car: not in the air"); hw.up=0;
            (usleep)(300000); hw_dirt=1; (usleep)(300000); hw_down=0; (usleep)(200000); CHECK(hw_asked>3 && hw_down==0.f, "car: beside the road: as built"); g_dirt=3; HLP(1400); (usleep)(400000); CHECK(hw_down<-19.5f, "car: off-road handling: more there"); hw_dirt=0; (usleep)(400000); CHECK(hw_down>-9.9f&&hw_down<-9.7f, "car: and its own on the road"); CHECK(g_own_grip==2.f&&g_own_dirt==3.f&&g_own_push, "car: our own driver is told"); g_dirt=0;
            { g_grip=0; g_stick=2; HLP(1400); (usleep)(300000); hw_down=0; hw.fall=0; (usleep)(300000); CHECK(hw_down==0.f, "stick: an even road: nothing"); hw_down=0; hw.fall=9.f; (usleep)(350000); CHECK(hw_down<-7.f&&hw_down>-11.f, "stick: the road falls away: pressed onto it");
              hw_low=0; hw.fall=0; hw.vz=0; (usleep)(400000); hw.up=1; (usleep)(300000); CHECK(hw_down<-15.9f, "stick: the wheels came off: pressed back"); (usleep)(700000); hw_down=0; NONE("stick: a long jump: left alone"); hw.up=0; (usleep)(300000);
              g_stick=0; hw_down=0; hw.up=1; (usleep)(200000); CHECK(hw_down==0.f, "stick: off: nothing"); hw.up=0;
              g_stick=2; hs.mine=0; hs.sticks=1; (usleep)(400000); hw_down=0; hw.pushes=0; hw.up=1; (usleep)(300000); CHECK(hw_down<-15.9f&&hw.push==0&&hw.slow==0, "stick: one of the game's drivers has it: that and nothing else"); hw.up=0; hs.sticks=0; (usleep)(400000); NONE("stick: not while it backs"); hs.mine=1; g_stick=0; HLP(1400); g_grip=2; }
            g_grip=3; g_power=5; g_topup=4; g_tyres=g_strong=1; HLP(1400); HLP(1400); (usleep)(500000); CHECK(hw.power==5.f && cg.mytop==40.f && hw_down<-19.5f && !hw.v[HF_TYRES] && hp.tyres && hp.strong, "car: each at its most, together");
            HLP(400); (usleep)(600000); HLP(400); CHECK(strstr(hp_said,"Acceleration Max")&&strstr(hp_said,"and 1 more"), "car: and says so"); config_save();
            cg.car=0; HLP(1400); CHECK(cg.mytop==0.f, "car: out of it: as built"); cg.car=kc; HLP(2400); CHECK(cg.mytop==40.f, "car: in again"); g_topup=g_power=0; HLP(1400); HLP(1400); CHECK(cg.mytop==0.f && hw.power==1.f, "car: turned off: as built");
            g_grip=g_dirt=g_tyres=g_strong=0; g_brakes=2; HLP(1400); (usleep)(600000); HLP(400); (usleep)(600000); HLP(400); g_max=1; HLP(1400); HLP(1400); (usleep)(500000); CHECK(hw.power==5.f && cg.mytop==40.f && hw_down<-19.5f && g_brakes==2 && !g_grip && !hw.v[HF_TYRES] && hp.tyres && hp.strong, "car: Max Performance: all of it, the settings themselves as they were");
            HLP(400); (usleep)(600000); HLP(400); CHECK(strstr(hp_said,"Max Performance On"), "car: and says so"); config_save(); g_max=0; config_load(); CHECK(g_max==1&&g_brakes==2, "car: Max Performance: kept");
            CHECK(pr_full(0)&&pr_full(5), "phone: each says Max with it"); g_max=0; HLP(3400); HLP(1400); CHECK(cg.mytop==0.f && hw.power==1.f && !hp.strong && !hp.tyres, "car: Max Performance off: as built");
            for(int i=0;i<HP_N;i++) *HP_CFG[i].v=keep[i]; config_save(); hw.side=1; HLP(3400); U64(NR_TOP+0xe4)=t_; }
          helps_off(77); CHECK(!hs.runs&&hw.power==1.f&&!ey.power.fn, "helps: this ELF ends: the power back"); for(int i=0;i<9;i++) *HP_CFG[i].v=0; config_save(); memset(&hp,0,sizeof hp); hp.pid=77; hp.in=-1; cg.car=kc; cg.speed=ks; g_way=0; g_flee=1; g_ad_type=AD_OWN; ow_want=OWN_DRIVES; }
        { /* Semi Auto Drive */
          #define HAND(bits,ms) do{ for(int t_=0;t_<(ms);t_+=50){ __sync_fetch_and_or((uint16_t*)(MEM+SC_CTL+2),(uint16_t)(bits)); (usleep)(10000); if(t_%200==0) DRV(200); else (usleep)(25000); } }while(0)
          #define REST(ms) do{ for(int t_=0;t_<(ms);t_+=200){ DRV(200); (usleep)(200000); } }while(0)
          g_semi=1; g_ad_ask=1; DRV(1400); SEE(1); DRV(800); CHECK(ad.own==2, "semi: our own driver has the car"); int st_=ow_starts;
          HAND(0x201,400); CHECK(ow_feet==1 && ad.own==2 && ow_starts==st_ && !ad.hands, "semi: R2: more gas, it goes on steering"); HAND(0x101,400); CHECK(ow_feet==2 && ad.own==2, "semi: L2: brakes, it goes on steering"); (usleep)(300000); CHECK(!ow_feet, "semi: let go: its own pedals");
          cg.autos=0; HAND(3,1600); CHECK(ad.mode==AD_WAY && ad.hands==1 && !ow_runs && !cg.autos, "semi: the stick: you have the car, nobody else drives, the drive is not over"); HLP(1400); CHECK(hs.mine, "semi: your own driving helps count then");
          REST(600); CHECK(ad.hands, "semi: just let go: still yours"); REST(1000); DRV(800); SEE(1); DRV(800); CHECK(!ad.hands && ad.mode==AD_WAY && ad.own==2 && ow_starts==st_+1, "semi: a second later it drives on");
          g_ad_type=AD_PARTNER; g_ad_ask=4; DRV(1200); cg.autos=0; cg.n=0; HAND(0x201,800); CHECK(ad.hands==1 && ASKED(SC_CLEAR) && !cg.autos && ad.mode==AD_WAY, "semi: Jason: a trigger too gives you the car"); REST(1800); CHECK(!ad.hands && cg.autos, "semi: Jason drives on"); 
          HAND(3,800); float px_=cg.pos[0], py_=cg.pos[1]; cg.pos[0]=ad.to[0]; cg.pos[1]=ad.to[1]; DRV(800); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"you are there"), "semi: you drive it to the waypoint yourself: over"); cg.pos[0]=px_; cg.pos[1]=py_;
          g_ad_ask=1; DRV(1400); HAND(3,600); g_ad_ask=3; DRV(400); CHECK(ad.mode==AD_OFF, "semi: Stop ends it, also while you drive"); g_ad_ask=1; DRV(1400); HAND(3,600); uint64_t c_=cg.car; cg.car=0; DRV(1200); CHECK(ad.mode==AD_OFF, "semi: out of the car: over"); cg.car=c_;
          g_semi=0; g_ad_type=AD_OWN; memset(MEM+SC_CTL+2,0,2); }
        g_ad_ask=1; DRV(1400); SEE(1); DRV(800); CHECK(ad.own==2, "own: once more"); { uint16_t one=1; memcpy(MEM+SC_CTL+2,&one,2); } DRV(400); CHECK(ad.mode==AD_OFF && !ow_runs && strstr(g_ad_say,"you are driving"), "own: a stick: yours at once"); { uint16_t no=0; memcpy(MEM+SC_CTL+2,&no,2); }
        { const uint32_t GM=0xd21e000; const uint64_t SL=0xc000000; U64(RC_ROUTES)=GM; U64(GM+0x30)=SL; U32(SL+RC_SLOT+0x10)=100; MEM[SL+RC_SLOT+RC_KIND]=3; for(int i=0;i<100;i++) CIRC(i,0); ONIT(0); cg.hx=1; cg.hy=0; cg.speed=0;
          g_ad_ask=8; DRV(1400); SEE(1); cg.autos=0; DRV(6000); CHECK(ad.mode==AD_RACE && ad.own==2 && ow_trip.race==1 && ow_trip.slot==1 && !cg.autos, "own: a race: from the grid on"); { int r_=ow_runs; g_ad_ask=8; DRV(200); CHECK(ad.mode==AD_RACE && ad.own==2 && ow_runs==r_ && strstr(g_ad_say,"waits for the start"), "own: a race: asked once more on the grid: does not start over"); }
          static float p[2560][4]; uint32_t sum=0, was; CHECK(own_route(1,p,2560,&sum)==100 && p[50][2]==9.f && (was=sum, own_route(1,p,2560,&sum)==100) && was==sum, "own: the course"); U32(SL+RC_SLOT+0x10)=99; own_route(1,p,2560,&sum); CHECK(sum!=was, "own: another course");
          cg.speed=50; { int bad=0; for(int k=0;k<96;k+=2){ ONIT(k); DRV(400); bad+=ad.mode!=AD_RACE||ad.own!=2; } CHECK(!bad && !cg.autos, "own: a race: round and round"); }
          ow_want=OWN_NEEDS; cg.speed=30; SEE(2); cg.autos=0; ONIT(5); DRV(2400); CHECK(ad.mode==AD_RACE && ad.own==1 && ad.test && cg.autos && cg.aspeed<16.8f && cg.aspeed>16.5f, "own: a race: 60 km/h until the test is done, as elsewhere");
          ow_want=OWN_DRIVES; SEE(2); DRV(800); CHECK(ad.own==2 && !ad.test, "own: a race: then the car is ours"); { g_semi=1; int st_=ow_starts; HAND(3,800); CHECK(ad.hands && ad.mode==AD_RACE, "semi: a race: yours"); REST(1800); SEE(1); DRV(800); CHECK(!ad.hands && ad.mode==AD_RACE && ad.own==2 && ow_starts==st_+1, "semi: a race: along its course again"); g_semi=0; }
          { /* race.h, rc_lead */ g_ad_ask=3; DRV(6000); g_ad_type=AD_PARTNER; ow_want=OWN_DRIVES; cg.speed=0; ONIT(0); g_ad_ask=8; DRV(1400); SEE(1); DRV(800);
            CHECK(ad.mode==AD_RACE && ad.type==AD_PARTNER && ad.lead && ad.own==2 && ow_runs, "jason: a race: ours drives it off"); { int r_=ow_starts; g_ad_ask=8; DRV(400); g_ad_ask=4; DRV(400); CHECK(ad.lead && ad.own==2 && ow_starts==r_, "jason: a race: asked again on the grid: goes on"); }
            cg.speed=10; ONIT(3); DRV(800); CHECK(ad.lead && ad.own==2, "jason: a race: not handed over too early"); cg.autos=0; cg.speed=18; ONIT(5); DRV(1200); CHECK(!ad.lead && !ad.wants && !ow_runs && !ad.own && ad.type==AD_PARTNER && rc.moved && cg.autos && ad.mode==AD_RACE, "jason: a race: then it is his");
            { int bad=0; cg.speed=50; for(int k=6;k<60;k+=2){ ONIT(k); DRV(400); bad+=ad.mode!=AD_RACE||ad.lead||ow_runs; } CHECK(!bad, "jason: a race: and stays his"); }
            { /* follow */ float x_, y_; CHECK(!rc_follow(), "follow: not for Jason"); g_fw_bad[1]=g_fw_bad[2]=0; ONIT(10); cg.speed=50; cg.wflags=0; cg.wgps=0; g_ad_type=AD_FOLLOW; g_ad_ask=4; DRV(1600);
              CHECK(ad.type==AD_FOLLOW && ad.mode==AD_RACE && !ad.wants && rc_follow()==2 && cg.wflags==0x4051b7fu && cg.wgps==1, "follow: chosen in a race: the cruise task along the line on the map");
              { int n_=rc.turns, bad=0; for(int k=12;k<30;k++){ ONIT(k); DRV(800); bad+=rc_follow()!=2; } CHECK(!bad && rc.turns-n_<4, "follow: left alone while it keeps to it"); }
              x_=cg.pos[0]; y_=cg.pos[1]; cg.pos[0]=x_+18; DRV(4000); CHECK(rc_follow()==2, "follow: 18 m beside the line is no reason"); ONIT(30); DRV(1600); cg.wgps=0; U32(0xd2130d0)=0x224; DRV(4400); CHECK(cg.wgps==1, "follow: the game let go of it: asked again"); U32(0xd2130d0)=0x1ce;
              cg.pos[0]=2000; cg.pos[1]=3000; cg.autos=0; cg.pt2f=0; DRV(4000);
              CHECK(rc_follow()==1 && g_fw_bad[2]==1 && cg.autos && cg.astyle==0x44180014u && cg.pt2f==0x04199003u && ad.mode==AD_RACE && rc_len(rc.at,rc.goal)>.4f*rc_len(0,rc.n-1), "follow: it left it: Jason's driving along the line, a goal far off");
              cg.autos=0; DRV(9600); CHECK(!rc_follow() && g_fw_bad[1]==1 && cg.autos && !(cg.astyle&0x4000000u) && ad.type==AD_FOLLOW, "follow: that one too: from point to point");
              rc_way(); CHECK(rc.fw==2, "follow: the next race: once more"); g_fw_bad[2]=2; rc_way(); CHECK(rc.fw==1, "follow: failed twice: the other one"); g_fw_bad[1]=2; rc_way(); CHECK(!rc.fw, "follow: both: not any more");
              ad.wants=AD_OWN; rc.fw=1; CHECK(!rc_follow(), "follow: not for our own driver"); ad.wants=0; g_fw_bad[1]=g_fw_bad[2]=0; ONIT(58); rc.at=-1; { float d_[2]={0,0}; rc_read(); rc_place(cg.pos,d_); } ad.hit=0; g_ad_type=AD_PARTNER; g_ad_ask=4; DRV(1600); CHECK(ad.type==AD_PARTNER && !rc_follow(), "follow: and Jason again"); }
            { /* v2.0.115 on the console: rolls, and the game does not take his task */ cg.apno=1; U32(0xd2130d0)=0x224; ad.ap=0; ad_task(); ONIT(60); cg.speed=40; for(int k=0;k<12&&!ad.lead;k++) DRV(400); CHECK(ad.lead && ad.ap>=0 && ad.mode==AD_RACE, "jason: a race: not taken: ours has it, no cruise task"); { int t_=rc.turns,m_=rc.moved,a_=rc.at; rc.moved=1; rc.turns=20; rc.at=rc.n-2; CHECK(rc_ended(), "race: by the line after a lap"); rc.at=rc.n/2; CHECK(!rc_ended(), "race: not on its way"); rc.at=1; rc.turns=2; CHECK(!rc_ended(), "race: nor on the grid"); rc.turns=t_; rc.moved=m_; rc.at=a_; } SEE(1); DRV(1200); CHECK(ad.lead && ad.own==2 && ow_runs, "jason: a race: ours drives"); cg.apno=0; DRV(6000); CHECK(!ad.lead && !ow_runs && ad.ap>0 && ad.type==AD_PARTNER, "jason: a race: his again after 5 s"); }
            { /* rubber.h, nr_rank */ struct ent e={0xCC,5}; memset(&nr,0,sizeof nr); nr.pid=sc.pid; nr.n=1; nr.c[0].obj=OB; nr.c[0].state=1; nr.c[0].e=e; float s_,c_,hx_=cg.hx,hy_=cg.hy; ONIT(50); round_at(50,&s_,&c_); cg.hx=c_; cg.hy=s_; DRV(2800); g_own_chase=0;
              CHECK(ln_obj(e)==OB, "rank: the car is found"); round_at((rc.at+5)%100,&s_,&c_); SQ(OB,2000+160*s_,3000-160*c_); DRV(1200); CHECK(g_own_chase==1.f, "rank: last: drives harder"); round_at((rc.at+95)%100,&s_,&c_); SQ(OB,2000+160*s_,3000-160*c_); DRV(1200); CHECK(g_own_chase==0.f, "rank: leads: as always");
              nr.n=2; nr.c[1].side=1; DRV(1200); CHECK(g_own_chase==.5f, "rank: one ahead, one behind: a little"); nr_rank(1); CHECK(g_own_chase==0.f && !nr.c[1].side, "rank: a new race: forgotten"); memset(&nr,0,sizeof nr); cg.hx=hx_; cg.hy=hy_; }
            for(int k=42;k>2;k-=8){ cg.speed=k; DRV(400); } cg.speed=2; DRV(1200); CHECK(!ad.lead, "jason: a race: stands for a moment: his"); cg.speed=0; DRV(16000); SEE(1); DRV(800); CHECK(ad.lead || ad.backing || ad.tries, "jason: a race: stuck: helped loose");
            ad.backing=0; cg.speed=0; DRV(6000); g_ad_ask=3; DRV(6000); CHECK(!ow_runs, "jason: a race: off"); ONIT(0); g_ad_ask=8; DRV(1400); SEE(1); DRV(800); ow_want=OWN_GAVE_UP; SEE(1); DRV(1600); CHECK(!ad.lead && ad.mode==AD_RACE && !ad.wants && !ad.gave, "jason: a race: ours cannot: the game's drives");
            g_ad_ask=3; DRV(6000); ow_want=OWN_DRIVES; g_ad_type=AD_OWN; ONIT(5); cg.speed=30; g_ad_ask=8; DRV(1400); SEE(1); DRV(800); CHECK(ad.own==2 && !ad.lead, "own: a race: ours again"); }
          { g_ad_ask=3; DRV(6000); ow_want=OWN_DRIVES; ad_racer=1; g_racer=0; g_ad_type=AD_PARTNER; ONIT(5); cg.speed=30; g_ad_ask=8; DRV(1400); SEE(1); DRV(800); CHECK(ad.mode==AD_RACE && ad.wants==AD_RACER && ey.t.craft==2 && !ad.lead && g_ad_type==AD_PARTNER, "race: Drive the Race is AutoDrive Race's, the chosen type stays");
            { int r_=ow_starts; cg.speed=0; g_ad_ask=8; DRV(400); CHECK(ow_starts==r_ && ad.wants==AD_RACER, "race: once more on the grid: no new start"); cg.speed=30; }
            { SEE(1); DRV(400); int r_=ow_starts; g_ad_type=AD_FIVE; g_ad_ask=4; DRV(800); CHECK(ow_starts==r_ && ad.wants==AD_RACER, "race driver: another type for the road changes nothing here"); g_ad_type=AD_PARTNER; }
            g_racer=1; g_ad_ask=4; DRV(1400); SEE(1); DRV(800); CHECK(ad.wants==AD_RACER && ey.t.craft==4 && ad.rp==2, "race driver: Aggressive, in the middle of the race");
            U64(NR_TOP+0xe4)=0x8b353295ca526c73ull; rp.in=0; rp.plus=0; cg.mytop=-1; g_racer=0; g_ad_ask=4; DRV(1400); SEE(1); DRV(1600); CHECK(ey.t.craft==2 && cg.mytop==3.f, "race driver: AutoDrive Race, 3 per cent more, as Formula GTA");
            g_racer=2; g_ad_ask=4; cg.able=cg.aggr=0; cg.speed=30; DRV(5000); CHECK(ad.type==AD_PARTNER && !ad.wants && !ow_runs && ad.rp==RP_JASON+1 && cg.mytop==10.f && cg.able==1.f && cg.aggr==1.f && hs.races && !(cg.astyle&4u), "race driver: Partner Drive Race: Jason with more car under him, who does not wait behind others");
            { int k=0; ad.hit=T; ad.nolead=0; cg.speed=0; rc.moved=1; for(;k<12&&!ad.lead;k++) DRV(200); CHECK(ad.lead && k<10 && !ad.tries, "race driver: stands after a crash: ours takes it out of there at once"); cg.speed=30; ad.hit=0; SEE(1); DRV(6000); CHECK(!ad.lead && !ad.wants && ad.type==AD_PARTNER, "race driver: and his again"); }
            g_ad_ask=3; DRV(6000); CHECK(cg.mytop==0.f && !rp.able && ad.mode==AD_OFF, "race driver: off: the car as built, the driver as he was"); g_ad_ask=8; ONIT(5); DRV(5000);
            g_topup=3; DRV(2400); CHECK(cg.mytop==30.f, "race driver: the user's own top speed is more: that one"); g_topup=0; g_ad_ask=3; DRV(6000); CHECK(!hs.races && cg.mytop==0.f, "race driver: and off");
            { /* Race AI: the rivals' own driving */
              U64(GR_CAR+0x23a)=0x1f53806e0a62c08eull; U64(GR_DRIVER+0x349)=0xcab5b4fc7cb24446ull; memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); g_racer=3; g_ad_type=AD_PARTNER;
              gt.takes=1; cg.autos=0; cg.speed=30; ONIT(5); g_ad_ask=8; DRV(9000); CHECK(gt.car && !gt.driver && !cg.autos && ad.mode==AD_RACE && ad.ap==2 && gr.held>3 && !gr.lost && !ad.wants && !ow_runs && hs.races && cg.mytop==10.f, "race AI: the rivals' driving in the car, and it stays");
              { int n_=gt.car; DRV(9000); CHECK(gt.car==n_ && gr.held>25, "race AI: not asked again while it holds"); }
              { float x_=cg.pos[1]; ad.hit=0; gt.takes=3; cg.pos[1]-=80; DRV(4800); CHECK(gr.lost==1 && gr.way==0 && !gt.driver && gt.car>1, "race AI: off the course after it held for long: the same way again"); cg.pos[1]=x_; }
              { float hx_=cg.hx, hy_=cg.hy, s_, c_; g_ad_ask=3; DRV(6000); memset(rc_knows,0,sizeof rc_knows); memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); gt.takes=1; cg.speed=30; ONIT(2); round_at(2,&s_,&c_); cg.hx=c_; cg.hy=s_; g_ad_ask=8; DRV(3000); CHECK(!rc.back && rc_known()==0, "race: the grid tells which way the course goes");
                g_ad_ask=3; DRV(6000); ONIT(50); round_at(50,&s_,&c_); cg.hx=-c_; cg.hy=-s_; g_ad_ask=8; DRV(3000); CHECK(ad.mode==AD_RACE && !rc.back && rc.at>45 && rc.at<55, "race: started again in the middle by a car that has spun: still that way");
                cg.hx=c_; cg.hy=s_; ad.hit=0; rc.back=1; rc.at=60; DRV(3000); CHECK(!rc.back && rc.at>45 && rc.at<55, "race: lost on it: found, the way the grid told"); rc.back=1; rc.at=60; rc_learn(); DRV(4000); CHECK(!rc.back && rc_known()==0 && rc.at>45 && rc.at<55 && !gr.lost, "race: read the wrong way: found again, and the Race AI keeps the car"); cg.hx=hx_; cg.hy=hy_; }
              { /* the start line of a rolling start: the game takes the task out of the car */
                g_ad_ask=3; DRV(6000); memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); gt.takes=3; cg.autos=0; cg.speed=40; ONIT(20); g_ad_ask=8; DRV(5000); int n_=gt.car; CHECK(n_&&gr.held&&ad.ap==2, "race AI: rolling start: it has the car");
                U32(0xd2130d0)=0x224; DRV(1000); CHECK(gt.car>n_&&gt.car<n_+3&&!gr.lost&&!ad.lead&&!ad.wants, "race AI: over the line: asked for again at once"); DRV(2400); CHECK(ad.ap==2&&!gr.again&&!gr.lost&&!ad.lead&&!cg.autos, "race AI: and has it again, our own driver never had it");
                gt.takes=0; n_=gt.car; U32(0xd2130d0)=0x224; DRV(3000); CHECK(gt.car>=n_+3&&!gr.lost&&!ad.lead, "race AI: the game takes nothing yet: asked again and again"); DRV(5000); CHECK(gr.lost==1&&ad.lead, "race AI: not after 5 s: our own driver");
                gt.takes=3; for(int k=0;k<4;k++){ SEE(1); DRV(400); } CHECK(ad.own==2, "race AI: ours drives"); cg.speed=0; DRV(5000); CHECK(ad.lead, "race AI: ours stands: a while is left to it"); DRV(5000); CHECK(!ad.lead&&ad.own!=2&&(gt.car>n_||gt.driver)&&ad.mode==AD_RACE, "race AI: 8 s: the rivals' driving gets the car"); cg.speed=30; }
              g_ad_ask=3; DRV(6000); memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); gt.takes=2; cg.autos=0; ONIT(5); g_ad_ask=8; DRV(3600); CHECK(gt.car && gr.lost==1 && gr.way==1 && ad.lead, "race AI: the car does not keep it: our own driver meanwhile");
              for(int k=0;k<8;k++){ SEE(1); DRV(1600); } CHECK(gt.driver && !cg.autos && ad.ap==2 && !ad.lead && gr.lost==1 && gr.held && rc_len(rc.at,rc.goal)>.4f*rc_len(0,rc.n-1), "race AI: then for the driver, with a goal far off");
              g_ad_ask=3; DRV(6000); CHECK(!cg.racing && ad.mode==AD_OFF && cg.mytop==0.f, "race AI: off"); g_ad_ask=8; DRV(4000); CHECK(gr.way==1 && !gr.lost && gt.driver, "race AI: the next race: the way that held first");
              g_ad_ask=3; DRV(6000); memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); cg.autos=0; ONIT(5); g_ad_ask=8; for(int k=0;k<32&&!cg.autos;k++){ SEE(1); DRV(1600); } CHECK(gr.lost==GR_TRIES && gt.car && gt.driver && cg.autos && !gr_on(), "race AI: neither holds: Speed it up's");
              g_ad_ask=3; DRV(6000); U64(GR_CAR+0x23a)=0; memset(&gr,0,sizeof gr); memset(&gt,0,sizeof gt); cg.autos=0; ONIT(5); g_ad_ask=8; DRV(4000); CHECK(!gt.car && cg.autos, "race AI: another build of the game: nothing is called, Speed it up's");
              g_ad_ask=3; DRV(6000); g_racer=0; }
            g_racer=2; config_save(); config_load(); CHECK(g_racer==RP_RACER, "race driver: a file with another one: Race AI, the only one"); config_defaults(); CHECK(g_racer==RP_RACER, "race driver: and from the start"); config_load(); g_racer=0; config_save(); U64(NR_TOP+0xe4)=0;
            g_ad_type=AD_RACER; ad_racer=0; ONIT(5); g_ad_ask=8; DRV(1400); SEE(1); DRV(800); }
          U32(SL+RC_SLOT+0x10)=0; cg.temp=0; DRV(7000); CHECK(ad.mode==AD_STOPPING && !ow_runs && cg.temp==1, "own: the race is over: stops"); DRV(5000); CHECK(ad.mode==AD_OFF, "own: and is off");
          { int way=cg.way; U32(SL+RC_SLOT+0x10)=100; ONIT(0); cg.speed=0; cg.way=0; g_ad_ask=1; DRV(800); CHECK(ad.mode==AD_RACE, "own: no mark, but in a race: along its course"); g_ad_ask=3; DRV(6000);
            g_ad_type=AD_RACING; g_ad_ask=1; DRV(800); CHECK(ad.mode==AD_RACE, "racing: no mark, but in a race: along its course"); DRV(1200); SEE(1); CHECK(ow_trip.race && ow_trip.over && !ow_trip.craft, "racing: AutoDrive 2.0 without the racing AI"); g_ad_type=AD_FIVE; g_ad_ask=4; DRV(1600); SEE(1); DRV(400); CHECK(ad.wants==AD_FIVE && ow_trip.over && ow_trip.craft, "five: AutoDrive V, chosen in the race: with it"); g_ad_type=AD_RACING; g_ad_ask=3; DRV(6000);
            cg.way=1; g_ad_type=AD_PARTNER; ow_want=OWN_DRIVES; g_ad_ask=1; DRV(1400); SEE(1); DRV(800); CHECK(ad.mode==AD_RACE && ad.lead && ad.own==2 && ow_trip.race==1, "jason: in a race with a mark on the map: along the course, and driven off from a stand"); g_ad_ask=3; DRV(6000);
            { float x_=cg.pos[0]; cg.pos[0]=x_+2000; g_ad_ask=1; DRV(1400); CHECK(ad.mode==AD_WAY, "jason: far from that course: to the mark"); g_ad_ask=3; DRV(6000); cg.pos[0]=x_; }
            cg.way=0; g_ad_type=AD_RACING;
            MEM[SL+RC_SLOT+RC_KIND]=1; g_ad_ask=1; DRV(800); CHECK(ad.mode==AD_OFF && strstr(g_ad_say,"put a waypoint"), "racing: a mission's route is no race"); g_ad_type=AD_OWN; cg.way=way; }
          U64(RC_ROUTES)=0; }
        cg.speed=20; g_ad_ask=0; g_kmh_asked=0; DRV(800); CHECK(g_kmh==-1, "speed: not asked for: none"); g_kmh_asked=T; DRV(800); CHECK(g_kmh==72, "speed: 20 m/s is 72 km/h"); DRV(5000); CHECK(g_kmh==-1, "speed: the page is closed: no more calls");
        own_set("a","1 2"); own_set("hands","3"); own_set("a","4"); { char x[20]; CHECK(own_get("a",x,20)&&!strcmp(x,"4")&&own_get("hands",x,20)&&!strcmp(x,"3")&&!own_get("han",x,20), "own: what it learned is kept"); }
        cg.pos[0]=1000; cg.pos[1]=500; cg.speed=20; g_ad_ask=1; DRV(1400); SEE(1); g_ad_ask=3; DRV(400);
        memset(&sc,0,sizeof sc); memset(&ey,0,sizeof ey); g_ad_ask=1; n=ow_starts; cg.fn[0]=0; DRV(1400); SEE(1); DRV(400); CHECK(sc.in==1 && ey.in==1 && ey.b==0xc100000 && ow_starts==n+1 && ad.mode==AD_WAY, "own: the ELF anew while the old one's way is in: takes it over");
        { /* money.h, while the own driver drives */ const uint32_t F[3]={MO_ADD,MO_OF,MO_BALANCE}; int k=ow_asks; struct ent em={cg.who?cg.who:0x3E,0x3F}; uint32_t h=ln_hash(em), t=(uint32_t)U64(0x0e674850)+(h>>7&(U32(0x0e674848)-1))*0x190; CHECK(MEM[t+9]&0x80, "money: room in the table"); MEM[t+9]=h&127; U64(t+16+9*24)=em.a; U64(t+24+9*24)=em.b; U64(t+32+9*24)=0xc300200; U64(0xc300218)=0xc300300; U32(0xc30039c)=0x60001; for(int i=0;i<3;i++) memset(MEM+F[i]-1,0x11,8); U32(MO_REFUSED)=7; mw.have[0]=500; mw.have[1]=100;
          g_mo_ask=1000; DRV(200); CHECK(!mw.adds && strstr(g_mo_say,"not for this"), "money: another game: nothing is called"); for(int i=0;i<3;i++) memcpy(MEM+F[i],"\x55\x48\x89\xe5",4);
          g_mo_ask=100000; DRV(200); CHECK(mw.have[0]==100500 && mw.adds==1 && !g_mo_ask && !strcmp(g_mo_say,"+$100000, cash now $100500"), "money: cash"); 
          g_mo_ask=-300000; DRV(200); CHECK(mw.have[1]==300100 && mw.adds==2 && strstr(g_mo_say,"bank now $300100"), "money: to the bank, two dollars each");
          mw.have[1]=1999000; g_mo_ask=-300000; DRV(200); CHECK(mw.have[1]==2000000, "money: the bank: no more than it holds"); g_mo_ask=-300000; DRV(200); CHECK(mw.adds==3 && strstr(g_mo_say,"full"), "money: the bank is full");
          mw.no=1; g_mo_ask=5; DRV(200); CHECK(mw.have[0]==100500 && strstr(g_mo_say,"said no"), "money: the game says no"); mw.no=0; mw.late=1; g_mo_ask=5; DRV(200); CHECK(strstr(g_mo_say,"not changed"), "money: not there yet: it says so"); mw.late=0;
          mw.quiet=1; g_mo_ask=5; DRV(200); CHECK(strstr(g_mo_say,"inventory"), "money: no inventory"); mw.quiet=0; mw.have[0]=-4; mw.adds=0; g_mo_ask=5; DRV(200); CHECK(!mw.adds && strstr(g_mo_say,"no sense"), "money: a balance below 0: left alone"); mw.have[0]=0;
          cg.paused=1; g_mo_ask=5; DRV(200); CHECK(!mw.adds && strstr(g_mo_say,"paused"), "money: paused: nothing is left behind"); cg.paused=0; DRV(400); CHECK(!mw.adds, "money: and nothing comes later");
          for(int i=0;i<30;i++){ g_mo_ask=100; DRV(200); } CHECK(mw.have[0]==3000 && ow_asks>k && ad.mode==AD_WAY, "money: thirty times while it drives: every one, once"); MEM[t+9]=0x80; }
        calls_off(77,0); CHECK(!ow_runs && !memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].orig,5), "own: the ELF ends: the game's own code is back");
        MEM[EY_CAVE+0x30]^=1; g_ad_ask=1; DRV(1400); CHECK(ad.gave && ad.mode==AD_WAY && !ow_runs && MEM[EY_CAVE+0x30]!=EY_CODE[0x30], "own: its place is taken: left alone, the game's driver drives"); MEM[EY_CAVE+0x30]^=1; g_ad_ask=3; DRV(1000); memset(&ey,0,sizeof ey);
        memcpy(cg.pos,kp,16); cg.hx=0; cg.hy=1; g_way=kw; g_ad_type=kt; U64(0xd211078)=0; T+=20000; }
      { /* saves.h */ const uint32_t J=0xc340000; char SF[]=XP_SAVE_HOME "/1/savedata_prospero/PPSA38500/sdimg_SAVEDATASARC0015", cmd[300]; uint8_t KB[6][256];
        #define SVF(n) (MEM+SV_FILES+(n)*0x138+0x108)
        #define SVD(n,on) do{ snprintf(SF+sizeof SF-3,3,"%02d",n); if(on){ FILE*f_=fopen(SF,"w"); fclose(f_); } else remove(SF); }while(0)
        #define SAVES(ms) do{ g_sv_ask=1; DRV(ms); }while(0)
        for(int i=0;i<6;i++) memcpy(KB[i],MEM+SV_KNOWN[i].at,SV_KNOWN[i].len);
        snprintf(cmd,sizeof cmd,"rm -rf %s; mkdir -p %s/1/savedata_prospero/PPSA38500",XP_SAVE_HOME,XP_SAVE_HOME); system(cmd); cg.paused=0; sw.asked=0;
        memset(MEM+SV_CAVE,0,sizeof SV_CODE); memcpy(MEM+SV_HOOKS[0].rva,SV_HOOKS[0].orig,6); U64(SV_JOB)=0; U32(J+8)=0; U32(SV_STATE)=U32(SV_OPERATION)=0; MEM[SV_NOT1]=MEM[SV_NOT2]=MEM[GW_MISSION]=0; for(int i=0;i<16;i++) *SVF(i)=0;
        SAVES(1000); CHECK(!sw.asked && !memcmp(MEM+SV_HOOKS[0].rva,SV_HOOKS[0].orig,6) && strstr(g_sv_say,"not for this version"), "save: other code: nothing is written");
        for(int i=0;i<6;i++) SV_KNOWN[i].is=sv_sum(MEM+SV_KNOWN[i].at,SV_KNOWN[i].len); memset(&sv,0,sizeof sv);
        SAVES(1000); CHECK(!sw.asked && !memcmp(MEM+SV_HOOKS[0].rva,SV_HOOKS[0].ours,6) && U64(SV_CAVE+SV_BLOCK)==ey.b+SV_AT && strstr(g_sv_say,"load your game"), "save: in; no game loaded yet");
        U64(SV_JOB)=J; SAVES(1000); CHECK(!sw.asked && strstr(g_sv_say,"cannot be seen"), "save: no save seen on the disk: nothing is written");
        SVD(15,1); *SVF(15)='S'; MEM[GW_MISSION]=1; SAVES(1000); CHECK(!sw.asked && strstr(g_sv_say,"mission"), "save: not in a mission"); MEM[GW_MISSION]=0;
        MEM[SV_NOT1]=1; SAVES(1000); CHECK(!sw.asked && strstr(g_sv_say,"allows no"), "save: the game allows none"); MEM[SV_NOT1]=0;
        U32(SV_OPERATION)=6; SAVES(1000); CHECK(!sw.asked && strstr(g_sv_say,"is saving"), "save: one at a time"); U32(SV_OPERATION)=0; U32(J+8)=1; SAVES(1000); CHECK(!sw.asked && strstr(g_sv_say,"is saving"), "save: the job is on its way"); U32(J+8)=0;
        cg.paused=1; SAVES(1000); CHECK(!sw.asked && !U32(ey.b+SV_AT) && !sv.from, "save: paused: no wish is left behind"); cg.paused=0; DRV(1000); CHECK(!sw.asked, "save: and nothing comes later");
        sw.no=1; SAVES(1000); CHECK(sw.asked==1 && !U32(ey.b+SV_AT) && strstr(g_sv_say,"said no"), "save: the game says no"); sw.no=0; sw.asked=0;
        SAVES(1000); CHECK(sw.asked==1 && sv.from && U32(ey.b+SV_AT)==12 && strstr(g_sv_say,"slot 13 ..."), "save: asked for, slot 13"); SAVES(1000); CHECK(sw.asked==1, "save: not a second one meanwhile");
        #define TAKE(r) do{ U32(ey.b+SV_AT)=0; U32(ey.b+SV_AT+4)=(r); U32(SV_OPERATION)=5; U32(SV_STATE)=1; }while(0)
        TAKE(12); DRV(20000); CHECK(sv.from, "save: writing"); SVD(12,1); *SVF(12)='S'; U32(SV_OPERATION)=U32(SV_STATE)=0; U32(SV_RESULT)=0; DRV(600); CHECK(sv.from, "save: not before the job is done"); U32(J+8)=0; DRV(2000); CHECK(!sv.from && strstr(g_sv_say,"saved in manual slot 13"), "save: done");
        SVD(13,1); SAVES(1000); CHECK(U32(ey.b+SV_AT)==14 && strstr(g_sv_say,"slot 15 ..."), "save: a file on the disk alone keeps the slot"); TAKE(14); U32(SV_OPERATION)=U32(SV_STATE)=0; U32(SV_RESULT)=2; U32(J+8)=2; DRV(3000); CHECK(!sv.from && strstr(g_sv_say,"could not write slot 15"), "save: the game could not");
        U32(J+8)=0; U32(SV_RESULT)=0; SAVES(1000); TAKE(0xff); U32(SV_OPERATION)=U32(SV_STATE)=0; U32(J+8)=0; DRV(6000); CHECK(!sv.from && strstr(g_sv_say,"not empty after all"), "save: the game's code saw a save there");
        SAVES(1000); U32(J+8)=0; DRV(6000); CHECK(!sv.from && !U32(ey.b+SV_AT) && strstr(g_sv_say,"did not get as far"), "save: never begun: the wish is taken back");
        SAVES(1000); TAKE(14); U32(SV_OPERATION)=U32(SV_STATE)=0; U32(J+8)=0; DRV(14000); CHECK(!sv.from && strstr(g_sv_say,"there is no file"), "save: no file: it says so");
        SAVES(1000); TAKE(14); DRV(95000); CHECK(!sv.from && strstr(g_sv_say,"not done after"), "save: never done: it says so"); U32(SV_OPERATION)=U32(SV_STATE)=0; U32(J+8)=0;
        *SVF(14)='S'; { int k_=sw.asked; SAVES(1000); CHECK(sw.asked==k_ && strstr(g_sv_say,"all taken"), "save: all taken: nothing is written"); }
        U64(SV_JOB)=0; memcpy(MEM+SV_HOOKS[0].rva,SV_HOOKS[0].orig,6); memset(MEM+SV_CAVE,0,sizeof SV_CODE); memset(&sv,0,sizeof sv); system("rm -rf " XP_SAVE_HOME); for(int i=0;i<16;i++) *SVF(i)=0; }
      { /* cine.h */ int kc=g_ad_type, kf=g_flee, kw2=g_way; g_flee=0; g_way=0; g_ad_type=1; g_ad_ask=3; DRV(1000); const uint32_t TK=0xd213000; CHECK(g_cine==1, "cinematic: a fourth speed unless turned off");
        for(int i=0;i<CN_N;i++){ uint32_t q=CNF+i*0x100; memset(MEM+q-16,0xcc,0x100); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=CN_ID[i]; }
        cg.car=0xCA; cg.seat=0x3E; cg.way=1; cg.pos[0]=1000; cg.to[0]=0; cg.speed=20; cg.apno=0; cg.stars=0; U64(0xd211078)=0xd212000; U32(0xd212010)=1; U64(0xd212028)=0xd213000;
        #define OWNDRIVE() do{ cw.on=cw.cam=1; U32(TK+0xd0)=0x3f9e2; U32(TK+0x244)=U32(TK+0x248)=1; U32(TK+0x140)=0x4000003; F32(TK+0x1d4)=15.f; F32(TK+0x210)=5.f; F32(TK+0x214)=6.f; }while(0)
        #define TAP(b) do{ *(uint16_t*)(MEM+SC_CTL+2)|=(b)|1; DRV(400); }while(0)
        memset(&cn,0,sizeof cn); cg.autos=0; DRV(32000); CHECK(cn.in==1 && !cn.on && !cg.autos, "cinematic: the functions by their ids; the game's does not drive: nothing");
        #define CIRCLE(ms) do{ for(int q_=0;q_<(ms);q_+=200){ *(uint16_t*)(MEM+SC_CTL+2)|=0x2000; DRV(200); } }while(0)
        cw.cam=1; U32(TK+0xd0)=0; DRV(2000); CHECK(!cn.on && !cg.autos, "cinematic: the camera alone: nothing");
        OWNDRIVE(); DRV(2000); CHECK(cn.on && ad.pad && ad.mode==AD_OFF && !cg.autos && !cw.off && cn.at==2 && cn.style==0x4000003, "cinematic: the game's drives, and is left alone");
        TAP(0x200); CHECK(cn.at==3 && ad.mode==AD_OFF, "cinematic: R2: the game's Speed 3"); TAP(0x200);
        CHECK(ad.mode==AD_WAY && ad.type==AD_PARTNER && ad.cine && cg.amode==3 && cg.aspeed==120.f && cg.ato[0]==0.f && g_ad_type==1, "cinematic: R2 at Speed 3: Partner Drive (Sped-up), the chosen type stays"); CHECK(cw.off && !cw.on, "cinematic: the game's own is switched off");
        F32(TK+0x1d4)=120.f; { int n=cg.autos; DRV(9000); CHECK(cg.autos==n && ad.mode==AD_WAY && ad.cine, "cinematic: drives on though the game's says it is off"); }
        *(uint16_t*)(MEM+SC_CTL+2)|=1; DRV(2000); CHECK(ad.mode==AD_WAY, "cinematic: a stick only turns the camera"); CIRCLE(200); DRV(1000); CHECK(ad.mode==AD_WAY, "cinematic: a tap on Circle does not stop it");
        cg.vclear=0; TAP(0x100); CHECK(ad.mode==AD_OFF && cn.calm && cw.off && cg.amode==1 && cg.aspeed==15.f && cg.astyle==0x4000003 && cg.ato[0]==5.f && !cg.vclear && ad.pad, "cinematic: L2: the game's Speed 3 again"); DRV(3000); CHECK(cn.calm, "cinematic: and it stays");
        TAP(0x200); CHECK(ad.mode==AD_WAY && ad.cine && !cn.calm, "cinematic: R2: ours again"); DRV(2000);
        cg.vclear=0; CIRCLE(1000); CHECK(ad.mode==AD_OFF && cg.vclear && !ad.cine && cw.off, "cinematic: Circle held: off"); CIRCLE(2000); CHECK(cw.off && ad.mode==AD_OFF, "cinematic: still held: the game does not see it as a start"); DRV(1400); CHECK(!cw.off && !ad.pad && !cn.block, "cinematic: then the game has its own back");
        OWNDRIVE(); DRV(1600); TAP(0x200); TAP(0x200); TAP(0x100); CHECK(cn.calm, "cinematic: Speed 3 once more"); cg.vclear=0; CIRCLE(1000); CHECK(!cn.calm && cg.vclear, "cinematic: Circle stops that too"); DRV(1400); CHECK(!cw.off && !ad.pad, "cinematic: and the game has its own back");
        OWNDRIVE(); DRV(1600); TAP(0x200); TAP(0x200); DRV(2000); CHECK(ad.cine, "cinematic: once more"); cw.cam=0; *(uint16_t*)(MEM+SC_CTL+2)|=1; DRV(1600); CHECK(ad.mode==AD_WAY && !ad.cine && cw.off, "cinematic: the camera is left: drives on"); *(uint16_t*)(MEM+SC_CTL+2)|=0x201; DRV(800); *(uint16_t*)(MEM+SC_CTL+2)|=0x201; DRV(3000); *(uint16_t*)(MEM+SC_CTL+2)|=1; DRV(800); CHECK(ad.mode==AD_WAY && ad.type==AD_PARTNER, "cinematic: R2 again, also a light one: drives on"); *(uint16_t*)(MEM+SC_CTL+2)|=3; DRV(400); CHECK(ad.mode==AD_OFF, "cinematic: then the stick ends it"); DRV(1600);
        cw.cam=1; OWNDRIVE(); DRV(1600); TAP(0x200); TAP(0x200); DRV(2000); cw.cam=0; DRV(4000); CHECK(ad.mode==AD_WAY && !ad.cine, "cinematic: left again"); *(uint16_t*)(MEM+SC_CTL+2)|=0x101; DRV(400); CHECK(ad.mode==AD_OFF, "cinematic: L2 ends it too"); DRV(1600);
        cw.cam=1; OWNDRIVE(); DRV(1600); TAP(0x200); TAP(0x200); DRV(2000); cw.cam=0; DRV(4000); CIRCLE(1000); CHECK(ad.mode==AD_OFF, "cinematic: and Circle"); DRV(1600); CHECK(!cw.off, "cinematic: the game has its own back then too");
        OWNDRIVE(); cw.on=0; DRV(2000); CHECK(cn.on, "cinematic: the game says no, but its task drives: seen by that"); cw.cam=0; U32(TK+0xd0)=0; DRV(1600); CHECK(!cn.on && !ad.pad, "cinematic: over");
        g_cine=2; OWNDRIVE(); *(uint16_t*)(MEM+SC_CTL+2)|=0x2000; DRV(600); CIRCLE(1400); CHECK(ad.mode==AD_WAY && ad.cine && cw.off, "cinematic: in place of the game's: at once, Circle still held from the start"); DRV(400); g_ad_ask=3; DRV(3000); CHECK(ad.mode==AD_OFF && !cw.off, "cinematic: stopped on the web page"); U32(TK+0xd0)=0; DRV(2000);
        cg.way=0; OWNDRIVE(); DRV(3000); CHECK(ad.mode==AD_OFF && cn.wait && cw.on && !cw.off, "cinematic: no waypoint: the game's own drives on"); cw.on=0; U32(TK+0xd0)=0; DRV(2000); cg.way=1;
        g_cine=0; OWNDRIVE(); cg.autos=0; DRV(4000); CHECK(!cn.on && !cg.autos && !ad.pad, "cinematic: turned off: nothing"); cw.on=cw.cam=0; config_save(); g_cine=1; config_load(); CHECK(g_cine==0, "cinematic: kept in config.txt"); config_defaults(); CHECK(g_cine==1, "cinematic: on unless turned off"); config_save();
        g_ad_type=kc; g_flee=kf; g_way=kw2; DRV(1000); }
      CHECK(!g_quiet && !qw.puts, "quiet siren: off unless turned on"); { struct ent c0={0xCA,1};
        for(int i=0;i<QS_N;i++){ uint32_t q=QF+i*0x100; memset(MEM+q-16,0xcc,0x100); memcpy(MEM+q,"\x55\x48\x89\xe5",4); MEM[q+0x20]=0x48; MEM[q+0x21]=0xb9; U64(q+0x22)=QS_ID[i]; }
        #define QT(n) do{ for(int q_=0;q_<(n);q_++){ T+=800; qs_tick(c0,T); } }while(0)
        g_quiet=1; memset(&qs,0,sizeof qs); QT(1); CHECK(qs.in==1 && qw.act==1 && qw.puts==1, "quiet siren: this car counts as one"); QT(8); CHECK(qw.puts>=2 && qw.puts<=4, "quiet siren: said again now and then");
        g_quiet=0; QT(5); CHECK(!qw.act && !qs.held, "quiet siren: turned off: back"); g_quiet=1; QT(5); CHECK(qw.act==1, "quiet siren: on again"); T+=5000; qs_quiet(T); CHECK(!qw.act && !qs.held, "quiet siren: nobody drives any more: back");
        qw.on=1; { int n=qw.puts; QT(9); CHECK(qw.puts==n, "quiet siren: one whose own siren is on is left alone"); } qw.on=0; memset(&qs,0,sizeof qs);
        config_save(); g_quiet=0; config_load(); CHECK(g_quiet==1, "quiet siren: kept in config.txt"); g_quiet=0; config_save(); }
      config_save(); g_way=0; config_load(); CHECK(g_way==2, "traffic: kept in config.txt"); g_way=kw; g_ad_type=kt; config_save(); GO(1000); cg.speed=20; U64(AI+0x100+8)=0; U64(AI+0x178)=0; }
    #define STOPPING() do{ cg.way=1; cg.speed=20; cg.to[0]=0; cg.pos[0]=1000; g_ad_ask=1; DRV(2000); cg.pos[0]=10; DRV(400); CHECK(ad.mode==AD_STOPPING, "autodrive: brakes"); cg.n=0; }while(0)
    STOPPING(); *(uint16_t*)(MEM+SC_CTL+2)=1; DRV(200); CHECK(ad.mode==AD_OFF && ASKED(SC_CLEAR)==1 && strstr(g_ad_say,"you are driving"), "autodrive: a stick or trigger takes over while it brakes");
    STOPPING(); g_ad_ask=3; DRV(200); CHECK(ad.mode==AD_OFF && ASKED(SC_CLEAR)==1 && !strcmp(g_ad_say,"off"), "autodrive: the stop button works while it brakes");
    STOPPING(); g_ad_ask=4; cg.style=0; DRV(200); CHECK(ad.mode==AD_STOPPING && !cg.style, "autodrive: another type while it brakes starts nothing");
    cg.dead=SC_SPEED; DRV(4400); CHECK(ad.mode==AD_OFF && !ad.clear && ASKED(SC_CLEAR)==1, "autodrive: braking ends after 4 s without the speed"); cg.dead=0;
    STOPPING(); cg.paused=1; DRV(4400); CHECK(ad.mode==AD_OFF && ad.clear && U64(SC_PAD_SLOT)==0x123456789aull, "autodrive: braking ends after 4 s with no answer at all");
    cg.paused=0; DRV(800); CHECK(!ad.clear && ASKED(SC_CLEAR)==1, "autodrive: and the task is let go when the game answers again");
    cg.pos[0]=1000; g_ad_ask=2; DRV(400); cg.paused=1; g_ad_ask=3; cg.n=0; DRV(1000); CHECK(ad.mode==AD_OFF && ad.clear, "autodrive: stopped while the game is paused"); cg.paused=0; DRV(800); CHECK(!ad.clear && ASKED(SC_CLEAR)==1, "autodrive: the car is let go after the pause"); DRV(2000); CHECK(ASKED(SC_CLEAR)==1, "autodrive: once");
    { static const uint32_t f[3]={SC_REMOVE,SC_TANK,SC_FIRES}; for(int i=0;i<3;i++){ g_va_ask=1; DRV(200); CHECK(!strcmp(g_va_say,"on 3 3"), "armour: on"); cg.dead=f[i]; g_va_ask=2; DRV(200); CHECK(strstr(g_va_say,"not all"), "armour off: a call without an answer is not \"off\"");
        cg.dead=0; g_va_ask=2; DRV(200); CHECK(!strcmp(g_va_say,"off") && !cg.slot[1] && !cg.slot[2] && !cg.tank && !cg.fires, "armour off: pressed again: off"); }
      static const uint32_t o[3]={SC_FIT,SC_TANK,SC_FIRES}; for(int i=0;i<3;i++){ cg.dead=o[i]; g_va_ask=1; DRV(200); CHECK(strstr(g_va_say,"not all") && MEM[D+0x40+3*0x80+0x19]==0, "armour on: a call without an answer is told, the part list as it was"); cg.dead=0; } }
    calls_off(77,0); CHECK(ad.mode==AD_OFF && !memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].orig,5) && U64(SC_PAD_SLOT)==0x123456789aull, "cars: this ELF ends: the game's own code back");
    memset(&sc,0,sizeof sc); g_va_ask=1; DRV(200); CHECK(!strcmp(g_va_say,"on 3 3"), "cars: this ELF started again: in again"); calls_off(77,0);
    memset(&sc,0,sizeof sc); MEM[SC_CAVE+5]^=1; g_va_ask=1; cg.n=0; DRV(200); CHECK(!cg.n && !memcmp(MEM+SC_HOOKS[0].rva,SC_HOOKS[0].orig,5) && strstr(g_va_say,"another mod"), "cars: the place is somebody else's: nothing written"); MEM[SC_CAVE+5]^=1;
    g_build=2; g_va_ask=1; g_ad_ask=1; cg.n=0; DRV(400); CHECK(!cg.n && !g_va_ask && !g_ad_ask, "cars: the older game: nothing");
    CHECK(ad_type("offroad\n")==3 && ad_type("aggressive")==2 && ad_type("x")==-1, "autodrive: the types' names");
    { char b[40000]; config_defaults(); g_ad_type=2; g_ad_kmh=140; config_save(); g_ad_type=0; g_ad_kmh=90; config_load(); CHECK(g_ad_type==AD_RACING && g_ad_kmh==140, "autodrive: a type that is gone: AutoDrive 2.0; the speed is kept"); g_ad_type=AD_PARTNER; config_save(); config_defaults(); CHECK(g_ad_type==AD_RACING, "autodrive: AutoDrive 2.0 from the start"); config_load(); CHECK(g_ad_type==AD_PARTNER, "autodrive: Partner Drive (Sped-up) is kept"); config_defaults(); config_save(); (void)b; }
   phone:;
    { /* phone.h */ g_build=3; int kt=g_ad_type,kw=g_way,kf=g_fair; memset(&sc,0,sizeof sc); memset(&ph,0,sizeof ph); config_defaults(); cg.car=0; cg.paused=0; ad.mode=AD_OFF; U64(PH_SLOT)=PH_ROUTINE; memset(MEM+PH_CAVE,0,sizeof PH_CODE); memset(MEM+PHB,0xA5,PH_SIZE);
      memcpy(MEM+PH_ROUTINE+0x23,"\x4c\x8b\xb7\xc0\0\0\0\x4d\x85\xf6\x74",11); { uint32_t f[5]={PH_F_FIND,PH_F_NEW,PH_F_SET,PH_F_GET,PH_F_DO}; for(int i=0;i<5;i++) MEM[f[i]]=0x55; }
      DRV(30000); CHECK(!ph.in && U64(PH_SLOT)==PH_ROUTINE, "phone: nothing in the game's first half minute");
      cg.paused=1; DRV(12000); CHECK(!ph.in && U64(PH_SLOT)==PH_ROUTINE, "phone: nothing while the game is paused"); cg.paused=0; DRV(6000);
      CHECK(ph.in==1 && U64(PH_SLOT)==PH_CAVE && U64(PH_CAVE+PH_BLOCK)==PHB && U64(PHB+0x18)==PH_ROUTINE && U64(SC_PAD_SLOT)==SC_PADR && !ad.pad && !U32(SC_PADBLK), "phone: its code is in, the controller's way too");
      /* the movies: a list, a home screen with 14 icons */
      const uint32_t ML=0xc300000, EN=0xc300100, NM=0xc301000, HO=0xc302000, DE=0xc303000, RD=0xc304000, RA=0xc305000, HC=0xc306000, HA=0xc307000, ND=0xc308000; memset(MEM+ML,0,0x10000);
      U64(PH_MOVIES)=ML; U32(ML+0x1c)=2; U64(ML+0x20)=EN; for(int i=0;i<2;i++){ uint32_t e=0xc30a000+i*0x1800, o=HO+i*0x200, d=DE+i*0x200; U64(EN+i*8)=e; U64(e+0x1348)=o; U64(o+0xc0)=d; U64(d+0x18)=0xe300000+i*0x1000; U64(d+0x48)=d+0x100; U64(d+0x100+0x68)=NM+i*0x80; } strcpy((char*)MEM+NM,"memory:$1,824569,0:str"); strcpy((char*)MEM+NM+0x80,"nothing yet");
      U64(0xe200000+0x88)=RD; U64(RD+0xd8)=RA; U64(RD+0xe0)=3; for(int i=0;i<3;i++) U64(RA+i*16)=i==1?HC:0xc300800; U64(HC)=0xa000000; U64(HC+0xd8)=HA; U64(HC+0xe0)=23+14; for(int i=0;i<37;i++){ uint32_t c=ND+i*0x40*3; U64(HA+i*16)=c; U64(c+0x48)=c+0x60; U64(c+0x60+0x28)=c+0x10; U32(c+0x10+0x40)=0x10000; }
      #define ICON(i,w) do{ uint32_t c=ND+(23+(i))*0x40*3+0x10+0x50; float x=20*((i)%4*200+40), y=20*((i)/4*220+100); F32(c)=x; F32(c+4)=y; F32(c+8)=x+20*(w); F32(c+12)=y+20*(w); }while(0)
      #define FOCUS(k) do{ for(int i_=0;i_<14;i_++) ICON(i_,i_==(k)?152.f:144.f); }while(0)
      static uint16_t down; unsigned long pt=9000000;
      #define PH(ms) do{ for(unsigned long e_=pt+(ms);pt<e_;){ *(uint16_t*)(MEM+SC_CTL+2)|=down; ph_step(pt); phone_game(); pt+=25; } }while(0)
      #define KEY(b) do{ down=(b); PH(75); down=0; PH(150); }while(0)
      down=0; FOCUS(0); PH(500); CHECK(!ph.obj && !pw.runs && !U64(PHB), "phone: it is not up: nothing"); strcpy((char*)MEM+NM+0x80,"memory:$2,1379793,0:str"); PH(3000);
      CHECK(ph.obj==HO+0x200 && ph.bound==2 && ph.apps==14 && ph.sel==0 && pw.discs==2 && pw.lines==15 && !pg_shown() && !U32(SC_PADBLK), "phone: up: our icon in the place of News, the buttons are the game's");
      { float x=20*(1*200+40)*(512.f/864.f)/20; CHECK(pw.disc[0][0]>x-1 && pw.disc[0][0]<x && pw.o[2].in && pw.o[2].on, "phone: right on that tile"); }
      { uint32_t c=ND+14*0x40*3+0x10+0x40; FOCUS(9); PH(200); CHECK(pw.discs==3 && pg_shown()==1 && pg_seen("VIREE VI") && !U32(c) && U32(SC_PADBLK)==PB_CROSS, "phone: ours has the focus: larger, its name, Cross is ours"); FOCUS(8); PH(200); CHECK(pw.discs==2 && !pg_shown() && U32(c)==0x10000 && !U32(SC_PADBLK), "phone: another has it: its own name again"); }
      down=PB_CROSS; PH(50); CHECK(!pw.discs, "phone: another app is opened: our icon is gone at once"); PH(25); down=0; PH(150); CHECK(!ph.open && !pw.discs, "phone: Cross on another app is the game's"); PH(800); CHECK(pw.discs==2, "phone: nothing came of it: ours is back");
      ICON(13,300.f); PH(50); CHECK(!pw.discs, "phone: an app over the whole screen: ours goes at once"); PH(400); CHECK(!pw.discs, "phone: and stays away"); FOCUS(8); PH(100); CHECK(pw.discs==2, "phone: the app is closed: ours is there again"); FOCUS(9); PH(200); cg.car=0xCA; KEY(PB_CROSS);
      CHECK(ph.open && pg_shown()==25 && pg_seen("1 / 19<br>") && pg_seen("X Start") && !pg_seen(">Stop<") && pg_seen("Drive to Waypoint") && pg_seen("Flee the Cops") && !pw.discs && U32(SC_PADBLK)==(PB_ALL|0x8000), "phone: Cross: the menu, and no button for the game");
      { int n_=(PR_N+4)/5; KEY(PB_R1); CHECK(ph.row==5 && ph.top==5 && pg_seen("6 / 19<br>") && pg_seen("Armour") && !pg_seen("Drive Around"), "phone: R1: the next page"); KEY(PB_L1); CHECK(!ph.row && !ph.top, "phone: L1: back"); KEY(PB_L1); CHECK(ph.row==15 && ph.top==PR_N-5 && pg_shown()==25 && pg_seen("Stop"), "phone: L1 from the first: the last"); KEY(PB_R1); CHECK(!ph.row && !ph.top && pg_seen("R1 Page"), "phone: R1 from the last: the first"); for(int i=0;i<n_;i++) KEY(PB_R1); CHECK(!ph.row, "phone: all the way round"); }
      { int bad=0,last=0; for(int i=1;i<=pw.n;i++) if(pw.o[i].kind==1){ bad+=pw.o[i].order<last; last=pw.o[i].order; if(pw.o[i].on) bad+=pw.o[i].num[0]+pw.o[i].num[2]>512.5f||pw.o[i].num[1]+pw.o[i].num[3]>1024.5f||pw.o[i].num[6]!=1; } CHECK(!bad, "phone: every part is on the screen, one over the other as they come"); }
      { int r=pw.runs; PH(1000); CHECK(pw.runs==r, "phone: nothing changes: nothing is drawn"); }
      down=PB_CROSS; PH(600); down=0; PH(150); CHECK(g_ad_ask==1, "phone: Cross, held: drives to the marker, once"); g_ad_ask=0;
      KEY(PB_DOWN); CHECK(ph.row==PR_TYPE && strstr(pg_seen("Driving Type"),"111216") && strstr(pg_seen("Drive to"),"E5E7EB"), "phone: down: the next row"); CHECK(g_ad_type==AD_RACING && pg_seen(">2.0<"), "phone: the type that is chosen");
      KEY(PB_LEFT); CHECK(g_ad_type==AD_RIVAL && pg_seen("Race AI"), "phone: left: Race AI"); KEY(PB_LEFT); CHECK(g_ad_type==AD_LEON && pg_seen("Leonida"), "phone: left: Leonida"); KEY(PB_LEFT); CHECK(g_ad_type==AD_PARTNER && pg_seen("Partner"), "phone: and Partner Drive"); KEY(PB_LEFT); CHECK(g_ad_type==AD_RACING, "phone: and round"); KEY(PB_LEFT); PH(800); CHECK(!g_ad_ask, "phone: nobody drives: only kept"); g_ad_type=0; config_load(); CHECK(g_ad_type==AD_RIVAL, "phone: the type is in config.txt");
      ad.mode=AD_WAY; KEY(PB_RIGHT); KEY(PB_RIGHT); KEY(PB_RIGHT); KEY(PB_RIGHT); KEY(PB_RIGHT); CHECK(!g_ad_ask, "phone: while it drives: not at every press"); PH(900); CHECK(g_ad_ask==4 && g_ad_type==AD_RACING, "phone: then the new type"); g_ad_ask=0; PH(100); ad.mode=AD_OFF;
      down=PB_DOWN; PH(1000); down=0; PH(150); CHECK(ph.row>=PR_ARMOUR && ph.row<PR_N, "phone: held: goes on"); while(ph.row!=PR_FLEE) KEY(ph.row<PR_FLEE?PB_DOWN:PB_UP); g_ad_ask=0; KEY(PB_CROSS); CHECK(g_ad_ask==7 && pg_seen("Flee the Cops"), "phone: flee the cops"); g_ad_ask=0; ad.mode=AD_FLEE; PH(100); CHECK(pg_seen(">On<"), "phone: it says so"); ad.mode=AD_OFF; KEY(PB_DOWN);
      KEY(PB_CROSS); CHECK(g_va_ask==1 && pg_seen(">Fit<"), "phone: armour on"); g_va_ask=0; KEY(PB_RIGHT); CHECK(!g_va_ask && pg_seen("Remove"), "phone: armour: the other way"); KEY(PB_CROSS); CHECK(g_va_ask==2, "phone: armour off"); g_va_ask=0;
      KEY(PB_DOWN); CHECK(ph.row==PR_CASH && pg_seen("Add Cash") && pg_seen(">$100K<"), "phone: cash"); KEY(PB_CROSS); CHECK(g_mo_ask==100000, "phone: cash: asked for"); g_mo_ask=0; KEY(PB_RIGHT); CHECK(!g_mo_ask && pg_seen(">$10K<"), "phone: cash: another amount"); KEY(PB_LEFT);
      KEY(PB_DOWN); KEY(PB_LEFT); CHECK(!g_mo_ask && pg_seen("Add to Bank"), "phone: bank"); KEY(PB_CROSS); CHECK(ph.row==PR_BANK && g_mo_ask==-100000, "phone: bank: asked for"); g_mo_ask=0;
      KEY(PB_DOWN); { int w=g_way; KEY(PB_RIGHT); CHECK((int)g_way==(w+1)%3, "phone: the traffic"); } KEY(PB_DOWN); { int w=g_fair; KEY(PB_CROSS); CHECK((int)g_fair==!w, "phone: fair races"); config_load(); CHECK((int)g_fair==!w, "phone: kept too"); }
      KEY(PB_DOWN); g_rival=1; KEY(PB_RIGHT); CHECK(ph.row==PR_RIVAL && g_rival==2 && pg_seen(">Medium<"), "phone: the rivals"); KEY(PB_LEFT); KEY(PB_LEFT); KEY(PB_LEFT); CHECK(g_rival==4, "phone: and round"); g_rival=1; KEY(PB_DOWN); CHECK(ph.row==PR_SEMI && !g_semi, "phone: Semi Auto: off"); KEY(PB_RIGHT); CHECK(g_semi, "phone: Semi Auto: on"); KEY(PB_LEFT); CHECK(!g_semi, "phone: and off"); while(ph.row!=PR_STOP) KEY(PB_DOWN); KEY(PB_CROSS); CHECK(ph.row==PR_STOP && ph.top==PR_N-PH_ROWS && pg_shown()==25 && pg_seen(">Stop<") && !pg_seen("Driving Type") && g_ad_ask==3, "phone: stop"); g_ad_ask=0; KEY(PB_DOWN); CHECK(ph.row==0 && ph.top==0 && pg_seen("Driving Type"), "phone: round again");
      { uint32_t k_[7]={g_topup,g_power,g_grip,g_dirt,g_strong,g_tyres,g_brakes}; g_topup=g_power=g_grip=g_dirt=g_strong=g_tyres=g_brakes=0; for(int i=PR_SPEED;i<=PR_STOPS;i++){ while(ph.row!=i) KEY(PB_DOWN); KEY(PB_CROSS); }
        CHECK(g_topup==4&&g_power==5&&g_grip==3&&g_dirt==3&&g_strong==1&&g_tyres==1&&g_brakes==5&&pg_seen("Max Brakes")&&pg_seen(">Max<"), "phone: the car's five values and the brakes: Max"); KEY(PB_RIGHT); CHECK(!g_brakes&&g_topup==4, "phone: one of them off");
        g_topup=0; config_load(); CHECK(g_topup==4&&!g_brakes, "phone: kept"); g_topup=g_power=g_grip=g_dirt=g_strong=g_tyres=g_brakes=0;
        g_topup=k_[0]; g_power=k_[1]; g_grip=k_[2]; g_dirt=k_[3]; g_strong=k_[4]; g_tyres=k_[5]; g_brakes=k_[6]; config_save(); }
      snprintf(g_ad_say,sizeof g_ad_say,"get in <a> car & first"); PH(100); CHECK(pg_seen("get in &lt;a&gt; car + first"), "phone: what Auto Drive says, whatever is in it"); g_ad_say[0]=0;
      ad.pad=1; *(uint16_t*)(MEM+SC_CTL+2)|=0x80; CHECK(!pd_down() && U32(SC_CTL)>>16&0x80, "phone: its buttons are not for hotels and Skip Trip"); ad.pad=0;
      strcpy((char*)MEM+NM,"memory:$3,777088,0:str(1063842)"); PH(2300); KEY(PB_CROSS); CHECK(ph.paused && !g_ad_ask && !U32(SC_PADBLK), "phone: the map is over it: its buttons are the game's"); strcpy((char*)MEM+NM,"memory:$1,824569,0:str"); PH(2300);
      down=PB_CIRCLE; PH(400); CHECK(!ph.open && U32(SC_PADBLK)&PB_CIRCLE, "phone: Circle: back, and the game does not see it while it is held"); down=0; PH(300); CHECK(pg_shown()==1 && pg_seen("VIREE VI") && pw.discs==3 && U32(SC_PADBLK)==PB_CROSS, "phone: the home screen again");
      U64(HC+0xe0)=5; PH(400); CHECK(!pw.discs && !pg_shown() && !U32(SC_PADBLK), "phone: another app is open: nothing of ours"); U64(HC+0xe0)=37; PH(300); CHECK(pw.discs==3, "phone: home again");
      { /* another mod's parts: 26 more before the icons, 16 of them a page of tiles, and a card after them */
        const uint32_t HB=0xc310000, NB=0xc311000; memset(MEM+HB,0,0x8000); float sx=512.f/864.f; int np=23+26+14+1;
        #define PART(i,x,y,w,h,on) do{ uint32_t c=NB+(i)*0xc0; U64(HB+(i)*16)=c; U64(c+0x48)=c+0x60; U64(c+0x60+0x28)=c+0x10; U32(c+0x50)=(on)?0x10000:0; F32(c+0x60)=20*(x); F32(c+0x64)=20*(y); F32(c+0x68)=20*((x)+(w)); F32(c+0x6c)=20*((y)+(h)); }while(0)
        #define TILES(k,p1) do{ for(int i=0;i<23+10;i++) PART(i,0.f,0.f,50.f,20.f,1); PART(14,332.f,1296.f,200.f,60.f,1); for(int i=0;i<16;i++) PART(33+i,i%4*200+40.f,i/4*220+300.f,144.f,144.f,!(p1)); \
          for(int i=0;i<14;i++) PART(49+i,i%4*200+40.f,i/4*220+300.f,i==(k)?152.f:144.f,i==(k)?152.f:144.f,p1); PART(63,40.f,1100.f,700.f,120.f,1); }while(0)
        TILES(2,1); U64(HC+0xd8)=HB; U64(HC+0xe0)=np; PH(2500); CHECK(!pw.discs && !ph.other, "phone: a home screen that is not known, no other mod: nothing of ours"); MEM[PH_OTHER]=0xe9; PH(2600); CHECK(ph.other && ph.apps==14 && ph.sel==2 && pw.discs>=2 && !U32(SC_PADBLK), "phone: beside another mod's parts: our icon is there");
        { float x=20*(1*200+40)*sx/20; CHECK(pw.disc[0][0]>x-1 && pw.disc[0][0]<x, "phone: and on News"); }
        TILES(9,1); PH(300); CHECK(pg_seen("VIREE VI") && U32(SC_PADBLK)==PB_CROSS && !U32(NB+14*0xc0+0x50), "phone: beside it: ours has the focus, the game's word is away"); KEY(PB_CROSS); CHECK(ph.open, "phone: beside it: the menu opens"); KEY(PB_CIRCLE); PH(300); CHECK(!ph.open, "phone: beside it: and back");
        TILES(9,0); PH(500); CHECK(!pw.discs && !pg_shown() && !U32(SC_PADBLK), "phone: beside it: its second page: nothing of ours"); TILES(9,1); PH(300); CHECK(pw.discs==3, "phone: beside it: the first page again");
        PART(63,0.f,0.f,864.f,1536.f,1); PH(500); CHECK(!pw.discs && !U32(SC_PADBLK), "phone: beside it: an app over it: nothing of ours");
        U64(HC+0xd8)=HA; U64(HC+0xe0)=37; PH(500); CHECK(pw.discs==3, "phone: the game's own home screen again"); MEM[PH_OTHER]=0; }
      KEY(PB_CROSS); CHECK(ph.open, "phone: the menu"); U32(ML+0x1c)=1; { int r=pw.runs; PH(300); CHECK(!ph.obj && !U64(PHB) && !U32(SC_PADBLK) && pw.runs==r, "phone: put away: nothing more, every button is the game's"); }
      { int n=pw.n; U32(ML+0x1c)=2; FOCUS(9); PH(500); CHECK(pw.n>n && !ph.open && pw.discs==3 && pg_seen("VIREE VI"), "phone: up again: made anew"); }
      g_ad_ask=1; cg.way=1; cg.pos[0]=1000; cg.speed=20; DRV(400); CHECK(ad.mode==AD_WAY && ad.pad && U64(SC_PAD_SLOT)==SC_PADR, "phone: Auto Drive has the controller too"); g_ad_ask=3; DRV(400); CHECK(ad.mode==AD_OFF && !ad.pad && U64(SC_PAD_SLOT)==SC_PADR, "phone: and the phone keeps it");
      { g_phone=0; pw.refuse=0; DRV(200); CHECK(!ph.in && U64(PH_SLOT)==PH_ROUTINE && U64(SC_PAD_SLOT)==0x123456789aull && !U32(SC_PADBLK) && !U64(PHB), "phone: turned off: the game's own again"); }
      g_phone=1; DRV(6000); CHECK(ph.in==1 && U64(PH_SLOT)==PH_CAVE, "phone: on again"); { struct ent k=ad.me; (void)k; memset(&ph,0,sizeof ph); memset(&sc,0,sizeof sc); U32(SC_PADBLK)=0x4000; g_ad_ask=2; DRV(42000); CHECK(ph.in==1 && ph.was==PH_ROUTINE && U64(PH_SLOT)==PH_CAVE && !U32(SC_PADBLK), "phone: the ELF anew while the old one's is in: takes it over"); }
      calls_off(77,0); CHECK(!ph.in && U64(PH_SLOT)==PH_ROUTINE && U64(SC_PAD_SLOT)==0x123456789aull, "phone: the ELF ends: News is back");
      memset(&ph,0,sizeof ph); memset(&sc,0,sizeof sc); MEM[PH_CAVE+3]^=1; DRV(42000); CHECK(ph.in==-1 && U64(PH_SLOT)==PH_ROUTINE, "phone: its place is somebody else's: left alone"); MEM[PH_CAVE+3]^=1; MEM[PH_ROUTINE+0x23]^=1; memset(&ph,0,sizeof ph); DRV(42000); CHECK(ph.in==-1 && U64(PH_SLOT)==PH_ROUTINE, "phone: not the function that it was made for: left alone");
      g_phone=0; config_save(); g_phone=1; config_load(); CHECK(g_phone==0, "phone: kept in config.txt"); config_defaults(); CHECK(g_phone==1, "phone: on unless turned off"); g_ad_type=kt; g_way=kw; g_fair=kf; config_save(); calls_off(77,0); }
    cg.run=0; pthread_join(th,NULL); g_build=kb; memset(&sc,0,sizeof sc); memset(&ad,0,sizeof ad); }
  printf("FAILS: %d\n",fails); return fails;
}

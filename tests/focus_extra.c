/* Host-only test for the actual assembly with stub game functions. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
uint32_t ASK,DONE;
uint64_t METER,FCLASS;
uint64_t REL(void){return 123;}
void BACK1(void){}
void BACK2(void){}
struct ctx { uint64_t *a,*r; uint32_t argc,pad; };
static int ranks,sets,skills,stats,empty;
void SKILL(struct ctx *c){assert(c->a[1]==0xe391e9e5 && c->a[2]==3);skills++;}
void STAT(struct ctx *c){assert(c->a[1]==3);stats++;}
void GETPED(struct ctx *c){
    assert(!c->argc);
    if(!empty){c->r[0]=1001;c->r[1]=1002;}
}
void SETRANK(struct ctx *c){
    static const unsigned slots[]={3,27,28,33};
    assert(c->argc==4 && c->a[0]==1001 && c->a[1]==1002);
    assert(ranks<4 && c->a[2]==slots[ranks] && c->a[3]==100);
    ranks++;
}
void SETSTAT(uint32_t *p,int n){assert(n==75 && p[11]!=75);p[11]=n;sets++;}
struct table {void *base; uint32_t stride;} *CHARTAB;
extern uint64_t run_focus(void);
int main(void){
    uintptr_t players[2][40]={{0}};
    uint32_t objects[4][12]={{0}};
    struct table table={players,sizeof players[0]};
    CHARTAB=&table;
    for(int i=0;i<2;i++){
        players[i][1]=1;
        players[i][8]=(uintptr_t)objects[2*i];
        players[i][38]=(uintptr_t)objects[2*i+1];
    }
    objects[2][11]=75;
    ASK=3;assert(run_focus()==123 && skills==2 && !sets && !ranks);
    ASK=12;assert(run_focus()==123 && stats==2 && sets==3 && ranks==4);
    for(int i=0;i<4;i++)assert(objects[i][11]==75);
    assert(!ASK && DONE==2);
    run_focus();assert(DONE==2 && sets==3 && ranks==4);
    empty=1;ASK=4;run_focus();assert(ranks==4 && sets==3);
    CHARTAB=NULL;ASK=8;run_focus();assert(DONE==4 && ranks==4 && sets==3);
    puts("focus assembly checks passed");
}

#include "foc_stm32.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef struct { uint64_t time;int gate,critical; } Fake;
static int init(void* p,unsigned n,int e,int c) { (void)p;(void)e;(void)c;return n==1; }
static int pwm(void* p,unsigned a,const float v[3]) { (void)p;assert(a==0);for(int i=0;i<3;++i)assert(v[i]>=0&&v[i]<=1);return 1; }
static uint64_t time_us(void* p) { return ((Fake*)p)->time; }
static void sleep_us(void* p,uint32_t t) { ((Fake*)p)->time+=t; }
static void gate(void* p,int value) { Fake* f=p;assert(f->critical);f->gate=value; }
static uint32_t enter(void* p) { Fake* f=p;uint32_t old=f->critical;f->critical=1;return old; }
static void leave(void* p,uint32_t old) { ((Fake*)p)->critical=old; }
int main(void) {
    Fake f={1000000,0,0};foc_callbacks cb={0};cb.context=&f;cb.initialize=init;cb.pwm=pwm;
    cb.time_us=time_us;cb.sleep_us=sleep_us;cb.gate_write=gate;cb.critical_enter=enter;cb.critical_exit=leave;
    foc_settings s;foc_default_settings(&s);assert(foc_example_count()==11);assert(!foc_example_name(11));
    assert(!foc_create(99,&s,&cb));assert(!foc_create(0,&s,&cb));
    foc_app* a=foc_create(1,&s,&cb);assert(a&&!f.gate);assert(!foc_create(1,&s,&cb));
    assert(strstr(foc_command(a,"start"),"running"));assert(f.gate);
    foc_command(a,"target 0 1");f.time+=1000;assert(foc_tick(a)==1);
    foc_emergency_stop(a);assert(!f.gate&&!f.critical);assert(foc_tick(a)==0);
    foc_command(a,"start");f.time+=10000;assert(foc_tick(a)==-1&&!f.gate);
    foc_destroy(a);assert(!f.critical);
    a=foc_create(1,&s,&cb);assert(a);foc_destroy(a);
    puts("PASS: C ABI, callback validation, start/stop, ISR gate critical sections, fault propagation, lifecycle");
}

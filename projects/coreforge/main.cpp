#include "cpu.hpp"
#ifdef CF_WINDOWS
extern "C" {
void* GetStdHandle(int);
int ReadFile(void*,void*,U,U*,void*);
int WriteFile(void*,const void*,U,U*,void*);
void ExitProcess(U);
}
static U read_bytes(void* data,U size){
    U n=0;
    ReadFile(GetStdHandle(-10),data,size,&n,nullptr);
    return n;
}
static void print(const char* data,U size){
    U n;
    WriteFile(GetStdHandle(-11),data,size,&n,nullptr);
}
#else
#include <cstdio>
static U read_bytes(void* data,U size){return std::fread(data,1,size,stdin);}
static void print(const char* data,U size){std::fwrite(data,1,size,stdout);}
#endif
static void text(const char* s){U n=0;while(s[n])n++;print(s,n);}
static void number(U v){
    char digits[12];U n=12;
    do{digits[--n]=char('0'+v%10);v/=10;}while(v);
    print(digits+n,12-n);
}
static CPU cpu;
struct Bus {
    unsigned char ram[262144];
    U us,mask,irq,rising,watchdog;
    U load(U a,U n,U& trap){
        if(a<=sizeof(ram)-n){
            U v=0;
            for(U i=0;i<n;i++)v|=U(ram[a+i])<<(i*8);
            return v;
        }
        switch(a){
            case 0x10000000:case 0x10000008:case 0x10000014:case 0x10000018:return 0;
            case 0x10000004:return mask;
            case 0x1000000c:return us;
            case 0x10000010:return 2048;
            case 0x1000001c:{U r=irq;irq=0;return r;}
            default:trap=5;return 0;
        }
    }
    void store(U a,U n,U v,U& trap){
        if(a<=sizeof(ram)-n){
            for(U i=0;i<n;i++)ram[a+i]=v>>(i*8);
            return;
        }
        switch(a){
        case 0x10000000:
            text("{\"event\":\"uart\",\"us\":");number(us);
            text(",\"byte\":");number(v&255);text("}\n");break;
        case 0x10000004:
            irq|=(mask^v)&v&rising;
            for(U p=0;p<32;p++)if((mask^v)&(1u<<p)){
                text("{\"event\":\"gpio_write\",\"pin\":");number(p);
                text(",\"value\":");number(v>>p&1);
                text(",\"us\":");number(us);text("}\n");
            }
            mask=v;break;
        case 0x1000000c:us=v>(3600000000u-us)/1000?3600000000u:us+v*1000;break;
        case 0x1000001c:rising=v;break;
        case 0x10000020:watchdog=v;break;
        default:trap=5;
        }
    }
};
static Bus bus;
static int run(){
    U len=0;
    while(len<sizeof(bus.ram)){
        U n=read_bytes(bus.ram+len,sizeof(bus.ram)-len);
        if(!n)break;
        len+=n;
    }
    unsigned char extra;
    if(!len||len%4||(len==sizeof(bus.ram)&&read_bytes(&extra,1)))return 64;
    cpu.x[2]=sizeof(bus.ram);
    while(!cpu.stop&&cpu.count<1000000){
        cpu.step(bus);
        if(bus.us<3600000000u)bus.us++;
    }
    text("{\"event\":\"end\",\"us\":");number(bus.us);
    text(",\"pc\":");number(cpu.pc);text(",\"steps\":");number(cpu.count);
    text(",\"stop\":");number(cpu.stop);text(",\"registers\":[");
    for(U i=0;i<32;i++){if(i)text(",");number(cpu.x[i]);}
    text("]}\n");
    return cpu.stop==1||cpu.stop==2?0:1;
}
#ifdef CF_WINDOWS
extern "C" void start(){ExitProcess(run());}
#else
int main(){return run();}
#endif

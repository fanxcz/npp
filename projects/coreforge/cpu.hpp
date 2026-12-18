#pragma once
// Shared RV32IM instruction decoder. build_web.py maps the marked subset to JS.
using U = unsigned;
using I = int;
static_assert(sizeof(U)==4);
constexpr U word(U n) {return n;}
constexpr I signed32(U n) {return I(n);}
constexpr U shr(U n,U k) {return n>>k;}
constexpr U sext(U x,U bits) {return U(I(x<<(32-bits))>>(32-bits));}
constexpr U product(U a,U b,U f) {
    using L = unsigned long long;
    L x=f==3?a:L(I(a)), y=f>=2?b:L(I(b));
    return U((x*y)>>(f?32:0));
}
constexpr U divide(U a,U b,U f) {
    if(!b)return f<6?~0u:a;
    if(f&1)return f==5?a/b:a%b;
    if(a==0x80000000 && b==0xffffffff)return f==4?a:0;
    return f==4?U(I(a)/I(b)):U(I(a)%I(b));
}
struct CPU {
    U x[32]{},pc=0,count=0,stop=0;
    // stop: 1=EBREAK, 2=ECALL, 3=illegal, 4=alignment, 5=bus
    template<class Bus> void step(Bus& bus){
        auto load=[&](U addr,U size){return bus.load(addr,size,stop);};
        auto store=[&](U addr,U size,U value){bus.store(addr,size,value,stop);};
        // BEGIN DECODE
        if(stop)return;
        if(pc&3){stop=4;return;}
        U w=load(pc,4);
        if(stop)return;
        U op=w&127,rd=shr(w,7)&31,f=shr(w,12)&7,h=shr(w,25);
        U a=x[shr(w,15)&31],b=x[shr(w,20)&31],imm=sext(shr(w,20),12);
        U next=word(pc+4),v=0;
        if(op==55)v=word(w&0xfffff000);
        else if(op==23)v=word(pc+(w&0xfffff000));
        else if(op==111){
            U j=sext((shr(w,31)<<20)|(w&0xff000)|((shr(w,20)&1)<<11)|((shr(w,21)&1023)<<1),21);
            v=next;next=word(pc+j);
        }else if(op==103 && f==0){
            v=next;next=word((a+imm)&0xfffffffe);
        }else if(op==99){
            U off=sext((shr(w,31)<<12)|((rd&1)<<11)|((h&63)<<5)|(rd&30),13);
            if(f==2||f==3){stop=3;return;}
            if((f==0&&a==b)||(f==1&&a!=b)||(f==4&&signed32(a)<signed32(b))||
               (f==5&&signed32(a)>=signed32(b))||(f==6&&a<b)||(f==7&&a>=b))next=word(pc+off);
            rd=0;
        }else if(op==3||op==35){
            if(f==3||f>5||(op==35&&f>2)){stop=3;return;}
            U size=1<<(f&3);
            U addr=word(a+(op==3?imm:sext((h<<5)|rd,12)));
            if(addr&(size-1)){stop=4;return;}
            if(op==35){store(addr,size,b);rd=0;}
            else{
                v=load(addr,size);
                if(f<2)v=sext(v,size*8);
            }
            if(stop)return;
        }else if(op==19||op==51){
            if(op==19)b=imm;
            U sh=b&31;
            if(op==51&&h==1)v=f<4?product(a,b,f):divide(a,b,f);
            else{
                if((op==51||f==1||f==5)&&h!=0&&!(h==32&&(f==5||(op==51&&f==0)))){
                    stop=3;return;
                }
                if(f==0)v=op==51&&h==32?a-b:a+b;
                if(f==1)v=a<<sh;
                if(f==2)v=signed32(a)<signed32(b)?1:0;
                if(f==3)v=a<b?1:0;
                if(f==4)v=a^b;
                if(f==5)v=h==32?signed32(a)>>sh:shr(a,sh);
                if(f==6)v=a|b;
                if(f==7)v=a&b;
            }
        }else if(op==15&&f==0)rd=0;
        else if(w==0x00100073){stop=1;return;}
        else if(w==0x00000073){stop=2;return;}
        else{stop=3;return;}
        if(next&3){stop=4;return;}
        if(rd)x[rd]=word(v);
        pc=next;count=word(count+1);
        // END DECODE
    }
};

// Generated from cpu.hpp. Run python build_web.py after edits.
'use strict';
const word=x=>x>>>0,signed32=x=>x|0,shr=(x,k)=>x>>>k;
const sext=(x,k)=>((x<<(32-k))>>(32-k))>>>0;
function product(a,b,f){
  if(!f)return Math.imul(a,b)>>>0;
  return Number(BigInt.asUintN(32,(BigInt(f===3?a:a|0)*BigInt(f>=2?b:b|0))>>32n));
}
function divide(a,b,f){
  if(!b)return f<6?0xffffffff:a;
  if(!(f&1)){a|=0;b|=0}
  return (f<6?Math.trunc(a/b):a%b)>>>0;
}
function step(m){
  const load=(addr,n)=>m.load(addr,n),store=(addr,n,v)=>m.store(addr,n,v);

        if(m.stop)return;
        if(m.pc&3){m.stop=4;return;}
        let w=load(m.pc,4);
        if(m.stop)return;
        let op=w&127,rd=shr(w,7)&31,f=shr(w,12)&7,h=shr(w,25);
        let a=m.x[shr(w,15)&31],b=m.x[shr(w,20)&31],imm=sext(shr(w,20),12);
        let next=word(m.pc+4),v=0;
        if(op==55)v=word(w&0xfffff000);
        else if(op==23)v=word(m.pc+(w&0xfffff000));
        else if(op==111){
            let j=sext((shr(w,31)<<20)|(w&0xff000)|((shr(w,20)&1)<<11)|((shr(w,21)&1023)<<1),21);
            v=next;next=word(m.pc+j);
        }else if(op==103 && f==0){
            v=next;next=word((a+imm)&0xfffffffe);
        }else if(op==99){
            let off=sext((shr(w,31)<<12)|((rd&1)<<11)|((h&63)<<5)|(rd&30),13);
            if(f==2||f==3){m.stop=3;return;}
            if((f==0&&a==b)||(f==1&&a!=b)||(f==4&&signed32(a)<signed32(b))||
               (f==5&&signed32(a)>=signed32(b))||(f==6&&a<b)||(f==7&&a>=b))next=word(m.pc+off);
            rd=0;
        }else if(op==3||op==35){
            if(f==3||f>5||(op==35&&f>2)){m.stop=3;return;}
            let size=1<<(f&3);
            let addr=word(a+(op==3?imm:sext((h<<5)|rd,12)));
            if(addr&(size-1)){m.stop=4;return;}
            if(op==35){store(addr,size,b);rd=0;}
            else{
                v=load(addr,size);
                if(f<2)v=sext(v,size*8);
            }
            if(m.stop)return;
        }else if(op==19||op==51){
            if(op==19)b=imm;
            let sh=b&31;
            if(op==51&&h==1)v=f<4?product(a,b,f):divide(a,b,f);
            else{
                if((op==51||f==1||f==5)&&h!=0&&!(h==32&&(f==5||(op==51&&f==0)))){
                    m.stop=3;return;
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
        else if(w==0x00100073){m.stop=1;return;}
        else if(w==0x00000073){m.stop=2;return;}
        else{m.stop=3;return;}
        if(next&3){m.stop=4;return;}
        if(rd)m.x[rd]=word(v);
        m.pc=next;m.count=word(m.count+1);
        }

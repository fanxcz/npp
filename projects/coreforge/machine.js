'use strict';
const IO=0x10000000;
class Machine {
  constructor(kib=256){
    this.ram=new Uint8Array(kib*1024);
    this.view=new DataView(this.ram.buffer);
    this.x=new Uint32Array(32);
    this.psram=new DataView(new ArrayBuffer(2*1024*1024));
    this.flash=new Uint8Array(4*1024*1024).fill(255);
    this.eeprom=new Uint8Array(256).fill(255);
    this.adc=2048;this.input=0;this.uartIn=[];this.hid=[];
    this.reset();
  }
  reset(){
    this.ram.fill(0);this.x.fill(0);this.x[2]=this.ram.length;
    this.count=this.stop=this.pc=this.us=this.mask=this.irq=this.rising=this.watchdog=0;
    new Uint8Array(this.psram.buffer).fill(0);
    this.spi=0;this.i2c=0;
    this.uart='';this.trace=[];this.uartIn.length=0;this.hid.length=0;
  }
  boot(bytes){
    if(!bytes.length||bytes.length>8388608)throw Error('Размер образа вне диапазона');
    const d=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
    const u=i=>d.getUint32(i,true),h=i=>d.getUint16(i,true);
    const segments=[];
    let entry=0;
    if(bytes.length>=4&&u(0)===0x464c457f){
      if(bytes.length<52||bytes[4]!==1||bytes[5]!==1||h(16)!==2||h(18)!==243||
         h(42)!==32||h(44)>128||(u(36)&1))throw Error('Нужен ELF32 RISC-V без RVC');
      entry=u(24);
      for(let i=0;i<h(44);i++){
        const p=u(28)+i*32;
        if(p+32>bytes.length)throw Error('ELF: заголовок повреждён');
        if(u(p)!==1)continue;
        const off=u(p+4),addr=u(p+8),len=u(p+16),size=u(p+20);
        if(len>size||off+len>bytes.length||addr+size>this.ram.length)throw Error('ELF: сегмент вне памяти');
        segments.push({off,addr,len,size});
      }
      if(entry%4||!segments.some(s=>entry>=s.addr&&entry+4<=s.addr+s.len))throw Error('ELF: неверная точка входа');
    }else{
      if(bytes[0]===0xe9)throw Error('Образ ESP требует отдельного загрузчика и модели SoC');
      if(bytes.length%4||bytes.length>this.ram.length)throw Error('BIN: нужны слова RV32IM в пределах RAM');
      segments.push({off:0,addr:0,len:bytes.length});
    }
    this.reset();
    for(const s of segments)this.ram.set(bytes.subarray(s.off,s.off+s.len),s.addr);
    this.pc=entry;
    this.flash.fill(255);
    this.flash.set(bytes.subarray(0,this.flash.length));
  }
  load(a,n){
    if(a+n<=this.ram.length)return this.view['getUint'+n*8](a,true);
    if(a>=0x20000000&&a+n<=0x20200000)return this.psram['getUint'+n*8](a-0x20000000,true);
    if(a>=0x30000000&&a+n<=0x30400000)return new DataView(this.flash.buffer)['getUint'+n*8](a-0x30000000,true);
    switch(a-IO){
      case 36:return this.spi;
      case 40:return this.i2c;
      case 0:return this.uartIn.shift()??0;
      case 4:return this.mask;
      case 8:return this.input;
      case 12:return word(this.us);
      case 16:return this.adc;
      case 20:return this.hid.shift()??0;
      case 24:return this.hid.length;
      case 28:{const r=this.irq;this.irq=0;return r}
    }
    this.stop=5;return 0;
  }
  store(a,n,v){
    if(a+n<=this.ram.length){this.view['setUint'+n*8](a,v,true);return}
    if(a>=0x20000000&&a+n<=0x20200000){this.psram['setUint'+n*8](a-0x20000000,v,true);return}
    switch(a-IO){
      case 36:{
        // A single SPI transaction: command byte and a 24-bit address.
        const cmd=v>>>24,offset=v&0xffffff;
        this.spi=cmd===0x9f?0xef4016:cmd===3?(this.flash[offset]??255):0xffffffff;
        return;
      }
      case 40:{
        // I2C register transaction: direction, 7-bit device, offset, byte.
        const id=(v>>>16)&127,index=(v>>>8)&255;
        if(id!==0x50){this.i2c=0xffffffff;return}
        if(v>>>31)this.eeprom[index]=v&255;
        this.i2c=this.eeprom[index];return;
      }
      case 0:this.uart=(this.uart+String.fromCharCode(v&255)).slice(-4096);return;
      case 4:{
        const changed=v^this.mask;
        this.irq=word(this.irq|(changed&v&this.rising));
        for(let pin=0;pin<32;pin++)if(changed&(1<<pin)){
          if(this.trace.length>=9999)this.trace.splice(0,1000);
          this.trace.push({event:'gpio_write',pin,value:(v>>>pin)&1,us:this.us});
        }
        this.mask=v;return;
      }
      case 12:this.us=Math.min(3600000000,this.us+v*1000);return;
      case 28:this.rising=v;return;
      case 32:this.watchdog=v;return;
      default:this.stop=5;
    }
  }
  tick(){if(!this.stop){step(this);this.us=Math.min(3600000000,this.us+1)}}
  log(){return [...this.trace,{event:'end',us:this.us}].map(r=>JSON.stringify(r)).join('\n')+'\n'}
}
function compile(source){
  // Deliberately small, strict N++ lab profile. No host eval.
  const words=[],lines=[],vars=new Map(),loops=[];
  const fail=(line,why)=>{throw Error('Строка '+line+': '+why)};
  let line=0,opened=false,closed=false;
  function emit(w){words.push(word(w));lines.push(line)}
  function li(rd,v){
    const upper=word(v+2048)&0xfffff000;
    emit(upper|(rd<<7)|55);
    emit(((v&4095)<<20)|(rd<<15)|(rd<<7)|19);
  }
  function sw(rs,off){emit((off>>5)<<25|rs<<20|5<<15|2<<12|(off&31)<<7|35)}
  function lw(rd,off){emit(off<<20|5<<15|2<<12|rd<<7|3)}
  function pin(n){if(n>31)fail(line,'GPIO 0–31');return word(1<<n)}
  for(const raw of source.split('\n')){
    line++;
    const s=raw.replace(/\/\/.*$/,'').trim().replace(/;$/,'');
    if(!s)continue;
    if(!opened&&/^import std\.(embedded|gpio|tasks|interrupts|watchdog|uart)$/.test(s))continue;
    if(!opened&&/^fn run\(\)\s*\{$/.test(s)){opened=true;emit(IO|5<<7|55);continue}
    if(!opened||closed)fail(line,'ожидается fn run()');
    let m;
    if(s==='}'){
      if(!loops.length){closed=true;emit(0x00100073);continue}
      const {start}=loops.pop();
      const delta=(start-words.length)*4;
      if(delta< -4096)fail(line,'слишком большой цикл');
      emit(((delta>>12)&1)<<31|((delta>>5)&63)<<25|((delta>>1)&15)<<8|((delta>>11)&1)<<7|99);
      const exit=(words.length-start-1)*4;
      words[start+1]=word(((exit>>1)&1023)<<21|((exit>>11)&1)<<20|111);
      continue;
    }
    if((m=s.match(/^let mut (\w+):\s*u(?:32|64)\s*=\s*(\d+)$/))){
      if(vars.size>=16||vars.has(m[1])||+m[2]>2147483647)fail(line,'переменная вне профиля');
      vars.set(m[1],10+vars.size);li(vars.get(m[1]),+m[2]);continue;
    }
    if((m=s.match(/^while (\w+)\s*<\s*(\d+)\s*\{$/))){
      if(!vars.has(m[1])||+m[2]>2147483647)fail(line,'проверьте счётчик');
      const reg=vars.get(m[1]);
      if(loops.length)fail(line,"вложенные циклы вне профиля");
      li(8,+m[2]);
      loops.push({start:words.length,reg});
      emit(8<<20|reg<<15|4<<12|8<<7|99);
      emit(0);continue;
    }
    if((m=s.match(/^(\w+)\s*=\s*\1\s*\+\s*(\d+)$/))){
      const r=vars.get(m[1]);if(!r||+m[2]>2047)fail(line,'проверьте приращение');
      emit(+m[2]<<20|r<<15|r<<7|19);continue;
    }
    if((m=s.match(/^gpio_output\((\d+)\)$/))){pin(+m[1]);continue}
    if((m=s.match(/^gpio_write\((\d+),\s*(true|false)\)$/))){
      const mask=pin(+m[1]),on=m[2]==='true';li(6,on?mask:~mask);lw(7,4);
      emit(6<<20|7<<15|(on?6:7)<<12|7<<7|51);sw(7,4);continue;
    }
    if((m=s.match(/^tasks_sleep\((\d+)\)$/))){
      if(+m[1]>3600000)fail(line,'слишком большая задержка');
      li(6,+m[1]);sw(6,12);continue;
    }
    if((m=s.match(/^uart_write\("(.*)"\)$/))){
      for(const b of new TextEncoder().encode(JSON.parse('"'+m[1]+'"'))){li(6,b);sw(6,0)}
      continue;
    }
    if((m=s.match(/^interrupts_(attach_rising|detach|take)\((\d+)\)$/))){
      const mask=pin(+m[2]);
      if(m[1]==='take')lw(9,28);else{li(6,m[1]==='detach'?0:mask);sw(6,28)}
      continue;
    }
    if((m=s.match(/^watchdog_(subscribe|feed|unsubscribe)\(\)$/))){
      li(6,m[1]==='unsubscribe'?0:m[1]==='subscribe'?1:2);sw(6,32);continue;
    }
    fail(line,'команда вне учебного профиля N++');
  }
  if(!closed||loops.length||words.length>65536)fail(line,'проверьте скобки и размер программы');
  const bytes=new Uint8Array(words.length*4),d=new DataView(bytes.buffer);
  words.forEach((v,i)=>d.setUint32(i*4,v,true));
  return {bytes,lines};
}

// Poll the byte count, then consume a V6 packet and show its opcode on GPIO.
function hidDemo(){
  const code=[0x100002b7,0x0182a303,0x02030463,0x0142a303,0x0142a383,0x0072a223];
  for(let i=0;i<6;i++)code.push(0x0142a303);
  code.push(0x06400313,0x0062a623,0xfc0006e3,0x00100073);
  // Branch to EBREAK when the queue is empty, otherwise loop back to the poll.
  function branch(i,target,rs){
    const d=(target-i)*4;
    code[i]=word(((d>>12)&1)<<31|((d>>5)&63)<<25|rs<<15|((d>>1)&15)<<8|((d>>11)&1)<<7|99);
  }
  branch(2,15,6);branch(14,1,0);
  const bytes=new Uint8Array(code.length*4),d=new DataView(bytes.buffer);
  code.forEach((v,i)=>d.setUint32(i*4,v,true));
  return {bytes};
}

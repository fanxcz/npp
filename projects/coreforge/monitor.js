'use strict';
// Small RV32I guest monitor. Each console command is decoded by the guest CPU.
function monitorImage(){
  const words=[0x100002b7],labels=new Map(),fix=[];
  const mark=name=>labels.set(name,words.length);
  const li=(rd,n)=>words.push((n&4095)<<20|rd<<7|19);
  const sw=(rs,offset)=>words.push(rs<<20|5<<15|2<<12|offset<<7|35);
  const lw=(rd,offset)=>words.push(offset<<20|5<<15|2<<12|rd<<7|3);
  function output(s){for(const c of s){li(7,c.charCodeAt(0));sw(7,0)}}
  function jump(label,a=0,b=0){
    fix.push({i:words.length,label,a,b});words.push(0);
  }
  output('CF-32 ROM 1.0\n1 LED on / 0 off / i input / q halt\n> ');
  mark('wait');lw(6,0);jump('wait',6,0);
  for(const [ch,target] of [['1','high'],['0','low'],['i','input'],['q','exit'],['\n','wait'],['\r','wait']]){
    li(7,ch.charCodeAt(0));jump(target,6,7);
  }
  output('?\n> ');jump('wait');
  mark('high');words.push(0x000043b7);sw(7,4);output('IO14 HIGH\n> ');jump('wait');
  mark('low');sw(0,4);output('IO14 LOW\n> ');jump('wait');
  mark('input');lw(7,8);jump('zero',7,0);output('1\n> ');jump('wait');
  mark('zero');output('0\n> ');jump('wait');
  mark('exit');output('HALT\n');words.push(0x00100073);
  for(const {i,label,a,b} of fix){
    const d=(labels.get(label)-i)*4;
    if(!Number.isInteger(d)||d< -4096||d>4094)throw Error('Monitor branch');
    words[i]=((d>>12)&1)<<31|((d>>5)&63)<<25|b<<20|a<<15|((d>>1)&15)<<8|((d>>11)&1)<<7|99;
  }
  const bytes=new Uint8Array(words.length*4),d=new DataView(bytes.buffer);
  words.forEach((v,i)=>d.setUint32(i*4,v,true));
  return {bytes};
}

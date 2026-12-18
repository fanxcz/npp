'use strict';
// WebAssembly backend for the instruction forms emitted by compile().
// Branches follow the fixed structured loop layout, never arbitrary host code.
function wasmLab(result){
  const u=n=>{
    const out=[];n>>>=0;
    do{const b=n&127;n>>>=7;out.push(b|(n?128:0))}while(n);
    return out;
  };
  function signed(n){
    n|=0;const out=[];
    while(true){
      const b=n&127;n>>=7;
      const end=(n===0&&!(b&64))||(n===-1&&(b&64));
      out.push(b|(end?0:128));if(end)return out;
    }
  }
  const name=s=>[...u(s.length),...new TextEncoder().encode(s)];
  const section=(id,data)=>[id,...u(data.length),...data];
  const i32=127;
  const types=[3,96,1,i32,1,i32,96,2,i32,i32,0,96,1,i32,0];
  const imports=[2,...name('cf32'),...name('read'),0,0,...name('cf32'),...name('write'),0,1];
  const code=[1,32,i32];
  const get=r=>[32,r+1],set=r=>[33,r+1],val=v=>[65,...signed(v)];
  const d=new DataView(result.bytes.buffer,result.bytes.byteOffset,result.bytes.byteLength);
  let loop=false;
  for(let i=0;i<d.byteLength;i+=4){
    const w=d.getUint32(i,true),op=w&127,rd=(w>>>7)&31,rs=(w>>>15)&31,rt=(w>>>20)&31,f=(w>>>12)&7;
    // Return before the next instruction if the caller's fuel runs out.
    code.push(32,0,69,4,64,15,11,32,0,65,1,107,33,0);
    if(w===0x100073){code.push(15);continue}
    if(op===55)code.push(...val(w&0xfffff000),...set(rd));
    else if(op===19&&f===0)code.push(...get(rs),...val(w>>20),106,...set(rd));
    else if(op===51&&(f===6||f===7))code.push(...get(rs),...get(rt),f===6?114:113,...set(rd));
    else if(op===3&&f===2)code.push(...get(rs),...val(w>>20),106,16,0,...set(rd));
    else if(op===35&&f===2)code.push(...get(rs),...val((w>>25)*32+rd),106,...get(rt),16,1);
    else if(op===99&&f===4&&!loop){
      if(i+4>=d.byteLength||(d.getUint32(i+4,true)&127)!==111)throw Error('WASM: loop');
      code.push(2,64,3,64,...get(rs),...get(rt),78,13,1);
      loop=true;i+=4;
    }else if(op===99&&f===0&&loop){
      code.push(12,0,11,11);loop=false;
    }else throw Error('WASM: команда вне профиля');
    if(code.length>1800000)throw Error('WASM: ограничение размера');
  }
  code.push(11);
  const bytes=new Uint8Array([0,97,115,109,1,0,0,0,...section(1,types),...section(2,imports),
    ...section(3,[1,2]),...section(7,[1,...name('run'),0,2]),...section(10,[1,...u(code.length),...code])]);
  if(!WebAssembly.validate(bytes))throw Error('WASM: неверный модуль');
  return bytes;
}

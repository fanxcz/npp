'use strict';
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const cp=require('node:child_process');
vm.runInThisContext(fs.readFileSync('cpu.js','utf8')+fs.readFileSync('machine.js','utf8'));
const demo=compile(fs.readFileSync('blink.npp','utf8'));
function run(bytes){
  const m=new Machine();m.boot(bytes);
  for(let i=0;i<10000&&!m.stop;i++)m.tick();
  return m;
}
function compare(bytes){
  const m=run(bytes);
  assert(m.stop);
  const out=cp.spawnSync(process.platform==='win32'?'CoreForge.exe':'./coreforge',[],{input:bytes});
  if(out.error)throw out.error;
  const rows=out.stdout.toString().trim().split('\n').map(s=>JSON.parse(s));
  const last=rows.pop();
  assert.equal(last.stop,m.stop);
  assert.equal(last.pc,m.pc);
  assert.equal(last.steps,m.count);
  assert.deepEqual(last.registers,[...m.x]);
  assert.deepEqual(rows.filter(e=>e.event==='gpio_write'),m.trace);
  return m;
}
assert.deepEqual(compare(demo.bytes).trace.map(e=>e.value),[1,0,1,0]);
const bin=words=>new Uint8Array(new Uint32Array(words).buffer);
for(let f=0;f<8;f++){
  const sequence=[];
  for(const a of [0,1,-1,25,-36,-2048])for(const b of [0,1,-1,200,-10]){
    sequence.push((a<<20)|0x93,(b<<20)|0x113,0x022081b3|(f<<12),0x00320233);
  }
  compare(bin([...sequence,0x100073]));
}
assert.equal(compare(bin([0x800000b7,0xfff00113,0x0220c1b3,0x100073])).x[3],0x80000000);
assert.equal(compare(bin([0xfff00093,0x04102023,0x04004103,0x00100073])).x[2],255);
assert.equal(compare(bin([0xffffffff])).stop,3);
assert.equal(compare(bin([0x00102103])).stop,4);
assert.equal(compare(bin([0x400000b7,0x0000a103])).stop,5);
assert.equal(compare(bin([0x00000073])).stop,2);
assert.throws(()=>compile('fn run() {\nunsupported()\n}'));
assert.throws(()=>run(new Uint8Array([0xe9,0,0,0])));
const elf=new Uint8Array(84+demo.bytes.length),d=new DataView(elf.buffer);
elf.set([127,69,76,70,1,1,1]);elf.set(demo.bytes,84);
for(const [i,n] of [[16,2],[18,243],[40,52],[42,32],[44,1]])d.setUint16(i,n,true);
for(const [i,n] of [[20,1],[24,128],[28,52],[52,1],[56,84],[60,128],[68,demo.bytes.length],[72,demo.bytes.length]])d.setUint32(i,n,true);
assert.equal(run(elf).trace.length,4);fs.writeFileSync('blink.elf',elf);
d.setUint32(60,0xffffffff,true);assert.throws(()=>run(elf));
console.log('PASS: shared C++ and JS decoder, traps, M arithmetic, ELF and N++ GPIO demo');
const hid=new Machine();hid.boot(hidDemo().bytes);hid.hid=[6,3,0,80,0,0,0,0,6,5,1,0,0,0,0,0];
for(let i=0;i<100&&!hid.stop;i++)hid.tick();
assert.equal(hid.mask,5);assert.equal(hid.stop,1);assert.equal(hid.hid.length,0);
vm.runInThisContext(fs.readFileSync('wasm.js','utf8'));
const wasm=wasmLab(demo);
const board=new Machine();
const imports={cf32:{read:a=>board.load(a>>>0,4),write:(a,v)=>board.store(a>>>0,4,v>>>0)}};
new WebAssembly.Instance(new WebAssembly.Module(wasm),imports).exports.run(10000);
assert.deepEqual(board.trace.map(t=>[t.pin,t.value]),[[4,1],[4,0],[4,1],[4,0]]);
assert.equal(board.us,400000);
fs.writeFileSync('blink.wasm',wasm);
console.log('PASS: WebAssembly N++ lab profile');
vm.runInThisContext(fs.readFileSync('monitor.js','utf8'));
const monitor=new Machine();monitor.boot(monitorImage().bytes);
monitor.uartIn=[...Buffer.from('1i0q')];
for(let i=0;i<1000&&!monitor.stop;i++)monitor.tick();
assert.equal(monitor.stop,1);assert.equal(monitor.mask,0);
assert.deepEqual(monitor.trace.map(e=>e.value),[1,0]);
assert.match(monitor.uart,/IO14 HIGH/);assert.match(monitor.uart,/HALT/);
console.log('PASS: UART guest monitor');
const peripherals=new Machine();
peripherals.boot(demo.bytes);
peripherals.store(0x201ffffc,4,0xdeadbeef);
assert.equal(peripherals.load(0x201ffffc,4),0xdeadbeef);
peripherals.store(IO+36,4,0x03000000);
assert.equal(peripherals.load(IO+36,4),demo.bytes[0]);
peripherals.store(IO+40,4,0x8050037e);
peripherals.store(IO+40,4,0x00500300);
assert.equal(peripherals.load(IO+40,4),126);
peripherals.store(IO+40,4,0x00450300);
assert.equal(peripherals.load(IO+40,4),0xffffffff);
console.log('PASS: PSRAM, SPI flash read, I2C EEPROM and missing-device response');

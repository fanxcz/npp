'use strict';
const examples=[`import std.gpio
import std.tasks

fn run() {
    gpio_output(14)
    let mut i: u32 = 0
    while i < 6 {
        gpio_write(14, true)
        tasks_sleep(250)
        gpio_write(14, false)
        tasks_sleep(250)
        i = i + 1
    }
}`,`import std.uart

fn run() {
    uart_write("Hello from CoreForge!\\n")
}`,`import std.gpio
fn run() {
    let mut i: u32 = 0
    while i < 10 {
        gpio_write(4, true)
        tasks_sleep(30)
        gpio_write(4, false)
        tasks_sleep(70)
        i = i + 1
    }
}`];
let m,program,running=false,deadline=0,skip=-1,previous=[],dirty=false;
const breaks=new Set(),hex=n=>word(n).toString(16).padStart(8,'0');
const message=s=>$('state').textContent=s;
const stops=['Пауза','EBREAK · завершено','ECALL · завершено','Недопустимая инструкция','Выравнивание','Адрес вне памяти'];
function halt(){running=false;$('run').textContent='▶ Пуск'}
function safe(fn){return async()=>{try{await fn()}catch(e){halt();message(e.message)}}}
function boot(p,clear=true){
  const next=new Machine(+$('ram').value);
  next.boot(p.bytes);halt();m=next;program=p;
  if(clear)breaks.clear();
  previous=[];skip=-1;inputs();$('addr').value='0';draw();message('Готово · '+p.bytes.length+' Б');
}
function inputs(){
  m.adc=+$('adc').value;m.input=Number($('input').checked);
  $('reading').value=m.adc;
}
function mnemonic(w){
  const op=w&127,f=w>>>12&7;
  if(op===51&&w>>>25===1)return ['mul','mulh','mulhsu','mulhu','div','divu','rem','remu'][f];
  if(op===51||op===19){
    const base=['add','sll','slt','sltu','xor','srl','or','and'];
    if(w>>>25===32){base[5]='sra';if(op===51)base[0]='sub'}
    return base[f]+(op===19?'i':'');
  }
  return ({3:['lb','lh','lw','?','lbu','lhu'][f],35:['sb','sh','sw'][f],55:'lui',23:'auipc',99:['beq','bne','?','?','blt','bge','bltu','bgeu'][f],103:'jalr',111:'jal',15:'fence',115:w===0x100073?'ebreak':'ecall'})[op]||'—';
}
function draw(){
  $('metrics').textContent='PC '+hex(m.pc)+'   /   '+m.count+' instr   /   '+(m.us/1000).toFixed(3)+' ms';
  $('pins').replaceChildren();$('regs').replaceChildren();
  m.x.forEach((v,i)=>{
    const reg=document.createElement('span');reg.textContent='x'+i+' '+hex(v);
    if(previous.length&&v!==previous[i])reg.className='changed';
    $('regs').append(reg);
    const pin=document.createElement('span');pin.textContent=i;
    if((m.mask>>>i)&1)pin.className='lit';
    $('pins').append(pin);
  });
  previous=Array.from(m.x);
  $('led').classList.toggle('on',!!m.mask);
  $('serial').textContent=new TextDecoder().decode(Uint8Array.from(m.uart,c=>c.charCodeAt(0)))||'RX '+m.uartIn.length+' Б · HID '+m.hid.length+' Б';
  $('serial').scrollTop=$('serial').scrollHeight;
  $('events').textContent=['BOOT  CF-32  /  '+m.ram.length/1024+' KiB',...m.trace.slice(-5).map(e=>e.us+' µs   IO'+e.pin+' → '+e.value)].join('\n');
  $('events').scrollTop=$('events').scrollHeight;
  $('code').replaceChildren();
  const first=Math.max(0,m.pc-16);
  for(let a=first;a<Math.min(first+64,m.ram.length);a+=4){
    const line=document.createElement('div'),w=m.view.getUint32(a,true);
    line.textContent=(breaks.has(a)?'● ':'  ')+hex(a)+'  '+hex(w)+'  '+mnemonic(w).padEnd(7)+(program.lines?.[a/4]?'L'+program.lines[a/4]:'');
    if(a===m.pc)line.classList.add('here');
    if(breaks.has(a))line.classList.add('brk');
    line.onclick=()=>{if(breaks.has(a))breaks.delete(a);else breaks.add(a);draw()};
    $('code').append(line);
  }
  memory();
}
function memory(){
  const start=parseInt($('addr').value,16);
  const base=Number($('region').value);
  const data=base===0?m.ram:base===0x20000000?new Uint8Array(m.psram.buffer):m.flash;
  const rows=[];
  if(start>=0&&start<data.length)for(let a=start;a<Math.min(start+128,data.length);a+=16)
    rows.push(hex(base+a)+'  '+Array.from(data.slice(a,a+16),v=>hex(v).slice(-2)).join(' '));
  $('mem').textContent=rows.join('\n')||'Адрес вне RAM';
}
function frame(now){
  if(!running)return;
  if(now>=deadline){
    for(let i=0;i<1000&&!m.stop;i++){
      if(breaks.has(m.pc)&&skip!==m.pc){skip=m.pc;halt();message('Останов · '+hex(m.pc));break}
      skip=-1;
      const t=m.us;m.tick();
      if(m.us>t+1){deadline=now+Math.min(1000,(m.us-t)/1000);break}
    }
    draw();
    if(m.stop){halt();message(stops[m.stop])}
  }
  if(running)requestAnimationFrame(frame);
}
function download(name,content){
  const a=document.createElement('a');a.href=URL.createObjectURL(new Blob([content]));
  a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
}
function build(){boot(compile($('source').value));dirty=false}
$('build').onclick=safe(build);
$('example').onchange=safe(()=>{$('source').value=examples[$('example').selectedIndex];build()});
$('source').oninput=()=>{halt();dirty=true;message('Исходник изменён')};
$('run').onclick=safe(()=>{
  if(running){halt();message('Пауза');return}
  if(dirty)build();else if(m.stop)boot(program,false);
  running=true;deadline=0;$('run').textContent='Ⅱ Пауза';message('Выполнение');requestAnimationFrame(frame);
});
$('step').onclick=safe(()=>{halt();if(dirty)build();skip=-1;m.tick();draw();message(stops[m.stop])});
$('reset').onclick=safe(()=>boot(program,false));
$('ram').onchange=safe(()=>{try{boot(program,false)}catch(e){$('ram').value=m.ram.length/1024;throw e}});
$('adc').oninput=$('input').onchange=inputs;
$('region').onchange=()=>{$('addr').value='0';memory()};
$('addr').oninput=memory;
$('stack').onclick=()=>{$('region').value='0';$('addr').value=hex(Math.max(0,m.x[2]-128));memory()};
$('inspect').onclick=()=>{$('viewer').showModal();showMesh('cf32')};
$('bin').onclick=safe(()=>{if(dirty)build();download(program.elf?'cf32.elf':'cf32.bin',program.bytes)});
$('trace').onclick=()=>download('cf32.ndjson',m.log());
$('send').onclick=()=>{m.uartIn.push(...new TextEncoder().encode($('tx').value.slice(0,512)+'\n'));$('tx').value='';draw()};
$('file').onclick=()=>$('upload').click();
$('hid').onclick=()=>$('packets').click();
$('packets').onchange=safe(async()=>{
  const f=$('packets').files[0];$('packets').value='';if(!f)return;
  if(f.size>4096)throw Error('Максимум 4096 Б');
  const data=JSON.parse(await f.text());
  if(!Array.isArray(data)||!data.length||data.length>64||data.some(s=>typeof s!=='string'||!/^060[1-6][0-9a-f]{12}$/i.test(s)))throw Error('Неверный формат Pult V6');
  m.hid=data.flatMap(s=>s.match(/../g).map(v=>parseInt(v,16)));draw();message('Пакетов: '+data.length);
});
function binary(bytes){
  boot({bytes,elf:bytes[0]===127&&bytes[1]===69});dirty=false;
  $('source').value='';$('source').placeholder='Загружен машинный образ';
}
$('upload').onchange=safe(async()=>{
  const f=$('upload').files[0];$('upload').value='';if(!f)return;
  if(f.size>8388608)throw Error('Образ больше 8 МиБ');
  if(/\.npp$/i.test(f.name)){
    if(f.size>65536)throw Error('Исходник больше 64 КиБ');
    $('source').value=await f.text();dirty=true;build();
  }else binary(new Uint8Array(await f.arrayBuffer()));
});
$('save').onclick=safe(()=>{
  if(dirty)build();let s='';
  if(program.bytes.length>1048576)throw Error('Flash: до 1 МиБ');
  for(const b of program.bytes)s+=String.fromCharCode(b);
  localStorage.setItem('cf32.flash',btoa(s));message('Flash · сохранено');
});
$('restore').onclick=safe(()=>{
  const s=localStorage.getItem('cf32.flash');if(!s)throw Error('Flash пуста');
  binary(Uint8Array.from(atob(s),c=>c.charCodeAt(0)));
});
$('example').onchange();
$('demoHid').onclick=()=>{
  boot(hidDemo());dirty=false;$('source').value='';
  $('source').placeholder='RV32IM · чтение пакетов Pult через 0x10000014';
  m.hid=[6,3,0,80,0,0,0,0,6,5,1,0,0,0,0,0,6,4,0,0,0,0,0,0];
  draw();message('Демо HID · загрузите JSON или нажмите Пуск');
};
if(window.parent!==window&&location.protocol!=='file:'){
  $('toLab').hidden=false;
  $('toLab').onclick=()=>{
    if(!m.trace.length){message('Нет событий GPIO');return}
    parent.postMessage({type:'coreforge-gpio',trace:m.log()},location.origin);
  };
}
if(location.protocol==='file:')$('bundle').hidden=true;
$('wasm').onclick=safe(()=>{
  const wasm=wasmLab(compile($('source').value));
  download('cf32.wasm',wasm);message('WebAssembly · '+wasm.length+' Б');
});
$('rom').onclick=()=>{
  binary(monitorImage().bytes);
  $('source').placeholder='ROM · UART\n1 — включить GPIO 14\n0 — выключить\ni — прочитать вход 0\nq — остановить';
  $('run').click();$('tx').focus();
};
$('tx').onkeydown=e=>{if(e.key==='Enter')$('send').click()};
$('snippet').onchange=()=>{
  const text=$('snippet').value,src=$('source');
  if(!text)return;
  src.setRangeText(text+'\n    ',src.selectionStart,src.selectionEnd,'end');
  src.oninput();src.focus();$('snippet').selectedIndex=0;
};

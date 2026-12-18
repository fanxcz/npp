'use strict';
// Time in microseconds for HAL logs, ordinal packet positions for HID.
function decode(text){
  if(text.length>2000000)throw Error('Максимум 2 МБ');
  const channels=new Map();
  let end=0;
  const hid=text.trimStart().startsWith('[');
  if(hid){
    const packets=JSON.parse(text);
    if(!Array.isArray(packets)||!packets.length||packets.length>64)throw Error('Нужно 1–64 пакета');
    packets.forEach((s,i)=>{
      if(typeof s!=='string'||!/^060[1-6][0-9a-f]{12}$/i.test(s))throw Error('Неверный пакет V6');
      ['Операция','Байт 2','Байт 3','Байт 4','Байт 5','Байт 6','Байт 7'].forEach((key,j)=>{
        if(!channels.has(key))channels.set(key,[]);
        channels.get(key).push([i,parseInt(s.slice(j*2+2,j*2+4),16)]);
      });
    });
    end=packets.length;
  }else{
    const rows=text.trim().split(/\r?\n/);
    if(rows.length>10000)throw Error('Максимум 10 000 событий');
    for(const row of rows){
      const e=JSON.parse(row);
      if(!e||!Number.isSafeInteger(e.us)||e.us<end||e.us>3600000000)throw Error('Проверьте время событий');
      end=e.us;
      if(!['gpio_read','gpio_write'].includes(e.event))continue;
      if(!Number.isInteger(e.pin)||e.pin<0||e.pin>54||![0,1].includes(e.value))throw Error('Проверьте GPIO');
      const name='GPIO '+e.pin;
      if(!channels.has(name))channels.set(name,[]);
      channels.get(name).push([end,e.value]);
    }
    if(!channels.size)throw Error('Нет GPIO');
    end=Math.max(1,end);
  }
  return {channels,end,hid};
}
function generate(hz,duty){
  const period=1000000/hz;
  const channels=new Map([['PWM',[]],['DIV 2',[]]]);
  for(let i=0;i<16;i++){
    channels.get('PWM').push([i*period,1],[(i+duty/100)*period,0]);
    channels.get('DIV 2').push([i*period,i%2]);
  }
  return {channels,end:period*16,hid:false};
}
function measure(rows){
  let first,last,rises=0,prev;
  for(const [t,v] of rows){
    if(prev===0&&v===1){
      if(!rises)first=t;
      last=t;rises++;
    }
    prev=v;
  }
  return rises>1&&last>first?1e6*(rises-1)/(last-first):null;
}
if(typeof module!=='undefined')module.exports={generate,decode,measure};

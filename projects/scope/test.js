const assert=require('node:assert/strict');
const {generate,measure,decode}=require('./signal');
for(const f of [1,37,500,1000]){
  const {channels}=generate(f,35);
  for(const [k,n] of [['PWM',f],['DIV 2',f/2]])assert(Math.abs(measure(channels.get(k))-n)<1e-8);
}
const e='{"event":"gpio_write","us":3,"pin":4,"value":1}';
assert.deepEqual(decode(e).channels.get('GPIO 4'),[[3,1]]);
assert.equal(decode('["0603005000000000"]').channels.get('Байт 3')[0][1],80);
for(const s of ['[]','["wrong"]',e+'\n'+e.replace(':3',':2'),e.replace(':4',':60'),'{}'])assert.throws(()=>decode(s));
console.log('PASS: generator, divider, GPIO, HID and invalid recordings');

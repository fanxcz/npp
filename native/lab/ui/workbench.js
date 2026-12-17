// Digital module model: each signal has one driver and any number of loads.
(() => {
  const {types,pins}=labCatalog;
  const demo = [
    {kind:'button',x:32,y:200,value:0,links:{OUT:3,GND:8}},
    {kind:'led',x:792,y:200,value:0,links:{IN:12,GND:17}}
  ];
  const cooling=[
    {kind:'sensor',x:32,y:200,value:2457,links:{VCC:0,OUT:3,GND:8}},
    {kind:'motor',x:792,y:72,value:0,links:{VCC:9,IN:12,GND:17}},
    {kind:'strip',x:792,y:362,value:0,links:{VCC:9,IN:15,GND:17}}
  ];
  const undo=[],redo=[],history=[];
  let snapshot, restoring=false, measured=0;
  let modules=[], selected=null, running=true, elapsed=0, last=performance.now();
  let recording=[], manual=new Set(), drag=null, scale=1;
  const say = text => $('hint').textContent=text;
  const isSource = m => !!types[m.kind][3];
  const terminals = m => types[m.kind][2].split(' ');
  const signal = m => isSource(m)?'OUT':'IN';
  const gpio = i => /^\d+$/.test(pins[i]);
  function button(text,action){
    const b=document.createElement('button');
    b.textContent=text;
    b.onclick=action;
    return b;
  }
  function tab(bench){
    stop();
    $('analysis').hidden=bench;
    $('bench').hidden=!bench;
    $('benchTab').classList.toggle('active',bench);
    $('scopeTab').classList.toggle('active',!bench);
    resize();
  }
  $('benchTab').onclick=()=>tab(true);
  $('scopeTab').onclick=()=>tab(false);
  function resize(){
    if($('bench').hidden)return;
    scale=Math.max(.65,$('viewport').clientWidth/1040);
    $('surface').style.zoom=scale;
  }
  new ResizeObserver(resize).observe($('viewport'));
  function circuit(){
    const logic=$('logic').value;
    return {modules,logic:logic==='trace'?'follow':logic,outputs:[...manual],probe:$('probe').value};
  }
  function saveState(){
    const text=JSON.stringify(circuit());
    if(!restoring&&snapshot&&snapshot!==text){
      undo.push(snapshot);
      if(undo.length>48)undo.shift();
      redo.length=0;
    }
    snapshot=text;
    $('undo').disabled=!undo.length;$('redo').disabled=!redo.length;
    try { localStorage.setItem('npp.circuit.1',text); } catch {}
  }
  function travel(from,to){
    if(!from.length)return;
    to.push(snapshot);
    const text=from.pop();
    restoring=true;
    try{restore(text)}finally{restoring=false}
    say('Схема восстановлена');
  }
  $('undo').onclick=()=>travel(undo,redo);
  $('redo').onclick=()=>travel(redo,undo);
  function restore(text){
    const data=JSON.parse(text);
    const {modules:list,logic='follow',outputs=[],probe='14'}=Array.isArray(data)?{modules:data}:data;
    if(!['follow','manual','blink','regulate'].includes(logic)||!Array.isArray(outputs)||
       outputs.length>14||outputs.some(i=>!Number.isInteger(i)||i<0||i>=pins.length||!gpio(i))||
       !pins.some((name,i)=>gpio(i)&&name===probe))throw Error('Ошибка режима GPIO');
    if(!Array.isArray(list)||list.length>6)throw Error('Нужно от 0 до 6 модулей');
    const roles=new Map();
    for(const m of list){
      if(!m || typeof m.kind!=='string'||!Object.hasOwn(types,m.kind)||
         !Number.isFinite(m.x)||!Number.isFinite(m.y)||m.x<16||m.x>808||m.y<0||m.y>456||
         !Number.isInteger(m.value)||m.value<0||m.value>4095||
         !m.links||typeof m.links!=='object'||Array.isArray(m.links))throw Error('Ошибка модуля');
      for(const [name,i] of Object.entries(m.links)){
        if(!terminals(m).includes(name)||!Number.isInteger(i)||i<0||i>=pins.length||
           !compatible(name,i)|| (gpio(i)&&roles.has(i)&&(name==='OUT'||roles.get(i)==='OUT')))
          throw Error('Несовместимые контакты');
        roles.set(i,name);
      }
    }
    modules=list;
    manual.clear();
    outputs.forEach(i=>manual.add(i));
    $('probe').value=probe;history.length=0;
    elapsed=0;
    $('logic').value=logic;
    render();
  }
  function compatible(name,i){
    return name==='VCC'?pins[i]==='3V3':name==='GND'?pins[i]==='GND':gpio(i);
  }
  function connect(a,b){
    if(a.startsWith('p'))[a,b]=[b,a];
    if(!a.startsWith('m')||!b.startsWith('p'))return say('Соедините контакт модуля с платой.');
    const [,index,name]=a.split('-'),i=Number(b.slice(1)),m=modules[index];
    if(!compatible(name,i))return say(`Для ${name} нужен ${name==='VCC'?'3V3':name==='GND'?'GND':'GPIO'}.`);
    if(gpio(i)&&modules.some(other=>other!==m&&other.links[signal(other)]===i&&(isSource(other)||isSource(m))))
      return say('GPIO занят. Выберите другой сигнальный контакт.');
    m.links[name]=i;
    render();
    say(`${types[m.kind][0]} · ${name} → ${gpio(i)?'GPIO ':''}${pins[i]}`);
  }
  function choose(id){
    const previous=selected;
    selected=null;
    if(previous&&previous!==id)connect(previous,id);
    else if(!previous){
      selected=id;
      say('Выберите второй контакт. Esc — отмена.');
    }else say('Соединение отменено');
    wires();
  }
  function port(parent,id,label,x,y,left){
    const el=button('',e=>{if(e.detail===0)choose(id)});
    el.className='port '+(left?'left':'right');
    el.id=id;
    el.style.left=x+'px';el.style.top=y+'px';
    el.style.setProperty('--tone',tone(label));
    el.setAttribute('aria-label',label);
    const caption=document.createElement('span');
    caption.textContent=label;
    el.append(caption);
    el.onpointerdown=e=>{
      if(e.button!==0)return;
      e.preventDefault();
      drag={id,x:e.clientX,y:e.clientY};
    };
    parent.append(el);
  }
  function tone(label){
    return label==='GND'?'#aabbd0':['3V3','VCC'].includes(label)?'#ff846d':'#65e7cc';
  }
  pins.forEach((name,i)=>port($('pads'),'p'+i,name,i<9?363:677,104.8+50.8*(i%9),i<9));
  function point(id){
    const r=$(id).getBoundingClientRect(),s=$('surface').getBoundingClientRect();
    return [(r.left+r.width/2-s.left)/scale,(r.top+r.height/2-s.top)/scale];
  }
  function cable([x,y],[u,v],color,remove){
    const bend=Math.max(42,Math.abs(x-u)/2);
    const d=`M${x} ${y} C${x+(x<u?bend:-bend)} ${y} ${u+(x<u?-bend:bend)} ${v} ${u} ${v}`;
    for(const [width,stroke] of [[9,'#06101aca'],[5,color],[16,'transparent']]){
      const path=document.createElementNS('http://www.w3.org/2000/svg','path');
      for(const [k,val] of Object.entries({d,fill:'none',stroke,'stroke-width':width}))path.setAttribute(k,val);
      if(remove&&width===16){path.classList.add('hit');path.onclick=remove}
      $('cables').append(path);
    }
  }
  function wires(){
    $('cables').replaceChildren();
    document.querySelectorAll('.port').forEach(p=>{
      p.classList.toggle('selected',p.id===selected);
      p.classList.remove('connected');
    });
    modules.forEach((m,k)=>{
      for(const [name,i] of Object.entries(m.links)){
        const a=`m-${k}-${name}`,b='p'+i;
        $(a).classList.add('connected');$(b).classList.add('connected');
        cable(point(a),point(b),tone(name),()=>disconnect(m,name));
      }
    });
  }
  function disconnect(m,name){
    delete m.links[name];
    render();
    say('Провод снят');
  }
  function place(el,m){
    el.style.left=m.x+'px';el.style.top=m.y+'px';
    const left=m.x<410;
    el.querySelectorAll('.port').forEach(p=>{
      p.style.left=left?'214px':'0px';
      p.className='port '+(left?'right':'left');
    });
  }
  document.addEventListener('pointermove',e=>{
    if(!drag)return;
    const dx=(e.clientX-drag.x)/scale,dy=(e.clientY-drag.y)/scale;
    if(!drag.moved&&Math.hypot(dx,dy)<5)return;
    drag.moved=true;
    if(drag.id){
      wires();
      const r=$('surface').getBoundingClientRect();
      cable(point(drag.id),[(e.clientX-r.left)/scale,(e.clientY-r.top)/scale],'#fff');
    }else{
      drag.m.x=Math.max(16,Math.min(808,drag.ox+dx));
      drag.m.y=Math.max(0,Math.min(456,drag.oy+dy));
      place(drag.el,drag.m);
      wires();
    }
  });
  document.addEventListener('pointerup',e=>{
    if(!drag)return;
    const d=drag;drag=null;
    if(!d.id){saveState();return}
    if(!d.moved)return choose(d.id);
    const end=document.elementFromPoint(e.clientX,e.clientY)?.closest('.port');
    selected=null;
    if(end)connect(d.id,end.id);
    else say('Отпустите провод на контакте.');
    wires();
  });
  function cancel(){selected=null;drag=null;wires();say('Соединение отменено')}
  document.addEventListener('pointercancel',cancel);
  document.addEventListener('keydown',e=>{if(e.key==='Escape')cancel()});
  function render(){
    drag=null;selected=null;
    $('modules').replaceChildren();$('links').replaceChildren();
    modules.forEach((m,k)=>{
      const el=document.createElement('article');
      el.className='module';el.id='part'+k;
      el.innerHTML='<h3></h3><div class="face"></div><footer></footer>';
      const h=el.firstChild,face=h.nextSibling;
      h.textContent=types[m.kind][0]+' '+(k+1);
      h.append(button('×',()=>{modules.splice(k,1);render()}));
      h.onpointerdown=e=>{
        if(e.target===h&&e.button===0)drag={m,el,x:e.clientX,y:e.clientY,ox:m.x,oy:m.y};
      };
      if(m.kind==='button'){
        const b=button('',()=>{m.value=+!m.value;saveState();update()});
        b.className='switch';b.setAttribute('aria-label','Переключить кнопку');face.append(b);
      }else if(m.kind==='sensor'){
        face.innerHTML='<input aria-label="Сигнал ADC" type="range" min="0" max="4095">';
        face.firstChild.value=m.value;
        face.firstChild.oninput=e=>{m.value=Number(e.target.value);update()};
        face.firstChild.onchange=saveState;
      }else{
        const view=document.createElement('div');
        view.className={led:'lamp',display:'readout',relay:'relay',motor:'rotor',strip:'strip'}[m.kind];
        if(m.kind==='strip')for(let j=0;j<10;j++)view.append(document.createElement('i'));
        face.append(view);
      }
      terminals(m).forEach((name,j)=>{
        port(el,`m-${k}-${name}`,name,0,66+j*(terminals(m).length===3?37:65),false);
        const i=m.links[name];
        if(i!==undefined){
          const link=button(`${k+1}·${name} → ${gpio(i)?'IO':''}${pins[i]}  ×`,()=>disconnect(m,name));
          link.style.borderLeft='3px solid '+tone(name);
          $('links').append(link);
        }
      });
      $('modules').append(el);
      place(el,m);
    });
    if(!$('links').children.length)$('links').textContent='Нет проводов';
    $('levels').replaceChildren();
    pins.forEach((name,i)=>{
      if(!gpio(i))return;
      const b=button('',()=>{if(manual.has(i))manual.delete(i);else manual.add(i);saveState();update()});
      b.id='io'+i;
      $('levels').append(b);
    });
    resize();wires();saveState();update();
  }
  function update(){
    const logic=$('logic').value,levels=new Map();
    const complete=m=>terminals(m).every(name=>m.links[name]!==undefined);
    const sources=modules.filter(isSource);
    for(const m of sources){
      if(m.links.OUT!==undefined)levels.set(m.links.OUT,complete(m)&&m.value>=(m.kind==='sensor'?2048:1));
    }
    const high=[...levels.values()].some(Boolean);
    const power=Math.max(0,...sources.filter(m=>m.kind==='sensor'&&complete(m)).map(m=>m.value/4095));
    if(logic==='trace'&&recording.length){
      const us=(elapsed*1000)%Math.max(1000,recording.at(-1).us);
      levels.clear();
      for(const e of recording){
        if(e.us>us)break;
        if(e.event==='gpio_write'||e.event==='gpio_read')levels.set(pins.indexOf(String(e.pin)),!!e.value);
      }
    }
    pins.forEach((name,i)=>{
      if(!gpio(i))return;
      const input=sources.some(m=>m.links.OUT===i);
      if(!levels.has(i))levels.set(i,logic==='manual'?manual.has(i):logic==='blink'?elapsed%1000<500:logic==='regulate'?power:logic==='follow'&&high);
      const ratio=Number(levels.get(i));
      if(name===$('probe').value)measured=ratio;
      const b=$('io'+i);
      b.disabled=logic!=='manual'||input||!running;
      b.textContent=`${input?'IN':'IO'}${name} · ${ratio>0&&ratio<1?Math.round(ratio*100)+'%':ratio}`;
      b.classList.toggle('active',!!ratio);
    });
    modules.forEach((m,k)=>{
      const el=$('part'+k),on=complete(m)&&levels.get(m.links[signal(m)]);
      const ratio=Number(on)||0;
      el.classList.toggle('live',!!on);
      const missing=terminals(m).filter(name=>m.links[name]===undefined);
      el.querySelector('footer').textContent=missing.length?'Нет: '+missing.join(', '):
        m.kind==='sensor'?`ADC ${m.value}`:on?'HIGH · 3.3 В':'LOW · 0 В';
      if(m.kind==='button')el.querySelector('button.switch').setAttribute('aria-pressed',String(!!m.value));
      if(m.kind==='relay')el.querySelector('.relay').textContent=on?'ON':'OFF';
      if(m.kind==='display')el.querySelector('.readout').textContent=!complete(m)?'—':on?'3.30 V':'0.00 V';
      if(m.kind==='motor'){
        const rotor=el.querySelector('.rotor');
        rotor.style.animationDuration=(.25/Math.max(.05,ratio))+'s';
        rotor.style.animationPlayState=running&&ratio?'running':'paused';
      }
      if(m.kind==='strip')el.querySelectorAll('.strip i').forEach((bar,i)=>bar.classList.toggle('lit',i<Math.round(10*ratio)));
      if(complete(m)&&logic==='regulate'&&!isSource(m)){
        el.querySelector('footer').textContent=`${Math.round(ratio*100)}% · ${(ratio*3.3).toFixed(2)} В`;
        if(m.kind==='display')el.querySelector('.readout').textContent=(ratio*3.3).toFixed(2)+' V';
        if(m.kind==='led')el.querySelector('.lamp').style.opacity=.3+.7*ratio;
      }else if(m.kind==='led')el.querySelector('.lamp').style.opacity=1;
      el.querySelector('.face').firstChild.disabled=!running||logic==='trace';
    });
    $('state').textContent=running?'● Запущено':'Ⅱ Пауза';
    $('power').textContent=running?'Ⅱ Пауза':'▶ Старт';
    $('power').classList.toggle('active',running);
  }
  Object.entries(types).forEach(([kind,[title,icon]])=>{
    const b=button(title,()=>{
      const slots=[32,792].flatMap(x=>[24,224,424].map(y=>({x,y})));
      const slot=slots.find(s=>!modules.some(m=>Math.abs(s.x-m.x)<216&&Math.abs(s.y-m.y)<164));
      if(!slot||modules.length>=6)return say('Нет свободного места. Передвиньте или удалите модуль.');
      modules.push({kind,...slot,value:0,links:{}});
      render();say('OUT или IN → GPIO, GND → GND, VCC → 3V3.');
    });
    const glyph=document.createElement('i');glyph.textContent=icon;
    b.prepend(glyph);b.dataset.kind=kind;$('parts').append(b);
  });
  $('demo').onclick=()=>{running=true;restore(JSON.stringify(demo));say('Нажмите красную кнопку слева.')};
  $('cooling').onclick=()=>{
    running=true;restore(JSON.stringify({modules:cooling,logic:'regulate'}));
    say('Двигайте ползунок ADC: скорость вентилятора и шкала меняются вместе.');
  };
  pins.filter((_,i)=>gpio(i)).forEach(name=>$('probe').add(new Option('GPIO '+name,name)));
  $('probe').value='14';
  $('probe').onchange=()=>{history.length=0;saveState();update()};
  const ctx=$('wave').getContext('2d');
  setInterval(()=>{
    if(!running||$('bench').hidden)return;
    history.push(measured);if(history.length>120)history.shift();
    $('volts').textContent=(measured*3.3).toFixed(2)+' В';
    ctx.clearRect(0,0,1000,112);ctx.beginPath();
    history.forEach((v,i)=>{
      const x=995-(history.length-i-1)*8.3;
      if(i)ctx.lineTo(x,98-history[i-1]*84);
      ctx.lineTo(x,98-v*84);
    });
    ctx.strokeStyle='#6af4cc';ctx.lineWidth=3;ctx.stroke();
  },50);
  $('clear').onclick=()=>{restore('[]');say('Добавьте модули из списка.')};
  $('logic').onchange=()=>{elapsed=0;saveState();update();say($('logic').selectedOptions[0].textContent)};
  $('power').onclick=()=>{running=!running;update()};
  $('save').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(circuit(),null,2)],{type:'application/json'}));
    a.download='esp32-circuit.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  for(const [id,file] of [['load','circuitFile'],['importHal','halFile']]){
    $(id).onclick=()=>$(file).click();
    $(file).onchange=async e=>{
      try{
        const f=e.target.files[0];if(!f)return;
        if(f.size>2000000)throw Error('Файл больше 2 МБ');
        const text=await f.text();
        if(id==='load'){restore(text);say('Схема открыта');return}
        const list=parseTrace(text);
        const outputs=[...new Set(list.filter(v=>v.event==='gpio_write'&&pins.includes(String(v.pin))).map(v=>v.pin))];
        if(!outputs.length)throw Error('Нет записей gpio_write для GPIO 1–14');
        recording=list;
        $('logic').querySelector('[value=trace]').disabled=false;
        $('logic').value='trace';elapsed=0;running=true;update();
        say('Повтор журнала. Подключите IN к GPIO '+outputs.join(', '));
      }catch(err){say('Ошибка: '+err.message)}
      finally{e.target.value=''}
    };
  }
  try{
    const saved=localStorage.getItem('npp.circuit.1');
    restore(saved||JSON.stringify(demo));
    if(saved)say('Схема восстановлена. Нажмите «Пример» для демонстрации.');
  }
  catch{restore(JSON.stringify(demo))}
  setInterval(()=>{
    const now=performance.now();
    if(running&&!$('bench').hidden){
      elapsed+=now-last;
      if(['blink','trace'].includes($('logic').value))update();
    }
    last=now;
  },25);
})();

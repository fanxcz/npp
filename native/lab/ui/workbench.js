// Digital module model: each signal has one driver and any number of loads.
(() => {
  const {types}=labCatalog;
  for(const entry of Object.values(types))entry[0]=tr(entry[0]);
  for(const spec of Object.values(labBoards))spec.name=tr(spec.name);
  let board='s3',pins=labBoards[board].pins;
  const digital=kind=>['button','pir','tilt','reed','touch','ir'].includes(kind);
  const bus=name=>name==='SCL'||name==='SDA';
  const inputOnly=(name,key=board)=>labBoards[key].inputs.includes(name);
  const usable=name=>/^\d+$/.test(name);
  const firstProbe=key=>labBoards[key].pins.find(usable);
  const reading=m=>(labUnits[m.kind]|| (v=>`${Math.round(v*100)} %`))(m.value/4095);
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
  let previousLogic="follow", previousRun=true, previousTime=0;
  let recording=[], manual=new Set(), drag=null, scale=1;
  const say = text => $('hint').textContent=tr(text);
  const isSource = m => !!types[m.kind][3];
  const terminals = m => types[m.kind][2].split(' ');
  const signal = m => isSource(m)?'OUT':'IN';
  const gpio = i => /^\d+$/.test(pins[i]);
  function button(text,action){
    const b=document.createElement('button');
    b.textContent=tr(text);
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
    const selected=$('logic').value;
    const logic=selected==='s3live'?previousLogic:selected;
    return {board,modules,logic:logic==='trace'?'follow':logic,outputs:[...manual],probe:$('probe').value};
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
    const {board:key='esp32s3',modules:list,logic='follow',outputs=[],probe}=Array.isArray(data)?{modules:data}:data;
    if(typeof key!=='string'||!Object.hasOwn(labBoards,key))throw Error(tr('Неизвестная плата'));
    const pads=labBoards[key].pins;
    const target=probe??(pads.includes('14')?'14':firstProbe(key));
    if(!['follow','manual','blink','regulate'].includes(logic)||!Array.isArray(outputs)||
       outputs.length>pads.length||outputs.some(i=>!Number.isInteger(i)||!usable(pads[i])||inputOnly(pads[i],key))||
       !pads.some(name=>usable(name)&&name===target))throw Error(tr('Ошибка режима GPIO'));
    if(!Array.isArray(list)||list.length>6)throw Error(tr('Нужно от 0 до 6 модулей'));
    const roles=new Map();
    for(const m of list){
      if(!m || typeof m.kind!=='string'||!Object.hasOwn(types,m.kind)||
         !Number.isFinite(m.x)||!Number.isFinite(m.y)||m.x<16||m.x>808||m.y<0||m.y>456||
         !Number.isInteger(m.value)||m.value<0||m.value>4095||
         !m.links||typeof m.links!=='object'||Array.isArray(m.links))throw Error(tr('Ошибка модуля'));
      for(const [name,i] of Object.entries(m.links)){
        if(!terminals(m).includes(name)||!Number.isInteger(i)||i<0||i>=pads.length||
           !compatible(name,i,key)|| (usable(pads[i])&&roles.has(i)&&conflict(name,roles.get(i))))
          throw Error(tr('Несовместимые контакты'));
        roles.set(i,name);
      }
    }
    setBoard(key);
    modules=list;
    manual.clear();
    outputs.forEach(i=>manual.add(i));
    $('probe').value=target;history.length=0;
    elapsed=0;
    $('logic').value=logic;
    const live=$('logic').querySelector('[value=s3live]');
    if(live)live.disabled=board!=='s3';
    render();
  }
  function compatible(name,i,key=board){
    const pin=labBoards[key].pins[i];
    return name==='VCC'?pin==='3V3':name==='GND'?pin==='GND':
      usable(pin)&&(name==='OUT'||!inputOnly(pin,key));
  }
  const conflict=(a,b)=>a!==b||a==='OUT';
  function connect(a,b){
    if(a.startsWith('p'))[a,b]=[b,a];
    if(!a.startsWith('m')||!b.startsWith('p'))return say('Соедините контакт модуля с платой.');
    const [,index,name]=a.split('-'),i=Number(b.slice(1)),m=modules[index];
    if(!compatible(name,i))return say(english?`Invalid pin for ${name}.`:`Для ${name} нужен ${name==='VCC'?'3V3':name==='GND'?'GND':'GPIO'}.`);
    if(gpio(i)&&modules.some(other=>Object.entries(other.links).some(([role,p])=>
       p===i&&(other!==m||role!==name)&&conflict(name,role))))
      return say('GPIO занят. Выберите другой сигнальный контакт.');
    manual.delete(i);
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
  function setBoard(key){
    const spec=labBoards[key];
    board=key;pins=spec.pins;
    $('board').value=key;
    $('esp').src=`lab/assets/${key}.webp`;$('esp').alt=spec.name;
    $('spec').textContent=`${pins.length} ${tr("контактов")} · ${pins.filter(usable).length} GPIO · `+
      (spec.url?(key==='p4'?tr('J1 развёрнут в два ряда'):tr('по таблице производителя')):tr('учебная разводка'));
    $('guide').hidden=!spec.url;$('guide').href=spec.url||'';
    $('pads').replaceChildren();$('probe').replaceChildren();
    const n=pins.length/2,legacy=key==='esp32s3';
    $('pads').classList.toggle('dense',n>14);
    pins.forEach((name,i)=>{
      const y=legacy?104.8+50.8*(i%n):101+446*(i%n)/(n-1);
      port($('pads'),'p'+i,name,i<n?363:677,y,i<n);
      const el=$('p'+i);
      el.disabled=!gpio(i)&&!['GND','3V3'].includes(name);
      el.title=`${i<n?'L':'R'}${i%n+1} · ${gpio(i)?'GPIO ':''}${name}${inputOnly(name)?tr(' · только вход'):''}`;
      if(gpio(i))$('probe').add(new Option('GPIO '+name,name));
    });
  }
  Object.entries(labBoards).forEach(([key,spec])=>$('board').add(new Option(spec.name,key)));
  $('board').onchange=()=>{
    const key=$('board').value,next=labBoards[key].pins;
    let removed=0;
    const list=modules.map(m=>{
      const links={};
      for(const [role,i] of Object.entries(m.links)){
        const j=next.indexOf(pins[i]);
        if(j>=0&&compatible(role,j,key))links[role]=j;else removed++;
      }
      return {...m,links};
    });
    restore(JSON.stringify({board:key,modules:list,logic:circuit().logic}));
    say(english?`Matching pins kept. Removed wires: ${removed}. ↶ restores the circuit.`:`Сохранены одноимённые контакты · снято проводов: ${removed}. ↶ — вернуть схему.`);
  };
  function inspect(key,name){
    const viewer=$('viewer');
    viewer.querySelector('img').src=`lab/assets/${key}.webp`;
    viewer.querySelector('p').textContent=name+' · Blender';
    viewer.showModal();
    showMesh(key);
  }
  $('inspect').onclick=()=>inspect(board,labBoards[board].name);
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
      el.dataset.model=m.kind;
      face.style.backgroundImage=`url("lab/assets/${m.kind}.webp")`;
      const zoom=button('⊕',()=>inspect(m.kind,types[m.kind][0]));
      zoom.title=tr('Увеличить модель');zoom.className='inspect';
      h.textContent=types[m.kind][0]+' '+(k+1);
      h.append(zoom,button('×',()=>{modules.splice(k,1);render()}));
      h.onpointerdown=e=>{
        if(e.target===h&&e.button===0)drag={m,el,x:e.clientX,y:e.clientY,ox:m.x,oy:m.y};
      };
      if(digital(m.kind)){
        const b=button('',()=>{m.value=+!m.value;saveState();update()});
        b.className='switch';b.setAttribute('aria-label',tr('Переключить кнопку'));face.append(b);
      }else if(isSource(m)){
        face.innerHTML='<input aria-label="Сигнал ADC" type="range" min="0" max="4095">';
        face.firstChild.setAttribute('aria-label',types[m.kind][0]);
        face.firstChild.value=m.value;
        face.firstChild.oninput=e=>{m.value=Number(e.target.value);update()};
        face.firstChild.onchange=saveState;
      }else{
        const view=document.createElement('div');
        view.className={led:'lamp',display:'readout',relay:'relay',motor:'rotor',strip:'strip',servo:'arm',buzzer:'buzz',oled:'readout'}[m.kind];
        if(m.kind==='strip')for(let j=0;j<10;j++)view.append(document.createElement('i'));
        face.append(view);
      }
      terminals(m).forEach((name,j)=>{
        const count=terminals(m).length;
        port(el,`m-${k}-${name}`,name,0,count===4?54+j*30:66+j*(count===3?37:65),false);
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
    if(!$('links').children.length)$('links').textContent=tr('Нет проводов');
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
    if(logic!=='s3live'){
      previousLogic=logic;
      previousRun=running;
      previousTime=elapsed;
    }
    const complete=m=>terminals(m).every(name=>m.links[name]!==undefined);
    const sources=modules.filter(isSource);
    for(const m of sources){
      if(m.links.OUT!==undefined)levels.set(m.links.OUT,complete(m)&&m.value>=(digital(m.kind)?1:2048));
    }
    const high=[...levels.values()].some(Boolean);
    const power=Math.max(0,...sources.filter(m=>!digital(m.kind)&&complete(m)&&m.links.OUT!==undefined).map(m=>m.value/4095));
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
      const input=inputOnly(name)||modules.some(m=>[m.links.OUT,m.links.SCL,m.links.SDA].includes(i));
      if(logic==='s3live'&&!input)levels.set(i,livePins.has(Number(name)));
      if(input&&!levels.has(i))levels.set(i,false);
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
      el.querySelector('footer').textContent=missing.length?tr('Нет: ')+missing.join(', '):
        isSource(m)&&!digital(m.kind)?reading(m):(on?'HIGH · 3.3':'LOW · 0')+tr(' В');
      if(digital(m.kind))el.querySelector('button.switch').setAttribute('aria-pressed',String(!!m.value));
      if(m.kind==='servo'){
        el.querySelector('.arm').style.transform=`rotate(${180*ratio-90}deg)`;
        if(complete(m))el.querySelector('footer').textContent=`${Math.round(180*ratio)}°`;
      }
      if(m.kind==='buzzer')el.querySelector('.buzz').textContent=on?')))':'';
      if(m.kind==='oled'){
        const peers=sources.filter(s=>complete(s)&&s.links.SDA===m.links.SDA&&s.links.SCL===m.links.SCL);
        const active=complete(m)&&peers.length>0;
        el.classList.toggle('live',active);
        el.querySelector('.readout').textContent=active?peers.map(reading).join('\n'):'—';
        if(complete(m))el.querySelector('footer').textContent=active?'I²C · '+peers.length:tr('Нет датчика I²C');
      }
      if(m.kind==='relay')el.querySelector('.relay').textContent=on?'ON':'OFF';
      if(m.kind==='display')el.querySelector('.readout').textContent=!complete(m)?'—':on?'3.30 V':'0.00 V';
      if(m.kind==='motor'){
        const rotor=el.querySelector('.rotor');
        rotor.style.animationDuration=(.25/Math.max(.05,ratio))+'s';
        rotor.style.animationPlayState=running&&ratio?'running':'paused';
      }
      if(m.kind==='strip')el.querySelectorAll('.strip i').forEach((bar,i)=>bar.classList.toggle('lit',i<Math.round(10*ratio)));
      if(complete(m)&&logic==='regulate'&&!isSource(m)&&!['servo','oled'].includes(m.kind)){
        el.querySelector('footer').textContent=`${Math.round(ratio*100)}% · ${(ratio*3.3).toFixed(2)}${tr(" В")}`;
        if(m.kind==='display')el.querySelector('.readout').textContent=(ratio*3.3).toFixed(2)+' V';
        if(m.kind==='led')el.querySelector('.lamp').style.opacity=.3+.7*ratio;
      }else if(m.kind==='led')el.querySelector('.lamp').style.opacity=1;
      el.querySelector('.face').firstChild.disabled=!running||logic==='trace';
    });
    $('state').textContent=running?tr('● Запущено'):tr('Ⅱ Пауза');
    $('power').textContent=running?tr('Ⅱ Пауза'):tr('▶ Старт');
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
    const glyph=document.createElement('img');glyph.src=`lab/assets/${kind}.webp`;glyph.alt='';
    b.prepend(glyph);b.dataset.kind=kind;$('parts').append(b);
  });
  $('findPart').oninput=e=>{
    const q=e.target.value.toLowerCase().trim();
    for(const b of $('parts').children)b.hidden=!(b.textContent+' '+b.dataset.kind).toLowerCase().includes(q);
  };
  function example(list,logic='follow',key=board){
    const pads=labBoards[key].pins;
    const free=pads.filter(n=>usable(n)&&!inputOnly(n,key));
    const ids=['13','14','11'].map(n=>{
      const i=free.indexOf(n);
      return pads.indexOf(free.splice(i<0?0:i,1)[0]);
    });
    const modules=list.map(m=>({...m,links:Object.fromEntries(Object.entries(m.links).map(([name,i])=>{
      if(key==='esp32s3')return [name,i];
      return [name,i===3?ids[0]:i===12?ids[1]:i===15?ids[2]:pads.indexOf(labCatalog.pins[i])];
    }))}));
    running=true;restore(JSON.stringify({board:key,modules,logic,probe:pads[ids[1]]}));
  }
  $('demo').onclick=()=>{example(demo);say('Нажмите красную кнопку слева.')};
  $('cooling').onclick=()=>{
    example(cooling,'regulate');
    say('Двигайте ползунок ADC: скорость вентилятора и шкала меняются вместе.');
  };
  $('weather').onclick=()=>{
    example(['bme280','bh1750','oled'].map((kind,i)=>({kind,x:i===2?792:32,y:[60,364,210][i],value:i?640:2110,
      links:{VCC:0,GND:8,SDA:3,SCL:12}})));
    say('Датчики и OLED делят SDA и SCL. Измените температуру или освещённость.');
  };
  $('probe').onchange=()=>{history.length=0;saveState();update()};
  const ctx=$('wave').getContext('2d');
  setInterval(()=>{
    if(!running||$('bench').hidden)return;
    history.push(measured);if(history.length>120)history.shift();
    $('volts').textContent=(measured*3.3).toFixed(2)+tr(' В');
    ctx.clearRect(0,0,1000,112);ctx.beginPath();
    history.forEach((v,i)=>{
      const x=995-(history.length-i-1)*8.3;
      if(i)ctx.lineTo(x,98-history[i-1]*84);
      ctx.lineTo(x,98-v*84);
    });
    ctx.strokeStyle='#6af4cc';ctx.lineWidth=3;ctx.stroke();
  },50);
  $('clear').onclick=()=>{restore(JSON.stringify({board,modules:[]}));say('Добавьте модули из списка.')};
  $('logic').onchange=()=>{
    if($('logic').value==='s3live'){activatePanel();return}
    elapsed=0;saveState();update();say($('logic').selectedOptions[0].textContent)};
  $('power').onclick=()=>{running=!running;update()};
  $('save').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(circuit(),null,2)],{type:'application/json'}));
    a.download='esp32-circuit.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  function replayCoreTrace(text){
        const list=parseTrace(text);
        const outputs=[...new Set(list.filter(v=>v.event==='gpio_write'&&pins.includes(String(v.pin))).map(v=>v.pin))];
        if(!outputs.length)throw Error(tr('Нет записей gpio_write для выбранной платы'));
        recording=list;
        $('logic').querySelector('[value=trace]').disabled=false;
        $('logic').value='trace';elapsed=0;running=true;update();
        say(tr('Повтор журнала. Подключите IN к GPIO ')+outputs.join(', '));
  }
  for(const [id,file] of [['load','circuitFile'],['importHal','halFile']]){
    $(id).onclick=()=>$(file).click();
    $(file).onchange=async e=>{
      try{
        const f=e.target.files[0];if(!f)return;
        if(f.size>2000000)throw Error(tr('Файл больше 2 МБ'));
        const text=await f.text();
        if(id==='load'){restore(text);say('Схема открыта');return}
        replayCoreTrace(text);
      }catch(err){say(tr('Ошибка: ')+err.message)}
      finally{e.target.value=''}
    };
  }
  try{
    const saved=localStorage.getItem('npp.circuit.1');
    if(saved)restore(saved);else example(demo);
    if(saved)say('Схема восстановлена. Нажмите «Пример» для демонстрации.');
  }
  catch{example(demo,'follow','s3')}
  const livePins=new Set();
  const liveOption=new Option(english?'ESP32-S3 · Live':'ESP32-S3 · С панели','s3live');
  liveOption.disabled=board!=='s3';
  $('logic').add(liveOption);
  const toolbar=$('benchTab').parentElement;
  const launch=document.createElement('button');
  launch.textContent=english?'Control ESP32-S3':'Управлять ESP32-S3';
  launch.style.cssText='background:#69e4bc;color:#102332;font-weight:700';
  $('benchTab').after(launch);
  const desktop=document.createElement('a');
  desktop.textContent=english?'Desktop · Python/Tk ↓':'Для ПК · Python/Tk ↓';
  desktop.style.cssText='color:var(--green);padding:8px';
  if(location.protocol==='file:'){
    desktop.href='ESP-Lab.md';
  }else{
    desktop.href='Virtual-Lab-Desktop.zip';
    desktop.download='Virtual-Lab-Desktop.zip';
  }
  const scope=document.createElement('a');
  scope.textContent='Scope 02 ↗';
  scope.href=location.protocol==='file:'?'scope/index.html':'../scope/';
  scope.target='_blank';
  scope.rel='noopener';
  scope.style.cssText='color:#ffcb6b;padding:8px';
  const forge=document.createElement('button');
  forge.textContent='CoreForge · RV32IM';
  const machine=document.createElement('dialog');
  machine.style.cssText='width:96vw;max-width:1520px;height:93vh;padding:8px;background:#10202a;border:1px solid #446477;border-radius:12px';
  const closeForge=document.createElement('button');
  closeForge.textContent=english?'Back to circuit':'Назад к схеме';
  closeForge.onclick=()=>machine.close();
  const frame=document.createElement('iframe');
  frame.title='CoreForge RV32IM';
  frame.style.cssText='display:block;width:100%;height:calc(100% - 50px);border:0';
  machine.append(closeForge,frame);
  document.body.append(machine);
  forge.onclick=()=>{
    if(!frame.hasAttribute('src'))frame.src=location.protocol==='file:'?'coreforge/index.html':'../coreforge/';
    machine.showModal();
  };
  window.addEventListener('message',e=>{
    if(location.protocol==='file:'||e.origin!==location.origin||!machine.open||
       e.source!==frame.contentWindow||e.data?.type!=='coreforge-gpio'||typeof e.data.trace!=='string')return;
    try{replayCoreTrace(e.data.trace)}catch(err){say(tr('Ошибка: ')+err.message)}
    machine.close();
    tab(true);
  });
  toolbar.append(forge,scope,desktop);
  const controls=document.createElement('details');
  controls.id='esp32s3';
  launch.setAttribute('aria-controls',controls.id);
  launch.id='controlS3';
  launch.setAttribute('aria-expanded','false');
  function exitPanel(){
    if($('logic').value!=='s3live')return;
    $('logic').value=previousLogic;
    running=previousRun;
    elapsed=previousTime;
    update();
    say($('logic').selectedOptions[0].textContent);
  }
  controls.ontoggle=()=>{
    launch.setAttribute('aria-expanded',String(controls.open));
    if(!controls.open)exitPanel();
  };
  function activatePanel(){
    if($('logic').value!=='s3live'){
      previousRun=running;
      previousTime=elapsed;
    }
    $('benchTab').click();
    controls.open=true;
    if(board==='s3'){
      $('logic').value='s3live';
      running=true;
      update();
      say(english?'GPIO control enabled. Try pin 14 with the example LED.':'Управление включено. В стандартном примере GPIO 14 переключает LED.');
    }else{
      say(english?'Select ESP32-S3 DevKitC-1 to drive this circuit.':'Для управления схемой выберите ESP32-S3 DevKitC-1.');
    }
  }
  launch.onclick=()=>{
    if(controls.open&&$('logic').value==='s3live'&&!$('bench').hidden){
      controls.open=false;
      exitPanel();
    }else activatePanel();
  };
  const title=document.createElement('summary');
  title.textContent=english?'ESP32-S3 · Board controls':'ESP32-S3 · Управление платой';
  title.style.cssText='cursor:pointer;padding:12px 0;font-weight:600';
  const panel=document.createElement('div');
  controls.append(title,panel);
  $('bench').querySelector('.hardware').after(controls);
  virtualS3(panel,!english,text=>{
    if(board!=='s3'){
      title.textContent=english?'Select ESP32-S3 DevKitC-1 first':'Сначала выберите ESP32-S3 DevKitC-1';
      return;
    }
    recording=parseTrace(text);
    $('logic').querySelector('[value=trace]').disabled=false;
    $('logic').value='trace';
    elapsed=0;
    running=true;
    update();
    controls.open=false;
    title.textContent=english?'ESP32-S3 · Board controls':'ESP32-S3 · Управление платой';
    say(english?'Replaying GPIO on the circuit':'Повтор GPIO на схеме');
  },high=>{
    livePins.clear();
    for(const pin of high)livePins.add(pin);
    if(board==='s3'&&running&&$('logic').value==='s3live')update();
  });
  if(location.hash==='#esp32s3')activatePanel();
  setInterval(()=>{
    const now=performance.now();
    if(running&&!$('bench').hidden){
      elapsed+=now-last;
      if(['blink','trace'].includes($('logic').value))update();
    }
    last=now;
  },25);
})();

// ESP32-S3 DevKitC-1 behavioral controls. Also runs outside the circuit editor.
function virtualS3(host, ru, replay, publish) {
  const pins = [...Array.from({length:21},(_,i)=>i+1),35,36,37,38,39,40,41,42,45,47,48];
  const high = new Set(), events = [];
  let ms=0, loader=false, running=true;
  const root=host.attachShadow({mode:'open'});
  root.innerHTML=`
    <style>
    *{box-sizing:border-box}
    section{font:15px system-ui;color:#e4eff7;background:#102332;border-radius:20px;padding:clamp(14px,4vw,30px);margin:12px auto;max-width:820px}
    h2{margin:0 0 12px;font-size:21px}small,output{color:#69e4bc}output{font:15px monospace;display:block;margin:14px 0}
    nav{display:flex;gap:7px;align-items:center;flex-wrap:wrap}
    button,select{cursor:pointer;background:#254055;border:1px solid #39576c;border-radius:8px;color:inherit;padding:10px;font:inherit}
    button:hover{border-color:#69e4bc}button[aria-pressed=true]{color:#102332;background:#69e4bc}
    button:disabled{cursor:default;border-style:dashed}
    article{clear:both;display:grid;grid-template-columns:repeat(auto-fit,minmax(75px,1fr));gap:6px;margin:12px 0}
    article button{font:15px monospace}
    input[type=range]{width:100%;margin:16px 0;accent-color:#69e4bc}
    </style>
    <section><small>N++   /   VIRTUAL LAB</small><h2>ESP32-S3 · DevKitC-1</h2>
    <img style="float:right;width:clamp(74px,18%,134px);margin:0 0 12px 12px" alt="ESP32-S3 DevKitC-1" src="lab/assets/s3.webp">
    <nav><label><input id="boot" type="checkbox"> BOOT</label><button id="reset">RESET</button>
    <button id="run"></button><button id="step">+50 ms</button>
    <select aria-label="Mode"><option>GPIO</option><option>Blink</option><option>ADC → GPIO 4</option></select></nav>
    <output></output><input aria-label="ADC" type="range" min="0" max="4095" value="0">
    <small>GPIO  /  ${ru?'номер · уровень':'pin · level'}</small><article></article>
    <nav><button id="save">↓ NDJSON</button><button id="play">${ru?'Повторить на схеме':'Replay on circuit'}</button></nav>
    <p>${ru?'BOOT + RESET — режим загрузчика. Снимите BOOT и нажмите RESET для запуска.':'BOOT + RESET enters download mode. Clear BOOT and reset to resume.'}</p></section>`;
  if(publish){
    const help=document.createElement('p');
    help.textContent=ru?'Для управления схемой выберите «ESP32-S3 · С панели» в списке логики.':'Choose ESP32-S3 · Live in the logic selector to drive the circuit.';
    root.querySelector('section').append(help);
  }
  const q=s=>root.querySelector(s), mode=q('select'),adc=q('[type=range]'),boot=q('#boot');
  const keys=new Map();
  function record(pin){
    events.push({us:ms*1000,event:'gpio_write',pin,value:Number(high.has(pin))});
    if(events.length>9999)events.shift();
    if(publish)publish(high);
  }
  function write(pin,value){
    if(loader||high.has(pin)===value)return;
    if(value)high.add(pin);else high.delete(pin);
    record(pin);
  }
  function draw(){
    const state=loader?'ROM DOWNLOAD':running?'RUN':'PAUSE';
    q('output').textContent=state+'   '+(ms/1000).toFixed(2)+' s   GPIO 0 = '+Number(!boot.checked)+'   ADC = '+adc.value;
    q('#run').textContent=running?(ru?'Пауза':'Pause'):(ru?'Пуск':'Run');
    for(const [pin,key] of keys){
      key.disabled=loader||(pin===4&&mode.selectedIndex!==0);
      const value=high.has(pin);
      if(key.getAttribute('aria-pressed')!==String(value)){
        key.setAttribute('aria-pressed',String(value));
        key.textContent=String(pin).padStart(2,'0')+' · '+Number(value);
      }
    }
  }
  function update(){
    if(mode.selectedIndex)write(4,mode.selectedIndex===1?ms%1000<500:Number(adc.value)>=2048);
    draw();
  }
  function reset(){
    ms=0;loader=boot.checked;mode.selectedIndex=0;events.length=0;high.clear();record(4);draw();
  }
  for(const pin of pins){
    const key=document.createElement('button');
    key.onclick=()=>{write(pin,!high.has(pin));draw()};
    keys.set(pin,key);q('article').append(key);
  }
  function step(){if(ms<3600000){ms+=50;update()}}
  mode.onchange=adc.oninput=boot.onchange=update;
  q('#reset').onclick=reset;
  q('#run').onclick=()=>{running=!running;draw()};
  q('#step').onclick=()=>{running=false;step();draw()};
  function trace(){
    return events.concat({us:Math.min(ms+50,3600000)*1000,event:'end'}).map(e=>JSON.stringify(e)).join('\n')+'\n';
  }
  q('#save').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([trace()],{type:'application/x-ndjson'}));
    a.download='esp32s3.ndjson';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  };
  q('#play').hidden=!replay;
  q('#play').onclick=()=>replay(trace());
  reset();
  setInterval(()=>{if(running&&host.getClientRects().length)step()},50);
  return trace;
}

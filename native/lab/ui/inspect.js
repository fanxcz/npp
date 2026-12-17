// Load only the inspected Blender mesh. Script transport also works over file://.
const showMesh=(()=>{
  const canvas=$('model'),photo=$('viewer').querySelector('img');
  let gl,program,vertex,index,count,selected,angleX,angleY,zoom,drag;
  const cache=new Map();
  function shader(type,source){
    const obj=gl.createShader(type);
    gl.shaderSource(obj,source);gl.compileShader(obj);
    if(!gl.getShaderParameter(obj,gl.COMPILE_STATUS))throw Error(gl.getShaderInfoLog(obj));
    gl.attachShader(program,obj);gl.deleteShader(obj);
  }
  function init(){
    gl=canvas.getContext('webgl2',{alpha:true,antialias:true});
    if(!gl)return false;
    program=gl.createProgram();
    shader(gl.VERTEX_SHADER,`#version 300 es
      layout(location=0) in vec3 position;
      layout(location=1) in vec3 normal;
      layout(location=2) in vec3 color;
      uniform vec3 view;
      out vec3 n;
      out vec3 rgb;
      void main(){
        vec2 c=cos(view.xy),s=sin(view.xy);
        mat3 rot=mat3(1.,0.,0.,0.,c.x,s.x,0.,-s.x,c.x)
                *mat3(c.y,0.,-s.y,0.,1.,0.,s.y,0.,c.y);
        vec3 p=rot*(position/1000.);
        gl_Position=vec4(p.xy*view.z,-p.z/24.,1.);
        n=rot*normal;rgb=color;
      }`);
    shader(gl.FRAGMENT_SHADER,`#version 300 es
      precision highp float;
      in vec3 n;
      in vec3 rgb;
      out vec4 pixel;
      void main(){
        vec3 v=normalize(n), l=normalize(vec3(-.6,.7,1.));
        float gloss=pow(max(0.,dot(v,normalize(l+vec3(0.,0.,1.)))),32.);
        pixel=vec4(rgb*(.54+.62*max(0.,dot(v,l)))+.23*gloss,1.);
      }`);
    gl.linkProgram(program);
    if(!gl.getProgramParameter(program,gl.LINK_STATUS))throw Error(gl.getProgramInfoLog(program));
    gl.useProgram(program);
    gl.enable(gl.DEPTH_TEST);
    vertex=gl.createBuffer();index=gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER,vertex);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,index);
    for(const [i,type,offset] of [[0,gl.SHORT,0],[1,gl.BYTE,6],[2,gl.UNSIGNED_BYTE,9]]){
      gl.vertexAttribPointer(i,3,type,i!==0,12,offset);
      gl.enableVertexAttribArray(i);
    }
    return true;
  }
  function draw(){
    if(!count)return;
    gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
    gl.uniform3f(gl.getUniformLocation(program,'view'),angleX,angleY,zoom);
    gl.drawElements(gl.TRIANGLES,count,gl.UNSIGNED_INT,0);
  }
  async function load(key,data){
    const bytes=Uint8Array.from(atob(data),c=>c.charCodeAt(0));
    const stream=new Blob([bytes]).stream().pipeThrough(new DecompressionStream('gzip'));
    const buf=await new Response(stream).arrayBuffer();
    if(selected!==key||!$('viewer').open)return;
    const size=new DataView(buf).getUint32(0,true);
    gl.bufferData(gl.ARRAY_BUFFER,new Uint8Array(buf,4,size),gl.STATIC_DRAW);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER,new Uint8Array(buf,4+size),gl.STATIC_DRAW);
    count=(buf.byteLength-size-4)/4;
    angleX=-.34;angleY=.32;zoom=Object.hasOwn(labBoards,key)?.066:.11;
    photo.hidden=true;canvas.hidden=false;$('rotateHint').hidden=false;
    draw();canvas.focus();
  }
  window.labMesh=(key,data)=>{cache.set(key,data);if(selected===key)void load(key,data)};
  canvas.onpointerdown=e=>{
    canvas.setPointerCapture(e.pointerId);
    drag=[e.clientX,e.clientY,angleX,angleY];
  };
  canvas.onlostpointercapture=()=>{drag=null};
  canvas.onpointermove=e=>{
    if(!drag)return;
    angleX=drag[2]+(e.clientY-drag[1])*.012;
    angleY=drag[3]+(e.clientX-drag[0])*.012;draw();
  };
  function scale(factor){zoom=Math.min(.35,Math.max(.03,zoom*factor));draw()}
  canvas.onwheel=e=>{e.preventDefault();scale(e.deltaY<0?1.12:1/1.12)};
  canvas.onkeydown=e=>{
    switch(e.key){
      case 'ArrowLeft':angleY-=.15;break;
      case 'ArrowRight':angleY+=.15;break;
      case 'ArrowUp':angleX-=.15;break;
      case 'ArrowDown':angleX+=.15;break;
      case '+':case '=':scale(1.12);break;
      case '-':scale(1/1.12);break;
      default:return;
    }
    e.preventDefault();draw();
  };
  return key=>{
    selected=key;count=0;
    photo.hidden=false;canvas.hidden=true;$('rotateHint').hidden=true;
    if(key==='esp32s3'||!window.DecompressionStream||(!gl&&!init()))return;
    if(cache.has(key)){void load(key,cache.get(key));return}
    const script=document.createElement('script');
    script.src=`lab/geometry/${key}.js`;script.onload=()=>script.remove();
    document.head.append(script);
  };
})();

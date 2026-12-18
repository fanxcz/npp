"""Generate the browser decoder from the portable subset of cpu.hpp."""
from pathlib import Path
import re
root=Path(__file__).resolve().parent
src=(root/'cpu.hpp').read_text().split('// BEGIN DECODE')[1].split('// END DECODE')[0]
src=re.sub(r'\bU ', 'let ',src)
src=re.sub(r'\b(pc|count|x|stop)\b',r'm.\1',src)
header="""// Generated from cpu.hpp. Run python build_web.py after edits.
'use strict';
const word=x=>x>>>0,signed32=x=>x|0,shr=(x,k)=>x>>>k;
const sext=(x,k)=>((x<<(32-k))>>(32-k))>>>0;
function product(a,b,f){
  if(!f)return Math.imul(a,b)>>>0;
  return Number(BigInt.asUintN(32,(BigInt(f===3?a:a|0)*BigInt(f>=2?b:b|0))>>32n));
}
function divide(a,b,f){
  if(!b)return f<6?0xffffffff:a;
  if(!(f&1)){a|=0;b|=0}
  return (f<6?Math.trunc(a/b):a%b)>>>0;
}
function step(m){
  const load=(addr,n)=>m.load(addr,n),store=(addr,n,v)=>m.store(addr,n,v);
"""
(root/'cpu.js').write_text(header+src+'}\n')

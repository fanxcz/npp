"""Rebuild the CF-32 educational motherboard with Blender."""
from pathlib import Path
import bpy, os, gzip, base64, struct
assets=Path(__file__).resolve().parent
lab=assets.parents[1]/'native/lab/blender'
lib=(lab/'render.py').read_text()
exec(lib[lib.index('def start('):lib.index('# Lab 18 pins')])
start('cf32',1280,920)
s=bpy.context.scene
s.camera.data.ortho_scale=25.7
s.cycles.samples=10
pcb='11413f'
cu='498478'
box(0,0,0,24,16.9,.45,pcb,'Six layer PCB',.2)
for x in (-11.3,11.3):
    for y in (-7.7,7.7):pad(x,y)
for i in range(20):
    y=-3+i*.3
    box(1,y,.238,17,.065,.016,cu,edge=0)
    box(2+i*.14,y-2,.242,.062,4,.013,cu,edge=0)
for i in range(15):
    box(-6+i*.43,0,.24,.055,13,.015,cu,edge=0)
for x in (-9.8,-8.4):
    for j in range(5):
        y=-2.4+j*1.52
        disk(x,y,.76,.55,.98,'192632')
        disk(x,y,1.3,.51,.12,tin)
        box(x,y,1.37,.64,.04,.018,black,edge=0)
label('CORE FORGE',-5.8,7.32,.26,1.02)
label('CF-32    /    REV 01',-5.8,6.37,.26,.45)
for i in range(11):
    resistor(-7+i*.96,5.48)
box(-3,0,.58,7.9,7.9,.6,black,'CPU socket',.2)
for j in range(20):
    a=j*.36-3.42
    for side in (-1,1):
        box(-3+a,side*3.67,.88,.15,.71,.13,tin,edge=0)
        box(-3+side*3.67,a,.88,.71,.15,.13,tin,edge=0)
box(-3,0,1.03,6.98,6.98,.44,'1b222d','CPU substrate',.17)
box(-3,0,1.33,5.82,5.82,.38,tin,'Heat spreader',.18)
label('RV32IM',-3,.6,1.54,1.12,black)
label('F A N X C Z',-3,-.56,1.54,.48,black)
for i in range(12):box(-4+i*.18,-1.7,1.55,.06+.03*(i%3),.52,.02,black,edge=0)
for i,x in enumerate((6.4,9.25)):
    box(x,.62,.56,2.38,12.25,.55,black,'DIMM socket')
    box(x,.62,.99,2.05,11.31,.45,'146159','RAM')
    for j in range(6):
        box(x,.62-4.5+j*1.8,1.42,1.61,1.38,.42,'162535','DRAM')
    for y in (-5.35,6.59):box(x,y,1.24,2.14,.65,.71,white)
    label('RAM '+str(i),x,7.28,.25,.5)
box(-2.2,-6.27,.64,12.8,2.21,.43,'17293a','Flash')
for i in range(4):box(-6+i*2.15,-6.27,1.08,1.83,1.66,.47,black)
label('FLASH',2.52,-6.27,.89,.55)
for j in range(14):
    for x in (2.12,2.88):
        y=5.65-j*.68
        box(x,y,.55,.64,.64,.62,black)
        box(x,y,1.15,.23,.23,.85,gold)
label('GPIO',2.52,6.55,.25,.54)
for x,c in [(5.9,'19e79c'),(7.5,'ffac2b'),(9.1,'ff5b50')]:
    box(x,-7,.6,.92,.72,.42,tin)
    disk(x,-7,.98,.32,.48,c)
render('cf32')
geo=(lab/'geometry.py').read_text()
exec(geo[geo.index('def export'):geo.index("if __name__")].replace("Path(__file__).resolve().parents[1]/'geometry'","assets"))
export('cf32')

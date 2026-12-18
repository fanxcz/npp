"""Blender models for the instrument front panel and Pult board."""
from pathlib import Path
import math
import os
os.environ['LAB_ONLY']='instruments'
base=Path(__file__).resolve().parent
assets=base
import bpy
src=(base.parents[1]/'native/lab/blender/render.py').read_text()
exec(src[src.index('def start('):src.index('# Lab 18 pins')])
start('scope',1600,900)
bpy.context.scene.camera.data.ortho_scale=16
box(0,0,0,15.75,8.7,.74,'344553','Enclosure',.34)
box(0,0,.4,15.4,8.35,.4,'bfc7c8','Faceplate',.18)
box(-1.85,-.03,.7,10.96,7.17,.42,'253442','Bezel',.2)
box(-1.85,-.03,.97,10.36,6.51,.18,'091720','Display',.08)
label('F A N X C Z    /    S C O P E     0 2',-4.9,3.83,.62,.27,black)
label('DUAL CHANNEL',2.5,3.83,.62,.22,black)
for x in (-7.39,7.39):
    for y in (-3.82,3.82):
        disk(x,y,.65,.13,.09,tin)
        box(x,y,.71,.18,.036,.01,black,edge=0)
for y,caption,col in [(2.28,'TIME / DIV','243e48'),(-.29,'POSITION','37444b')]:
    label(caption,5.62,y+1.23,.62,.26,black)
    for i in range(31):
        a=math.radians(225-9*i)
        box(5.62+1.08*math.cos(a),y+1.08*math.sin(a),.62,.12 if i%5==0 else .058,.028,.02,black,edge=0)
        bpy.context.object.rotation_euler.z=a
    disk(5.62,y,.75,.93,.27,'7d8a91')
    disk(5.62,y,1.11,.83,.62,col)
    for i in range(32):
        a=i*math.pi/16
        disk(5.62+.805*math.cos(a),y+.805*math.sin(a),1.2,.044,.4,col)
    disk(5.62,y,1.45,.68,.08,'263440')
for x,name,color in [(4.73,'CH 1','ffbd38'),(6.53,'CH 2','00b69b')]:
    label(name,x,-2.06,.62,.24,black)
    for j,(r,c) in enumerate([(.73,color),(.59,tin),(.44,black),(.32,white),(.135,gold),(.068,black)]):
        disk(x,-3,.72+j*.14,r,.17,c)
for i in range(16):box(-6+i*.54,-3.83,.65,.29,.072,.05,black)
render('scope')
start('supermini',640,960)
bpy.context.scene.camera.data.ortho_scale=24
box(0,0,0,14.4,21,.58,'111923','PCB',.29)
for side in (-1,1):
    for i in range(11):
        y=9.4-1.88*i
        pad(side*6.37,y)
        box(side*5.7,y,.31,.52,.11,.025,'bd8635')
        box(side*6.97,y,.32,.45,.61,.04,gold)
box(0,2.4,.51,10.1,13,.4,'0a131a')
box(0,1.18,1,9.5,9.78,.65,tin,'Shield',.22)
label('ESP32-S3',0,1.56,1.35,1.16,black)
label('SUPERMINI',0,.23,1.35,.65,black)
for i in range(14):box(-1.7+i*.26,-2.11,1.35,.08+.04*(i%3),.93,.025,black,edge=0)
for i in range(10):
    box(-4.05+.9*i,7.89,.76,.16,2.18,.06,gold)
    if i<9:box(-3.6+.9*i,7.89+(-1)**i*1.03,.76,.95,.16,.06,gold)
for x,txt in [(-4,'RST'),(4,'BOOT')]:
    box(x,-7.4,.6,2.1,2.1,.64,tin)
    disk(x,-7.4,1.09,.73,.6,black)
    label(txt,x,-9.04,.34,.49)
    for j in range(3):resistor(x,-4.59-.44*j)
box(0,-8.9,.98,5.54,4.52,1.32,tin,'USB C',.27)
box(0,-10.9,1.66,4.61,.24,.1,black)
for x in (-1.6,1.6):box(x,-8.35,1.67,.51,.5,.04,black)
for x,c in [(-1,'42ce89'),(1,'f89438')]:box(x,-5.24,.57,1.07,.75,.36,c)
render('supermini')

import bpy
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'BlockDeflect.blend'))
sc=bpy.context.scene
cache=out.parents[1]/'Saved/CodexAnalysis/BlockDeflectFrames';cache.mkdir(exist_ok=True)
sc.render.filepath=str(cache/'f')
# Render the new sequence and one loop of the existing Hold with the same camera.
bpy.ops.render.render(animation=True)
rig=next(o for o in sc.objects if o.type=='ARMATURE')
rig.animation_data.action=bpy.data.actions['FP_Block']
sc.frame_start=13;sc.frame_end=109
bpy.ops.render.render(animation=True)
sc.frame_start=1
editor=sc.sequence_editor_create()
seq=editor.sequences
hit=list(range(1,12))
hold=list(range(14,61))
parts=[('BLOK    /    1x',hold+hit+list(range(62,109))+hit+hold),('ODBICIE    /    0.25x',[13]*20+[i for i in hit for _ in range(4)]+[13]*28),('BLOK    /    1x',hold[-20:]+hit+hold[:9]+hit+hold)]
cursor=1
for title,frames in parts:
 strip=seq.new_image(title,str(cache/('f%04d.png'%frames[0])),1,cursor)
 for f in frames[1:]:strip.elements.append('f%04d.png'%f)
 label=seq.new_effect(title,'TEXT',channel=3,frame_start=cursor,frame_end=cursor+len(frames))
 label.text=title;label.font_size=24;label.location=(.04,.085);label.align_x='LEFT'
 cursor+=len(frames)
sc.frame_end=cursor-1
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'BlockDeflect_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',cursor-1)

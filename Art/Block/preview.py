import bpy
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'Block.blend'))
sc=bpy.context.scene
cache=out.parents[1]/'Saved/CodexAnalysis/BlockFrames';cache.mkdir(exist_ok=True)
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
parts=[('IDLE',[1]*26),('BLOK   /   WEJSCIE',list(range(1,13))),('BLOK   /   TRZYMANIE',list(range(13,109))*2),('POWROT',list(range(109,125))),('IDLE',[1]*36)]
cursor=1
for title,frames in parts:
 strip=seq.new_image(title,str(cache/('f%04d.png'%frames[0])),1,cursor)
 for f in frames[1:]:strip.elements.append('f%04d.png'%f)
 label=seq.new_effect(title,'TEXT',channel=3,frame_start=cursor,frame_end=cursor+len(frames))
 label.text=title;label.font_size=24;label.location=(.04,.91);label.align_x='LEFT'
 cursor+=len(frames)
sc.frame_end=cursor-1
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'Block_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',cursor-1)

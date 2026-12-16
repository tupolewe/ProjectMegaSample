import bpy
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'Combo.blend'))
sc=bpy.context.scene
cache=out.parents[1]/'Saved/CodexAnalysis/ComboFramesRev';cache.mkdir(exist_ok=True)
sc.render.resolution_percentage=100
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
run=list(range(1,31))+list(range(45,72))+list(range(73,112))
parts=[('COMBO    /    1x',[1]*26+run+[111]*35),('COMBO    /    0.25x',[1]*14+[f for f in run for _ in range(4)]+[111]*34)]
cursor=1
for title,frames in parts:
 strip=seq.new_image(title,str(cache/('f%04d.png'%frames[0])),1,cursor)
 for f in frames[1:]:strip.elements.append('f%04d.png'%f)
 label=seq.new_effect(title,'TEXT',channel=3,frame_start=cursor,frame_end=cursor+len(frames))
 label.text=title;label.font_size=24;label.location=(.04,.91);label.align_x='LEFT'
 cursor+=len(frames)
sc.frame_end=cursor-1
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'Combo_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',cursor-1)

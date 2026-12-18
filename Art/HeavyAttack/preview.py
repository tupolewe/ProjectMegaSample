import bpy
from pathlib import Path
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'HeavyAttack.blend'))
sc=bpy.context.scene
cache=out.parents[1]/'Saved/CodexAnalysis/HeavyAttackFrames';cache.mkdir(exist_ok=True)
sc.render.resolution_percentage=100
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
raise_swing=list(range(1,25))
hold=list(range(25,109))
release=list(range(109,149))
parts=[('KATANA     /     1x',[1]*22),
       ('ZAMACH',raise_swing),('TRZYMANIE',hold),('CIĘCIE',release),
       ('',[148]*24),('KRÓTKIE PRZYTRZYMANIE     /     1x',raise_swing+hold[:14]+release+[148]*25),
       ('ZWOLNIONE TEMPO     /     0.25x',[i for i in raise_swing+hold[:16]+release for _ in range(4)]+[148]*26)]
cursor=1
for title,frames in parts:
 strip=seq.new_image(title,str(cache/('f%04d.png'%frames[0])),1,cursor)
 for f in frames[1:]:strip.elements.append('f%04d.png'%f)
 label=seq.new_effect(title,'TEXT',channel=3,frame_start=cursor,frame_end=cursor+len(frames))
 label.text=title;label.font_size=26;label.location=(.032,.066);label.use_shadow=True;label.align_x='LEFT'
 cursor+=len(frames)
sc.frame_end=cursor-1
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'HeavyAttack_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',cursor-1)



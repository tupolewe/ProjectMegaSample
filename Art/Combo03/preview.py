from pathlib import Path
import bpy
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'Combo03.blend'))
sc=bpy.context.scene
sc.render.resolution_x=1280;sc.render.resolution_y=720
cache=out.parents[1]/'Saved/CodexAnalysis/Combo03Frames'
cache.mkdir(exist_ok=True)
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
old=cache.parent/'SlashRL_v2Frames'
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
second=cache.parent/'Combo02Frames'
for combo in (False,True):
 for strip in list(seq):seq.remove(strip)
 ids=([(old,i) for i in range(1,31)]+[(second,i) for i in range(2,29)] if combo else [])+[(cache,i) for i in range(2 if combo else 1,41)]
 start=1
 for speed in [1,4]:
  first=start
  for folder in ([old,second,cache] if combo else [cache]):
   fs=[i for d,i in ids if d==folder for _ in range(speed)]
   if folder==ids[0][0]:fs=[fs[0]]*14+fs
   if folder==cache:fs+=[40]*17
   clip=seq.new_image('Preview',str(folder/('f%04d.png'%fs[0])),1,start)
   for i in fs[1:]:clip.elements.append('f%04d.png'%i)
   label=seq.new_effect('Label','TEXT',channel=3,frame_start=start,frame_end=start+len(fs))
   label.text=('01   /   RL' if folder==old else '02   /   LR' if folder==second else '03   /   RL UP')+('      1.00 x' if speed==1 else '      0.25 x')
   label.font_size=24;label.location=(.04,.91);label.align_x='LEFT'
   start+=len(fs)
 sc.frame_end=start-1
 sc.render.filepath=str(out/('Combo_01_02_03.mp4' if combo else 'Combo03_FPS.mp4'))
 bpy.ops.render.render(animation=True)
 print('VIDEO',start-1)



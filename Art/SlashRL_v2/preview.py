from pathlib import Path
import bpy
out=Path(__file__).resolve().parent
bpy.ops.wm.open_mainfile(filepath=str(out/'SlashRL_v2.blend'))
sc=bpy.context.scene
sc.render.resolution_x=1280;sc.render.resolution_y=720
cache=out.parents[1]/'Saved/CodexAnalysis/SlashRL_v2Frames'
cache.mkdir(exist_ok=True)
sc.render.filepath=str(cache/'f')
bpy.ops.render.render(animation=True)
editor=sc.sequence_editor_create()
seq=editor.sequences
frames=[1]*18+list(range(1,44))+[43]*24+[i for i in range(1,44) for j in range(4)]+[43]*20
clip=seq.new_image('Preview',str(cache/'f0001.png'),1,1)
for f in frames[1:]:clip.elements.append('f%04d.png'%f)
for a,b,title in [(1,85,'01    /    1.00 x'),(86,len(frames)+1,'02    /    0.25 x')]:
 label=seq.new_effect('Speed','TEXT',channel=3,frame_start=a,frame_end=b)
 label.text='KATANA     //     '+title;label.font_size=24;label.location=(.04,.91);label.align_x='LEFT'
sc.frame_end=len(frames)
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.ffmpeg.constant_rate_factor='HIGH'
sc.render.filepath=str(out/'SlashRL_v2_FPS.mp4')
bpy.ops.render.render(animation=True)
print('VIDEO',len(frames),clip.frame_duration)


sc.render.resolution_y=1440
clip.transform.offset_y=-360
clip.blend_type='ALPHA_OVER'
old=cache.parent/'SlashRLFrames'
other=seq.new_image('Original',str(old/'f0001.png'),2,1)
for f in frames[1:]:other.elements.append('f%04d.png'%f)
other.transform.offset_y=360;other.blend_type='ALPHA_OVER'
for item in seq:
 if item.type=='TEXT':item.location=(.04,.97)
for n,y,channel in [('V1',.925,4),('V2',.465,5)]:
 label=seq.new_effect(n,'TEXT',channel=channel,frame_start=1,frame_end=len(frames)+1)
 label.text=n;label.location=(.04,y);label.font_size=35;label.align_x='LEFT'
sc.render.filepath=str(out/'Compare.mp4')
sc.frame_set(39);sc.render.image_settings.file_format='PNG';sc.render.filepath=str(out/'Compare.png')
bpy.ops.render.render(write_still=True)
sc.render.image_settings.file_format='FFMPEG';sc.render.ffmpeg.format='MPEG4';sc.render.ffmpeg.codec='H264';sc.render.filepath=str(out/'Compare.mp4')
bpy.ops.render.render(animation=True)

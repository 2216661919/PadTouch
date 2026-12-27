from pathlib import Path
f=Path('build/build.ninja')
s=f.read_text()
s=s.replace(' -lGLESv2 ', ' /system/lib64/libGLESv2.so ').replace(' -lEGL ', ' /system/lib64/libEGL.so ').replace('LINK_FLAGS = -shared -Wl,--as-needed','LINK_FLAGS = -shared -Wl,--gc-sections,--as-needed')
s=s.replace(' -lz ', ' /system/lib64/libz.so ').replace(' -landroid ', ' /system/lib64/libandroid.so ').replace(' -lmediandk ', ' /system/lib64/libmediandk.so ').replace(' -llog ', ' /system/lib64/liblog.so ')
s=s.replace('LINK_FLAGS = -shared ', 'LINK_FLAGS = -shared -Wl,-z,max-page-size=16384 ')
parts=s.split('\n\n')
for i,p in enumerate(parts):
 if 'CMakeFiles/xkbcomp.dir/' in p and 'FLAGS = -DANDROID' in p:
  parts[i]=p.replace('FLAGS = -DANDROID', 'FLAGS = -ffunction-sections -fdata-sections -DANDROID')
f.write_text('\n\n'.join(parts))

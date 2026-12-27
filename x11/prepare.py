from pathlib import Path
import sys,shutil,subprocess
if not sys.flags.utf8_mode: raise SystemExit("Run python -X utf8 prepare.py ...")
base=Path(sys.argv[1]).resolve()
if not __debug__: raise RuntimeError("Run without -O")
rev=subprocess.check_output(["git","-C",str(base),"rev-parse","HEAD"]).strip()
if rev!=b"b86f298551269c90e04e56810a448e4666fc670b": raise RuntimeError("Unexpected Termux:X11 revision")
if not Path("app-base.gradle").is_file() or Path("app").exists() or Path("stub").exists():
    raise RuntimeError("Run from a fresh copy of x11/")
for module,path in (("app","lorie"),("stub","shell-loader/stub")):
 dst=Path(module)/"src/main"
 dst.mkdir(parents=True,exist_ok=True)
 src=base/path/"src/main"
 for folder in ('aidl','res','java','templates','assets','resources'):
  if (src/folder).is_dir(): shutil.copytree(src/folder,dst/folder,dirs_exist_ok=True)
 xml=(src/'AndroidManifest.xml').read_text(encoding="utf-8")
 if module=="app":
  xml=xml.replace('android:allowBackup="false"', '''android:allowBackup="false"
        android:icon="@mipmap/lorie_ic_launcher"
        android:label="@string/lorie_app_name"
        android:roundIcon="@mipmap/lorie_ic_launcher_round"
        android:supportsRtl="true"
        android:theme="@style/LorieAppTheme"
        android:hardwareAccelerated="true"''')
  xml=xml.replace('android:taskAffinity=".MainActivity"', 'android:taskAffinity="io.padwork.x11.desktop"')
  for f in (dst/'res').rglob('*.xml'):
   s=f.read_text(encoding="utf-8")
   if 'name="lorie_app_name"' in s:f.write_text(s.replace('<string name="lorie_app_name">&TERMUX_X11_APP_NAME;</string>','<string name="lorie_app_name">Pad X11</string>'))
 (dst/'AndroidManifest.xml').write_text(xml)
g=(base/'lorie/build.gradle').read_text(encoding="utf-8").split('afterEvaluate {',1)[1].split('// Transaction codes',1)[0]
Path('app/build.gradle').write_text(Path("app-base.gradle").read_text(encoding="utf-8")+'\nafterEvaluate {'+g)
Path('stub/build.gradle').write_text((base/'shell-loader/stub/build.gradle').read_text(encoding="utf-8").replace('annotation:1.11.0','annotation:1.9.1').replace('compileSdkVersion 34','compileSdkVersion 35'))
with Path('stub/build.gradle').open('a') as f: f.write("\nandroid.buildToolsVersion '35.0.0'\n")

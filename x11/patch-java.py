from pathlib import Path
import re
base=Path("app/src/main")
j=base/'java/com/termux/x11'
v=j/'LorieView.java'
s=v.read_text()
def once(before,after):
 global s
 assert s.count(before)==1, before
 s=s.replace(before,after)
once('import android.view.Choreographer;\n','')
a=s.index("    private final Choreographer.FrameCallback cursorPlacer")
b=s.index("    private final SurfaceHolder.Callback mSurfaceCallback",a)
s=s[:a]+'''    // xcallback runs on this view's Looper. Native sends a notification only
    // when the shared cursor geometry changes. Do not start a new vsync loop.
    @SuppressWarnings("unused") // called by JNI
    private void onPadCursor() {
        if (isAttachedToWindow() && getWindowVisibility() == VISIBLE && mNativeContext != 0)
            placeCursor();
    }

    @Override
    public void onVisibilityAggregated(boolean visible) {
        super.onVisibilityAggregated(visible);
        if (visible) onPadCursor();
    }

'''+s[b:]
once('Choreographer.getInstance().postFrameCallback(cursorPlacer);','onPadCursor();')
once('        Choreographer.getInstance().removeFrameCallback(cursorPlacer);\n','')
once('        pictureView.setHole(inputViewport);','        pictureView.setHole(inputViewport);\n        onPadCursor();')
once('            activity.cursorWindowChanged(holder.getSurface());','            appliedCursorFrame.setEmpty();\n            activity.cursorWindowChanged(holder.getSurface());\n            onPadCursor();')
once('        super.onWindowFocusChanged(hasFocus);','        super.onWindowFocusChanged(hasFocus);\n        if (hasFocus) onPadCursor();')
v.write_text(s)
e=j/'CmdEntryPoint.java'
s=e.read_text()
a=s.index('        try {',s.index('public static void main(String[] args)'))
b=s.index('        if (args.length > 0 && "--client-info"',a)
assert 'nativeSetExitWithoutCleanup' in s[a:b]
e.write_text(s[:a]+s[b:])
pr=base/'res/xml/preferences.xml'
s=pr.read_text()
for key,value in {'touchMode':'3','displayScale':'190','displayResolutionMode':'scaled','hideEKBarWithoutIme':'true'}.items():
 s,n=re.subn(r'(app:key="'+key+r'" app:defaultValue=")[^"]+"',r'\g<1>'+value+'"',s)
 assert n==1
pr.write_text(s)

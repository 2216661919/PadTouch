#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <pthread.h>
// The Android Xorg patch stubs OsSignal. Make writes to departed X
// clients report EPIPE, as upstream Xorg expects. Leave spawned desktop
// programs with the signal disposition originally inherited by the loader.
static struct sigaction previous;
static void restore_pipe(void) { sigaction(SIGPIPE,&previous,NULL); }
#include <dlfcn.h>
int main(int argc,char **argv) {
  const char *apk=getenv("PAD_X_APK");
  if(!apk||!*apk)return 78;
  setenv("TERMUX_X11_TRANSPORT","ndk",1);
  if (!dlopen("/system/lib64/libandroid.so", RTLD_NOW|RTLD_GLOBAL) ||
      !dlopen("/system/lib64/libmediandk.so", RTLD_NOW|RTLD_GLOBAL) ||
      !dlopen("/system/lib64/libEGL.so", RTLD_NOW|RTLD_GLOBAL) ||
      !dlopen("/system/lib64/libGLESv2.so",RTLD_NOW|RTLD_GLOBAL)) {fprintf(stderr,"%s\n",dlerror());return 79;}
  void *x=dlopen("libXlorie.so",RTLD_NOW|RTLD_LOCAL);
  if(!x){fprintf(stderr,"%s\n",dlerror());return 80;}
  int (*lorieMain)(int,char**,const char*)=dlsym(x,"lorieMain");
  if(!lorieMain)return 81;
  struct sigaction ignore={0};
  ignore.sa_handler=SIG_IGN;
  sigemptyset(&ignore.sa_mask);
  if(sigaction(SIGPIPE,&ignore,&previous)!=0 || pthread_atfork(NULL,NULL,restore_pipe)!=0)return 82;
  return lorieMain(argc,argv,apk);
}

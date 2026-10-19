#include "LS3D.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#define ENGINE_VERSION 395    //name is a guess; GetEngineVersion, TEV

                              //engine singletons (LS3DF 0x101c5294, 0x101c5298, 0x101c529c)
IGraph *pGlobalIGraph;
I3D_driver *pI3DDriver;
ISND_driver *pISndDriver;

                              //true = dbgPrintf writes nothing (LS3DF 0x101c5293; set by the driver init
                              // at 0x1001591c; name is a guess, not in LS3D)
bool dbg_log_disabled;

                              //full name of the log file, made on the first dbgPrintf (LS3DF 0x101c5048;
                              // size not known)
static char log_name[260];

//----------------------------

// LS3DF 0x1006b6d0
int __cdecl GetEngineVersion(){
   return ENGINE_VERSION;
}

//----------------------------

// LS3DF 0x1006b6e0
bool __cdecl TEV(const char *title, int version){
   if(version == ENGINE_VERSION)
      return true;
   char buf[128];
   sprintf(buf, "Bad version - engine:%d  client:%d", ENGINE_VERSION, version);
   MessageBox(NULL, buf, title, MB_ICONHAND | MB_SYSTEMMODAL);
   return false;
}

//----------------------------

// LS3DF 0x1006b740
IGraph *__cdecl GetIGraph(){
   return pGlobalIGraph;
}

//----------------------------

// LS3DF 0x1006b750
ISND_driver *__cdecl ISndGetDriver(){
   return pISndDriver;
}

//----------------------------

// LS3DF 0x1006b760
I3D_driver *__cdecl I3DGetDriver(){
   return pI3DDriver;
}

//----------------------------

// LS3DF 0x1006b890
int __cdecl dbgPrintf(const char *fmt, ...){
   if(dbg_log_disabled)
      return 0;
   if(!log_name[0]){
                              //log.txt in the folder of the exe
      char dir[248];
      _splitpath(GetCommandLine(), log_name, dir, NULL, NULL);
      if(dir[0]=='"')
         strcat(log_name, dir+1);
      else
         strcat(log_name, dir);
      strcat(log_name, "log.txt");
   }
   FILE *f = fopen(log_name, "at");
   if(!f)
      return -1;
   va_list va;
   va_start(va, fmt);
   int ret = vfprintf(f, fmt, va);
   fprintf(f, "\n");
   fclose(f);
   return ret;
}

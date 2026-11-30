#include "LS3D.h"
#include "I3D\I3d_frame.h"
#include "I3D\I3d_driver.h"
#include "IGraph\IGraph.h"
#include "ISnd\IS_driver.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>

#define ENGINE_VERSION 395    //name is a guess; GetEngineVersion, TEV

                              //explicitly initialized: LS3DF has them after the other globals, in this order
                              //true = dbgPrintf writes nothing (LS3DF 0x101c5293; set by the driver init
                              // at 0x1001591c; name is a guess, not in LS3D)
bool dbg_log_disabled = false;
                              //engine singletons (LS3DF 0x101c5294, 0x101c5298, 0x101c529c)
IGraph *pGlobalIGraph = NULL;
I3D_driver *pI3DDriver = NULL;
ISND_driver *pISndDriver = NULL;

                              //full name of the log file, made on the first dbgPrintf (LS3DF 0x101c5048;
                              // size: I3DGetResultMessage's buffer follows at 0x101c5148)
static char log_file_name[256];  //hash-fitted name

                              //QueryPerformanceFrequency in MHz, times 16 (LS3D name; LS3DF 0x101c51a0)
unsigned __int64 PerformanceFrequencyMHz16;

//----------------------------
                              //creates the engine singletons when the DLL is loaded and deletes them when it
                              // is unloaded (LS3D name)
class BreBre{
public:
   BreBre();
   ~BreBre(){
      delete pI3DDriver;
      pI3DDriver = NULL;
      delete pGlobalIGraph;
      pGlobalIGraph = NULL;
      delete pISndDriver;
      pISndDriver = NULL;
   }
};

                              //inline and before brebre: its copy follows the initializer as in LS3DF
// LS3DF 0x1006b450
inline BreBre::BreBre(){
                              //new log.txt in the folder of the exe (as in dbgPrintf)
   if(!log_file_name[0]){
      char dir[248];
      _splitpath(GetCommandLine(), log_file_name, dir, NULL, NULL);
      if(dir[0]=='"')
         strcat(log_file_name, dir+1);
      else
         strcat(log_file_name, dir);
      strcat(log_file_name, "log.txt");
   }
   FILE *f = fopen(log_file_name, "wt");
   if(f){
      char date[16], time[16];
      _strdate(date);
      _strtime(time);
      fprintf(f, "Date: %s    time:%s\n", date, time);
      fclose(f);
   }
   dbgPrintf("LS3D Engine V3.95.1\t\t\t%s    GetVer:%d\n", "Jun 24 2003", ENGINE_VERSION);

   QueryPerformanceFrequency((LARGE_INTEGER*)&PerformanceFrequencyMHz16);
   PerformanceFrequencyMHz16 = (PerformanceFrequencyMHz16 << 4) / 1000000;
   if(!PerformanceFrequencyMHz16)
      PerformanceFrequencyMHz16 = 1;

   pGlobalIGraph = new IGraph;
   pI3DDriver = new I3D_driver;
   pISndDriver = new ISND_driver;
}

// LS3DF 0x1006b430 `dynamic initializer for 'brebre''
// LS3DF 0x1006b660 `dynamic atexit destructor for 'brebre''
static BreBre brebre;         //LS3DF 0x101c5292

//----------------------------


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

// LS3DF 0x1006b770
const char *__cdecl I3DGetResultMessage(LS3D_RESULT r){
   switch(r){
   case I3D_OK: return "OK";
   case I3DERR_NOFILE: return "File not found";
   case I3DERR_OUTOFMEM: return "Out of memory";
   case I3DERR_BADTEXTUREFORMAT: return "Bad texture format";
   case I3DERR_BADTEXTURE: return "Bad texture";
   case I3DERR_GENERIC: return "Generic error";
   case I3DERR_OBJECTNOTFOUND: return "Object not found";
   case I3DERR_INVALIDPARAMS: return "Invalid parameter";
   case I3DERR_NOTLOADED: return "Not loaded";
   case I3DERR_NOTINITIALIZED: return "Not initialized";
   case I3DERR_FILECORRUPTED: return "File corrupted";
   case I3DERR_NOFILE1: return "No additional file (opacity map)";
   case I3DERR_CYCLICLINK: return "Cyclic link of hierarchy";
   case I3DERR_CANCELED: return "Enumeration canceled";
   case I3DERR_UNSUPPORTED: return "Unsupported";
   case I3DERR_NO3DHARDWARE: return "No 3D hardware";
   case I3DERR_BUFFERLOST: return "Sound buffer lost";
   case I3DERR_USERBREAK: return "User break";
   case I3DERR_FILESYSTEM: return "File system error";
   case I3DERR_BADVERSION: return "Bad version of file";
   case I3DERR_BADTIMESTAMP: return "Bad timestamp of file";
   case I3DERR_LIMITEXCEEDED: return "Some limit of engine is exceeded";
   }
   static char str[64];       //LS3DF 0x101c5148; size not known (hash-fitted name)
   sprintf(str, "Unknown result:0x%x", r);
   return str;
}

//----------------------------

// LS3DF 0x1006b890
int __cdecl dbgPrintf(const char *fmt, ...){
   if(dbg_log_disabled)
      return 0;
   if(!log_file_name[0]){
                              //log.txt in the folder of the exe
      char dir[248];
      _splitpath(GetCommandLine(), log_file_name, dir, NULL, NULL);
      if(dir[0]=='"')
         strcat(log_file_name, dir+1);
      else
         strcat(log_file_name, dir);
      strcat(log_file_name, "log.txt");
   }
   FILE *f = fopen(log_file_name, "at");
   if(!f)
      return -1;
   va_list va;
   va_start(va, fmt);
   int ret = vfprintf(f, fmt, va);
   fprintf(f, "\n");
   fclose(f);
   return ret;
}

//----------------------------

// LS3DF 0x1006b980
int __cdecl dbgPrintf1(const char *fmt, ...){
   if(dbg_log_disabled)
      return 0;
   if(!log_file_name[0]){
      char dir[248];
      _splitpath(GetCommandLine(), log_file_name, dir, NULL, NULL);
      if(dir[0]=='"')
         strcat(log_file_name, dir+1);
      else
         strcat(log_file_name, dir);
      strcat(log_file_name, "log.txt");
   }
   FILE *f = fopen(log_file_name, "at");
   if(!f)
      return -1;
   va_list va;
   va_start(va, fmt);
   int ret = vfprintf(f, fmt, va);
   fclose(f);
   return ret;
}

//----------------------------

// LS3DF 0x1006ba70
void dbgPrintGuid(const void *guid){
   if(dbg_log_disabled || !guid)
      return;
   if(!log_file_name[0]){
      char dir[248];
      _splitpath(GetCommandLine(), log_file_name, dir, NULL, NULL);
      if(dir[0]=='"')
         strcat(log_file_name, dir+1);
      else
         strcat(log_file_name, dir);
      strcat(log_file_name, "log.txt");
   }
   FILE *f = fopen(log_file_name, "at");
   if(f){
      const GUID &g = *(const GUID*)guid;
      fprintf(f, "                GUID: %08X-%04X-%04X-%02X%02X%02X%02X%02X%02X%02X%02X\n", g.Data1, g.Data2, g.Data3,
         g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
      fclose(f);
   }
}

//----------------------------
                              //box from -1 to 1; LS3DF (and LS3D) never use it (LS3D public)
// LS3DF 0x1006bb80 `dynamic initializer for 'UnitBBox''
I3D_bbox UnitBBox(S_vector(-1.0f, -1.0f, -1.0f), S_vector(1.0f, 1.0f, 1.0f));   //LS3DF 0x101c51a8

// LS3DF 0x1006bc00
S_vector *BBoxVertices(const I3D_bbox &bbox){
   static S_vector box_verts[8];  //hash-fitted name
   S_vector *v = box_verts;
   for(int i = 0; i < 2; i++){
      for(int j = 0; j < 2; j++){
         v->x = i ? bbox.min.x : bbox.max.x;
         v->y = j ? bbox.min.y : bbox.max.y;
         v->z = bbox.min.z;
         ++v;
         v->x = i ? bbox.min.x : bbox.max.x;
         v->y = j ? bbox.min.y : bbox.max.y;
         v->z = bbox.max.z;
         ++v;
      }
   }
   return box_verts;
}

//----------------------------
                              //not called: the linker drops it, its box_verts (LS3DF 0x101c51d0) and guard stay (LS3D
                              // has it at 0x10099980)
S_vector *BBoxVertices(const I3D_bbox *bbox){
   static S_vector box_verts[8];  //hash-fitted name
   S_vector *v = box_verts;
   for(int i = 0; i < 2; i++){
      for(int j = 0; j < 2; j++){
         v->x = i ? bbox->min.x : bbox->max.x;
         v->y = j ? bbox->min.y : bbox->max.y;
         v->z = bbox->min.z;
         ++v;
         v->x = i ? bbox->min.x : bbox->max.x;
         v->y = j ? bbox->min.y : bbox->max.y;
         v->z = bbox->max.z;
         ++v;
      }
   }
   return box_verts;
}

//----------------------------
                              //LS3D names (LS3DF 0x101c5188, 0x101c5194)
// LS3DF 0x1006bca0 `dynamic initializer for 'UnitVector''
S_vector UnitVector(1.0f, 1.0f, 1.0f);
// LS3DF 0x1006bcc0 `dynamic initializer for 'ZeroVector''
S_vector ZeroVector(0.0f, 0.0f, 0.0f);

//----------------------------
extern IGRAPH_INIT_DESC m_InitDesc;   //IGraph.cpp

//----------------------------

// LS3DF 0x1006bce0
void ReportError(LS3D_RESULT err, int severity, const char *text){
   if(m_InitDesc.error_func)
      m_InitDesc.error_func(err, severity, text ? text : "");
   if(severity >= 3)
      exit(-1);
}

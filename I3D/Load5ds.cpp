// Reader of .5ds animation files (LS3DF.dll, game 1.2). The file name follows LS3D's Load5ds.obj. LS3DF has
// no ConvertAnimation5ds (LS3D builds .5ds files from .3ds ones; LS3DF only reads them).

#include "I3D\Load.h"
#include <string.h>
#include "I3D\I3d_frame.h"

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" int __stdcall dtaClose(int handle);

#define ANIM_VERSION          0x14  //version of the .5ds files LS3DF reads (name is a guess)

//----------------------------

// LS3DF 0x10061800
LS3D_RESULT LoadAnimation5ds(const char *fname, void **data, const _FILETIME *ftime){

   if(!fname)
      return I3DERR_INVALIDPARAMS;
   int h = dtaOpen(fname, 0);
   if(h < 0)
      return I3DERR_NOFILE;

   char id[4];
   id[0] = 0;
   dtaRead(h, id, sizeof(id));
   if(strcmp(id, "5DS")){
      dtaClose(h);
      return I3DERR_FILECORRUPTED;
   }
   DWORD version = 0;
   dtaRead(h, &version, 2);
   if(version != ANIM_VERSION){
      dtaClose(h);
      return I3DERR_BADVERSION;
   }
   _FILETIME file_time;
   dtaRead(h, &file_time, sizeof(file_time));
   if(ftime && CompareFileTime(ftime, &file_time)){
      dtaClose(h);
      return I3DERR_BADTIMESTAMP;
   }
   DWORD size = 0;
   dtaRead(h, &size, sizeof(size));
   BYTE *buf = new BYTE[size];
   if(!buf){
      dbgPrintf("!! Out of memory  load5ds.cpp  LoadAnimation5ds()  %s  datasize:%d", fname, size);
      dtaClose(h);
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   dtaRead(h, buf, size);
   dtaClose(h);
   *data = buf;
   return I3D_OK;
}

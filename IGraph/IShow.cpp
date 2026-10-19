#include <windows.h>
#include "IGraph\IShow.h"

//----------------------------

// LS3DF 0x100740e0
bool IShow::IsInit(){
   return init;
}

//----------------------------

// LS3DF 0x10074640
LS3D_RESULT IShow::GetRect(RECT *rc){
   if(!init)
      return I3DERR_NOTINITIALIZED;
   *rc = rect;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10074af0
REGION_STRUCT *IShow::GetRegions(){
   Sleep(0);
   return regions;
}

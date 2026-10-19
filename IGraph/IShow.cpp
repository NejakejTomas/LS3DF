#include <windows.h>
#include "IGraph\IShow.h"

//----------------------------

// LS3DF 0x100740e0
bool IShow::IsInit(){
   return init;
}

//----------------------------

// LS3DF 0x10074af0
REGION_STRUCT *IShow::GetRegions(){
   Sleep(0);
   return regions;
}

#include "LS3D.h"

                              //engine singletons (LS3DF 0x101c5294, 0x101c5298, 0x101c529c)
IGraph *pGlobalIGraph;
I3D_driver *pI3DDriver;
ISND_driver *pISndDriver;

//----------------------------

// LS3DF 0x1006b6d0
int __cdecl GetEngineVersion(){
   return 395;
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

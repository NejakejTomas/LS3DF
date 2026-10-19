#include "ISnd\IS_3Dlistener.h"

//----------------------------

// LS3DF 0x1007b190
LS3D_RESULT ISND_3Dlistener::SetDopplerFactor(float factor){
   ds_data.flDopplerFactor = factor;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b1a0
LS3D_RESULT ISND_3Dlistener::SetRolloffFactor(float factor){
   ds_data.flRolloffFactor = factor;
   return I3D_OK;
}

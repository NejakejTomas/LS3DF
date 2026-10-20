#include "ISnd\IS_3Dlistener.h"
#include "ISnd\IS_driver.h"
#include <string.h>

//----------------------------

// LS3DF 0x1007b060
ISND_3Dlistener::ISND_3Dlistener(){
   ref = 1;
   memset(&ds_data, 0, sizeof(ds_data));
   ds_data.flDistanceFactor = DS3D_DEFAULTDISTANCEFACTOR;
   ds_data.flDopplerFactor = DS3D_DEFAULTDOPPLERFACTOR;
   ds_data.flRolloffFactor = DS3D_DEFAULTROLLOFFFACTOR;
   ds_data.dwSize = sizeof(ds_data);
}

//----------------------------

// LS3DF 0x1007b0c0
int ISND_3Dlistener::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  this:0x%x  ISND_3Dlistener", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x1007b100
LS3D_RESULT ISND_3Dlistener::SetPos(const S_vector &pos){
   ds_data.vPosition.x = pos.x;
   ds_data.vPosition.y = pos.y;
   ds_data.vPosition.z = pos.z;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b120
LS3D_RESULT ISND_3Dlistener::SetDir(const S_vector &dir, const S_vector &up){
   ds_data.vOrientFront.x = dir.x;
   ds_data.vOrientFront.y = dir.y;
   ds_data.vOrientFront.z = dir.z;
   ds_data.vOrientTop.x = up.x;
   ds_data.vOrientTop.y = up.y;
   ds_data.vOrientTop.z = up.z;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b160
LS3D_RESULT ISND_3Dlistener::SetVelocity(const S_vector &velocity){
   ds_data.vVelocity.x = velocity.x;
   ds_data.vVelocity.y = velocity.y;
   ds_data.vVelocity.z = velocity.z;
   return I3D_OK;
}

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

//----------------------------

// LS3DF 0x1007b1b0
LS3D_RESULT ISND_3Dlistener::Update(){
   HRESULT hr = pISndDriver->ds_listener8->SetAllParameters(&ds_data, DS3D_IMMEDIATE);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}

#include "ISnd\IS_3Dlistener.h"
#include "ISnd\IS_driver.h"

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
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_UNKNOWN_80000005;
}

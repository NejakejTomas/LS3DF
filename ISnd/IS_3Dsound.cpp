#include "ISnd\IS_3Dsound.h"

#define PI 3.14159265358979323846f

//----------------------------

// LS3DF 0x1007b4f0
LS3D_RESULT ISND_3Dsound::SetDistances(float min, float max){
   if(lpDSB3D8){
      HRESULT hr = lpDSB3D8->SetMinDistance(min, DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_UNKNOWN_80000005;
      hr = lpDSB3D8->SetMaxDistance(max, DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_UNKNOWN_80000005;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b540
LS3D_RESULT ISND_3Dsound::SetCone(float in_angle, float out_angle){
   if(lpDSB3D8){
      HRESULT hr = lpDSB3D8->SetConeAngles(DWORD(in_angle * (180.0f / PI)), DWORD(out_angle * (180.0f / PI)), DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_UNKNOWN_80000005;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b590
LS3D_RESULT ISND_3Dsound::SetOutVolume(float out_vol){
   if(lpDSB3D8){
      HRESULT hr = lpDSB3D8->SetConeOutsideVolume(long((1.0f - out_vol) * (float)DSBVOLUME_MIN), DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_UNKNOWN_80000005;
   }
   return I3D_OK;
}

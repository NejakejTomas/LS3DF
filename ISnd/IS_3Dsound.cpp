#include "ISnd\IS_3Dsound.h"

//----------------------------

// LS3DF 0x1007b370
ISND_3Dsound::ISND_3Dsound():
   is_3d_init(false),
   lpDSB3D8(NULL)
{}

//----------------------------

// LS3DF 0x1007b420
bool ISND_3Dsound::Is3DInit() const{
   return is_3d_init;
}

//----------------------------

// LS3DF 0x1007b4f0
LS3D_RESULT ISND_3Dsound::SetDistances(float min, float max){
   if(lpDSB3D8){
      HRESULT hr = lpDSB3D8->SetMinDistance(min, DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_GENERIC;
      hr = lpDSB3D8->SetMaxDistance(max, DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_GENERIC;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b540
LS3D_RESULT ISND_3Dsound::SetCone(float in_angle, float out_angle){
   if(lpDSB3D8){
                              //57.295784f, not 180.0f / PI (one bit more; same in LS3D)
      HRESULT hr = lpDSB3D8->SetConeAngles(DWORD(in_angle * 57.295784f), DWORD(out_angle * 57.295784f), DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_GENERIC;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b590
LS3D_RESULT ISND_3Dsound::SetOutVolume(float out_vol){
   if(lpDSB3D8){
      HRESULT hr = lpDSB3D8->SetConeOutsideVolume(long((1.0f - out_vol) * (float)DSBVOLUME_MIN), DS3D_IMMEDIATE);
      if(FAILED(hr))
         return I3DERR_GENERIC;
   }
   return I3D_OK;
}

#include "I3d_interpolator.h"
#include <stddef.h>

//----------------------------

// LS3DF 0x1001d2f0
void I3D_interpolator::SetPoseBlend(float blend){
   pose_blend = blend;
}

//----------------------------

// LS3DF 0x1001e8c0
void I3D_IPolSet::SetPoseBlend(float blend){
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++)
      (*ips)->SetPoseBlend(blend);
   changed = true;
}

//----------------------------

// LS3DF 0x1001e960
float I3D_IPolSet::GetPoseBlend() const{
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++){
      if((*ips)->pose)
         return (*ips)->pose_blend;
   }
   return 0.0f;
}

//----------------------------

// LS3DF 0x1001e9a0
void I3D_IPolSet::ResetAllPoses(){
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++){
      if((*ips)->pose)
         (*ips)->SetPose(NULL);
   }
   changed = true;
}

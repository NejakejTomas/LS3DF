#include "I3D\I3d_user.h"

//----------------------------

// LS3DF 0x1005a1a0
LS3D_RESULT I3D_user::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   const I3D_user *usr = (const I3D_user*)src;
   if(usr->type == FRAME_USER)
      add_data = usr->add_data;
   return I3D_frame::Duplicate(src);
}

//----------------------------

#include "I3D\I3d_model.h"

//----------------------------

// LS3DF 0x10033a20
LS3D_RESULT I3D_model::SetAnimOptions(unsigned int stage, I3D_ANIMOPTIONS options){
   if(stage >= MAX_ANIM_STAGES)
      return I3DERR_INVALIDPARAMS;
   if(!anim_stages)
      return I3DERR_OBJECTNOTFOUND;
   anim_stages[stage].options = options;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10033fd0
LS3D_RESULT I3D_model::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   LS3D_RESULT ir = I3D_frame::Duplicate(src);
   if(I3D_FAIL(ir))
      return ir;
   if(((I3D_model*)src)->type == FRAME_MODEL)
      return DuplicateHierarchy((I3D_model*)src);
   return ir;
}

//----------------------------

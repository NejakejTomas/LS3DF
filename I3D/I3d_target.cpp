#include "I3D\I3d_target.h"

//----------------------------

// LS3DF 0x10059680
LS3D_RESULT I3D_target::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   const I3D_target *src_target = (I3D_target*)src;
   if(src_target->type != FRAME_TARGET)
      return I3D_OK;
   target_flags = src_target->target_flags;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10059880
I3D_target *I3D_target::GetTarget(I3D_frame *frm){
   I3D_target **targets = &globalTargetList[0];
   for(int i = globalTargetList.size(); i--; targets++){
      I3D_frame **frames = &(*targets)->frames[0];
      for(int j = (*targets)->frames.size(); j--; frames++){
         if(*frames == frm)
            return *targets;
      }
   }
   return NULL;
}

//----------------------------

// LS3DF 0x100598d0
void I3D_target::DeleteFromAnyTarget(I3D_frame *frm){
   I3D_target **targets = &globalTargetList[0];
   for(int i = globalTargetList.size(); i--; targets++){
      I3D_frame **frames = &(*targets)->frames[0];
      for(int j = (*targets)->frames.size(); j--; frames++){
         if(*frames == frm){
            (*targets)->DeleteFromTarget(*frames);
            return;
         }
      }
   }
}

//----------------------------

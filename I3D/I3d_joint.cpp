#include "I3d_joint.h"
#include "I3d_singlemesh.h"

                              //from rw_data.dll and the loader (not decompiled yet)
extern "C" int __stdcall dtaRead(int handle, void *buf, int len);
extern int LoadImageHandle;

//----------------------------

// LS3DF 0x1001ed30
I3D_joint::I3D_joint(){
   type = FRAME_JOINT;
                              //default box: 1 cm cube (guess)
   box_matrix.Identity();
   box_matrix(0, 0) = box_matrix(1, 1) = box_matrix(2, 2) = .01f;
   box_world_matrix = box_matrix;
   jnt_flags = 0;
   joint_index = 0;
   smesh = NULL;
}

//----------------------------

                              //original bug: the slot is cleared also without a joint list (see
                              // docs/original-bugs.md)
// LS3DF 0x1001ede0
I3D_joint::~I3D_joint(){
   I3D_singlemesh *owner = smesh;
   if(owner){
      int index = joint_index;
      if(owner->joints && owner->joints[index])
         owner->joints[index]->smesh = NULL;
      owner->joints[index] = NULL;
   }
}

//----------------------------

// LS3DF 0x1001ee30
void I3D_joint::UpdateV(){
   if(!(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)))
      return;
   jnt_flags &= ~JNTF_001C;
   if((frm_flags & FRMF_CHANGED_2) && smesh){
                              //the single mesh must update its vertices and bounds
      smesh->SetJointsChanged();
      smesh->DiscardHRBoundVol();
      smesh->frm_flags = (smesh->frm_flags & ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID)) |
         FRMF_CHANGED_2;
   }
}

//----------------------------

// LS3DF 0x1001eeb0
LS3D_RESULT I3D_joint::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   const I3D_joint *jnt = (const I3D_joint*)src;
   if(jnt->type == FRAME_JOINT){
      box_matrix = jnt->box_matrix;
      jnt_flags = jnt->jnt_flags & JNTF_0001;
      joint_index = jnt->joint_index;
   }
   return I3D_frame::Duplicate(src);
}

//----------------------------

// LS3DF 0x1001ef10
void I3D_joint::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &box_matrix, sizeof(box_matrix) + sizeof(joint_index));
   jnt_flags = JNTF_0001;
}
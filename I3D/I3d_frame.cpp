#include "I3D\I3d_frame.h"
#include "I3D\I3d_visual.h"

                              //fast-find tree helpers (names from LS3D publics)
int OFFD_NumFrames;           //LS3DF 0x100c002c
I3D_frame **OFFD_pFrameList;  //LS3DF 0x100bfc6c
int OFFD_ListUsed;            //LS3DF 0x100bfd9c

//----------------------------

// LS3DF 0x1001aae0
int I3D_frame::Release(){
   if(--ref > 0)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// LS3DF 0x1001b3c0
void I3D_frame::SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask){
   msg_mask &= FRMF_CALLBACK_MASK;
   if(!cb){
      frm_flags &= ~msg_mask;
      return;
   }
   callback = cb;
   frm_flags |= msg_mask;
}

//----------------------------

// LS3DF 0x1001b400
void I3D_frame::SetOn(bool on){
   if(on)
      frm_flags |= FRMF_ON;
   else
      frm_flags &= ~FRMF_ON;
}

//----------------------------

// LS3DF 0x1001b680
void I3D_frame::OFFD_CountFrames_(){
   if(ff_left)
      ff_left->OFFD_CountFrames_();
   ++OFFD_NumFrames;
   if(ff_right)
      ff_right->OFFD_CountFrames_();
}

//----------------------------

// LS3DF 0x1001b6b0
void I3D_frame::AlphabeticalListOfFrames_(){
   if(ff_left)
      ff_left->AlphabeticalListOfFrames_();
   OFFD_pFrameList[OFFD_ListUsed++] = this;
   if(ff_right)
      ff_right->AlphabeticalListOfFrames_();
}

//----------------------------

// LS3DF 0x1001bfd0
I3D_frame *I3D_frame::GetChild(int index) const{
   if(index >= num_children)
      return NULL;
   for(I3D_frame *frm = first_child; frm; frm = frm->next_sibling){
      if(!index--)
         return frm;
   }
   dbgPrintf("!! Child frame not found  I3D_frame::GetChild()");
   return NULL;
}

//----------------------------

// LS3DF 0x1001c310
I3DENUMRET I3DAPI FindChildCallBack(I3D_frame *frm, unsigned int user){
   *(I3D_frame**)user = frm;
   return I3DENUMRET_CANCEL;
}

//----------------------------

// LS3DF 0x1001c330
I3D_frame *I3D_frame::FindChildFrame(const char *name, unsigned int flags) const{
   I3D_frame *frm = NULL;
   EnumFrames(FindChildCallBack, (unsigned int)&frm, flags, name);
   return frm;
}

//----------------------------

// LS3DF 0x1001c9a0
void I3D_frame::UpdateChildren(){
   unsigned int changed = frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2);
   if(changed){
      ++change_count;
      if(type == FRAME_VISUAL){
         I3D_visual *vis = (I3D_visual*)this;
         if(!(vis->vis_flags & VISF_0040))
            vis->vis_flags &= ~VISF_40000;
      }
   }
   for(I3D_frame *frm = first_child; frm; frm = frm->next_sibling){
      if(changed)
         frm->frm_flags = (frm->frm_flags & ~(FRMF_HR_BOUND_VALID_W | FRMF_WMAT_VALID)) | FRMF_CHANGED;
      frm->UpdateChildren();
      frm->UpdateV();
      if(frm->frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)){
         frm->frm_flags &= ~(FRMF_CHANGED | FRMF_CHANGED_2);
         frm_flags = (frm_flags & ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID)) | FRMF_CHANGED;
      }
   }
}

//----------------------------

// LS3DF 0x1001cc00
void I3D_frame::DiscardHRBoundVol(){
   if(type == FRAME_SECTOR)
      return;
   frm_flags &= ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID);
   for(I3D_frame *frm = parent; frm; frm = frm->parent){
      if(!(frm->frm_flags & FRMF_HR_BOUND_VALID))
         break;
      if(frm->type == FRAME_SECTOR)
         break;
      frm->frm_flags &= ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID);
   }
}

//----------------------------

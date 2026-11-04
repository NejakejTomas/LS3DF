#include "I3D\I3d_target.h"
#include "I3D\Load.h"
                              //declares operator delete throw(): ~I3D_target then has no exception frame, as in
                              // LS3DF (the original file must have got <new> through another header)
#include <new>

// LS3DF 0x10059440 `dynamic initializer for 'globalTargetList''
C_list<I3D_target*> globalTargetList(32); //LS3DF 0x101b50b8

//----------------------------

// LS3DF 0x10059490
I3D_target::I3D_target():
   frames(32)
{
   type = FRAME_TARGET;
   I3D_target *target = this;
   globalTargetList.push_back(target);
   target_flags = TGTF_LOOK_AT;
}

//----------------------------

// LS3DF 0x100595b0
I3D_target::~I3D_target(){
   I3D_frame **frms = frames.begin();
   for(int i = frames.size(); i; i--, frms++)
      (*frms)->frm_flags &= ~FRMF_TARGET;
   I3D_target *target = this;
   globalTargetList.fast_pop(target);
}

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

// LS3DF 0x100596d0
void I3D_target::SetTargetFlags(unsigned int flags){
   target_flags = flags;
   UpdateFrames();
}

//----------------------------

// LS3DF 0x100596f0
void I3D_target::AddToTarget(I3D_frame *frm){
   if(frm == this)
      return;
   if(frm->frm_flags & FRMF_TARGET){
                              //remove it from its old target
      I3D_target **targets = &globalTargetList[0];
      for(int i = globalTargetList.size(); i--; targets++){
         I3D_frame **frms = &(*targets)->frames[0];
         for(int j = (*targets)->frames.size(); j--; frms++){
            if(*frms == frm){
               (*targets)->DeleteFromTarget(*frms);
               goto removed;
            }
         }
      }
   }
removed:
   frames.push_back(frm);
   frm->frm_flags |= FRMF_TARGET;
}

//----------------------------

// LS3DF 0x100597f0
LS3D_RESULT I3D_target::DeleteFromTarget(I3D_frame *frm){
   if(frames.fast_pop(frm)){
      if(frm)
         frm->frm_flags &= ~FRMF_TARGET;
      return I3D_OK;
   }
   return I3DERR_OBJECTNOTFOUND;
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

// LS3DF 0x10059920
void I3D_target::UpdateV(){
   if(!(frm_flags & FRMF_ON))
      return;
   if(!(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)))
      return;
   UpdateTargetList.push_back(this);
}

//----------------------------

                              //not 100%: 'this' is in edi and the frame of the look-at branch in esi (LS3DF:
                              // the other way round), and the inverse's temporary is copied before the
                              // pushes; the code order matches
// LS3DF 0x100599b0
void I3D_target::UpdateFrames(){
   if(!frames.size())
      return;
   S_vector pos = GetMatrix()(3);
   I3D_frame **frms = frames.begin();
   for(int i = frames.size(); i; i--, frms++){
      if(target_flags & TGTF_LOOK_AT){
         S_vector dir;
         dir = pos - (*frms)->GetMatrix()(3);
         dir.Normalize();
         S_vector curr_dir = (*frms)->GetWorldDir();
         if(fabs(curr_dir.x - dir.x) > MRG_ZERO || fabs(curr_dir.y - dir.y) > MRG_ZERO ||
            fabs(curr_dir.z - dir.z) > MRG_ZERO){
            (*frms)->SetWorldDir(dir, 0.0f);
            (*frms)->Update();
         }
      }else
      if(target_flags & (TGTF_COPY_DIR | TGTF_COPY_POS | TGTF_COPY_SCALE)){
         I3D_frame *prnt = (*frms)->GetParent();
         if(prnt){
                              //the target's matrix in the space of the frame's parent
            S_matrix m = prnt->GetMatrix();
            m.Inverse(S_matrix(m));
            m = GetMatrix() * m;
            if(target_flags & TGTF_COPY_POS)
               (*frms)->SetPos(m(3));
            if(target_flags & TGTF_COPY_SCALE)
               (*frms)->SetScale(m.GetScale());
            if(target_flags & TGTF_COPY_DIR){
               I3D_frame *frm = *frms;
               frm->f_matrix.SetDir3(m(2), m(1));
               frm->frm_flags &= ~(FRMF_0004 | FRMF_0008 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
               frm->frm_flags |= FRMF_0010 | FRMF_CHANGED_2;
            }
         }else{
            const S_matrix &tm = GetMatrix();
            I3D_frame *frm = *frms;
            frm->f_matrix = tm;
            frm->scale = frm->f_matrix.GetScale();
            frm->frm_flags &= ~(FRMF_0008 | FRMF_WMAT_VALID);
            frm->frm_flags |= FRMF_0004 | FRMF_0010 | FRMF_CHANGED_2;
         }
      }
   }
}

//----------------------------
                              //LS3DF has no own code: folded with the other empty functions (linker)
// LS3DF 0x10088540
void I3D_target::SaveImage(){
}

//----------------------------

// LS3DF 0x10059f10
void I3D_target::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &target_flags, 2);
   int num_frames = 0;
   dtaRead(LoadImageHandle, &num_frames, 1);
   if(!num_frames)
      return;
                              //LoadImage (load4ds.cpp) turns the frame IDs into frames
   LoadTargetList.push_back(this);
   frames.reserve(num_frames);
   while(num_frames--){
      int frame_id = 0;
      dtaRead(LoadImageHandle, &frame_id, 2);
      if(frame_id)
         frames.push_back((I3D_frame*)frame_id);
   }
}

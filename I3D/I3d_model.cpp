#include "I3D\I3d_model.h"

//----------------------------

// LS3DF 0x10033410
I3D_model::I3D_model():
   frames(32)
{
   unknown_154 = 0;
   ipol_set = NULL;
   type = FRAME_MODEL;
}

//----------------------------

// LS3DF 0x10033720
LS3D_RESULT I3D_model::DeleteFrame(I3D_frame *frm){
   if(frames.fast_pop(frm)){
      frm->owner = NULL;
      if(frm->ref > 0)
         frm->Release();
      return I3D_OK;
   }
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x10033860
I3D_animation_set *I3D_model::GetAnimationSet(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return NULL;
   if(!ipol_set)
      return NULL;
   return ipol_set->stages[stage].anim_set;
}

//----------------------------

// LS3DF 0x10033890
void I3D_model::StopAnimation(unsigned int stage){
   if(stage < IPOL_NUM_STAGES && ipol_set)
      ipol_set->stages[stage].is_on = false;
}

//----------------------------

// LS3DF 0x100338c0
void I3D_model::StartAnimation(unsigned int stage){
   if(stage < IPOL_NUM_STAGES && ipol_set)
      ipol_set->stages[stage].is_on = true;
}

//----------------------------

// LS3DF 0x100338f0
LS3D_RESULT I3D_model::SetAnimBlend(unsigned int stage, float blend){
   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   I3D_IPolSet *set = ipol_set;
   if(!set)
      return I3DERR_OBJECTNOTFOUND;
   float clamped_blend = blend;
   if(blend < 0.0f)
      clamped_blend = 0.0f;
   else
   if(blend > 1.0f)
      clamped_blend = 1.0f;
   set->stages[stage].blend = clamped_blend;
   set->changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10033970
float I3D_model::GetAnimBlend(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return 0.0f;
   if(!ipol_set)
      return 0.0f;
   return ipol_set->stages[stage].blend;
}

//----------------------------

// LS3DF 0x100339b0
LS3D_RESULT I3D_model::SetAnimTime(unsigned int stage, int time){
   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   I3D_IPolSet *set = ipol_set;
   if(!set)
      return I3DERR_OBJECTNOTFOUND;
   set->stages[stage].curr_time = time;
   set->stages[stage].new_time = time;
   set->changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100339f0
int I3D_model::GetAnimTime(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return 0;
   if(!ipol_set)
      return 0;
   return ipol_set->stages[stage].curr_time;
}

//----------------------------

// LS3DF 0x10033a20
LS3D_RESULT I3D_model::SetAnimOptions(unsigned int stage, I3D_ANIMOPTIONS options){
   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   if(!ipol_set)
      return I3DERR_OBJECTNOTFOUND;
   ipol_set->stages[stage].options = options;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10033a60
I3D_ANIMOPTIONS I3D_model::GetAnimOptions(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return (I3D_ANIMOPTIONS)0;
   if(!ipol_set)
      return (I3D_ANIMOPTIONS)0;
   return ipol_set->stages[stage].options;
}

//----------------------------

// LS3DF 0x10033a90
bool I3D_model::AnimIsOn(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return false;
   if(!ipol_set)
      return false;
   return ipol_set->stages[stage].is_on;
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

// LS3DF 0x10034010
void I3D_model::Tick(int time){
   if(ipol_set && ipol_set->interpolators.size()){
      ipol_set->Tick(time);
      Update();
   }
}

//----------------------------

// LS3DF 0x10034040
void I3D_model::Tick(const int *const times){
   if(ipol_set){
      ipol_set->Tick(times);
      Update();
   }
}

//----------------------------

// LS3DF 0x10034070
void I3D_model::ResetAllPoses(){
   if(ipol_set)
      ipol_set->ResetAllPoses();
}

//----------------------------

// LS3DF 0x10034090
int I3D_model::NumInterpolators() const{
   if(!ipol_set)
      return 0;
   return ipol_set->interpolators.size();
}

//----------------------------

// LS3DF 0x100340b0
I3D_interpolator *const *I3D_model::GetInterpolators() const{
   if(!ipol_set)
      return NULL;
   return ipol_set->interpolators.begin();
}

//----------------------------

// LS3DF 0x100342b0
LS3D_RESULT I3D_model::SetPoseBlend(float blend){
   if(!ipol_set)
      return I3DERR_OBJECTNOTFOUND;
   ipol_set->SetPoseBlend(blend);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10034310
float I3D_model::GetPoseBlend() const{
   if(!ipol_set)
      return 0.0f;
   return ipol_set->GetPoseBlend();
}

//----------------------------

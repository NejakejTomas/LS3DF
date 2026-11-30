#include <string.h>
#include "I3D\I3d_model.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_target.h"
#include "I3D\I3d_shadow.h"
#include "I3D\Load.h"

//----------------------------

// LS3DF 0x10033410
I3D_model::I3D_model():
   frames(32)
{
   file_name = NULL;
   ipol_set = NULL;
   type = FRAME_MODEL;
}

//----------------------------

// LS3DF 0x10033480
I3D_model::~I3D_model(){
   Close();
}

//----------------------------

// LS3DF 0x10033500
void I3D_model::Close(){
   delete ipol_set;
   ipol_set = NULL;
   I3D_frame **frms = frames.begin();
   for(int i = frames.size(); i; i--, frms++){
      (*frms)->owner = NULL;
      (*frms)->Release();
   }
   frames.reset();
   if(file_name){
      int *ref = (int*)file_name - 1;
      if(--*ref <= 0)
         delete ref;
      file_name = NULL;
   }
   DiscardHRBoundVol();
}

//----------------------------

// LS3DF 0x100335a0
LS3D_RESULT I3D_model::Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context){
   Close();
                              //frames of a named model get the model name later (SetName), they don't go
                              // into the fast-find tree under their own names
   int save_ff_tree = renderState[RS_FF_TREE];
   if(*GetName())
      renderState[RS_FF_TREE] = false;
   LS3D_RESULT ret = LoadHierarchy(fname, flags, cb, context, this);
   renderState[RS_FF_TREE] = save_ff_tree;
   if(I3D_FAIL(ret))
      return ret;
                              //keep the file name: reference count, then the text
   int *ref = (int*)new char[sizeof(int) + strlen(fname) + 1];
   if(!ref){
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   *ref = 1;
   file_name = (char*)(ref + 1);
   strcpy(file_name, fname);
   if(!*GetName())
      return I3D_OK;
   return SetName();
}

//----------------------------

// LS3DF 0x10033680
void I3D_model::AddFrame(I3D_frame *frm){
   ++frm->ref;
   frm->DeleteFromOwner();
   frames.push_back(frm);
   frm->owner = this;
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

                              //(unlike I3D_scene::SetAnimation, the stage is not checked)
// LS3DF 0x100337b0
LS3D_RESULT I3D_model::SetAnimation(I3D_animation_set *set, unsigned int stage, float blend,
   I3D_ANIMOPTIONS options){

   if(!ipol_set){
      ipol_set = new I3D_IPolSet(this);
      if(!ipol_set){
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
   }
   return ipol_set->SetAnimation(set, stage, blend, options);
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
      return I3DANIMOP_SET;
   if(!ipol_set)
      return I3DANIMOP_SET;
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

                              //the frm locals keep this function over the /Ob2 inline limit: LS3DF calls it
                              // (docs/codegen.md, "Inlining")
// LS3DF 0x10033ac0
LS3D_RESULT I3D_model::SetName(){
   I3D_frame **frms = frames.begin();
   const char *model_name = GetName();
   if(*model_name){
      for(int i = frames.size(); i > 0; i--, frms++){
         I3D_frame *frm = *frms;
         LS3D_RESULT ir = frm->SetModelName(model_name);
         if(I3D_FAIL(ir))
            return ir;
      }
   }else{
      for(int i = frames.size(); i > 0; i--, frms++){
         I3D_frame *frm = *frms;
         LS3D_RESULT ir = frm->ResetModelName();
         if(I3D_FAIL(ir))
            return ir;
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10033b30
LS3D_RESULT I3D_model::SetName(const char *new_name){
   LS3D_RESULT ir = I3D_frame::SetName(new_name);
   if(!I3D_FAIL(ir))
      ir = SetName();
   return ir;
}

//----------------------------

                              //frame copied by duplicateChildren that is in a target's list (name is ours)
struct S_dupl_target{
   I3D_frame *frm;            //the copy
   I3D_target *target;        //target of the original frame (its copy is found by name)
};

                              //state of DuplicateHierarchy, filled by duplicateChildren (names are ours)
// LS3DF 0x10033b50 `dynamic initializer for 'dupl_targets''
static C_list<S_dupl_target> dupl_targets(16);
static S_dupl_target dupl_target;
// LS3DF 0x10033ba0 `dynamic initializer for 'copy_shd_list''
static C_list<I3D_shadow*> copy_shd_list(32); //copied shadows (hash-fitted name)
static I3D_model *copy_src_model;   //written, not read (hash-fitted name)
static I3D_model *dupl_model; //the model which gets the copied frames

//----------------------------

                              //copy the children of src (and their subtrees) to dst, except models; the copies
                              // are added to dupl_model, targets and shadows are kept for DuplicateHierarchy
// LS3DF 0x10033bf0
LS3D_RESULT __fastcall duplicateChildren(I3D_frame *dst, I3D_frame *src){
   for(I3D_frame *child = src->GetFirstChild(); child; child = child->GetNextSibling()){
      I3D_frame *dup;
      if(child->GetType() == FRAME_VISUAL)
         dup = pI3DDriver->CreateVisual((I3D_VISUAL_TYPE)((I3D_visual*)child)->visual_type);
      else
      if(child->GetType() == FRAME_MODEL)
         continue;
      else
         dup = pI3DDriver->CreateFrame(child->GetType());
      if(!dup)
         return I3DERR_OUTOFMEM;
      LS3D_RESULT ir = dup->Duplicate(child);
      if(I3D_FAIL(ir))
         return ir;
      if(child->GetFrameFlags() & FRMF_TARGET){
         dupl_target.target = I3D_target::GetTarget(child);
         dupl_target.frm = dup;
         dupl_targets.push_back(dupl_target);
      }
      if(dup->GetType() == FRAME_SHADOW)
         copy_shd_list.push_back((I3D_shadow*)dup);
      dst->AddChild(dup);
      dupl_model->AddFrame(dup);
      dup->Release();
      ir = duplicateChildren(dup, child);
      if(child->GetType() == FRAME_VISUAL){
         I3D_VISUAL_TYPE vis_type = (I3D_VISUAL_TYPE)((I3D_visual*)child)->visual_type;
         if(vis_type == I3D_VISUAL_SINGLEMESH || vis_type == I3D_VISUAL_SINGLEMORPH){
                              //the joints are copied now
            ((I3D_singlemesh*)dup)->DBuild();
         }
      }
      if(I3D_FAIL(ir))
         return ir;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10033e10
LS3D_RESULT I3D_model::DuplicateHierarchy(I3D_model *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   Close();
   if(src->file_name){
      file_name = src->file_name;
      ++((int*)file_name)[-1];
   }
                              //the copies get the model name later (SetName), they don't go into the
                              // fast-find tree under their own names
   int save_ff_tree = renderState[RS_FF_TREE];
   renderState[RS_FF_TREE] = false;
   dupl_targets.reset();
   copy_shd_list.reset();
   dupl_model = this;
   copy_src_model = src;
   LS3D_RESULT ir = duplicateChildren(this, src);
   renderState[RS_FF_TREE] = save_ff_tree;
   if(I3D_FAIL(ir))
      return ir;
   ir = SetName();
                              //add the copied frames to the copies of their targets
   S_dupl_target *dt = dupl_targets.begin();
   for(int i = dupl_targets.size(); i; i--, dt++){
      const I3D_target *target = dt->target;
      const char *target_name = target->orig_name ? target->orig_name : "";
      I3D_frame **frms = frames.begin();
      for(int j = frames.size(); j--; frms++){
         const I3D_frame *frm = *frms;
         if(!strcmp(frm->orig_name ? frm->orig_name : "", target_name)){
                              //(the original checks for NULL after reading the name)
            if(*frms)
               ((I3D_target*)*frms)->AddToTarget(dt->frm);
            break;
         }
      }
   }
                              //the copied shadows find their meshes again
   I3D_shadow **shd = copy_shd_list.begin();
   for(i = copy_shd_list.size(); i; i--, shd++){
      if((*shd)->parent)
         (*shd)->SetTo((*shd)->parent);
   }
   Update();
   if(src->ipol_set)
      SetAnimation(src->ipol_set->stages[0].anim_set, 0, 1.0f, I3DANIMOP_SET);
   return ir;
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

// LS3DF 0x100340d0
LS3D_RESULT I3D_model::SetPose(I3D_pose_set *const set){
   if(!ipol_set){
      ipol_set = new I3D_IPolSet(this);
      if(!ipol_set){
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
   }
   return ipol_set->SetPose(set);
}

//----------------------------

// LS3DF 0x10034170
LS3D_RESULT I3D_model::SetPose(I3D_frame *const frm, I3D_pose *pose){
   if(!ipol_set){
      ipol_set = new I3D_IPolSet(this);
      if(!ipol_set){
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
   }
   return ipol_set->SetPose(frm, pose);
}

//----------------------------

// LS3DF 0x10034210
LS3D_RESULT I3D_model::SetPose(const char *name, I3D_pose *pose){
   if(!ipol_set){
      ipol_set = new I3D_IPolSet(this);
      if(!ipol_set){
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
   }
   return ipol_set->SetPose(name, pose);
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

// LS3DF 0x100342e0
LS3D_RESULT I3D_model::SetPoseBlend(float blend, I3D_pose_set *const set){
   if(!ipol_set)
      return I3DERR_OBJECTNOTFOUND;
   return ipol_set->SetPoseBlend(blend, set);
}

//----------------------------

// LS3DF 0x10034310
float I3D_model::GetPoseBlend() const{
   if(!ipol_set)
      return 0.0f;
   return ipol_set->GetPoseBlend();
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before the template copies, so that
                              // the header initializer (zero_vec) comes before the C_list destructor's copy as
                              // in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------

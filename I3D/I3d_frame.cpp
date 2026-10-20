#include "I3D\I3d_frame.h"
#include "I3D\I3d_visual.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_target.h"
#include <string.h>
#include <math.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);

                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern LS3D_RESULT ImageErrFlg;


                              //fast-find tree helpers (names from LS3D publics)
int OFFD_NumFrames;           //LS3DF 0x100c002c
I3D_frame **OFFD_pFrameList;  //LS3DF 0x100bfc6c
int OFFD_ListUsed;            //LS3DF 0x100bfd9c

I3D_frame *pFFRoot;           //LS3DF 0x100bfc68
int ff_tree_changes;          //LS3DF 0x100c0044
int ff_tree_enabled;          //LS3DF 0x100bfd64
I3D_frame *enum_deleted_frame;   //LS3DF 0x100c0028
                              //true while Update runs the targets of UpdateTargetList (name is a guess)
bool updating_targets;        //LS3DF 0x100c0048

//----------------------------

                              //not 100%: store order differs (LS3DF keeps the source order of the
                              // stores, we move the zero stores into the copy of scale)
// LS3DF 0x1001a7f0
I3D_frame::I3D_frame(){
   ref = 1;
   type = FRAME_NULL;
   parent = NULL;
   first_child = NULL;
   unknown_128 = 0;
   next_sibling = NULL;
   num_children = 0;
   f_matrix.Identity();
   matrix.Identity();
   change_count = 0;
   scale = S_vector(1.0f, 1.0f, 1.0f);
   rot.v.z = 0.0f;
   rot.v.y = 0.0f;
   rot.v.x = 0.0f;
   rot.s = 1.0f;
   unknown_114 = 1.0f;
   owner = NULL;
   callback = NULL;
   unknown_08 = 0;
   name = NULL;
   orig_name = NULL;
   property = NULL;
   hr_bound.bbox.Invalidate();
   hr_bound.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   hr_bound.bsphere.radius = 0.0f;
   hr_bound_w.bbox.Invalidate();
   hr_bound_w.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   hr_bound_w.bsphere.radius = 0.0f;
   frm_flags = FRMF_ON | FRMF_0004 | FRMF_0008 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_CHANGED_2;
   unknown_130 = 0;
   ff_left = NULL;
   ff_right = NULL;
   unknown_13c = -1;
}

//----------------------------

// LS3DF 0x1001aae0
int I3D_frame::Release(){
   if(--ref > 0)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// Set the rotation from a direction and a roll angle.
                              //not 100%: stack slots of the temporaries differ (same code otherwise)
// LS3DF 0x1001ab50
void I3D_frame::SetDir(const S_vector &dir, float roll){
   float pitch = 0.0f, yaw = 0.0f;
   if(fabs(dir.x) > 1e-5f){
      if(fabs(dir.y) > 1e-5f){
         float f = dir.y / dir.Magnitude();
         if(fabs(f) < 1.0f)
            pitch = (float)asin(f);
         else
            pitch = f > 0.0f ? PI*.5f : -PI*.5f;
      }
      if(fabs(dir.z) >= 1e-5f){
         yaw = (float)atan(-dir.x / dir.z);
         if(dir.z < 0.0f)
            yaw += PI;
      }else
      if(dir.x > 0.0f)
         yaw = -PI*.5f;
      else
      if(dir.x < 0.0f)
         yaw = PI*.5f;
   }else{
      if(fabs(dir.y) > 1e-5f){
         float f = dir.y / dir.Magnitude();
         if(fabs(f) < 1.0f)
            pitch = (float)asin(f);
         else
            pitch = f > 0.0f ? PI*.5f : -PI*.5f;
      }
      if(dir.z < 0.0f)
         yaw = PI;
   }
   S_quat q_pitch, q_yaw, q_roll;
   q_pitch.Make(S_vector(1.0f, 0.0f, 0.0f), pitch);
   q_yaw.Make(S_vector(0.0f, 1.0f, 0.0f), yaw);
   q_roll.Make(S_vector(0.0f, 0.0f, 1.0f), roll);
   rot = q_roll * q_pitch * q_yaw;
   frm_flags &= ~(FRMF_0004 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
   frm_flags |= FRMF_0008 | FRMF_CHANGED_2;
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

// LS3DF 0x1001b430
void I3D_frame::RemoveFromFFTree(){
   frm_flags &= ~FRMF_IN_FF_TREE;
   if(!name)
      return;
   if(pI3DDriver->FindFrameFast_(name, this) == this){
                              //link of the parent which points to this frame
      I3D_frame *up = pFFLastUp_;
      I3D_frame **link;
      if(this == pFFRoot)
         link = &pFFRoot;
      else
         link = (up->ff_left == this) ? &up->ff_left : &up->ff_right;
      if(ff_right){
                              //right subtree takes the place, left subtree goes to its leftmost frame
         *link = ff_right;
         if(ff_left){
            I3D_frame *frm = ff_right;
            while(frm->ff_left)
               frm = frm->ff_left;
            frm->ff_left = ff_left;
         }
      }else
         *link = ff_left;
   }else
      dbgPrintf(" !! RemoveFromFFTree error! Can not remove frame %s !! ", name);
   ff_left = NULL;
   ff_right = NULL;
}

//----------------------------

// LS3DF 0x1001b500
void I3D_frame::AddToFFTree(){
   ++ff_tree_changes;
   if(!pFFRoot)
      pFFRoot = this;
   else{
      I3D_frame *frm = pFFRoot;
      for(;;){
         int cmp = strcmp(name, frm->name);
         if(cmp < 0){
            if(!frm->ff_left){
               frm->ff_left = this;
               break;
            }
            frm = frm->ff_left;
         }else
         if(!cmp){
                              //same name: put it after the last frame with this name
            while(frm->ff_right && !strcmp(name, frm->ff_right->name))
               frm = frm->ff_right;
            ff_right = frm->ff_right;
            frm->ff_right = this;
            break;
         }else{
            if(!frm->ff_right){
               frm->ff_right = this;
               break;
            }
            frm = frm->ff_right;
         }
      }
   }
   frm_flags |= FRMF_IN_FF_TREE;
}

//----------------------------
                              //inline: LS3DF has its body also inside OFFD_CountFrames
// LS3DF 0x1001b680
inline void I3D_frame::OFFD_CountFrames_(){
   if(ff_left)
      ff_left->OFFD_CountFrames_();
   ++OFFD_NumFrames;
   if(ff_right)
      ff_right->OFFD_CountFrames_();
}

//----------------------------

// LS3DF 0x1001b600
int I3D_frame::OFFD_CountFrames(){
   OFFD_NumFrames = 1;
   if(ff_left)
      ff_left->OFFD_CountFrames_();
   if(ff_right)
      ff_right->OFFD_CountFrames_();
   return OFFD_NumFrames;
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

// LS3DF 0x1001b6f0
LS3D_RESULT I3D_frame::SetName(const char *new_name){
   if(name == new_name)
      return I3D_OK;
   if(name && new_name && !strcmp(name, new_name))
      return I3D_OK;
   if(frm_flags & FRMF_IN_FF_TREE)
      RemoveFromFFTree();
   delete[] name;
   if(!new_name){
      name = NULL;
      orig_name = NULL;
      return I3D_OK;
   }
   name = new char[strlen(new_name) + 1];
   if(!name){
      dbgPrintf("!! Out of memory  I3D_frame::SetName()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   strcpy(name, new_name);
   orig_name = name;
   if(ff_tree_enabled)
      AddToFFTree();
   return I3D_OK;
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
                              //upper case of an ASCII letter
static inline int ToUpper(int c){ return (c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c; }

                              //not 100%: in the wildcard loops LS3DF computes orig_name - mask once before
                              // the loop and keeps the count in another register (210 bytes)
// LS3DF 0x1001c020
LS3D_RESULT I3D_frame::EnumSubtree(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
   const char *mask) const{

   unsigned int type_mask = flags & ENUMF_ALL;
   if(type_mask != ENUMF_ALL){
      switch(type){
      case FRAME_VISUAL: type_mask &= ENUMF_VISUAL; break;
      case FRAME_LIGHT: type_mask &= ENUMF_LIGHT; break;
      case FRAME_CAMERA: type_mask &= ENUMF_CAMERA; break;
      case FRAME_SOUND: type_mask &= ENUMF_SOUND; break;
      case FRAME_SECTOR: type_mask &= ENUMF_SECTOR; break;
      case FRAME_DUMMY: type_mask &= ENUMF_DUMMY; break;
      case FRAME_MODEL: type_mask &= ENUMF_MODEL; break;
      case FRAME_USER: type_mask &= ENUMF_USER; break;
      case FRAME_VOLUME: type_mask &= ENUMF_VOLUME; break;
      case FRAME_JOINT: type_mask &= ENUMF_JOINT; break;
      case FRAME_SHADOW: type_mask &= ENUMF_SHADOW; break;
      case FRAME_TARGET: type_mask &= ENUMF_TARGET; break;
      case FRAME_AREA: type_mask &= ENUMF_AREA; break;
      default: goto children;
      }
      if(!type_mask)
         goto children;
   }
   if(mask){
      if(!orig_name)
         goto children;
      if(!(flags & ENUMF_WILDMASK)){
         if(flags & ENUMF_CASESENS){
            if(strcmp(mask, orig_name))
               goto children;
         }else
         if(_strcmpi(mask, orig_name))
            goto children;
      }else{
                              //compare up to the shorter string (incl. its terminator); '*' matches
                              // the rest, '?' any character
         if(flags & ENUMF_CASESENS){
            size_t len = strlen((strlen(mask) < strlen(orig_name)) ? mask : orig_name) + 1;
            for(const char *m = mask; len; m++){
               char c = *m;
               --len;
               if(c == '*')
                  break;
               if(c == '?')
                  continue;
               if(c != orig_name[m - mask])
                  goto children;
            }
         }else{
            size_t len = strlen((strlen(mask) < strlen(orig_name)) ? mask : orig_name) + 1;
            for(const char *m = mask; len; m++){
               char c = *m;
               --len;
               if(c == '*')
                  break;
               if(c == '?')
                  continue;
               if(ToUpper(c) != ToUpper(orig_name[m - mask]))
                  goto children;
            }
         }
      }
   }
   {
      I3DENUMRET ret = proc((I3D_frame*)this, user);
      if(ret == I3DENUMRET_CANCEL)
         return I3DERR_CANCELED;
      if(ret == I3DENUMRET_SKIPCHILDREN)
         return I3D_OK;
   }
children:
                              //the callback deleted this frame
   if(enum_deleted_frame == this)
      return I3D_OK;
   for(I3D_frame *frm = first_child; frm; ){
      I3D_frame *next = frm->next_sibling;
      if(frm->EnumSubtree(proc, user, flags, mask) == I3DERR_CANCELED)
         return I3DERR_CANCELED;
      frm = next;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001c2a0
LS3D_RESULT I3D_frame::EnumFrames(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
   const char *mask) const{

   if(first_child){
      enum_deleted_frame = NULL;
      for(I3D_frame *frm = first_child; frm; ){
         I3D_frame *next = frm->next_sibling;
         if(frm->EnumSubtree(proc, user, flags, mask) == I3DERR_CANCELED)
            return I3DERR_CANCELED;
         frm = next;
      }
   }
   return I3D_OK;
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

// LS3DF 0x1001c5b0
LS3D_RESULT I3D_frame::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   if(frm_flags & FRMF_IN_FF_TREE)
      RemoveFromFFTree();
   delete[] name;
   memcpy(&f_matrix, &src->f_matrix, sizeof(f_matrix) + sizeof(scale) + sizeof(rot));
                              //keep own list memberships, take the rest from src
   frm_flags = (src->frm_flags & 0x0fa73e9f) |
      (frm_flags & (FRMF_TICK_LIST | FRMF_SHADOW_FOLLOW | FRMF_TARGET)) | FRMF_CHANGED_2;
   callback = src->callback;
   ++change_count;
   SetProperty(src->property);
   if(!src->name){
      name = NULL;
      orig_name = NULL;
   }else{
      name = new char[strlen(src->name) + 1];
      if(!name){
         orig_name = NULL;
         dbgPrintf("!! Out of memory  I3D_frame::Duplicate()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
      strcpy(name, src->name);
      if(ff_tree_enabled)
         AddToFFTree();
      orig_name = name + (src->orig_name - src->name);
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001c700
LS3D_RESULT I3D_frame::SetProperty(const char *prop){
   delete[] property;
   if(!prop){
      property = NULL;
      return I3D_OK;
   }
   size_t len = strlen(prop);
   if(!len){
      property = NULL;
      return I3D_OK;
   }
   property = new char[len + 1];
   if(!property)
      return I3DERR_OUTOFMEM;
   strcpy(property, prop);
   return I3D_OK;
}

//----------------------------

                              //not 100%: in the inlined UpdateMatrix some fmul operands are loaded in
                              // the other order (94 bytes)
// LS3DF 0x1001c7d0
void I3D_frame::UpdateWMatrixProc(){
   UpdateMatrix();
   if(parent){
      if(!(parent->frm_flags & FRMF_WMAT_VALID))
         parent->UpdateWMatrixProc();
      matrix = f_matrix * parent->matrix;
      unknown_114 = (scale.x + scale.y + scale.z) * parent->unknown_114 * (1.0f / 3.0f);
   }else{
      matrix = f_matrix;
      unknown_114 = (scale.x + scale.y + scale.z) * (1.0f / 3.0f);
   }
   frm_flags |= FRMF_WMAT_VALID;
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

// LS3DF 0x1001ca60
void I3D_frame::Update(){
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
   UpdateV();
                              //same as DiscardHRBoundVol
   if(type != FRAME_SECTOR){
      frm_flags &= ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID);
      for(I3D_frame *prnt = parent; prnt; prnt = prnt->parent){
         if(!(prnt->frm_flags & FRMF_HR_BOUND_VALID))
            break;
         if(prnt->type == FRAME_SECTOR)
            break;
         prnt->frm_flags &= ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID);
      }
   }
   if((frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)) && type == FRAME_VISUAL){
      I3D_visual *vis = (I3D_visual*)this;
      if(!(vis->vis_flags & VISF_0040))
         vis->vis_flags &= ~VISF_40000;
   }
   frm_flags &= ~(FRMF_CHANGED | FRMF_CHANGED_2);
                              //update the targets changed meanwhile (not when called from UpdateFrames)
   if(UpdateTargetList.size() && !updating_targets){
      updating_targets = true;
      I3D_target **targets = UpdateTargetList.begin();
      for(int i = UpdateTargetList.size(); i; i--, targets++)
         (*targets)->UpdateFrames();
                              //empty the list, keep the memory (C_list has no method for it)
      UpdateTargetList.reset();
      updating_targets = false;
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

// LS3DF 0x1001ce80
void I3D_frame::SetHRBBox(const I3D_bbox &bbox){
   if(bbox.IsValid()){
      hr_bound.bbox = bbox;
      S_vector half_size = (bbox.max - bbox.min) * .5f;
      hr_bound.bsphere.pos = bbox.min + half_size;
      hr_bound.bsphere.radius = (float)sqrt(half_size.Square());
   }else{
      hr_bound.bbox.Invalidate();
      hr_bound.bsphere.radius = 0.0f;
   }
   frm_flags = (frm_flags & ~FRMF_HR_BOUND_VALID_W) | FRMF_HR_BOUND_VALID;
}

//----------------------------

// LS3DF 0x1001d1c0
void I3D_frame::LoadImage(){
                              //position, scale, rotation and one byte of frm_flags
   dtaRead(LoadImageHandle, f_matrix.m[3], sizeof(S_vector));
   dtaRead(LoadImageHandle, &scale, 0x1d);
   int len = 0;
   dtaRead(LoadImageHandle, &len, 1);
   if(len){
      name = new char[len + 1];
      if(!name)
         goto out_of_memory;
      orig_name = name;
      dtaRead(LoadImageHandle, name, len);
      name[len] = 0;
      if(ff_tree_enabled)
         AddToFFTree();
   }
   dtaRead(LoadImageHandle, &len, 1);
   if(len){
      property = new char[len + 1];
      if(!property)
         goto out_of_memory;
      dtaRead(LoadImageHandle, property, len);
      property[len] = 0;
   }
   frm_flags = (frm_flags & ~(FRMF_HR_BOUND_VALID_W | FRMF_HR_BOUND_VALID | FRMF_WMAT_VALID |
      FRMF_0010 | FRMF_0004)) | FRMF_CHANGED_2 | FRMF_0008;
   return;

out_of_memory:
   dbgPrintf("!! Out of memory  I3D_frame::LoadImage()");
   ImageErrFlg = I3DERR_OUTOFMEM;
   ReportError(I3DERR_OUTOFMEM, 3);
}

//----------------------------

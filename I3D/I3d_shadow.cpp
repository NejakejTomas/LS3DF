#include "I3D\I3d_shadow.h"

C_list<I3D_shadow*> globalShadowList;  //LS3DF 0x101b4f4c

//----------------------------

// LS3DF 0x10050c60
LS3D_RESULT I3D_shadow::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   Close();
   const I3D_shadow *shd = (const I3D_shadow*)src;
   if(shd->type != FRAME_SHADOW)
      return I3D_OK;
   if(shd->shadow_def){
      shadow_def = shd->shadow_def;
      ++shadow_def->ref;
   }
   max_texture_distance = shd->max_texture_distance;
   range = shd->range;
   texture_size_x = shd->texture_size_x;
   texture_size_y = shd->texture_size_y;
   unknown_200 = shd->GetUnknown200();
   SetReverseFactor(shd->reverse_factor);
   SetColor(shd->color);
   SetShadowLock(shd->shadow_lock);
   SetOrthogonal(shd->orthogonal);
   return I3D_OK;
}

//----------------------------
// LS3DF 0x10051400
void I3D_shadow::SetShadowLock(I3D_LOCK lock){
   shadow_lock = lock;
   unknown_208 = 0;
   unknown_20c = -1;
}

//----------------------------

// LS3DF 0x10051480
void I3D_shadow::DeleteFromAnyShadow(I3D_frame *frm){
   I3D_shadow **shadows = &globalShadowList[0];
   for(int i = globalShadowList.size(); i; i--, shadows++){
      S_shadow_follow *follow = (*shadows)->follow_list;
      for(int j = (*shadows)->num_follow; j; j--, follow++){
         if(follow->frm && follow->frm == frm){
            follow->frm->frm_flags &= ~FRMF_SHADOW_FOLLOW;
            follow->frm = NULL;
         }
      }
   }
}

//----------------------------

// LS3DF 0x10051800
void I3D_shadow::SetRange(float r){
   if(r > 0.0f)
      range = r;
   unknown_1a8.x = 0.0f;
   unknown_1a8.y = 0.0f;
   unknown_1a8.z = 0.0f;
   unknown_208 = 0;
}

//----------------------------

// LS3DF 0x10051840
LS3D_RESULT I3D_shadow::SetMaxTextureDistance(float dist){
   if(dist < 0.0f || dist > 32.0f)
      return I3DERR_INVALIDPARAMS;
   max_texture_distance = dist;
   unknown_1a8.x = 0.0f;
   unknown_1a8.y = 0.0f;
   unknown_1a8.z = 0.0f;
   unknown_20c = -1;
   unknown_208 = 0;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100518b0
void I3D_shadow::SetColor(const S_vector &c){
   color = c;
   if(color.x < 0.0f)
      color.x = 0.0f;
   else
   if(color.x > 1.0f)
      color.x = 1.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   else
   if(color.y > 1.0f)
      color.y = 1.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   else
   if(color.z > 1.0f)
      color.z = 1.0f;
   unknown_208 = 0;
   unknown_20c = -1;
}

//----------------------------

// LS3DF 0x10051980
void I3D_shadow::SetReverseFactor(float f){
   reverse_factor = f;
   if(f < 0.0f)
      reverse_factor = 0.0f;
   else
   if(f > 1.0f)
      reverse_factor = 1.0f;
   unknown_208 = 0;
}

//----------------------------

// LS3DF 0x100519e0
void I3D_shadow::SetOrthogonal(bool on){
   orthogonal = on;
   unknown_20c = -1;
   unknown_1a8.x = 0.0f;
   unknown_1a8.y = 0.0f;
   unknown_1a8.z = 0.0f;
   unknown_208 = 0;
}

//----------------------------

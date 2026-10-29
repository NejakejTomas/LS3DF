#include "I3D\I3d_dummy.h"
#include "I3D\Load.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x1001a1e0
I3D_dummy::I3D_dummy(){
   type = FRAME_DUMMY;
   bbox.Invalidate();
   dmy_flags = 0;
}

//----------------------------

// LS3DF 0x1001a260
I3D_dummy::~I3D_dummy(){
   if(frm_flags & FRMF_WEATHER_DUMMY){
      for(int i = pI3DDriver->scenes.size(); i--; )
         pI3DDriver->scenes[i]->WeatherSystemDelDummy(this);
   }
}

//----------------------------

// LS3DF 0x1001a2e0
LS3D_RESULT I3D_dummy::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   const I3D_dummy *dum = (const I3D_dummy*)src;
   if(dum->type == FRAME_DUMMY)
      bbox = dum->bbox;
   return I3D_frame::Duplicate(src);
}

//----------------------------

// LS3DF 0x1001a330
void I3D_dummy::UpdateV(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      dmy_flags &= ~DMYF_INV_MATRIX_VALID;
}

//----------------------------

                              //not 100%: the else branch reads bbox.min.y, .z through edi in LS3DF (we:
                              // through this), 3 stack slots differ. GetScale() gives LS3DF's inline decisions
// LS3DF 0x1001a350
void I3D_dummy::Normalize(unsigned int mode){
   S_vector half;
   if(mode == DMY_NORMALIZE_CENTER){
      {
         S_vector center = (bbox.max + bbox.min) * .5f;
         SetPos(center * GetLocalMatrix());
      }
      half = (bbox.max - bbox.min) * .5f;
      const S_vector &s = GetScale();
      SetScale(S_vector(half.x * s.x, half.y * s.y, half.z * s.z));
      bbox.min = S_vector(-1.0f, -1.0f, -1.0f);
      bbox.max = S_vector(1.0f, 1.0f, 1.0f);
      dmy_flags &= ~(DMYF_INV_MATRIX_VALID | DMYF_NORMALIZED);
      dmy_flags |= DMYF_CENTERED;
   }else{
      S_vector pos;
      pos = bbox.min;
      SetPos(pos * GetLocalMatrix());
      S_vector size(bbox.max.x - bbox.min.x, bbox.max.y - bbox.min.y, bbox.max.z - bbox.min.z);
      const S_vector &s = GetScale();
      SetScale(S_vector(size.x * s.x, size.y * s.y, size.z * s.z));
      bbox.min.Zero();
      bbox.max = S_vector(1.0f, 1.0f, 1.0f);
      dmy_flags &= ~(DMYF_INV_MATRIX_VALID | DMYF_CENTERED);
      dmy_flags |= DMYF_NORMALIZED;
   }
}

//----------------------------

// LS3DF 0x1001a6a0
void I3D_dummy::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &bbox, sizeof(bbox));
}

//----------------------------

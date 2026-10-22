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

// LS3DF 0x1001a6a0
void I3D_dummy::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &bbox, sizeof(bbox));
}

//----------------------------

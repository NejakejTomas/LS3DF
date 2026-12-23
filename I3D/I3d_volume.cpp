#include "I3D\I3d_volume.h"
#include "I3D\I3d_dummy.h"
#include <string.h>

//----------------------------

// LS3DF 0x1005a7a0
I3D_volume::I3D_volume(){
   volume_type = I3DVOLUME_NULL;
   unknown_144 = 0;
   unknown_148 = 0;
   unknown_14c = 0;
   unknown_150 = 0;
   type = FRAME_VOLUME;
   bbox.Invalidate();
   unknown_16c = 0;
   unknown_170 = 0;
}

//----------------------------

// LS3DF 0x1005a840
I3D_volume::~I3D_volume(){
}

//----------------------------

// LS3DF 0x1005a850
I3D_VOLUMETYPE I3D_volume::GetVolumeType() const{
   return volume_type;
}

//----------------------------

                              //invented (todo): inline weight, costs a caller 43 or more of its inline budget and makes
                              // no code (docs/codegen.md, "Inlining")
static inline void InlinePad(){
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
}

//----------------------------

// LS3DF 0x1005a860
void I3D_volume::UpdateV(){

   InlinePad();
   if(frm_flags & FRMF_CHANGED_2){
      switch(volume_type){
      case I3DVOLUME_SPHERE:
                              //no scale; the position is kept in world space
         SetScale(S_vector(1.0f, 1.0f, 1.0f));
         SetPos(GetMatrix()(3));
         break;
      case I3DVOLUME_CAPCYL:
      case I3DVOLUME_6:
         SetScale(S_vector(scale.x, scale.x, scale.x));
         break;
      case I3DVOLUME_CYLINDER:
         {
            S_vector new_scale = scale;
            new_scale.y = 1.0f;
            SetScale(new_scale);
         }
         break;
      }
   }
   matrix = GetLocalMatrix();
   frm_flags = GetFrameFlags() | FRMF_WMAT_VALID;
}

//----------------------------

                              //LS3D 0x100794a0; dropped by the linker in LS3DF
I3D_volume *I3D_volume::CreateAutoVolume(I3D_dummy *dummy, char *name){

   if(strnicmp(name, "vol", 3))
      return NULL;
   dummy->SetName(name);
   dummy->Update();
   return (I3D_volume*)dummy;
}

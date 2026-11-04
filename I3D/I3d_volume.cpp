#include "I3D\I3d_volume.h"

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

                              //not 100%: LS3DF calls S_vector::operator*= out of line in the inlined
                              // UpdateMatrix (nested inline decision: 6 or more inline getter calls after
                              // UpdateMatrix give LS3DF's calls; asserts, weight in UpdateMatrix and
                              // GetLocalMatrix don't), and orders the loads/stores of the SetPos copy
                              // differently
// LS3DF 0x1005a860
void I3D_volume::UpdateV(){
   if(frm_flags & FRMF_CHANGED_2){
      switch(volume_type){
      case I3DVOLUME_SPHERE:
                              //no scale; the position is kept in world space
         SetScale(S_vector(1.0f, 1.0f, 1.0f));
         SetPos((const S_vector&)GetMatrix().m[3]);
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
      UpdateMatrix();
   }
   else{
      UpdateMatrix();
   }
   matrix = f_matrix;
   frm_flags |= FRMF_WMAT_VALID;
}
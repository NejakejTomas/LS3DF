#include "I3D\I3d_visual.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x1005a200
I3D_visual::I3D_visual(){
   type = FRAME_VISUAL;
   unknown_144.Identity();
   bound_volume.bbox.Invalidate();
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   bound_volume.bsphere.radius = 0.0f;
   unknown_184.bbox.Invalidate();
   unknown_184.bsphere.pos = S_vector(0.0f, 0.0f, 0.0f);
   unknown_184.bsphere.radius = 0.0f;
   vis_flags = 0x2200;        //meaning of the flags not known
}

//----------------------------

// LS3DF 0x1005a390
void I3D_visual::UpdateV(){
   if(!(vis_flags & VISF_0040) && (frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)))
      vis_flags &= ~VISF_1C0000;
}

//----------------------------

// LS3DF 0x1005a3c0
void I3D_visual::SetSpace(bool on){
   if(vis_flags & VISF_0040){
      if(on)
         return;
   }else{
      if(!on)
         return;
   }
   dbgPrintf("!! Unsupported for visual type:%s  I3D_visual::SetSpace()\tthis:0x%x  %s",
      pI3DDriver->VisualType2String((I3D_VISUAL_TYPE)unknown_1d4), this, GetName());
}

//----------------------------

// LS3DF 0x1005a730
void I3D_visual::SetBoundVolume(const I3D_bvolume &bvol){
   bound_volume = bvol;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------

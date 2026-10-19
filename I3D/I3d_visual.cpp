#include "I3D\I3d_visual.h"

//----------------------------

// LS3DF 0x1005a390
void I3D_visual::UpdateV(){
   if(!(vis_flags & VISF_0040) && (frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)))
      vis_flags &= ~VISF_1C0000;
}

//----------------------------

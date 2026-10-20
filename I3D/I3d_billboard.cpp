#include "IGraph\IGraph_i.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mesh.h"

                              //IGraph.cpp; alpha reference for ALPHA_STATE 3 (LS3D name)

//----------------------------

// LS3DF 0x10005e40
void I3D_billboard::UpdateBoundProc(){
   vis_flags |= VISF_20000;
   const I3D_mesh_object *mo = mesh;
   if(mo && mo->bbox.IsValid()){
                              //smallest and largest coordinate of the box
      float min_coord = mo->bbox.min.x;
      const float *coord = &mo->bbox.min.y;
      for(int i = 2; i; i--, coord++){
         if(min_coord > *coord)
            min_coord = *coord;
      }
      float max_coord = mo->bbox.max.x;
      coord = &mo->bbox.max.y;
      for(i = 2; i; i--, coord++){
         if(max_coord < *coord)
            max_coord = *coord;
      }
      bound_volume.bbox.min = S_vector(min_coord, min_coord, min_coord);
      bound_volume.bbox.max = S_vector(max_coord, max_coord, max_coord);
      bound_volume.bsphere = mo->bsphere;
   }else
                              //the mesh's box and sphere follow each other
      bound_volume = *(const I3D_bvolume*)&mo->bbox;
}

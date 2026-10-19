#include <memory.h>
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"

//----------------------------

// LS3DF 0x10036a20
void I3D_object::UpdateVertices(){
   for(int i = 0; i < I3D_OBJECT_NUM_LODS; i++){
      if(lods[i])
         lods[i]->vertices_dirty = true;
   }
}

//----------------------------

// LS3DF 0x10036a50
void I3D_object::UpdateVertices(int lod_index){
   if(lods[lod_index])
      lods[lod_index]->vertices_dirty = true;
}

//----------------------------

// LS3DF 0x10036c70
lod::lod():
   unknown_04(-1),
   unknown_08(-1),
   unknown_0c(-1)
{
   unknown_10.Clear();
   vertices_dirty = false;
   unknown_2d = false;
   unknown_2e = 0xff;
   unknown_1c = 0;
   unknown_20 = 0;
   unknown_24 = 0;
   unknown_28 = 0;
}

//----------------------------

// LS3DF 0x10037d50
void I3D_object::SetLightness(float new_lightness){
   if(!mesh)
      return;
   if(IsAbsMrgZero(lightness - new_lightness))
      return;
   lightness = new_lightness;
                              //the levels of detail must be lit again
   for(int i = mesh->num_lods; i--; ){
      if(lods[i]){
         lods[i]->unknown_04 = -1;
         lods[i]->unknown_0c = -1;
      }
   }
}

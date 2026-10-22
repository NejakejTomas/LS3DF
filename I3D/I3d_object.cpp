#include <memory.h>
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_driver.h"
#include "I3D\Load.h"

//----------------------------

// LS3DF 0x100367b0
I3D_object::I3D_object(){
   vis_flags |= VISF_0800;
   mesh = NULL;
   unknown_20c = 0;
   lightness = 1.0f;
   transparency = 1.0f;
   unknown_218 = 1.0f;
   unknown_1d4 = I3D_VISUAL_OBJECT;
   memset(lods, 0, sizeof(lods));
}

//----------------------------

// LS3DF 0x10036840
I3D_object::~I3D_object(){
   DeleteLods();
   if(mesh)
      mesh->Release();
}

//----------------------------

// LS3DF 0x100368e0
void I3D_object::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   if(new_mesh == mesh){
      if(!new_mesh)
         return;
   }else{
      if(!keep_lods)
         DeleteLods();
      else
      if(!new_mesh || !new_mesh->IsCompatible(mesh))
         DeleteLods();
      if(mesh)
         mesh->Release();
      mesh = new_mesh;
      if(!new_mesh){
         bound_volume.bbox.Invalidate();
         bound_volume.bsphere.pos = S_vector(0, 0, 0);
         bound_volume.bsphere.radius = 0;
         return;
      }
      ++new_mesh->ref;
   }
   if(!(vis_flags&VISF_0040))
      bound_volume = (const I3D_bvolume&)new_mesh->bbox;
}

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

// LS3DF 0x10036a70
LS3D_RESULT I3D_object::DetachMesh(){
                              //a shared mesh gets its own copy
   if(!mesh || mesh->ref < 2)
      return I3D_OK;
   I3D_mesh_object *new_mesh = pI3DDriver->CreateMesh();
   if(!new_mesh){
      dbgPrintf("!! Out of memory  I3D_object::DetachMesh()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   LS3D_RESULT ir = new_mesh->Duplicate(mesh);
   if(I3D_FAIL(ir)){
      new_mesh->Release();
      dbgPrintf("!! Can't duplicate mesh  I3D_object::DetachMesh()");
      return ir;
   }
   mesh->Release();
   mesh = new_mesh;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10036c70
lod::lod():
   unknown_04(-1),
   unknown_08(-1),
   unknown_0c(-1)
{
   vertices.Clear();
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

//----------------------------

// LS3DF 0x10037dd0
void I3D_object::SetTransparency(float new_transparency){
   if(!mesh)
      return;
                              //no visible change
   if(FloatToInt(transparency * 255.0f) == FloatToInt(new_transparency * 255.0f)){
      transparency = new_transparency;
      return;
   }
   transparency = new_transparency;
   for(int i = mesh->num_lods; i--; ){
      if(lods[i])
         lods[i]->unknown_2d = true;
   }
}

//----------------------------

// LS3DF 0x10037e60
void I3D_object::ResetLodLighting(){
   if(!mesh)
      return;
   for(int i = mesh->num_lods; i--; ){
      if(lods[i]){
         lods[i]->unknown_04 = -1;
         lods[i]->unknown_0c = -1;
      }
   }
}

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x10038020
void I3D_object::m_AddFGroups(){
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x10039280
void I3D_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
}

//----------------------------

// LS3DF 0x1003a400
void I3D_object::LoadImage(){
   I3D_frame::LoadImage();
   I3D_mesh_object *mo = LoadMeshImage();
   SetMesh(mo, false);
   if(mo)
      mo->Release();
}

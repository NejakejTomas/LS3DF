#include "IGraph\IGraph_i.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern LS3D_RESULT ImageErrFlg;
extern const char *ImageFileName;
extern int LoadMaterialu;     //number of loaded materials
extern I3D_material *LoadMaterialy[];  //loaded materials; material IDs start at 1

                              //bounding box of a loaded lens flare (half size) and its sphere radius
#define LENSFLARE_BOX_SIZE    .05f
#define LENSFLARE_SPHERE_RADIUS .01f

//----------------------------

// LS3DF 0x10005db0
I3D_billboard::I3D_billboard():
   unknown_220(0),
   unknown_264(0)
{
   unknown_1d4 = I3D_VISUAL_BILLBOARD;
   unknown_21c = 2;
}

//----------------------------

// LS3DF 0x10005e10
I3D_billboard::~I3D_billboard(){
}

//----------------------------

                              //the same empty function is I3D_lensflare::SetSpace (folded by the linker)
// LS3DF 0x10005e30
void I3D_billboard::SetSpace(bool){
}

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

//----------------------------

// LS3DF 0x10005f40
void I3D_billboard::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   I3D_object::SetMesh(new_mesh, keep_lods);
   UpdateBoundProc();
}

//----------------------------

// LS3DF 0x10005f60
LS3D_RESULT I3D_billboard::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
                              //a visual has the same members up to the object part
   I3D_billboard *vis = (I3D_billboard*)src;
   if(vis->type != FRAME_VISUAL){
      if(vis->type == FRAME_EMITOR)
         SetMesh(((I3D_emitor*)src)->mesh, true);
      return I3D_OK;
   }
   vis_flags = vis->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = vis->bound_volume;
   if(vis->vis_flags & VISF_0040){
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      unknown_184 = vis->unknown_184;
   }else
      vis_flags &= ~VISF_40000;

   switch(vis->unknown_1d4){
   case I3D_VISUAL_BILLBOARD:
      unknown_21c = vis->unknown_21c;
      unknown_220 = vis->unknown_220;
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      break;
   default:
      return I3DERR_GENERIC;
   }
   SetMesh(vis->mesh, false);
   return I3D_OK;
}

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x100073c0
void I3D_billboard::m_AddFGroups(){
   OutputDebugString("void I3D_billboard::m_AddFGroups()\n");
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x100083b0
void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
}

//----------------------------

// LS3DF 0x100094d0
void I3D_billboard::LoadImage(){
   I3D_object::LoadImage();
                              //the mode is 4 bytes, the axis 1 byte in the file
   dtaRead(LoadImageHandle, &unknown_21c, 5);
   if(unknown_21c > 2){
      unknown_21c = 0;
      unknown_220 = 2;
   }
   if(unknown_220 > 3)
      unknown_220 = 1;
}

//----------------------------

                              //the members are set in the body, not in the initializer list (LS3DF's store
                              // order and its unused temporary vectors on the stack come from that)
// LS3DF 0x10009520
I3D_lensflare::I3D_lensflare():
   elements(16)
{
   unknown_1d4 = I3D_VISUAL_LENSF;
   unknown_224 = 0;
   unknown_228 = 150;
   unknown_22c = 0;
   unknown_230 = 0;
   unknown_234 = 0;
   unknown_238 = 1.0f;
   unknown_248 = S_vector(1.0f, 1.0f, 1.0f);
   unknown_220 = 1.0f;
   unknown_21c = 1.0f;
   unknown_23c = S_vector(1.0f, 1.0f, 1.0f);
   unknown_254 = 15.0f;
   unknown_258 = 8.0f;
   unknown_26c = 0;
   unknown_270 = 0;
   unknown_274 = 300.0f;
   unknown_278 = 1.0f;
}

//----------------------------

// LS3DF 0x10009630
I3D_lensflare::~I3D_lensflare(){
                              //the extra 'if' gives LS3DF's instruction order
   int num = elements.size();
   if(num){
      for(S_lensflare_element *elem = elements.begin(); num; num--, elem++){
         if(elem->material)
            elem->material->Release();
      }
   }
}

//----------------------------

                              //not 100%: LS3DF inlines C_list::operator= but calls the reserve in it (LS3DF
                              // 0x1000af20, inline budget?), we inline both; register use differs from there
// LS3DF 0x100096e0
LS3D_RESULT I3D_lensflare::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   I3D_lensflare *lf = (I3D_lensflare*)src;
   if(lf->type != FRAME_VISUAL)
      return I3D_OK;
   if(lf->vis_flags & VISF_0040)
      vis_flags |= VISF_0040;
   if(lf->unknown_1d4 != I3D_VISUAL_LENSF)
      return I3D_OK;
   unknown_228 = lf->unknown_228;
   unknown_278 = lf->unknown_278;
   unknown_220 = lf->unknown_220;
   unknown_254 = lf->unknown_254;
   unknown_258 = lf->unknown_258;
   unknown_274 = lf->unknown_274;
   unknown_26c = lf->unknown_26c;
   unknown_270 = lf->unknown_270;
   elements = lf->elements;
   vis_flags = lf->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = lf->bound_volume;
   if(lf->vis_flags & VISF_0040){
      if(!(lf->vis_flags & VISF_40000))
         lf->UpdateWBoundProc();
      unknown_184 = lf->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
                              //the copied flares share the materials
   S_lensflare_element *element = elements.begin();
   for(int i = elements.size(); i; i--, element++){
      if(element->material)
         ++element->material->ref;
   }
   return I3D_OK;
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x10009890
void I3D_lensflare::Draw(bool visible){
   OutputDebugString("void I3D_lensflare::Draw(bool visible)\n");
}

//----------------------------

// LS3DF 0x1000ac90
void I3D_lensflare::LoadImage(){
   I3D_frame::LoadImage();
   int num_elements = 0;
   dtaRead(LoadImageHandle, &num_elements, 1);
   if(!num_elements)
      return;
   while(num_elements--){
      S_lensflare_element element;
      dtaRead(LoadImageHandle, &element.unknown_00, sizeof(element.unknown_00));
                              //the material ID is 2 bytes in the file
      int mat_id = 0;
      dtaRead(LoadImageHandle, &mat_id, 2);
      if(mat_id > LoadMaterialu){
         dbgPrintf("!! Invalid material ID:%d  materialu:%d  I3D_lensflare::LoadImage() %s",
            mat_id, LoadMaterialu, ImageFileName);
         ImageErrFlg = I3DERR_FILECORRUPTED;
         element.material = NULL;
      }else{
         element.material = LoadMaterialy[mat_id - 1];
         ++element.material->ref;
      }
      elements.push_back(element);
   }
   bound_volume.bsphere.radius = LENSFLARE_SPHERE_RADIUS;
   bound_volume.bbox.min = S_vector(-LENSFLARE_BOX_SIZE, -LENSFLARE_BOX_SIZE, -LENSFLARE_BOX_SIZE);
   bound_volume.bbox.max = S_vector(LENSFLARE_BOX_SIZE, LENSFLARE_BOX_SIZE, LENSFLARE_BOX_SIZE);
}

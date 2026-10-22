#include "I3D\I3d_lit_object.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"

extern int renderState[];     //I3d_driver.cpp
extern D3DFORMAT m_TrueColorTexturePixelFormat; //IGraph; 0 = no true color texture format

#define RS_LM_TRUECOLOR       34    //renderState index: true color lightmaps (name is a guess)

                              //UpdateLMFromRectInfos (names are guesses)
#define LM_PIXEL_SIZE         4     //bytes per pixel of a true color lightmap texture
#define LM_RECT_ROTATED_U     2.0f  //RECTANGLE_INFO::u from this value up: stored rotated, u - 2 is used
#define LM_COLOR_RECT_SIZE    3     //a rectangle of this size has one color in 'data'

//----------------------------

// LS3DF 0x10021570
I3D_lit_object::I3D_lit_object(){
   unknown_1d4 = I3D_VISUAL_LIT_OBJECT;
   active_level = 0;
   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      levels[i].constructed = false;
      levels[i].mode = LIT_DEFAULT_MODE;
      levels[i].unknown_08 = 5.0f;
      levels[i].unknown_0c = 45.0f;
      memset(levels[i].lods, 0, sizeof(levels[i].lods));
   }
}

//----------------------------

// LS3DF 0x10021600
I3D_lit_object::~I3D_lit_object(){
   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      S_lit_lod **lit_lod = levels[i].lods;
      for(int j = 0; j < MESH_MAX_LODS; j++, lit_lod++){
         delete *lit_lod;
         *lit_lod = NULL;
      }
   }
}

//----------------------------

// LS3DF 0x10021740
void I3D_lit_object::UpdateVertices(){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      for(int j = 0; j < MESH_MAX_LODS; j++){
         if(levels[i].lods[j]){
            levels[i].lods[j]->need_update = true;
            levels[i].lods[j]->unknown_04 = -1;
            levels[i].lods[j]->unknown_0c = -1;
         }
      }
   }
}

//----------------------------

// LS3DF 0x10021790
void I3D_lit_object::UpdateVertices(int lod){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      if(levels[i].lods[lod]){
         levels[i].lods[lod]->need_update = true;
         levels[i].lods[lod]->unknown_04 = -1;
         levels[i].lods[lod]->unknown_0c = -1;
      }
   }
}

//----------------------------

// LS3DF 0x100217d0
int I3D_lit_object::GetNumRectInfos(int lod, int level){

   const S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return 0;
   return lit_level.lods[lod]->num_rect_infos;
}

//----------------------------

// LS3DF 0x10021800
void *I3D_lit_object::GetRectInfos(int lod, int level){

   const S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return NULL;
   return lit_level.lods[lod]->rect_infos;
}

//----------------------------

                              //not 100%: other register and stack slot choice (LS3DF keeps 'light_map' in ebp
                              // and the 3 x 3 row counter on the stack)
// LS3DF 0x10021830
void I3D_lit_object::UpdateLMFromRectInfos(int lod, int level){

   if(!renderState[RS_LM_TRUECOLOR] || !m_TrueColorTexturePixelFormat){
      dbgPrintf("I3D_lit_object::UpdateLMFromRectInfos() - WARNING!! 16bit realtime LM update isn't "
         "implemented yet ! Use TRUECOLOR LMaps.");
      return;
   }
   S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return;
   LightMap *light_map = lit_level.lods[lod]->lightmap;
   unsigned int pitch;
   unsigned char *bits = (unsigned char*)light_map->texture->Lock(NULL, pitch, 0);
   if(!bits)
      return;
   RECTANGLE_INFO *rect = lit_level.lods[lod]->rect_infos;
   for(int i = lit_level.lods[lod]->num_rect_infos; i; i--, rect++){
      ITexture *texture = light_map->texture;
      bool rotated;
      int x;
      if(rect->u < LM_RECT_ROTATED_U){
         rotated = false;
         x = (int)(texture->size_x * rect->u);
      }else{
         rotated = true;
         x = (int)(texture->size_x * (rect->u - LM_RECT_ROTATED_U));
      }
      int y = (int)(texture->size_y * rect->v);
      unsigned char *dst = bits + y * pitch + x * LM_PIXEL_SIZE;
      if(rect->lm_size_x == LM_COLOR_RECT_SIZE && rect->lm_size_y == LM_COLOR_RECT_SIZE){
                              //3 x 3 rectangle: 'data' is the color
         int row_skip = pitch - rect->lm_size_x * LM_PIXEL_SIZE;
         unsigned int color = (unsigned int)rect->data;
         for(int row = 0; LM_COLOR_RECT_SIZE > row; row++){
            for(int col = 0; LM_COLOR_RECT_SIZE > col; col++){
               *dst++ = (unsigned char)color;
               *dst++ = (unsigned char)(color >> 8);
               *dst = (unsigned char)(color >> 16);
               dst += 2;
            }
            dst += row_skip;
         }
      }else{
         unsigned char *resized = NULL;
         unsigned char *src;
         if(rect->size_x == rect->lm_size_x && rect->size_y == rect->lm_size_y)
            src = rect->data;
         else{
            light_map->m_Resize(rect, rect->lm_size_x, rect->lm_size_y, &resized);
            src = resized;
         }
         if(rotated){
                              //the lines go down the columns
            for(int line = 0; line < rect->lm_size_y; line++){
               unsigned char *column = dst;
               light_map->m_FillLineRGB(&src, &column, rect->lm_size_x, pitch);
               dst += LM_PIXEL_SIZE;
            }
         }else{
            int row_skip = pitch - rect->lm_size_x * LM_PIXEL_SIZE;
            for(int line = 0; line < rect->lm_size_y; line++){
               light_map->m_FillLineRGB(&src, &dst, rect->lm_size_x, LM_PIXEL_SIZE);
               dst += row_skip;
            }
         }
         delete[] resized;
      }
   }
   light_map->texture->Unlock();
   light_map->texture->UpdateToVRAM(NULL);
}

//----------------------------

// LS3DF 0x10021ad0
unsigned int I3D_lit_object::GetRectInfoFlags(int lod, int level, int){

   S_lit_lod *lit_lod = levels[level].lods[lod];
   if(!lit_lod)
      return (unsigned int)-1;
   lit_lod->index_buffer->m_Lock(0, 0);
   return 0;
}

//----------------------------

                              //mock: computes no lightmaps
// LS3DF mock 0x10021bb0
LS3D_RESULT I3D_lit_object::Construct(I3D_scene*, S_vector&, float, unsigned int, I3D_LIT_CALLBACK*, void*){
   OutputDebugString("LS3D_RESULT I3D_lit_object::Construct(I3D_scene*, S_vector&, float, unsigned int, "
      "I3D_LIT_CALLBACK*, void*)\n");
   return I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x10026930
LS3D_RESULT I3D_lit_object::Destruct(unsigned int){

   levels[active_level].constructed = false;
   S_lit_level &level = levels[active_level];
   for(int i = 0; i < MESH_MAX_LODS; i++){
      delete level.lods[i];
      level.lods[i] = NULL;
   }
   return I3D_OK;
}

//----------------------------

                              //mock: loads no lightmaps
// LS3DF mock 0x10026980
LS3D_RESULT I3D_lit_object::Load(int){
   OutputDebugString("LS3D_RESULT I3D_lit_object::Load(int)\n");
   return I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x10027580
LS3D_RESULT I3D_lit_object::Save(int){

   dbgPrintf("NEMUZETE UKLADAT LM, KDYZ JE #define LS3D_FINAL !!!!!!!");
   return I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x100275a0
LS3D_RESULT I3D_lit_object::SetMode(unsigned int mode){

   Destruct(0);
   levels[active_level].mode = mode;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100275d0
LS3D_RESULT I3D_lit_object::Duplicate(I3D_frame *const src){

   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   Destruct(0);
   I3D_frame::Duplicate(src);
                              //only the I3D_object part is read, except for another lit object
   I3D_lit_object *lit = (I3D_lit_object*)src;
   if(lit->type != FRAME_VISUAL){
      if(lit->type == FRAME_EMITOR)
         SetMesh(((I3D_emitor*)src)->mesh, true);
      return I3D_OK;
   }
   switch(lit->unknown_1d4){
   case I3D_VISUAL_LIT_OBJECT:
      {
         for(int i = 0; i < LIT_NUM_LEVELS; i++){
            S_lit_level &dst_level = levels[i];
            const S_lit_level &src_level = lit->levels[i];
            dst_level.mode = src_level.mode;
            dst_level.unknown_08 = src_level.unknown_08;
            dst_level.unknown_0c = src_level.unknown_0c;
         }
      }
                              //flow
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      break;
   default:
      return I3DERR_GENERIC;
   }
   SetMesh(lit->mesh, true);
   lightness = lit->lightness;
   transparency = lit->transparency;
   vis_flags = lit->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = lit->bound_volume;
   if(lit->vis_flags & VISF_0040){
      if(!(lit->vis_flags & VISF_40000))
         lit->UpdateWBoundProc();
      unknown_184 = lit->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10027760
void I3D_lit_object::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lightmaps){

   if(new_mesh == mesh){
      if(!new_mesh)
         return;
   }else{
      if(!keep_lightmaps)
         Destruct(0);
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
   if(!(vis_flags & VISF_0040))
      bound_volume = (const I3D_bvolume&)new_mesh->bbox;
}

//----------------------------

// LS3DF 0x10027830
unsigned int I3D_lit_object::GetTotalLMMemory(){

   unsigned int size = 0;
   if(mesh){
      unsigned int num_lods = mesh->num_lods;
      for(int i = 0; i < LIT_NUM_LEVELS; i++){
         for(unsigned int j = 0; j < num_lods; j++){
            if(levels[i].lods[j])
               size += levels[i].lods[j]->lm_memory;
         }
      }
   }
   return size;
}

//----------------------------

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x10027880
void I3D_lit_object::m_AddFGroups(){
   OutputDebugString("void I3D_lit_object::m_AddFGroups()\n");
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x10028d40
void I3D_lit_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_lit_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
}

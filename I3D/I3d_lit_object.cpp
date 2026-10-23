#include "I3D\I3d_lit_object.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include "I3D\Load.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"

extern int renderState[];     //I3d_driver.cpp
extern D3DFORMAT m_TrueColorTexturePixelFormat; //IGraph; 0 = no true color texture format

                              //UpdateLMFromRectInfos (names are guesses)
#define LM_PIXEL_SIZE         4     //bytes per pixel of a true color lightmap texture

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
      litLod **lit_lod = levels[i].lods;
      for(int j = 0; j < MESH_MAX_LODS; j++, lit_lod++){
         delete *lit_lod;
         *lit_lod = NULL;
      }
   }
}

//----------------------------

// LS3DF 0x100216a0
void I3D_lit_object::SetActiveLevel(int level){
                              //free the vertex buffers of the old level, they are made again when it is used
   S_lit_level &old_level = levels[active_level];
   for(int i = 0; i < MESH_MAX_LODS; i++){
      if(old_level.lods[i]){
         cVBMan.m_Free(old_level.lods[i]->vertices);
         old_level.lods[i]->vertices.Clear();
         if(old_level.lods[i]->lm_memory > 0){
            cVBMan.m_Free(old_level.lods[i]->lit_vertices);
            old_level.lods[i]->lit_vertices.Clear();
         }
         old_level.lods[i]->vertices_dirty = true;
         old_level.lods[i]->light_change_count = -1;
         old_level.lods[i]->unknown_0c = -1;
      }
   }
   active_level = level;
}

//----------------------------

// LS3DF 0x10021740
void I3D_lit_object::UpdateVertices(){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      for(int j = 0; j < MESH_MAX_LODS; j++){
         if(levels[i].lods[j]){
            levels[i].lods[j]->vertices_dirty = true;
            levels[i].lods[j]->light_change_count = -1;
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
         levels[i].lods[lod]->vertices_dirty = true;
         levels[i].lods[lod]->light_change_count = -1;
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

   if(!renderState[RS_LMTRUECOLOR] ||!m_TrueColorTexturePixelFormat){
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

   litLod *lit_lod = levels[level].lods[lod];
   if(!lit_lod)
      return (unsigned int)-1;
   lit_lod->index_buffer.ibuffer->m_Lock(0, 0);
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

                              //counts of one LOD in the file (name is a guess)
struct S_lit_lod_header{
   unsigned short num_rects;
   unsigned short num_fgroups;
};

                              //not 100%: register use and stack slots
// LS3DF 0x10026980
LS3D_RESULT I3D_lit_object::Load(int handle){

   Destruct(0);
   if(!mesh){
      dbgPrintf("!! no mesh   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
      return I3DERR_INVALIDPARAMS;
   }
                              //one bit for each level in the file
   unsigned char level_bits;
   dtaRead(handle, &level_bits, 1);
   if(level_bits){
      unsigned char num_levels = 0;
      for(unsigned char bit = 1; bit; bit <<= 1){
         if(level_bits & bit)
            num_levels++;
      }
      for(int level_i = 0; level_i < num_levels; level_i++){
         S_lit_level_header header;
         if(dtaRead(handle, &header, sizeof(header)) != sizeof(header)){
            dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this, GetName(),
               handle);
            return I3DERR_FILECORRUPTED;
         }
         if(header.level > LIT_NUM_LEVELS)
            header.level = 1;
         S_lit_level &level = levels[header.level - 1];
         level.mode = header.mode;
         level.unknown_08 = header.unknown_08;
         level.unknown_0c = header.unknown_0c;
         if(header.version != LIT_FILE_VERSION){
            dbgPrintf("!! bad lightmap version:%d   I3D_lit_object::Load()  this:0x%x %s", header.version, this,
               GetName());
            return I3DERR_INVALIDPARAMS;
         }
         if(header.num_lods != mesh->num_lods){
            dbgPrintf("!! bad numLODs  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
            return I3DERR_INVALIDPARAMS;
         }
         for(int lod_i = 0; lod_i < header.num_lods; lod_i++){
            I3D_mesh_level *mesh_level = mesh->lods[lod_i];
            unsigned short unknown;
            if(dtaRead(handle, &unknown, 2) != 2){
               dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                  GetName(), handle);
               return I3DERR_FILECORRUPTED;
            }
            litLod *lit_lod = level.lods[lod_i];
            if(!lit_lod){
               lit_lod = new litLod;
               if(!lit_lod){
                  dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
            }
            if(header.mode & LITM_LIGHTMAP){
               S_lit_lod_header lod_header;
               if(dtaRead(handle, &lod_header, sizeof(lod_header)) != sizeof(lod_header)){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(lod_header.num_fgroups != mesh_level->num_fgroups){
                  dbgPrintf("!! bad num_face_groups:%d  mesh num_face_groups:%d  I3D_lit_object::Load()  this:0x%x %s",
                     lod_header.num_fgroups, mesh_level->num_fgroups, this, GetName());
                  delete lit_lod;
                  return I3DERR_INVALIDPARAMS;
               }
                              //lightmap rectangles; a 3 x 3 one is a color
               RECTANGLE_INFO *rect = new RECTANGLE_INFO[lod_header.num_rects];
               if(!rect){
                  dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               memset(rect, 0, lod_header.num_rects * sizeof(RECTANGLE_INFO));
               lit_lod->rect_infos = rect;
               lit_lod->num_rect_infos = lod_header.num_rects;
               for(int rect_i = 0; rect_i < lod_header.num_rects; rect_i++, rect++){
                  bool is_color;
                  if(dtaRead(handle, &is_color, 1) != 1){
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  if(is_color){
                     rect->size_x = rect->lm_size_x = LM_COLOR_RECT_SIZE;
                     rect->size_y = rect->lm_size_y = LM_COLOR_RECT_SIZE;
                     rect->area = LM_COLOR_RECT_SIZE * LM_COLOR_RECT_SIZE;
                     if(dtaRead(handle, &rect->data, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                  }
                              //mipmap levels; only the first one is kept
                  unsigned int num_mips;
                  if(dtaRead(handle, &num_mips, 4) != 4){
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  for(unsigned int mip = 0; mip < num_mips; mip++){
                     int size_x, size_y;
                     if(dtaRead(handle, &size_x, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(dtaRead(handle, &size_y, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(is_color)
                        continue;
                     unsigned char *data = new unsigned char[size_x * size_y * 3];
                     if(!data){
                        delete lit_lod;
                        return I3DERR_OUTOFMEM;
                     }
                     if(dtaRead(handle, data, size_x * size_y * 3) != size_x * size_y * 3){
                        delete data;
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(mip){
                        delete data;
                        continue;
                     }
                     if(size_x == LM_COLOR_RECT_SIZE && size_y == LM_COLOR_RECT_SIZE){
                              //bug of the original: 'data' is not freed (docs/original-bugs.md)
                        dbgPrintf("!! LM size 1x1   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this, GetName(),
                           handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     rect->data = data;
                     rect->size_x = rect->lm_size_x = size_x;
                     rect->size_y = rect->lm_size_y = size_y;
                     rect->area = size_x * size_y;
                  }
               }
                              //lit vertices: lightmap UVs and mesh vertex + rectangle
               int num_lverts;
               if(!dtaRead(handle, &num_lverts, 4)){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               lit_lod->num_lverts = num_lverts;
               lit_lod->lit_uvs = new S_vector2[num_lverts];
               if(!lit_lod->lit_uvs){
                  delete lit_lod;
                  return I3DERR_OUTOFMEM;
               }
               if(!dtaRead(handle, lit_lod->lit_uvs, lit_lod->num_lverts * sizeof(S_vector2))){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               lit_lod->lverts = new S_lit_vertex[num_lverts];
               if(!lit_lod->lverts){
                  delete lit_lod;
                  return I3DERR_OUTOFMEM;
               }
               if(!dtaRead(handle, lit_lod->lverts, lit_lod->num_lverts * sizeof(S_lit_vertex))){
                  dbgPrintf("!! error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
                              //faces as indices into the lit vertices
               int num_indices;
               if(!dtaRead(handle, &num_indices, 4)){
                  dbgPrintf("!! Error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(mesh_level->NumFaces() * 3 != num_indices){
                  dbgPrintf("!! Error detected [ ( pLevel->FaceCount * 3 ) != FaceNum ]   I3D_lit_object::load()  "
                     "this:0x%x %s  handle:0x%x", this, GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, num_indices, lit_lod->index_buffer)){
                  dbgPrintf("!! Out of memory  I3D_litobject::Load()");
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               unsigned short *indices = lit_lod->index_buffer.ibuffer->m_Lock(lit_lod->index_buffer.base_index, 0);
               if(!dtaRead(handle, indices, num_indices * 2)){
                  dbgPrintf("!! Error reading data   I3D_lit_object::read()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
                              //lightmap rectangle of each face, per face group
               if(!lit_lod->SetNumFGI(lod_header.num_fgroups)){
                  dbgPrintf("!! Out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               I3D_face_group *fg = mesh_level->fgroups;
               for(int fg_i = 0; fg_i < lod_header.num_fgroups; fg_i++, fg = fg->next){
                  int num_faces;
                  if(dtaRead(handle, &num_faces, 4) != 4){
                     dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  if(num_faces != fg->num_faces){
                     dbgPrintf("!! Different  num_faces:%d   mesh num_faces:%d   I3D_lit_object::Load() %s", num_faces,
                        fg->num_faces, GetName());
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  unsigned short *face_rects = new unsigned short[num_faces];
                  if(!face_rects){
                     dbgPrintf("!! out of memory   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                     delete lit_lod;
                     ReportError(I3DERR_OUTOFMEM, 3);
                     return I3DERR_OUTOFMEM;
                  }
                  if(dtaRead(handle, face_rects, num_faces * 2) != num_faces * 2){
                              //(reports "out of memory" too)
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     ReportError(I3DERR_OUTOFMEM, 3);
                     return I3DERR_FILECORRUPTED;
                  }
                  lit_lod->AddFGindex(face_rects, fg_i);
               }
               if(!lit_lod->postProcess(mesh->lods[lod_i], true)){
                  dbgPrintf("!! lightmap can't be loaded  %s", GetName());
                  delete lit_lod;
                  return I3DERR_GENERIC;
               }
            }else{
                              //vertex colors
               if(level.mode & LITM_NUM_VERTS){
                  dtaRead(handle, &lit_lod->num_lverts, 4);
                  if(lit_lod->num_lverts != mesh_level->num_vertices){
                     dbgPrintf("!! Different  num_verts:%d   mesh num_verts:%d   I3D_lit_object::Load()  %s",
                        lit_lod->num_lverts, mesh_level->num_vertices, GetName());
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
               }else
                  lit_lod->num_lverts = mesh_level->num_vertices;
               lit_lod->colors = new unsigned int[lit_lod->num_lverts];
               if(!lit_lod->colors){
                  dbgPrintf("!! Out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               if(dtaRead(handle, lit_lod->colors, lit_lod->num_lverts * 4) != lit_lod->num_lverts * 4){
                  dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
            }
            level.lods[lod_i] = lit_lod;
         }
         level.constructed = true;
      }
   }
   return I3D_OK;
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

//not 100%: other register and stack slot choice (LS3DF keeps no variable in ebp and 'this' in a stack slot); our
// build shares the ProcessVertices call of the two clip branches of the first part and the FogProcess call of
// the lightmap part (LS3DF has two calls each); the calls and their order are the same
// LS3DF 0x10027880
void I3D_lit_object::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in the sector of the source and draw
                              // them by this visual
      I3D_visual *src_vis = (I3D_visual*)unknown_08;
      for(I3D_frame *frm = src_vis->parent; ; frm = frm->parent){
         if(!frm){
            AddFGHlpStruct.sector = pCurrentScene->primary_sector;
            break;
         }
         if(frm->type == FRAME_SECTOR){
            AddFGHlpStruct.sector = (I3D_sector*)frm;
            break;
         }
      }
      int first = AddFGHlpStruct.fgroups.count;
      src_vis->m_AddFGroups();
      for(int i = first; i < AddFGHlpStruct.fgroups.count; i++)
         AddFGHlpStruct.fgroups.data[i].vis = this;
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   float dist_2 = (unknown_184.bsphere.pos - AddFGHlpStruct.cam_pos).Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   if(!mlevel->fgroups)
      return;
   unsigned int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
                              //make the vertices of the level of detail
   S_lit_level &level = levels[active_level];
   litLod *lp = level.lods[lod_index];
   if(!lp){
      lp = new litLod;
      if(!lp){
         dbgPrintf("!! Out of memory    renderLitObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      level.lods[lod_index] = lp;
   }
   if(lp->vertices_dirty || !lp->vertices.vb){
      if(!lp->Create(mlevel, mesh, level.mode)){
         dbgPrintf("!! Out of memory    renderLitObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      lp->light_change_count = -1;
      lp->unknown_0c = -1;
   }
   bool changed;
   if(lp->frame_change_count != change_count){
      changed = true;
      lp->frame_change_count = change_count;
   }else
      changed = false;
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
   unsigned int base_index = lp->vertices.base_index;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;

   RENDER_FG_HELP_STRUCT rfg;
   rfg.sector = AddFGHlpStruct.sector;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.vis = this;
   if(!level.constructed){
                              //no lightmap: the mesh vertices (two UV sets, see litLod::Create), not lit
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
         lp->UpdateUV(LODC_UV2, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
            mesh->u_offset, mesh->v_offset);
      }
                              //software T&L: transform the vertices
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)1);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)0);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }
                              //vertex fog when the device has no table fog
         if(!(m_HardwareCaps & 4)){
            unsigned char *dst = lp->vertices.vbuf->m_Lock(base_index, 0);
            FogProcess(dst + offsetof(TLVERTEX2, specular) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, 0);
         }
      }
                              //add the face groups to the render list (as I3D_object::m_AddFGroups)
      for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
         rfg.fgroup = fg;
         I3D_material *mat = fg->material;
         if(!mat || !(mat->mat_flags & MATF_TEXTURE)){
            rfg.texture = NULL;
            rfg.sort_key = 0;
            ++AddFGHlpStruct.num_opaque;
         }else{
            rfg.texture = mat->GetTexture();
            if(mat->mat_flags & (MATF_TXT_ALPHA | MATF_80000000)){
               rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
               ++AddFGHlpStruct.num_alpha;
            }else{
               if(mat->mat_flags & MATF_CKEY)
                  rfg.sort_key = ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff) | 0x40000000;
               else
                  rfg.sort_key = (rfg.texture ? rfg.texture->uid : 0) & 0x7fff;
               ++AddFGHlpStruct.num_opaque;
            }
         }
         AddFGHlpStruct.fgroups.push_back(rfg);
      }
      return;
   }
   int num_lverts = lp->num_lverts;
                              //uid of the lightmap texture, part of the sort key of opaque groups
   unsigned short lm_uid;
   if(level.mode & LITM_COLORS){
                              //vertex colors: the mesh vertices (one UV set) with the loaded colors
      rfg.env_texture = NULL;
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
         lp->UpdateUV(LODC_UV1, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
            mesh->u_offset, mesh->v_offset);
      }
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)1);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_lverts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)0);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_lverts, vb,
               D3DPV_DONOTCOPYDATA);
         }
         if(!(m_HardwareCaps & 4)){
            unsigned char *dst = lp->vertices.vbuf->m_Lock(base_index, 0);
            FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
               sizeof(TLVERTEX), num_lverts, AddFGHlpStruct.sector->fog_light, 0);
         }
      }
      lm_uid = 0;
   }else{
                              //lightmap: the lit vertices, lit by the vertex lights too
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset))
         lp->UpdateUV(LODC_UV2, num_lverts, (unsigned char*)lp->uvs, sizeof(S_vector2), mesh->u_offset,
            mesh->v_offset);
                              //the lighting overwrote the fog in the diffuse alpha (vertex fog without
                              // m_HardwareCaps bit 0x80)
      BOOL fog_lost = FALSE;
                              //locked when needed
      unsigned char *dst = NULL;
      if(changed || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
         lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
         LightingSetSector(AddFGHlpStruct.sector);
         if(!(m_HardwareCaps & 0x81))
            fog_lost = TRUE;
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
                              //light the mesh vertices, then copy the color of each lit vertex
         static C_list<unsigned int> light_colors(32);
         light_colors.reserve(mlevel->num_vertices);
                              //LightingProcess keeps its light hash in lods[unknown_20c]
         lods[unknown_20c] = level.lods[unknown_20c];
         if(LightingProcess(&light_colors[0], sizeof(unsigned int), mlevel, src, sizeof(I3D_vertex_mesh), this,
            GetInvGeoMatrix(), 0x10, changed, NULL)){
            int i;
            if(m_HardwareCaps & 1){
               LVERTEX2 *v = (LVERTEX2*)dst;
               for(i = 0; i < num_lverts; i++, v++)
                  v->diffuse = light_colors[lp->lverts[i].vertex];
            }else{
               TLVERTEX2 *v = (TLVERTEX2*)dst;
               for(i = 0; i < num_lverts; i++, v++)
                  v->diffuse = light_colors[lp->lverts[i].vertex];
            }
         }
         lods[unknown_20c] = NULL;
      }
                              //software T&L: transform the positions of the lit vertices
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, lp->lit_vertices.vb, lp->lit_vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            lp->lit_vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)1);
            m_pD3DDevice8->ProcessVertices(lp->lit_vertices.base_index, base_index, num_lverts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, lp->lit_vertices.vb, lp->lit_vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            lp->lit_vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState((CLIP_STATE)0);
            m_pD3DDevice8->ProcessVertices(lp->lit_vertices.base_index, base_index, num_lverts, vb,
               D3DPV_DONOTCOPYDATA);
         }
         fog_lost = TRUE;
      }
      if(fog_lost && !(m_HardwareCaps & 4)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         if(m_HardwareCaps & 0x80){
            FogProcess(dst + offsetof(TLVERTEX2, specular) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_lverts, AddFGHlpStruct.sector->fog_light, 0);
         }else{
            FogProcess(dst + offsetof(TLVERTEX2, diffuse) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_lverts, AddFGHlpStruct.sector->fog_light, 1);
         }
      }
                              //the lightmap is drawn as the env texture
      rfg.env_texture = lp->lightmap->texture;
      lm_uid = rfg.env_texture->uid;
   }
                              //add the face groups to the render list; opaque groups are sorted by lightmap and
                              // texture
   unsigned int first_index = 0;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.unknown_0c = first_index;
      rfg.fgroup = fg;
      I3D_material *mat = fg->material;
      if(!mat || !(mat->mat_flags & MATF_TEXTURE)){
         rfg.texture = NULL;
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else{
         rfg.texture = mat->GetTexture();
         if(mat->mat_flags & (MATF_TXT_ALPHA | MATF_80000000)){
            rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
            ++AddFGHlpStruct.num_alpha;
         }else{
            if(mat->mat_flags & MATF_CKEY)
               rfg.sort_key = ((lm_uid | 0x8000) << 15) | ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff);
            else
               rfg.sort_key = ((lm_uid & 0x7fff) << 15) | ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff);
            ++AddFGHlpStruct.num_opaque;
         }
      }
      AddFGHlpStruct.fgroups.push_back(rfg);
      first_index += fg->num_faces * 3;
   }
}

//----------------------------

                              //m_RenderFGroup: texture stage states set back at the end (names are guesses)
#define LRFG_RESET_TEXCOORDINDEX 0x01  //stage 0
#define LRFG_RESET_ADDRESSU   0x02  //stage of the texture
#define LRFG_RESET_ADDRESSV   0x04  //stage of the texture
#define LRFG_RESET_COLORARG2  0x08  //stage 0
#define LRFG_RESET_COLORARG1  0x10  //stage 0

                              //color of the groups of a level without lightmaps (D3DRS_TEXTUREFACTOR)
#define LIT_NOT_CONSTRUCTED_COLOR 0xff00ffff

//not 100%: esi and edi swapped ('level' / 'lp'); in the single pass lightmap part LS3DF still inlines
// setNewBlendState(1) and setNewCullState there, but calls setNewColorOp1(m_Modulate2X) (our build runs out of
// inline budget at setNewCullState); the calls and their order are the same
// LS3DF 0x10028d40
void I3D_lit_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
                              //lightmap level; a mirrored copy uses the level and LOD of its source
   const litLod *lp;
   S_lit_level *level;
   int lod_index;
   if(vis_flags & VISF_MIRROR_COPY){
      I3D_lit_object *src = (I3D_lit_object*)unknown_08;
      level = &src->levels[src->active_level];
      lod_index = src->unknown_20c;
   }else{
      lod_index = unknown_20c;
      level = &levels[active_level];
   }
   lp = level->lods[lod_index];
   unsigned int num_verts = mesh->lods[lod_index]->num_vertices;
   I3D_face_group *fgroup = fg->fgroup;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
   I3D_material *mat = fgroup->material;
   unsigned int reset = 0;    //LRFG_RESET_...
   setNewAlphaOp(D3DTOP_SELECTARG1);

   if(!level->constructed){
                              //no lightmaps made: the texture modulated by LIT_NOT_CONSTRUCTED_COLOR
      m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, LIT_NOT_CONSTRUCTED_COLOR);
      setNewColorOp1(D3DTOP_DISABLE);
      setNewColorOp(D3DTOP_MODULATE);
      if(!mat){
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
         setNewColorOp(D3DTOP_SELECTARG1);
         setNewAlphaState((ALPHA_STATE)0);
         m_pD3DDevice8->SetTexture(0, NULL);
         reset = LRFG_RESET_COLORARG1;
      }else{
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset = LRFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= LRFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_TXT_ALPHA){
            setNewAlphaState((ALPHA_STATE)1);
                              //additive with an emissive color (tested by its bits)
            if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
               setNewBlendState((BLEND_STATE)0);
            else
               setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState((ALPHA_STATE)3);
            setNewBlendState((BLEND_STATE)0);
         }else
            setNewAlphaState((ALPHA_STATE)0);
         setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

         if(fg->texture){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
            reset |= LRFG_RESET_COLORARG2;
         }else{
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
            setNewColorOp(D3DTOP_SELECTARG1);
            setNewAlphaState((ALPHA_STATE)0);
            m_pD3DDevice8->SetTexture(0, NULL);
            reset |= LRFG_RESET_COLORARG1;
         }
      }
      if(m_HardwareCaps & 1)
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
      if(reset & LRFG_RESET_COLORARG2)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
      if(reset & LRFG_RESET_COLORARG1)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }else
   if(level->mode & LITM_COLORS){
                              //vertex colors (made by litLod::Create): the mesh vertices and faces
      setNewColorOp1(D3DTOP_DISABLE);
      setNewColorOp(m_Modulate2X);
      int num_lverts = lp->num_lverts;
      if(!mat){
         setNewAlphaState((ALPHA_STATE)0);
         m_pD3DDevice8->SetTexture(0, NULL);
      }else{
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset = LRFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= LRFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_TXT_ALPHA){
            setNewAlphaState((ALPHA_STATE)1);
            if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
               setNewBlendState((BLEND_STATE)0);
            else
               setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState((ALPHA_STATE)3);
            setNewBlendState((BLEND_STATE)0);
         }else
            setNewAlphaState((ALPHA_STATE)0);
         setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

         if(fg->texture)
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
         else
            m_pD3DDevice8->SetTexture(0, NULL);
      }
      if(m_HardwareCaps & 1)
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts, fgroup->faces.base_index,
         fgroup->num_faces);
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }else{
                              //lightmap (RENDER_FG_HELP_STRUCT::env_texture, first UV set): the lit vertices
                              // and their faces; the texture uses the second UV set
      int num_lverts = lp->num_lverts;
      if(m_HardwareCaps & 0x80){
                              //single pass: lightmap + vertex light on stage 0, the texture on stage 1
         setNewColorOp(D3DTOP_ADD);
         m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
         if(!mat){
            setNewColorOp1(D3DTOP_DISABLE);
            setNewAlphaState((ALPHA_STATE)0);
         }else{
            if(mat->mat_flags & MATF_CLAMP_U){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
               reset = LRFG_RESET_ADDRESSU;
            }
            if(mat->mat_flags & MATF_CLAMP_V){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
               reset |= LRFG_RESET_ADDRESSV;
            }
            if(mat->mat_flags & MATF_80000000){
               setNewAlphaState((ALPHA_STATE)1);
               setNewBlendState((BLEND_STATE)1);
            }else
            if(mat->mat_flags & MATF_TXT_ALPHA){
               setNewAlphaState((ALPHA_STATE)1);
               if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
                  setNewBlendState((BLEND_STATE)0);
               else
                  setNewBlendState((BLEND_STATE)1);
            }else
            if(mat->mat_flags & MATF_CKEY){
               setNewAlphaState((ALPHA_STATE)3);
               setNewBlendState((BLEND_STATE)0);
            }else
               setNewAlphaState((ALPHA_STATE)0);
            setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

            if(fg->texture){
               setNewColorOp1(m_Modulate2X);
               m_pD3DDevice8->SetTexture(1, fg->texture->d3d_texture);
            }else
               setNewColorOp1(D3DTOP_DISABLE);
         }
         if(m_HardwareCaps & 1)
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
         m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetIndices(lp->index_buffer.ib, lp->vertices.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            lp->index_buffer.base_index + fg->unknown_0c, fgroup->num_faces);
                              //(nothing sets this bit in the single pass)
         if(reset & LRFG_RESET_TEXCOORDINDEX)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
      }else{
                              //multipass: the texture, the lightmap + vertex light blended over it (2x), then
                              // the fog
         setNewColorOp1(D3DTOP_DISABLE);
         if(m_CurrFogState == 1)
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
         if(!mat){
            m_pD3DDevice8->SetTexture(0, NULL);
            setNewAlphaState((ALPHA_STATE)0);
         }else{
                              //bug of the original: the clamp is set on stage 1, but the texture is drawn on
                              // stage 0 here (docs/original-bugs.md)
            if(mat->mat_flags & MATF_CLAMP_U){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
               reset = LRFG_RESET_ADDRESSU;
            }
            if(mat->mat_flags & MATF_CLAMP_V){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
               reset |= LRFG_RESET_ADDRESSV;
            }
            if(mat->mat_flags & MATF_80000000){
               setNewAlphaState((ALPHA_STATE)1);
               setNewBlendState((BLEND_STATE)1);
            }else
            if(mat->mat_flags & MATF_TXT_ALPHA){
               setNewAlphaState((ALPHA_STATE)1);
               if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
                  setNewBlendState((BLEND_STATE)0);
               else
                  setNewBlendState((BLEND_STATE)1);
            }else
            if(mat->mat_flags & MATF_CKEY){
               setNewAlphaState((ALPHA_STATE)3);
               setNewBlendState((BLEND_STATE)0);
            }else
               setNewAlphaState((ALPHA_STATE)0);
            setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

            if(fg->texture){
               m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
               m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
               setNewColorOp(D3DTOP_SELECTARG1);
               reset |= LRFG_RESET_TEXCOORDINDEX;
            }else{
               setNewColorOp(D3DTOP_SELECTARG1);
               m_pD3DDevice8->SetTexture(0, NULL);
            }
         }
         SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
         m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetIndices(lp->index_buffer.ib, lp->vertices.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            fg->unknown_0c + lp->index_buffer.base_index, fgroup->num_faces);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
                              //lightmap pass; m_ProblemFlags 0x40: the device has no D3DTOP_ADD
         D3DTEXTUREOP op = D3DTOP_SELECTARG1;
         if(!(m_ProblemFlags & 0x40))
            op = D3DTOP_ADD;
         setNewColorOp(op);
         if(reset & LRFG_RESET_TEXCOORDINDEX){
                              //over the texture: dest * src * 2
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)4);
            setNewAlphaOp(D3DTOP_SELECTARG1);
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
         }else
            setNewAlphaState((ALPHA_STATE)0);
         m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            fg->unknown_0c + lp->index_buffer.base_index, fgroup->num_faces);
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                              //fog pass: the fog color blended by the vertex fog (in the diffuse alpha, see
                              // m_AddFGroups)
         if(m_CurrFogState == 1){
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
            setNewAlphaOp(D3DTOP_SELECTARG2);
            setNewColorOp(D3DTOP_SELECTARG2);
            m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, m_CurrFogColor);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)0);
            m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
               fg->unknown_0c + lp->index_buffer.base_index, fgroup->num_faces);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
         }
      }
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }
}

//----------------------------

                              //not 100%: other inline decisions (LS3DF calls ~lod out of line)
// LS3DF 0x10029f80
litLod::~litLod(){

   delete uvs;
   delete lit_uvs;
   delete unknown_3c;
   delete lightmap;
   if(fg_rects){
      for(int i = 0; i < num_fgroups; i++)
         delete fg_rects[i];
      delete fg_rects;
   }
   fg_rects = NULL;
                              //the pixels of 3 x 3 rectangles are their color
   RECTANGLE_INFO *rect = rect_infos;
   while(num_rect_infos--){
      if(rect->lm_size_x > LM_COLOR_RECT_SIZE){
         if(rect->data)
            delete rect->data;
         if(rect->lm_data)
            delete rect->lm_data;
      }
      rect++;
   }
   delete rect_infos;
   cIBMan.m_Free(index_buffer);
   delete lverts;
   if(lm_memory > 0)
      cVBMan.m_Free(lit_vertices);
   else
      delete colors;
   lm_memory = 0;
}

//----------------------------

// LS3DF 0x1002a0e0
bool litLod::Create(I3D_mesh_level *mesh_level, I3D_mesh_object *mesh, unsigned int mode){

   if((mode & LITM_LIGHTMAP) && !vertices_dirty && lit_vertices.vb){
      cVBMan.m_Free(lit_vertices);
      lit_vertices.Clear();
   }
   unsigned char *src = mesh_level->vertices.vbuf->m_Lock(mesh_level->vertices.base_index, 0);
   if(!num_lverts){
                              //nothing loaded: the mesh vertices (no second UV set)
      lod::Create(LODC_UV2 | LODC_COPY_POS | LODC_STATIC, mesh_level->num_vertices, src, sizeof(I3D_vertex_mesh),
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset);
      return true;
   }
   if(mode & LITM_COLORS){
                              //the mesh vertices with the loaded colors
      if(!lod::Create(LODC_UV1 | LODC_COPY_POS | LODC_STATIC, mesh_level->num_vertices, src, sizeof(I3D_vertex_mesh),
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset))
         return false;
      if(m_HardwareCaps & 1){
         LVERTEX *dst = (LVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
         unsigned int *color = colors;
         for(int i = num_lverts; i; i--, color++, dst++)
            dst->diffuse = *color;
      }else{
         TLVERTEX *dst = (TLVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
         unsigned int *color = colors;
         if(m_ProblemFlags & 4){
                              //no D3DTOP_MODULATE2X: the colors doubled here
            for(int i = num_lverts; i; i--, color++, dst++){
               unsigned int c = *color;
               unsigned int r = (c >> 15) & 0x1fe;
               if(r > 255)
                  r = 255;
               unsigned int g = (c >> 7) & 0x1fe;
               if(g > 255)
                  g = 255;
               unsigned int b = (c & 0xff) * 2;
               if(b > 255)
                  b = 255;
               dst->diffuse = (((r << 8) | g) << 8) | (c & 0xff000000) | b;
            }
         }else{
            for(int i = num_lverts; i; i--, color++, dst++)
               dst->diffuse = *color;
         }
      }
      return true;
   }
                              //lightmap: the lit vertices with the mesh UVs and the lightmap UVs
   if(m_HardwareCaps & 1){
      if(!lod::Create(LODC_UV2_B | LODC_STATIC, num_lverts, NULL, 0, (unsigned char*)lit_uvs, sizeof(S_vector2),
         (unsigned char*)uvs, sizeof(S_vector2), mesh->u_offset, mesh->v_offset))
         return false;
      LVERTEX2 *dst = (LVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
      for(int i = 0; i < num_lverts; i++, dst++)
         *(S_vector*)&dst->x = ((I3D_vertex_mesh*)src)[lverts[i].vertex].pos;
      return true;
   }
                              //software T&L: the positions in a vertex buffer of their own, made into
                              // TLVERTEX2 by lod::Create
   if((!vertices_dirty || !lit_vertices.vbuf) && !cVBMan.m_Alloc(D3DFVF_XYZ, D3DUSAGE_SOFTWAREPROCESSING,
      sizeof(S_vector), num_lverts, lit_vertices, VF_TRANS, false)){
      dbgPrintf("litLod::Create() - Error create VertexBuffer for LM !!");
      return false;
   }
   S_vector *pos = (S_vector*)lit_vertices.vbuf->m_Lock(lit_vertices.base_index, 0);
   for(int i = num_lverts; i--; )
      pos[i] = ((I3D_vertex_mesh*)src)[lverts[i].vertex].pos;
   lod::Create(LODC_UV2 | LODC_COPY_POS | LODC_STATIC, num_lverts, (unsigned char*)pos, sizeof(S_vector),
      (unsigned char*)lit_uvs, sizeof(S_vector2), (unsigned char*)uvs, sizeof(S_vector2), mesh->u_offset,
      mesh->v_offset);
   return true;
}

//----------------------------

inline unsigned short litLod::m_GetLVertex(unsigned short &vertex, unsigned short &rect){

   S_lit_vertex *lv = lverts;
   for(int i = 0; i < num_lverts; i++, lv++){
      if(lv->vertex == vertex && lv->rect == rect)
         return i;
   }
   dbgPrintf("!! vertex not found GetLVertex() vertex:%d rectangle:%d", vertex, rect);
   return 0;
}

//----------------------------

                              //not 100%: register use in the index buffer part
// LS3DF 0x1002a790
bool litLod::postProcess(I3D_mesh_level *mesh_level, bool loaded){

   lightmap = new LightMap;
   if(!lightmap){
      dbgPrintf("!! out of memory  litLod::postLoadProcess()  this:0x%x", this);
      ReportError(I3DERR_OUTOFMEM, 3);
      return false;
   }
   unsigned short *indices = new unsigned short[num_rect_infos];
   for(int i = 0; i < num_rect_infos; i++)
      indices[i] = i;
   lm_memory = 0;
   if(!lightmap->m_CreateLM(indices, rect_infos, num_rect_infos, &lm_memory)){
      dbgPrintf("!! can't create LM  litLod::postLoadProcess()  this:0x%x", this);
      delete indices;
      return false;
   }
   delete indices;
   uvs = new S_vector2[num_lverts];
   if(!loaded){
      if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, mesh_level->NumFaces() * 3, index_buffer)){
         dbgPrintf("!! Out of memory  litLod::postLoadProcess");
         ReportError(I3DERR_OUTOFMEM, 3);
         return false;
      }
   }
   if(!uvs || !lit_uvs){
      dbgPrintf("!! neklaply kontroly m_pUV:0x%x  m_pLitUV:0x%x  litLod::postLoadProcess()", uvs, lit_uvs);
      return false;
   }
                              //UVs of the mesh, and the lightmap UVs from 0..1 in the rectangle to the texture
                              // (to the texel centers)
   S_vector2 *uv = uvs;
   float *lit_uv = (float*)lit_uvs;
   S_lit_vertex *lv = lverts;
   float texel_u = 1.0f / lightmap->texture->size_x;
   float texel_v = 1.0f / lightmap->texture->size_y;
   for(int n = num_lverts; n--; lv++, uv++){
      const I3D_vertex_mesh &vert = mesh_level->LockVertices(0)[lv->vertex];
      uv->x = vert.u;
      uv->y = vert.v;
      if(num_rect_infos <= lv->rect){
         dbgPrintf("!! corrupted lightmap  litLod::postProcess()  m_numRectangles:%d < pVI->rect:%d", num_rect_infos,
            lv->rect);
         return false;
      }
      const RECTANGLE_INFO &rect = rect_infos[lv->rect];
      float u = lit_uv[0], v = lit_uv[1];
      if(rect.u < LM_RECT_ROTATED_U){
         *lit_uv++ = (float)((rect.lm_size_x - 1) * u * texel_u + rect.u + texel_u * .5);
         *lit_uv++ = (float)((rect.lm_size_y - 1) * v * texel_v + rect.v + texel_v * .5);
      }else{
         *lit_uv++ = (float)((rect.lm_size_y - 1) * v * texel_u + rect.u - LM_RECT_ROTATED_U + texel_u * .5);
         *lit_uv++ = (float)((rect.lm_size_x - 1) * u * texel_v + rect.v + texel_v * .5);
      }
   }
   if(!loaded){
                              //the faces as indices into the lit vertices
      unsigned short *dst = index_buffer.ibuffer->m_Lock(index_buffer.base_index, 0);
      int fg_i = 0;
      for(I3D_face_group *fg = mesh_level->fgroups; fg; fg = fg->next, fg_i++){
         unsigned short *face_rect = fg_rects[fg_i];
         unsigned int num_faces = fg->num_faces;
         I3D_triface *face = fg->GetFaces();
         for(; num_faces; num_faces--, face++, face_rect++, dst += 3){
            unsigned short rect = *face_rect;
            dst[0] = m_GetLVertex(face->vertex[0], rect);
            dst[1] = m_GetLVertex(face->vertex[1], rect);
            dst[2] = m_GetLVertex(face->vertex[2], rect);
         }
      }
   }
   return true;
}

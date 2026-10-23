#include "I3D\I3d_lit_object.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include "I3D\Load.h"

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

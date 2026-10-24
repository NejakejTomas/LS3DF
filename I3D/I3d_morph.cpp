#include "I3d_morph.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include <stddef.h>
#include <string.h>

                              //rw_data.dll (LS3D: _dtaRead@12)
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);

//----------------------------

// LS3DF 0x10034370
morphBase::morphBase():
   flags(5),
   m_numLevels(0),
   m_numRegions(0),
   weights(NULL),
   norm_weights(NULL),
   m_pMorphDef(NULL),
   unknown_18(NULL)
{}

//----------------------------

                              //not 100%: LS3DF inlines ~morph_buildinfo (defined later in this file); matches
                              // with /Ob2
// LS3DF 0x10034390
void morphBase::Clear(){
   flags = (flags & ~MORPHF_HAS_DEF) | MORPHF_WEIGHTS_CHANGED;
   m_numLevels = 0;
   m_numRegions = 0;
   delete[] weights;
   weights = NULL;
   delete unknown_18;
   unknown_18 = NULL;
   if(m_pMorphDef){
      m_pMorphDef->Release();
      m_pMorphDef = NULL;
   }
}

//----------------------------

// LS3DF 0x10034460
LS3D_RESULT morphBase::SetWeightB(int region, int level, float weight){
   weights[region * m_numLevels + level] = weight;
   flags |= 1;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10034490
float morphBase::GetWeightB(int region, int level) const{
   return weights[region * m_numLevels + level];
}

//----------------------------

// LS3DF 0x100344b0
void morphBase::NormalizeWeights(){
   int base = 0;
   for(int s = m_numRegions; s--; ){
      const float *w = weights + base;
      float sum = 0.0f;
      int i;
      for(i = m_numLevels; i--; )
         sum += (float)fabs(*w++);
      if(sum < MRG_ZERO){
                              //all weights zero: the first one gets everything
         float *nw = norm_weights + base;
         *nw++ = 1.0f;
         for(i = m_numLevels - 1; i--; )
            *nw++ = 0.0f;
      }else{
         float k = 1.0f / sum;
         float *nw = norm_weights + base;
         w = weights + base;
         for(i = m_numLevels; i--; nw++)
            *nw = *w++ * k;
      }
      base += m_numLevels;
   }
}

//----------------------------

                              //not 100%: two float products have their operands swapped (initial normal,
                              // weighted position in the level loop)
// LS3DF 0x10034570
void morphBase::UpdateMorphLod(int lod, I3D_mesh_object *mesh){
   if(!(flags & MORPHF_WEIGHTS_CHANGED) || !(flags & MORPHF_HAS_DEF))
      return;
   NormalizeWeights();
   if(!m_pMorphDef || lod >= m_pMorphDef->num_lods)
      return;
   morph_region *region = &m_pMorphDef->regions[m_pMorphDef->num_regions * lod];
   if(!region || !mesh)
      return;
   I3D_mesh_level *mesh_level = mesh->GetLOD(lod);
   if(!mesh_level)
      return;
                              //the vertices are taken as I3D_vertex_mesh, whatever the buffer's stride
   I3D_vertex_mesh *mesh_verts = (I3D_vertex_mesh*)mesh_level->vertices.vbuf->m_Lock(
      mesh_level->vertices.base_index, 0);
   const float *region_weights = norm_weights;
   for(int i = m_numRegions; i--; region++){
                              //original bug: indices can be NULL (see LoadImageB), they are not checked
                              // (see docs/original-bugs.md)
      const unsigned short *index = region->indices;
      const S_morph_vertex *morph_vert = region->vertices;
      for(int j = region->num_vertices; j--; ){
                              //assigned, not initialized: the sums stay on the stack, as in LS3DF
         S_vector pos, normal;
         pos = morph_vert->pos * region_weights[0];
         normal = morph_vert->normal * region_weights[0];
         ++morph_vert;
         const float *weight = region_weights + 1;
         for(int k = m_numLevels - 1; k--; weight++, morph_vert++){
            if(*weight > MRG_ZERO){
               pos += morph_vert->pos * *weight;
               normal += morph_vert->normal * *weight;
            }
         }
         I3D_vertex_mesh &vertex = mesh_verts[*index++];
         vertex.pos = pos;
         vertex.normal = normal;
      }
      region_weights += m_numLevels;
   }
   flags &= ~MORPHF_WEIGHTS_CHANGED;
}

//----------------------------

                              //not 100%: one float product has its operands swapped (weighted position in
                              // the level loop)
// LS3DF 0x10034810
void morphBase::UpdateMorphLod(void *dst, unsigned int stride, int lod, I3D_mesh_object *const mesh){
   if(!(flags & MORPHF_WEIGHTS_CHANGED) || !(flags & MORPHF_HAS_DEF))
      return;
   NormalizeWeights();
   if(!m_pMorphDef || lod >= m_pMorphDef->num_lods)
      return;
   morph_region *region = &m_pMorphDef->regions[m_pMorphDef->num_regions * lod];
   if(!region || !mesh)
      return;
   I3D_mesh_level *mesh_level = mesh->GetLOD(lod);
   if(!mesh_level)
      return;
                              //the vertices are taken as I3D_vertex_mesh, whatever the buffer's stride
   I3D_vertex_mesh *mesh_verts = (I3D_vertex_mesh*)mesh_level->vertices.vbuf->m_Lock(
      mesh_level->vertices.base_index, 0);
   const float *region_weights = norm_weights;
   for(int i = m_numRegions; i--; region++){
                              //original bug: indices can be NULL (see LoadImageB), they are not checked
                              // (see docs/original-bugs.md)
      const unsigned short *index = region->indices;
      const S_morph_vertex *morph_vert = region->vertices;
      for(int j = region->num_vertices; j--; ){
                              //assigned, not initialized: the sums stay on the stack, as in LS3DF
         S_vector pos, normal;
         pos = morph_vert->pos * region_weights[0];
         normal = morph_vert->normal * region_weights[0];
         ++morph_vert;
         const float *weight = region_weights + 1;
         for(int k = m_numLevels - 1; k--; weight++, morph_vert++){
            if(*weight > MRG_ZERO){
               pos += morph_vert->pos * *weight;
               normal += morph_vert->normal * *weight;
            }
         }
         I3D_vertex_mesh &vertex = mesh_verts[*index];
         vertex.pos = pos;
         vertex.normal = normal;
         *(S_vector*)((BYTE*)dst + *index * stride) = pos;
         ++index;
      }
      region_weights += m_numLevels;
   }
   flags &= ~MORPHF_WEIGHTS_CHANGED;
}

//----------------------------

// LS3DF 0x10034ad0
LS3D_RESULT morphBase::DuplicateMorphDef(morphBase *const src){
   if(!src->m_pMorphDef){
      dbgPrintf("!! No m_pMorphDef  morphBase::DuplicateMorphDef()");
      return I3DERR_GENERIC;
   }
   if(m_pMorphDef)
      m_pMorphDef->Release();
   m_pMorphDef = src->m_pMorphDef;
   ++m_pMorphDef->ref;
   m_numLevels = src->m_numLevels;
   m_numRegions = src->m_numRegions;
   delete[] weights;
                              //weights and normalized weights in one block
   weights = new float[m_numLevels * m_numRegions * 2];
   if(!weights){
      dbgPrintf("!! Out of memory  morphBase::DuplicateMorphDef()");
      return I3DERR_OUTOFMEM;
   }
   norm_weights = weights + m_numLevels * m_numRegions;
   memcpy(weights, src->weights, m_numLevels * m_numRegions * sizeof(float));
   return I3D_OK;
}

//----------------------------
                              //out of memory: no morphing, set the image error and return
#define LOAD_IMAGE_OUT_OF_MEMORY \
   dbgPrintf("!! Out of memory  morphBase::LoadImageB()"); \
   m_numLevels = 0; \
   m_numRegions = 0; \
   ImageErrFlg = I3DERR_OUTOFMEM; \
   return

// LS3DF 0x10034bd0
void morphBase::LoadImageB(){
   dtaRead(LoadImageHandle, &m_numLevels, 1);
   if(!m_numLevels)
      return;
   dtaRead(LoadImageHandle, &m_numRegions, 1);
   int num_lods = 0;
   dtaRead(LoadImageHandle, &num_lods, 1);
   m_pMorphDef = new MorphDef(num_lods, m_numRegions);
   if(!m_pMorphDef){
      LOAD_IMAGE_OUT_OF_MEMORY;
   }
   morph_region *rg = (m_pMorphDef->num_lods > 0) ? m_pMorphDef->regions : NULL;
   for(int i = m_numRegions * num_lods; i--; rg++){
      rg->num_vertices = 0;
      dtaRead(LoadImageHandle, &rg->num_vertices, 2);
      if(!rg->num_vertices)
         continue;
      rg->vertices = (S_morph_vertex*)_aligned_malloc(rg->num_vertices * m_numLevels * sizeof(S_morph_vertex),
         16);
      if(!rg->vertices){
         LOAD_IMAGE_OUT_OF_MEMORY;
      }
      dtaRead(LoadImageHandle, rg->vertices, rg->num_vertices * m_numLevels * sizeof(S_morph_vertex));
      bool has_indices;
      dtaRead(LoadImageHandle, &has_indices, 1);
      if(has_indices){
         rg->indices = new unsigned short[rg->num_vertices];
         if(!rg->indices){
            LOAD_IMAGE_OUT_OF_MEMORY;
         }
         dtaRead(LoadImageHandle, rg->indices, rg->num_vertices * sizeof(unsigned short));
      }else
         rg->indices = NULL;
   }
                              //weights and norm_weights in one block; weight 1 for level 0
   weights = new float[m_numRegions * m_numLevels * 2];
   if(!weights){
      LOAD_IMAGE_OUT_OF_MEMORY;
   }
   norm_weights = weights + m_numLevels * m_numRegions;
   float *w = weights;
   for(int r = m_numRegions; r > 0; r--){
      *w++ = 1.0f;
      for(int j = m_numLevels - 1; j > 0; j--)
         *w++ = 0.0f;
   }
   flags |= 2;
   dtaRead(LoadImageHandle, &m_pMorphDef->bound_volume, sizeof(m_pMorphDef->bound_volume));
}

#undef LOAD_IMAGE_OUT_OF_MEMORY

//----------------------------

                              //not 100%: LS3DF inlines morphBase::morphBase (matches with /Ob2 for
                              // this file), we call it
// LS3DF 0x10034e30
I3D_morph::I3D_morph(){
   unknown_1d4 = I3D_VISUAL_MORPH;
}

//----------------------------

                              //not 100%: LS3DF inlines Clear (with ~morph_buildinfo and MorphDef::Release),
                              // we call it; matches with /Ob2
// LS3DF 0x10034eb0
I3D_morph::~I3D_morph(){
   Clear();
}

//----------------------------
                              //LS3DF has no own code: folded with I3D_billboard::SetSpace (same code)
// LS3DF 0x10005e30
void I3D_morph::SetSpace(bool){
}

//----------------------------

// LS3DF 0x10034fe0
int I3D_morph::NumLevels() const{
   return m_numLevels;
}

//----------------------------

// LS3DF 0x10034ff0
int I3D_morph::NumRegions() const{
   return m_numRegions;
}

//----------------------------

                              //not 100%: LS3DF keeps region in esi and level in edi, we get them swapped
// LS3DF 0x10035000
LS3D_RESULT I3D_morph::SetWeight(int region, int level, float weight){
   if(region >= 0 && region < m_numRegions && level >= 0 && level < m_numLevels){
      ++change_count;
      flags |= 1;
      weights[region * m_numLevels + level] = weight;
      vis_flags &= ~VISF_40000;
      return I3D_OK;
   }
   dbgPrintf("!! index out of range  I3D_morph::SetWeight()  this:0x%x  %s  region:%d m_numRegions:%d  level:%d m_numLevels:%d",
      this, GetName(), region, m_numRegions, level, m_numLevels);
   return I3DERR_INVALIDPARAMS;
}

//----------------------------

                              //not 100%: LS3DF keeps region in esi and level in edi, we get them swapped
// LS3DF 0x100350b0
float I3D_morph::GetWeight(int region, int level) const{
   if(region >= 0 && region < m_numRegions && level >= 0 && level < m_numLevels)
      return weights[region * m_numLevels + level];
   dbgPrintf("!! index out of range  I3D_morph::GetWeight()  this:0x%x  %s  region:%d m_numRegions:%d  level:%d m_numLevels:%d",
      this, GetName(), region, m_numRegions, level, m_numLevels);
   return 0.0f;
}

//----------------------------

// LS3DF 0x10035130
void I3D_morph::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   I3D_object::SetMesh(new_mesh, keep_lods);
   if(m_pMorphDef)
      bound_volume = m_pMorphDef->bound_volume;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------

                              //not 100%: LS3DF inlines Clear (but calls ~morph_buildinfo and MorphDef::Release
                              // in it) and ~morph_buildinfo for both 'delete unknown_18'; we call them. Also
                              // not 100% with /Ob2 (see docs/todo-after-matching.md, "Inlining flag")
// LS3DF 0x10035180
LS3D_RESULT I3D_morph::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   vis_flags &= ~VISF_40000;
   I3D_frame::Duplicate(src);
   flags &= ~(MORPHF_HAS_DEF | MORPHF_0004);
   I3D_morph *mrph = (I3D_morph*)src;
   if(mrph->type != FRAME_VISUAL){
      if(mrph->type != FRAME_EMITOR)
         return I3D_OK;
                              //LS3DF only clears the pointers of the levels of detail (no delete)
      memset(lods, 0, sizeof(lods));
      Clear();
      SetMesh(((I3D_emitor*)src)->mesh, true);
      delete unknown_18;
      unknown_18 = NULL;
      return I3D_OK;
   }
   memset(lods, 0, sizeof(lods));
   Clear();
   switch(mrph->unknown_1d4){
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMORPH:
                              //a mirrored copy only shares the mesh
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      {
                              //original bug: a single morph's morphBase is at another offset, but it is
                              // read as an I3D_morph's (see docs/original-bugs.md)
         LS3D_RESULT ir = DuplicateMorphDef(mrph);
         if(I3D_FAIL(ir)){
            SetMesh(mrph->mesh, false);
            return ir;
         }
                              //the morph changes the vertices: own copy of the mesh
         I3D_mesh_object *mo = pI3DDriver->CreateMesh();
         if(!mo){
            dbgPrintf("!! Out of memory  I3D_morph::Duplicate()");
            return I3DERR_OUTOFMEM;
         }
         ir = mo->Duplicate(mrph->mesh);
         if(I3D_FAIL(ir)){
            mo->Release();
            return ir;
         }
         flags |= MORPHF_HAS_DEF;
         SetMesh(mo, false);
         mo->Release();
      }
      lightness = mrph->lightness;
      transparency = mrph->transparency;
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
copy_mesh:
      SetMesh(mrph->mesh, false);
      lightness = mrph->lightness;
      transparency = mrph->transparency;
      break;
   default:
      return I3DERR_GENERIC;
   }
   vis_flags = mrph->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = mrph->bound_volume;
   if(mrph->vis_flags & VISF_0040){
      if(!(mrph->vis_flags & VISF_40000))
         mrph->UpdateWBoundProc();
      unknown_184 = mrph->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
   delete unknown_18;
   unknown_18 = NULL;
   return I3D_OK;
}

//----------------------------

//not 100%: other inline decisions (LS3DF calls C_list::push_back out of line in the first 4 C_VBuffer::m_Lock,
// we inline it in all 6) and other register use (we need ebp); the search of the sector loop has the test at
// the bottom (see docs/codegen.md, "Open problems"); the calls and their order are the same
// LS3DF 0x100354f0
void I3D_morph::m_AddFGroups(){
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
   lod *lp = lods[lod_index];
   if(!lp || lp->vertices_dirty){
      if(!lp){
         lp = new lod;
         if(!lp){
            dbgPrintf("!! Out of memory  I3D_morph::m_AddFGroups()");
            return;
         }
      }
                              //vertices_dirty stays set: the vertices are not made again
      lods[lod_index] = lp;
   }
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
                              //make the vertices of the level of detail
   if(!lp->vertices.vb){
      if(!lp->Create(((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1) | LODC_COPY_POS | LODC_STATIC,
         mlevel->num_vertices, src, sizeof(I3D_vertex_mesh), src + offsetof(I3D_vertex_mesh, u),
         sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset)){
         dbgPrintf("!! Out of memory    renderObject()");
         return;
      }
      lp->light_change_count = -1;
      lp->unknown_0c = -1;
   }
                              //the last level of detail fades out in the second half of its range (unlike
                              // I3D_object, the whole range of the level before is added)
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range;
      float scale = RSLodQuality * unknown_114;
      float fade = 1.0f - (dist_2 / (scale * scale) - fade_start) / (mlevel->lod_range - fade_start);
      if(fade > 1.0f)
         fade = 1.0f;
      m_SetLastLodDistTransparency(fade);
   }else
      m_SetLastLodDistTransparency(1.0f);

   bool changed;
   if(lp->frame_change_count != change_count){
      changed = true;
      lp->frame_change_count = change_count;
   }else
      changed = false;
   unsigned int base_index = lp->vertices.base_index;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //locked when needed
   unsigned char *dst = NULL;
                              //UV animation of the mesh
   if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
      lp->UpdateUV((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1, mlevel->num_vertices,
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), mesh->u_offset, mesh->v_offset);
   }
   if(changed){
                              //morph the mesh vertices; the positions also go into the vertices of the level
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            UpdateMorphLod(dst, sizeof(LVERTEX2), lod_index, mesh);
         else
            UpdateMorphLod(dst, sizeof(LVERTEX), lod_index, mesh);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            UpdateMorphLod(dst, sizeof(TLVERTEX2), lod_index, mesh);
         else
            UpdateMorphLod(dst, sizeof(TLVERTEX), lod_index, mesh);
      }
   }
                              //lighting
   if(changed || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
      lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
      LightingSetSector(AddFGHlpStruct.sector);
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, src, sizeof(I3D_vertex_mesh),
               this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, src, sizeof(I3D_vertex_mesh),
               this, GetInvGeoMatrix(), 1, changed, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, src,
               sizeof(I3D_vertex_mesh), this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, src,
               sizeof(I3D_vertex_mesh), this, GetInvGeoMatrix(), 1, changed, lp);
      }
   }
   if(lp->alpha_dirty){
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            TransparencyProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, this, lp);
         else
            TransparencyProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, this, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            TransparencyProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, this, lp);
         else
            TransparencyProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, this, lp);
      }
   }
                              //env map UVs
   if((mlevel->level_flags & MLF_ENV_TEXTURE) &&
      (last_render != RenderNumberMinus1 || changed || renderCameraChanged ||
      !IsAbsMrgZero(mesh->env_u_offset - lp->env_u_offset) || !IsAbsMrgZero(mesh->env_v_offset - lp->env_v_offset))){
      lp->env_u_offset = mesh->env_u_offset;
      lp->env_v_offset = mesh->env_v_offset;
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         EnvProcess(dst + offsetof(LVERTEX2, u2), sizeof(LVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
            AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
            mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
      }else{
         EnvProcess(dst + offsetof(TLVERTEX2, u2), sizeof(TLVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
            AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
            mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
      }
   }
                              //software T&L: transform the vertices
   if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
      if(frm_flags & FRMF_CLIP){
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)1);
      }else{
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)0);
      }
      m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
                              //vertex fog when the device has no table fog
      if(!(m_HardwareCaps & 4)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
            (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(TLVERTEX2) : sizeof(TLVERTEX), num_verts,
            AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & 0x80));
      }
   }
                              //add the face groups to the render list
   RENDER_FG_HELP_STRUCT rfg;
   rfg.sector = AddFGHlpStruct.sector;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.vis = this;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.fgroup = fg;
      I3D_material *mat = fg->material;
      if(mat && (mat->mat_flags & MATF_TEXTURE))
         rfg.texture = mat->GetTexture();
      else
         rfg.texture = NULL;
      if(mat && (mat->mat_flags & MATF_ENV_TEXTURE))
         rfg.env_texture = mat->GetEnvTexture();
      else
         rfg.env_texture = NULL;
                              //opaque groups are sorted by texture, transparent ones by depth
      if(!mat || (!rfg.texture && mat->alpha * lod_fade * transparency >= 1.0f)){
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else
      if(!(mat->mat_flags & (MATF_TXT_ALPHA | MATF_80000000)) && mat->alpha * lod_fade * transparency >= 1.0f){
         if(mat->mat_flags & MATF_CKEY)
            rfg.sort_key = ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff) | 0x40000000;
         else
            rfg.sort_key = (rfg.texture ? rfg.texture->uid : 0) & 0x7fff;
         ++AddFGHlpStruct.num_opaque;
      }else{
         rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
         ++AddFGHlpStruct.num_alpha;
      }
      AddFGHlpStruct.fgroups.push_back(rfg);
   }
}

//----------------------------

// LS3DF 0x10036540
morph_buildinfo::~morph_buildinfo(){
   int i;
   for(i = 0; i < 8; i++){
      if(unknown_00[i])
         unknown_00[i]->Release();
   }
   for(i = 0; i < 16; i++){
      if(unknown_20[i])
         unknown_20[i]->Release();
   }
}

//----------------------------

// LS3DF 0x10036580
MorphDef::MorphDef(int num_lods, int num_regions):
   ref(1)
{
   if(num_lods <= 0 || num_regions <= 0){
      dbgPrintf("!! Invalid parameter  MorphDef constructor");
      this->num_lods = 0;
      this->num_regions = 0;
      regions = NULL;
      return;
   }
   regions = new morph_region[num_lods * num_regions];
   if(!regions){
      dbgPrintf("!! Out of memory  MorphDef constructor");
      this->num_lods = 0;
      this->num_regions = 0;
      return;
   }
   this->num_lods = num_lods;
   this->num_regions = num_regions;
   bound_volume.bbox.Invalidate();
   bound_volume.bsphere.pos = S_vector(0, 0, 0);
   bound_volume.bsphere.radius = 0;
}

//----------------------------

// LS3DF 0x10036750
void I3D_morph::LoadImage(){
   flags &= ~MORPHF_0004;
   I3D_object::LoadImage();
   LoadImageB();
   if(m_pMorphDef)
      bound_volume = m_pMorphDef->bound_volume;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------

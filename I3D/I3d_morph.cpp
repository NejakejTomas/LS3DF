#include "I3d_morph.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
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
   int num_def_regions = 0;
   dtaRead(LoadImageHandle, &num_def_regions, 1);
   m_pMorphDef = new MorphDef(num_def_regions, m_numRegions);
   if(!m_pMorphDef){
      LOAD_IMAGE_OUT_OF_MEMORY;
   }
   morph_region *rg = (m_pMorphDef->num_regions > 0) ? m_pMorphDef->regions : NULL;
   for(int i = m_numRegions * num_def_regions; i--; rg++){
      rg->unknown_00 = 0;
      dtaRead(LoadImageHandle, &rg->unknown_00, 2);
      if(!rg->unknown_00)
         continue;
      rg->unknown_08 = _aligned_malloc(rg->unknown_00 * m_numLevels * 24, 16);
      if(!rg->unknown_08){
         LOAD_IMAGE_OUT_OF_MEMORY;
      }
      dtaRead(LoadImageHandle, rg->unknown_08, rg->unknown_00 * m_numLevels * 24);
      bool has_indices;
      dtaRead(LoadImageHandle, &has_indices, 1);
      if(has_indices){
         rg->unknown_04 = new short[rg->unknown_00];
         if(!rg->unknown_04){
            LOAD_IMAGE_OUT_OF_MEMORY;
         }
         dtaRead(LoadImageHandle, rg->unknown_04, rg->unknown_00 * 2);
      }else
         rg->unknown_04 = NULL;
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

                              //mock: adds nothing to the render list
// LS3DF mock 0x100354f0
void I3D_morph::m_AddFGroups(){
   OutputDebugString("void I3D_morph::m_AddFGroups()\n");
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
MorphDef::MorphDef(int num_regions, int num_levels):
   ref(1)
{
   if(num_regions <= 0 || num_levels <= 0){
      dbgPrintf("!! Invalid parameter  MorphDef constructor");
      this->num_regions = 0;
      this->num_levels = 0;
      regions = NULL;
      return;
   }
   regions = new morph_region[num_regions * num_levels];
   if(!regions){
      dbgPrintf("!! Out of memory  MorphDef constructor");
      this->num_regions = 0;
      this->num_levels = 0;
      return;
   }
   this->num_regions = num_regions;
   this->num_levels = num_levels;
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

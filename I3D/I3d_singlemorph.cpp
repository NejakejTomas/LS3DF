#include "I3D\I3d_singlemorph.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"

//----------------------------

// LS3DF 0x10056e80
I3D_singlemorph::I3D_singlemorph(){
   unknown_1d4 = I3D_VISUAL_SINGLEMORPH;
}

//----------------------------

// LS3DF 0x10056f10
I3D_singlemorph::~I3D_singlemorph(){
   Clear();
}

//----------------------------

// LS3DF 0x10056f70
int I3D_singlemorph::NumLevels() const{
   return m_numLevels;
}

//----------------------------

// LS3DF 0x10056f80
int I3D_singlemorph::NumRegions() const{
   return m_numRegions;
}

//----------------------------

                              //not 100%: LS3DF increments vertex_change_count in memory (inc [mem]) and saves
                              // ebx at the start; we load/increment/store it later (an inline call after the
                              // increment gives inc [mem], but then "and [mem]" for vis_flags)
// LS3DF 0x10056f90
LS3D_RESULT I3D_singlemorph::SetWeight(int region, int level, float weight){
   if(region >= 0 && region < m_numRegions && level >= 0 && level < m_numLevels){
      ++vertex_change_count;
      vis_flags &= ~VISF_40000;
      SetWeightB(region, level, weight);
      return I3D_OK;
   }
   dbgPrintf("!! index out of range  I3D_singlemorph::SetWeight()  this:0x%x  %s  region:%d m_numRegions:%d  level:%d m_numLevels:%d",
      this, GetName(), region, m_numRegions, level, m_numLevels);
   return I3DERR_INVALIDPARAMS;
}

//----------------------------

// LS3DF 0x10057030
float I3D_singlemorph::GetWeight(int region, int level) const{
   if(region >= 0 && region < m_numRegions && level >= 0 && level < m_numLevels)
      return GetWeightB(region, level);
   dbgPrintf("!! index out of range  I3D_singlemorph::GetWeight()  this:0x%x  %s  region:%d m_numRegions:%d  level:%d m_numLevels:%d",
      this, GetName(), region, m_numRegions, level, m_numLevels);
   return 0.0f;
}

//----------------------------

// LS3DF 0x100570b0
void I3D_singlemorph::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   I3D_singlemesh::SetMesh(new_mesh, keep_lods);
   if(m_pMorphDef)
      bound_volume = m_pMorphDef->bound_volume;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------

                              //not 100% (26 instructions): register use; LS3DF increments vertex_change_count
                              // in memory (inc [mem]; an inline morphBase method for the flags line gives it)
                              // and swaps esi/edi in the emitor branch
// LS3DF 0x10057100
LS3D_RESULT I3D_singlemorph::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   vis_flags &= ~VISF_40000;
   I3D_frame::Duplicate(src);
   ++vertex_change_count;
   flags &= ~(MORPHF_HAS_DEF | MORPHF_0004);
   I3D_singlemorph *smorph = (I3D_singlemorph*)src;
   if(smorph->type != FRAME_VISUAL){
      if(smorph->type == FRAME_EMITOR){
         Clear();
         ClearJoints();
         DeleteLods();
         src->UpdateV();
         SetMesh(((I3D_emitor*)src)->mesh, true);
      }
      return I3D_OK;
   }
   Clear();
   ClearJoints();
   DeleteLods();
   src->UpdateV();
   switch(smorph->unknown_1d4){
   case I3D_VISUAL_SINGLEMESH:
                              //a mirrored copy only shares the mesh
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      lightness = smorph->lightness;
      transparency = smorph->transparency;
                              //the mesh itself is not taken
      {
         LS3D_RESULT ir = DuplicateSinglemeshDef(smorph);
         if(I3D_FAIL(ir))
            return ir;
      }
      break;
   case I3D_VISUAL_MORPH:
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      {
         I3D_morph *mrph = (I3D_morph*)src;
         lightness = mrph->lightness;
         transparency = mrph->transparency;
         if(!(mrph->flags & MORPHF_HAS_DEF))
            SetMesh(mrph->mesh, false);
         else{
            LS3D_RESULT ir = DuplicateMorphDef(mrph);
            if(I3D_FAIL(ir)){
               SetMesh(mrph->mesh, false);
               return ir;
            }
                              //the morph changes the vertices: own copy of the mesh
            I3D_mesh_object *mo = pI3DDriver->CreateMesh();
            if(!mo){
               dbgPrintf("!! Out of memory  I3D_singlemorph::Duplicate()");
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
      }
      break;
   case I3D_VISUAL_SINGLEMORPH:
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      lightness = smorph->lightness;
      transparency = smorph->transparency;
                              //as for I3D_VISUAL_MORPH (LS3DF has the code twice), then the joint data
      {
         if(!(smorph->flags & MORPHF_HAS_DEF))
            SetMesh(smorph->mesh, false);
         else{
            LS3D_RESULT ir = DuplicateMorphDef(smorph);
            if(I3D_FAIL(ir)){
               SetMesh(smorph->mesh, false);
               return ir;
            }
            I3D_mesh_object *mo = pI3DDriver->CreateMesh();
            if(!mo){
               dbgPrintf("!! Out of memory  I3D_singlemorph::Duplicate()");
               return I3DERR_OUTOFMEM;
            }
            ir = mo->Duplicate(smorph->mesh);
            if(I3D_FAIL(ir)){
               mo->Release();
               return ir;
            }
            flags |= MORPHF_HAS_DEF;
            SetMesh(mo, false);
            mo->Release();
         }
         LS3D_RESULT ir = DuplicateSinglemeshDef(smorph);
         if(I3D_FAIL(ir))
            return ir;
      }
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
copy_mesh:
      SetMesh(smorph->mesh, false);
      lightness = smorph->lightness;
      transparency = smorph->transparency;
      break;
   default:
      return I3DERR_GENERIC;
   }
   vis_flags = smorph->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = smorph->bound_volume;
   if(smorph->vis_flags & VISF_0040){
      if(!(smorph->vis_flags & VISF_40000))
         smorph->UpdateWBoundProc();
      unknown_184 = smorph->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10057580
void I3D_singlemorph::UpdateBoundProc(){
   I3D_singlemesh::UpdateBoundProc();
}

//----------------------------

// LS3DF 0x10057590
void I3D_singlemorph::UpdateLod(int lod_index){
   if(flags & MORPHF_WEIGHTS_CHANGED){
      UpdateMorphLod(lod_index, mesh);
      UpdateVertices(lod_index);
   }
   I3D_singlemesh::UpdateLod(lod_index);
}

//----------------------------

// LS3DF 0x100575d0
void I3D_singlemorph::LoadImage(){
   flags &= ~MORPHF_0004;
   I3D_singlemesh::LoadImage();
   if(ImageErrFlg)
      return;
   LoadImageB();
   if(m_pMorphDef)
      bound_volume = m_pMorphDef->bound_volume;
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
}

//----------------------------
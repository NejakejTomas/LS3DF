#include "I3D\I3d_singlemorph.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x10056e80
I3D_singlemorph::I3D_singlemorph(){
   unknown_1d4 = I3D_VISUAL_SINGLEMORPH;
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
                              // ebx at the start; we load/increment/store it later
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

// LS3DF 0x10057580
void I3D_singlemorph::UpdateBoundProc(){
   I3D_singlemesh::UpdateBoundProc();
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
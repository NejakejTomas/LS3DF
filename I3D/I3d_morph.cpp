#include "I3d_morph.h"
#include <stddef.h>

//----------------------------

// LS3DF 0x10034370
morphBase::morphBase():
   flags(5),
   m_numLevels(0),
   m_numRegions(0),
   weights(NULL),
   norm_weights(NULL),
   unknown_14(0),
   unknown_18(NULL)
{}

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

                              //not 100%: LS3DF keeps the row pointer and m_numLevels in registers for both
                              // loops (other register use, the second loop copies the pointer)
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
         w = weights + base;
         float *nw = norm_weights + base;
         for(i = m_numLevels; i--; )
            *nw++ = *w++ * k;
      }
      base += m_numLevels;
   }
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
      weights[region * m_numLevels + level] = weight;
      flags |= 1;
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
   bbox.Invalidate();
   unknown_28 = S_vector(0, 0, 0);
   unknown_34 = 0;
}

//----------------------------

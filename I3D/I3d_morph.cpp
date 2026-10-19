#include "I3d_morph.h"

//----------------------------

// LS3DF 0x10034460
LS3D_RESULT morphBase::SetWeightB(int set, int index, float weight){
   weights[set * num_weights + index] = weight;
   flags |= 1;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10034490
float morphBase::GetWeightB(int set, int index) const{
   return weights[set * num_weights + index];
}

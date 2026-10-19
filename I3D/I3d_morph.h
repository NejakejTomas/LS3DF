// Morphing base class (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_morph.obj.
// Layout from LS3DF: constructor 0x10034370 (size 0x1c, no vtable), SetWeightB, GetWeightB, NormalizeWeights.
// Signatures from the LS3D mangled names.

#ifndef __I3D_MORPH_H
#define __I3D_MORPH_H

#include "LS3D.h"

#ifndef GHIDRA_TYPES

class morphBase{
   unsigned int flags;        //0x00: set to 5 by the constructor; bit 1 = weights changed
   int num_weights;           //0x04: weights per set (row size of weights)
   int num_weight_sets;       //0x08: NormalizeWeights loops over this many sets
   float *weights;            //0x0c
   float *norm_weights;       //0x10: written by NormalizeWeights
   int unknown_14;
   void *unknown_18;          //allocated by AddRegion (LS3D)
protected:
   LS3D_RESULT SetWeightB(int set, int index, float weight);
   float GetWeightB(int set, int index) const;
};

#endif   //!GHIDRA_TYPES

#endif

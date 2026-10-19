// Morphing (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_morph.obj.
// morphBase: constructor 0x10034370 (size 0x1c, no vtable), SetWeightB, GetWeightB, NormalizeWeights. Member names
// m_numLevels, m_numRegions from the I3D_morph::SetWeight messages.
// I3D_morph: base I3D_object, then morphBase at +0x21c (constructor 0x10034e30). Only the I3D_void_interface
// methods are declared; the vtable order is not done yet.
// Signatures from the LS3D mangled names.

#ifndef __I3D_MORPH_H
#define __I3D_MORPH_H

#include "I3D\I3d_object.h"

#ifndef GHIDRA_TYPES

class morphBase{
protected:
   unsigned int flags;        //0x00: set to 5 by the constructor; bit 1 = weights changed
   int m_numLevels;           //0x04: weights per region (row size of weights)
   int m_numRegions;          //0x08
   float *weights;            //0x0c, [m_numRegions][m_numLevels]
   float *norm_weights;       //0x10: written by NormalizeWeights
   int unknown_14;
   void *unknown_18;          //allocated by AddRegion (LS3D)

   morphBase();
   LS3D_RESULT SetWeightB(int region, int level, float weight);
   float GetWeightB(int region, int level) const;
public:
   void NormalizeWeights();
};

//----------------------------

class I3D_morph: public I3D_object, public morphBase{
public:
   virtual int I3DAPI NumLevels() const;
   virtual int I3DAPI NumRegions() const;
   virtual LS3D_RESULT I3DAPI SetWeight(int region, int level, float weight);
   virtual float I3DAPI GetWeight(int region, int level) const;
};

#endif   //!GHIDRA_TYPES

#endif

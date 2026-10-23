// Morphing (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_morph.obj.
// morphBase: constructor 0x10034370 (size 0x1c, no vtable), SetWeightB, GetWeightB, NormalizeWeights. Member names
// m_numLevels, m_numRegions from the I3D_morph::SetWeight messages.
// I3D_morph: base I3D_object, then morphBase at +0x21c (constructor 0x10034e30). Only the I3D_void_interface
// methods are declared; the vtable order is not done yet.
// Signatures from the LS3D mangled names.

#ifndef __I3D_MORPH_H
#define __I3D_MORPH_H

#include <malloc.h>
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"

#ifndef GHIDRA_TYPES

                              //morphBase::flags (names are guesses)
#define MORPHF_WEIGHTS_CHANGED 0x0001 //set by SetWeightB and Clear
#define MORPHF_HAS_DEF        0x0002  //the morph data were loaded or copied (LoadImageB, Duplicate)
#define MORPHF_0004           0x0004  //set by the constructor, cleared by LoadImage (meaning not known)

                              //one morphed region of one level (LS3D name); member names are not known
struct morph_region{
   int unknown_00;
   void *unknown_04;          //freed with delete
   void *unknown_08;          //freed with _aligned_free
// LS3DF 0x10036710
   morph_region(): unknown_00(0), unknown_04(NULL), unknown_08(NULL){}
// LS3DF 0x10036720
   ~morph_region(){
      delete[] (char*)unknown_04;
      if(unknown_08)
         _aligned_free(unknown_08);
   }
};

//----------------------------
                              //morph data shared by morph objects (LS3D name); ref-counted
class MorphDef{
   friend class morphBase;    //LoadImageB
   int num_regions;           //+0x00 (names of the counts are guesses)
   int num_levels;            //+0x04
   morph_region *regions;     //+0x08, [num_regions * num_levels]
   int ref;                   //+0x0c
   I3D_bvolume bound_volume;  //+0x10, bounding volume of the morphed mesh (LS3D SetBBox sets the box)
   friend class I3D_morph;    //LoadImage takes the bounding volume
   friend class I3D_singlemorph;
public:
   MorphDef(int num_regions, int num_levels);
                              //out of line in LS3D (??1MorphDef@@QAE@XZ), inlined in LS3DF
   ~MorphDef(){
      delete[] regions;
   }

//----------------------------
// Decrease the reference count; delete the object when it reaches 0. Returns the new count.
// Inline: LS3DF inlines it into morphBase::DuplicateMorphDef.
// LS3DF 0x100366b0
   int Release(){
      if(--ref < 0){
         dbgPrintf("!! RefCount:0x%x    (MorphDef)", this);
         return 0;
      }
      if(!ref){
         delete this;
         return 0;
      }
      return ref;
   }
};

//----------------------------
                              //data for building morph regions (LS3D name; constructor and destructor only);
                              // the member types are guesses: objects with Release in vtable slot 0 (in
                              // LS3D slot 1, after AddRef), as I3D_mesh_level
struct morph_buildinfo{
   I3D_mesh_level *unknown_00[8];
   I3D_mesh_level *unknown_20[16];

   morph_buildinfo();
   ~morph_buildinfo();
};

//----------------------------

class morphBase{
protected:
   unsigned int flags;        //0x00: set to 5 by the constructor; bit 1 = weights changed
   int m_numLevels;           //0x04: weights per region (row size of weights)
   int m_numRegions;          //0x08
   float *weights;            //0x0c, [m_numRegions][m_numLevels]
   float *norm_weights;       //0x10: written by NormalizeWeights
   MorphDef *m_pMorphDef;     //0x14 (LS3D message: "No m_pMorphDef")
   morph_buildinfo *unknown_18;  //allocated by AddRegion (LS3D)

   morphBase();
   LS3D_RESULT SetWeightB(int region, int level, float weight);
   float GetWeightB(int region, int level) const;
public:
//----------------------------
// Delete the weights and the build info, release the morph data.
   void Clear();

   void NormalizeWeights();

//----------------------------
// Share the morph data of src and copy its weights.
   LS3D_RESULT DuplicateMorphDef(morphBase *const src);

                              //read the morph data from LoadImageHandle
   void LoadImageB();
};

//----------------------------

class I3D_morph: public I3D_object, public morphBase{
   friend class I3D_driver;   //CreateVisual
   friend class I3D_singlemorph; //Duplicate reads the object and morph parts

   I3D_morph();

//----------------------------
// Clear the morph data.
// LS3DF 0x10034e90 I3D_morph::`scalar deleting destructor'
   virtual ~I3D_morph();      //LS3D: ??_GI3D_morph@@EAEPAXI@Z
public:
//----------------------------
// Copy the frame, the mesh of a visual (from a morph also the morph data, with an own copy of the mesh) or
// of an emitor, the flags and bound volumes.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual int I3DAPI NumLevels() const;
   virtual int I3DAPI NumRegions() const;
   virtual LS3D_RESULT I3DAPI SetWeight(int region, int level, float weight);
   virtual float I3DAPI GetWeight(int region, int level) const;
//----------------------------
// Set the mesh (see I3D_object::SetMesh), then take the morph data's bounding volume.
   virtual void I3DAPI SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods);
protected:
//----------------------------
// Read the object and the morph data; take the morph data's bounding volume.
   virtual void LoadImage();
public:
                              //render list (mock, see the .cpp)
   virtual void m_AddFGroups();
};

#endif   //!GHIDRA_TYPES

#endif

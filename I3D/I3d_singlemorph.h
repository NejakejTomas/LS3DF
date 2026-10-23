// Morphing single meshes (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_singlemorph.obj.
// Base I3D_singlemesh, then morphBase at +0x22c (constructor 0x10056e80). Only the decompiled methods are declared;
// the vtable order is not done yet. Signatures from the LS3D mangled names.

#ifndef __I3D_SINGLEMORPH_H
#define __I3D_SINGLEMORPH_H

#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_morph.h"

#ifndef GHIDRA_TYPES

class I3D_singlemorph: public I3D_singlemesh, public morphBase{
   friend class I3D_driver;   //CreateVisual

   I3D_singlemorph();

//----------------------------
// Clear the morph data.
// LS3DF 0x10056ef0 I3D_singlemorph::`scalar deleting destructor'
   virtual ~I3D_singlemorph();   //LS3D: ??_GI3D_singlemorph@@EAEPAXI@Z
public:
//----------------------------
// Copy the frame, the mesh of a visual (from a morph or single morph also the morph data, with an own copy of
// the mesh; from a single mesh only its joint data) or of an emitor, the flags and bound volumes.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual int I3DAPI NumLevels() const;
   virtual int I3DAPI NumRegions() const;
   virtual LS3D_RESULT I3DAPI SetWeight(int region, int level, float weight);
   virtual float I3DAPI GetWeight(int region, int level) const;
//----------------------------
// Set the mesh (see I3D_object::SetMesh), then take the morph data's bounding volume.
   virtual void I3DAPI SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods);
private:
   virtual void I3DAPI UpdateBoundProc();
//----------------------------
// If the weights changed: morph the vertices of the level of detail and mark them as changed. Then make the
// skinned vertices.
   virtual void UpdateLod(int lod_index);   //LS3D: ?UpdateLod@I3D_singlemorph@@EAEXH@Z
public:
//----------------------------
// Read the single mesh and the morph data; take the morph data's bounding volume.
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif

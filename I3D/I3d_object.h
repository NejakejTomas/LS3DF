// Objects (visuals with a mesh) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_object.obj.
// Size from the constructor 0x100367b0 (I3D_morph's morphBase starts at +0x21c). Members are known only in part.

#ifndef __I3D_OBJECT_H
#define __I3D_OBJECT_H

#include "I3D\I3d_visual.h"

#ifndef GHIDRA_TYPES

#define I3D_OBJECT_NUM_LODS 10   //number of entries in I3D_object::lods

//----------------------------
                              //one level of detail of an object; member names are not known
class lod{
   friend class I3D_object;   //SetLightness resets unknown_04, unknown_0c
   int unknown_04;            //set to -1 by the constructor
   int unknown_08;            //set to -1 by the constructor
   int unknown_0c;            //set to -1 by the constructor
   struct S_unknown_10{
      int unknown_00, unknown_04, unknown_08;
      inline void Clear(){ memset(this, 0, sizeof(S_unknown_10)); }
   } unknown_10;
   int unknown_1c;
   int unknown_20;
   int unknown_24;
   int unknown_28;
public:
   bool vertices_dirty;       //+0x2c, set by I3D_object::UpdateVertices
private:
   bool unknown_2d;
   unsigned char unknown_2e;  //set to 0xff by the constructor
public:
   lod();
   virtual ~lod();
};

//----------------------------

class I3D_mesh_object;

class I3D_object: public I3D_visual{
protected:
   int unknown_1dc;
   I3D_mesh_object *mesh;     //+0x1e0
   lod *lods[I3D_OBJECT_NUM_LODS];  //+0x1e4
   int unknown_20c;
   float lightness;           //+0x210, SetLightness (name is a guess)
   unsigned char unknown_214[0x21c - 0x214];
public:
                              //vtable slots 0x70..0x8c (LS3DF 0x1009bd70, I3D_lit_object's vtable)
   virtual void I3DAPI SetMesh(I3D_mesh_object *const mesh, bool);
   virtual LS3D_RESULT I3DAPI DetachMesh();
                              //overloads: VC6 puts them into the vtable in reverse order
//----------------------------
                              //mark the vertices of all levels of detail as changed
   virtual void I3DAPI UpdateVertices();
//----------------------------
                              //mark the vertices of the given level of detail as changed
   virtual void I3DAPI UpdateVertices(int lod_index);
   virtual void I3DAPI SetLightness(float);
   virtual void I3DAPI SetTransparency(float);
   virtual void unknown_88();
   virtual void unknown_8c();
};

#endif   //!GHIDRA_TYPES

#endif
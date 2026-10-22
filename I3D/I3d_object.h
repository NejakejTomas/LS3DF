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
   bool unknown_2d;           //set by I3D_object::SetTransparency
   unsigned char unknown_2e;  //set to 0xff by the constructor
public:
   lod();
   virtual ~lod();
};

//----------------------------

class I3D_mesh_object;

class I3D_object: public I3D_visual{
   friend class I3D_emitor;   //Duplicate takes the mesh
   friend I3D_mesh_object *LoadMeshImage();  //takes the mesh of an earlier frame
   friend class I3D_driver;   //CreateVisual
   friend class I3D_projector;   //ProcessProjector reads unknown_20c
protected:
   I3D_mesh_object *mesh;     //+0x1e0
   lod *lods[I3D_OBJECT_NUM_LODS];  //+0x1e4
   int unknown_20c;
   float lightness;           //+0x210, SetLightness (name is a guess)
   float transparency;        //+0x214, SetTransparency (name is a guess)
   float unknown_218;         //set to 1.0 by the constructor

   I3D_object();
   virtual ~I3D_object();     //LS3D: ??_GI3D_object@@MAEPAXI@Z; LS3DF 0x10036840, not decompiled yet

//----------------------------
// Read the frame and the mesh (LoadMeshImage).
   virtual void LoadImage();
                              //delete all levels of detail
   inline void DeleteLods(){
      for(int i = 0; i < I3D_OBJECT_NUM_LODS; i++)
         delete lods[i];
      memset(lods, 0, sizeof(lods));
   }
public:
                              //vtable slots 0x70..0x8c (LS3DF 0x1009bd70, I3D_lit_object's vtable)
                              //set the mesh; keep_lods: keep the levels of detail if the new mesh is
                              // compatible with the old one
   virtual void I3DAPI SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods);
                              //give the object its own copy of a shared mesh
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
                              //the levels of detail must be lit again (as SetLightness does); not in LS3D, name
                              // is a guess
   virtual void I3DAPI ResetLodLighting();
   virtual void unknown_8c();
public:
                              //render list (mocks, see the .cpp)
   virtual void m_AddFGroups();
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

#endif   //!GHIDRA_TYPES

#endif
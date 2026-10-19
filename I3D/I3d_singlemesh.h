// Single meshes (skinned objects) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_singlemesh.obj.
// Layout from the constructor 0x10054240 (size 0x22c). Only the methods used by other code are declared.

#ifndef __I3D_SINGLEMESH_H
#define __I3D_SINGLEMESH_H

#include "I3D\I3d_object.h"

#ifndef GHIDRA_TYPES

//----------------------------
                              //per-joint data of a single mesh level; member names are not known
struct S_smesh_joint{
   unsigned char unknown_00[0x4c];
   I3D_bbox bbox;             //+0x4c, returned by I3D_singlemesh::GetJointBBox
   int unknown_64;
};

//----------------------------
                              //joint data of a single mesh level; member names are not known
struct S_smesh_joints{
   int unknown_00;
   int num_joints;            //+0x04
   S_smesh_joint *joints;     //+0x08
   int unknown_0c;
   I3D_bbox bbox;             //+0x10, bounding box of the whole mesh
};

//----------------------------
                              //level of detail of a single mesh (stand-in: only what GetJointBBox uses)
class SMeshLod: public lod{
public:
   S_smesh_joints *joint_data;   //+0x30
};

//----------------------------

class I3D_singlemesh: public I3D_object{
protected:
   int unknown_21c;
   int unknown_220;
   int unknown_224;           //set to -300 by the constructor; incremented by I3D_singlemorph::SetWeight
   int unknown_228;           //set to -400 by the constructor

   virtual void I3DAPI UpdateBoundProc();   //LS3D: ?UpdateBoundProc@I3D_singlemesh@@MAGXXZ
public:
                              //bounding box of a joint (joint < 0: of the whole mesh); NULL if not available
   virtual I3D_bbox *I3DAPI GetJointBBox(int joint) const;
};

#endif   //!GHIDRA_TYPES

#endif

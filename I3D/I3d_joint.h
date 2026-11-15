// Joint frame (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_joint.obj.
// Minimal stand-in: only what the decompiled methods use. Size 0x20c (CreateFrame).

#ifndef __I3D_JOINT_H
#define __I3D_JOINT_H

#include <assert.h>
#include "I3d_frame.h"

                              //jnt_flags; names not known
#define JNTF_0001             0x00000001  //set by LoadImage, kept by Duplicate
#define JNTF_MESH_MATRIX_VALID 0x00000010 //mesh_matrix is valid (GetMeshMatrix; name is a guess)
#define JNTF_001C             0x0000001c  //cleared when the frame changed (UpdateV)

#ifndef GHIDRA_TYPES

class I3D_singlemesh;

class I3D_joint: public I3D_frame{
   friend class I3D_singlemesh;  //DBuild: joint_index, smesh
   S_matrix box_matrix;       //+0x140, saved by SaveImage (name is a guess, LS3D SetJointBox)
   int joint_index;           //+0x180, saved by SaveImage; index in I3D_singlemesh::joints (name is a guess)
   S_matrix box_world_matrix; //+0x184, guess (LS3D GetBoxWorldMatrix)
                              //+0x1c4, local matrix times the parents' local matrices up to the single mesh
                              // (GetMeshMatrix; name is a guess)
   S_matrix mesh_matrix;
   unsigned int jnt_flags;    //+0x204
   I3D_singlemesh *smesh;     //+0x208, single mesh using this joint (name is a guess)

   friend class I3D_driver;   //CreateFrame
   I3D_joint();

//----------------------------
// Remove the joint from its single mesh.
// LS3DF 0x1001edc0 I3D_joint::`scalar deleting destructor'
   virtual ~I3D_joint();      //LS3D: ??_GI3D_joint@@EAEPAXI@Z
public:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual void UpdateV();
private:
   virtual void LoadImage();
public:
//----------------------------
// mesh_matrix, made first if needed: multiply the local matrices of this joint and its parents, up to
// the first visual, sector or model, or up to a joint with a valid mesh_matrix (inline in LS3DF, called by
// I3D_singlemesh::UpdateBVolumeProc; name is ours).
// LS3DF 0x10056ba0
   const S_matrix &GetMeshMatrix(){
                              //invented: inline weight that makes UpdateLod call the 2nd GetMeshMatrix as
                              // LS3DF (32 to 112 work; docs/todo-after-matching.md)
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true); assert(true);
      if(!(jnt_flags & JNTF_MESH_MATRIX_VALID)){
         jnt_flags |= JNTF_MESH_MATRIX_VALID;
         mesh_matrix = GetLocalMatrix();
                              //GetParent() (a guess, todo): the 3rd inline site of the out-of-line copy
         for(I3D_frame *prnt = GetParent(); prnt; prnt = prnt->parent){
            switch(prnt->type){
            case FRAME_VISUAL:
            case FRAME_SECTOR:
            case FRAME_MODEL:
               return mesh_matrix;
            case FRAME_JOINT:
               if(((I3D_joint*)prnt)->jnt_flags & JNTF_MESH_MATRIX_VALID){
                  mesh_matrix = mesh_matrix * ((I3D_joint*)prnt)->mesh_matrix;
                  return mesh_matrix;
               }
                              //fall through
            default:
               mesh_matrix = mesh_matrix * prnt->GetLocalMatrix();
            }
         }
      }
      return mesh_matrix;
   }
};

#endif   //!GHIDRA_TYPES

#endif

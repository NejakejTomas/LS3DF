// Single meshes (skinned objects) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_singlemesh.obj.
// Layout from the constructor 0x10054240 (size 0x22c). Only the methods used by other code are declared.

#ifndef __I3D_SINGLEMESH_H
#define __I3D_SINGLEMESH_H

#include "I3D\I3d_object.h"
#include "I3D\I3d_joint.h"
#include "I3D\VBManager.h"

struct POS_NORM;

#define SMESH_MAX_JOINTS 64   //joints of a single mesh found by DBuild (more are ignored)

#ifndef GHIDRA_TYPES

//----------------------------
                              //per-joint data of a single mesh level; member names are not known
struct S_smesh_joint{
                              //from mesh space into the joint's space; times the joint's mesh matrix it
                              // transforms the joint's vertices (name is a guess)
   S_matrix matrix;
   int num_verts;             //+0x40, vertices of this joint (names are guesses)
                              //+0x44, more vertices of this joint, after num_verts, blended with blend_joint
                              // by weights (LS3D message: m_vertNum)
   int num_verts_2;
                              //+0x48, joint blended with the num_verts_2 vertices: index in joints + 1, 0 = the
                              // mesh itself (name is a guess)
   int blend_joint;
   I3D_bbox bbox;             //+0x4c, returned by I3D_singlemesh::GetJointBBox
   float *weights;            //+0x64, [num_verts_2] (type and name are guesses)
};

//----------------------------
                              //joint data of a single mesh level, shared (LS3D: SMeshDef, from its RefCount
                              // message); member names are not known
struct S_smesh_joints{
   int ref;
   int num_joints;            //+0x04
   S_smesh_joint *joints;     //+0x08
                              //+0x0c, vertices of no joint, at the end of the mesh level; not transformed
                              // (name is a guess)
   int num_free_verts;
   I3D_bbox bbox;             //+0x10, bounding box of the whole mesh

   S_smesh_joints():
      ref(1),
      num_joints(0),
      joints(NULL),
      num_free_verts(0)
   {
      bbox.Invalidate();
   }
                              //decrease the reference count; delete the data at 0
   void Release(){
      if(--ref < 0)
         return;
      if(!ref){
         S_smesh_joint *jnt = joints;
         if(num_joints){
            for(int i = num_joints; i; i--, jnt++)
               delete[] jnt->weights;
         }
         delete[] joints;
         delete this;
      }
   }
};

//----------------------------
                              //level of detail of a single mesh (stand-in: only what GetJointBBox,
                              // LoadImage, GetVertices and m_AddFGroups use)
class SMeshLod: public lod{
public:
   S_smesh_joints *joint_data;   //+0x30
   COMPLETE_VB_STRUCT vertices;  //+0x34, skinned vertices (POS_NORM), made by UpdateLod (name is a guess)
                              //+0x40, I3D_singlemesh::vertex_change_count when the vertices were made (set to
                              // -2000 by the constructor; name is a guess)
   int vertex_change_count;

                              //out of line in LS3D (??0SMeshLod@@QAE@XZ), inlined in LS3DF
   SMeshLod(){
      joint_data = NULL;
      vertices.Clear();
      vertex_change_count = -2000;
   }
// LS3DF 0x10056ad0 SMeshLod::`scalar deleting destructor'
   virtual ~SMeshLod();
};

//----------------------------

class I3D_joint;

class I3D_singlemesh: public I3D_object{
   friend class I3D_joint;    //UpdateV marks the mesh as changed
   friend class I3D_driver;   //CreateVisual
protected:
   int num_joints;            //+0x21c
   I3D_joint **joints;        //+0x220, [num_joints], ordered by I3D_joint::joint_index
                              //+0x224, incremented when the vertices change (set to -300 by the constructor;
                              // name is a guess)
   int vertex_change_count;
                              //+0x228, vertex_change_count when the bounding volume was made (set to -400 by
                              // the constructor; name is a guess)
   int bound_vertex_change_count;

   I3D_singlemesh();

//----------------------------
// Detach the joints, delete the joint list and the levels of detail.
// LS3DF 0x10054290 I3D_singlemesh::`scalar deleting destructor'
   virtual ~I3D_singlemesh(); //LS3D: ??_GI3D_singlemesh@@MAEPAXI@Z

//----------------------------
// Make the bounding volume again if the vertices changed since it was made.
   virtual void I3DAPI UpdateBoundProc();   //LS3D: ?UpdateBoundProc@I3D_singlemesh@@MAGXXZ

//----------------------------
// Make the bounding volume: the joints' boxes (first level of detail) in the joints' mesh matrices; the
// mesh's bounding volume if there are no joint data. Finds the joints first (DBuild) if needed.
   void UpdateBVolumeProc();  //LS3D: ?UpdateBVolumeProc@I3D_singlemesh@@IAEXXZ

//----------------------------
// Read the object, then the joint data of each level of detail.
   virtual void LoadImage();

//----------------------------
// Mark the skinned vertices as changed (name is a guess).
   inline void SetJointsChanged(){
      ++vertex_change_count;
      vis_flags &= ~(VISF_40000 | VISF_20000);
   }

//----------------------------
// Detach the joints from the single mesh and delete the joint list (name is ours).
   inline void ClearJoints(){
      for(int i = 0; i < num_joints; i++){
         if(joints[i])
            joints[i]->smesh = NULL;
      }
      delete[] joints;
      joints = NULL;
      num_joints = 0;
   }

//----------------------------
// Make own levels of detail for the levels that src has; they share src's joint data.
   LS3D_RESULT DuplicateSinglemeshDef(I3D_singlemesh *const src);
public:
                              //overloads (reverse vtable order); also count the change in vertex_change_count
   virtual void I3DAPI UpdateVertices();
   virtual void I3DAPI UpdateVertices(int lod_index);
                              //bounding box of a joint (joint < 0: of the whole mesh); NULL if not available
   virtual I3D_bbox *I3DAPI GetJointBBox(int joint) const;
                              //does nothing for single meshes
   virtual void I3DAPI SetSpace(bool);
                              //skinned positions and normals of a level of detail (made again by UpdateLod if
                              // the vertices changed); NULL if the level has no vertices
   virtual POS_NORM *I3DAPI GetVertices(int lod_index);
//----------------------------
                              //joint which owns a vertex of a level of detail; NULL if not found
   virtual I3D_joint *I3DAPI GetVertexJoint(int vertex, int lod_index);
protected:
//----------------------------
// Make the skinned vertices of a level of detail: each joint's vertices transformed by the joint, the blended
// vertices by two joints. A mirrored copy makes those of its source.
   virtual void UpdateLod(int lod_index);   //LS3D: ?UpdateLod@I3D_singlemesh@@MAEXH@Z
public:
//----------------------------
// Copy the frame, the mesh of a visual (the joint data too from another single mesh) or of an emitor, the
// flags and bound volumes. The joints are found again later (DBuild).
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Find the joints in the subtree (at most SMESH_MAX_JOINTS) and order them by their joint_index, then make
// the bounding volume. Returns false if there is no mesh or no joint.
   bool DBuild();             //LS3D: ?DBuild@I3D_singlemesh@@QAE_NXZ
protected:
//----------------------------
// Copy the positions of the vertices of no joint (untransformed, from the mesh level) into dst, a vertex buffer
// with vertices of dst_stride bytes (at the same index). A mirrored copy uses the data of its source.
   void UpdateVBPos0(void *dst, unsigned int dst_stride, int lod_index);   //LS3D: ?UpdateVBPos0@I3D_singlemesh@@IAEXPAXIH@Z

//----------------------------
// Copy the skinned positions of the joints' vertices (made by UpdateLod) into dst, a vertex buffer with vertices
// of dst_stride bytes. A mirrored copy uses the data of its source.
   void UpdateVBPos(void *dst, unsigned int dst_stride, int lod_index);   //LS3D: ?UpdateVBPos@I3D_singlemesh@@IAEXPAXIH@Z

//----------------------------
// Size of a vertex of a level of detail: LVERTEX (LVERTEX2 with an env texture) with hardware T&L, else TLVERTEX
// (TLVERTEX2). Name is ours.
   static inline unsigned int GetLodVertexSize(const I3D_mesh_level *mlevel);
public:
//----------------------------
// Add the face groups of the current level of detail to the render list. Makes the vertices of the level first:
// positions from the skinned vertices (UpdateLod) when the joints or the frame changed, then lighting, alpha,
// env UVs and the software transform as I3D_object::m_AddFGroups.
   virtual void m_AddFGroups();
};

#endif   //!GHIDRA_TYPES

#endif

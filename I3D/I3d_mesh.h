// Meshes: face groups, mesh levels (LODs), mesh objects (LS3DF.dll, game 1.2). The file name follows LS3D's
// I3d_mesh.obj. Layouts from the LS3DF code; member names are guesses unless noted.
// Vtables (LS3DF): I3D_face_group 0x1009bfe0 (7), I3D_mesh_level 0x1009bffc (11, LS3D's AddRef is gone),
// I3D_mesh_object 0x1009c030 (8, LS3D's AddRef is gone).

#ifndef __I3D_MESH_H
#define __I3D_MESH_H

#include <string.h>
#include <d3d8.h>
#include "LS3D.h"
#include "C_list.h"
#include "I3D\I3d_math.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_frame.h"           //I3D_bbox, I3D_bsphere

#define MESH_MAX_LODS 10

                              //I3D_mesh_level::LockVertices flags (name is a guess)
#define MESH_LOCK_READONLY 0x00000001

                              //I3D_stats_mesh::size written by the GetStats methods
#define STATS_MESH_LEVEL_SIZE 0x44
#define STATS_MESH_OBJECT_SIZE 0x6c

                              //I3D_mesh_level::level_flags; meaning not known, set from the materials
#define MLF_ENV_MODE_MASK 0x00000007
#define MLF_ENV_TEXTURE   0x00000008
#define MLF_TEXTURE       0x00000010
#define MLF_MAT_08000000  0x00000020

                              //material flag 0x08000000 (name not known)
#define MATF_08000000 0x08000000

//----------------------------
                              //triangle: 3 vertex indices
struct I3D_triface{
   unsigned short vertex[3];
};

//----------------------------
                              //one vertex of a mesh level (32 bytes, from GetStats); members are guesses
struct I3D_vertex_mesh{
   S_vector pos;
   S_vector normal;
   float u, v;
};

//----------------------------
                              //vertex as the transform code reads it (LS3D name; 32 bytes); members are guesses
struct LS3DVERTEX{
   S_vector pos;
   S_vector normal;
   float u, v;
};

                              //transformed position and normal (LS3D name)
struct POS_NORM{
   S_vector pos;
   S_vector normal;
};

//----------------------------
                              //statistics; only the members written in I3d_mesh are known
struct I3D_stats_mesh{
   unsigned int size;         //+0x00
   unsigned int num_vertices; //+0x04
   unsigned int vertex_bytes; //+0x08
   unsigned int num_faces;    //+0x0c
   unsigned int face_bytes;   //+0x10
};

//----------------------------
                              //block of the shared index buffer (names are guesses)
struct S_index_block{
   BYTE *data;                //+0x00, locked memory or NULL
   unsigned int lock_flags;   //+0x04, D3DLOCK_... of the last Lock
   int unknown_08[2];
   IDirect3DIndexBuffer8 *ib; //+0x10
   int unknown_14[10];
   int locked_index;          //+0x3c, index in locked_index_blocks, -1 = not there
#ifndef GHIDRA_TYPES
                              //lock the block (D3DLOCK_... flags) if needed and add it to the locked blocks;
                              // returns index 'first'
   inline WORD *Lock(DWORD flags, unsigned int first);
#endif
};

//----------------------------
                              //block of the shared vertex buffer (names are guesses)
struct S_vertex_block{
   BYTE *data;                //+0x00, locked memory or NULL
   unsigned int lock_flags;   //+0x04, D3DLOCK_... of the last Lock
   int unknown_08[4];
   unsigned int vertex_size;  //+0x18
   IDirect3DVertexBuffer8 *vb;//+0x1c
   int unknown_20[10];
   int locked_index;          //+0x48, index in locked_vertex_blocks, -1 = not there
#ifndef GHIDRA_TYPES
                              //lock the block (D3DLOCK_... flags) if needed and add it to the locked blocks;
                              // returns vertex 'first'
   inline BYTE *Lock(DWORD flags, unsigned int first);
#endif
};

#ifndef GHIDRA_TYPES
                              //locked blocks (LS3DF 0x101b50f8, 0x101c5014; defined in another file, names
                              // are guesses)
extern C_list<S_index_block*> locked_index_blocks;
extern C_list<S_vertex_block*> locked_vertex_blocks;

//----------------------------

inline WORD *S_index_block::Lock(DWORD flags, unsigned int first){
   if(data){
                              //a read-only lock is locked again only for writing
      if(!(lock_flags&D3DLOCK_READONLY) || (flags&D3DLOCK_READONLY))
         return (WORD*)data + first;
      ib->Unlock();
   }
   lock_flags = flags;
   ib->Lock(0, 0, &data, flags);
   if(locked_index < 0){
      locked_index = locked_index_blocks.size();
      locked_index_blocks.push_back(this);
   }
   return (WORD*)data + first;
}

//----------------------------

inline BYTE *S_vertex_block::Lock(DWORD flags, unsigned int first){
   if(data){
                              //a read-only lock is locked again only for writing
      if(!(lock_flags&D3DLOCK_READONLY) || (flags&D3DLOCK_READONLY))
         return data + vertex_size * first;
      vb->Unlock();
   }
   lock_flags = flags;
   vb->Lock(0, 0, &data, flags);
   if(locked_index < 0){
      locked_index = locked_vertex_blocks.size();
      locked_vertex_blocks.push_back(this);
   }
   return data + vertex_size * first;
}
#endif

//----------------------------
                              //faces of a face group in the shared index buffer
struct S_face_buffer{
   S_index_block *block;      //+0x00
   int unknown_4;             //+0x04
   unsigned int base_index;   //+0x08
#ifndef GHIDRA_TYPES
                              //memset: storing the members one by one gives other code
   void Clear(){ memset(this, 0, sizeof(S_face_buffer)); }
#endif
};

//----------------------------
                              //vertices of a mesh level in the shared vertex buffer
struct S_vertex_buffer{
   S_vertex_block *block;     //+0x00
   int unknown_4;             //+0x04, not 0 when vertices are allocated
   unsigned int base_index;   //+0x08
#ifndef GHIDRA_TYPES
                              //memset as S_face_buffer::Clear
   void Clear(){ memset(this, 0, sizeof(S_vertex_buffer)); }
#endif
};

#ifndef GHIDRA_TYPES

class I3D_mesh_level;
class I3D_mesh_object;

//----------------------------

class I3D_face_group{
   friend class I3D_driver;
   friend class I3D_mesh_level;
   friend class I3D_mesh_object;
protected:
   I3D_material *material;    //+0x04
   unsigned int num_faces;    //+0x08
   I3D_face_group *next;      //+0x0c, next group of the mesh level
   S_face_buffer faces;       //+0x10

private:
   I3D_face_group();
public:
//----------------------------
// Material of the faces.
// LS3DF 0x1002acd0
   I3D_material *const &GetMaterial() const{ return material; }

   virtual void I3DAPI SetMaterial(I3D_material *const mat);
   virtual void I3DAPI SetFaces(I3D_triface *const faces, int num);
   virtual I3D_triface *I3DAPI CreateFaces(int num);
   virtual I3D_triface *I3DAPI GetFaces() const;
   virtual void I3DAPI UnlockFaces() const;
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_face_group *const src);
   virtual LS3D_RESULT I3DAPI DetachMaterial();
};

//----------------------------

class I3D_mesh_level{
   friend class I3D_driver;
   friend class I3D_mesh_object;
protected:
   int ref;                   //+0x04
   unsigned int num_vertices; //+0x08
   S_vertex_buffer vertices;  //+0x0c
   unsigned int num_fgroups;  //+0x18
   I3D_face_group *fgroups;   //+0x1c, linked by I3D_face_group::next
   I3D_bbox bbox;             //+0x20
   int unknown_38;
   unsigned int level_flags;  //+0x3c, MLF_...
   float env_scale;           //+0x40, 2*sqrt(2) / env tile (name is a guess)

private:
   I3D_mesh_level();
public:
   virtual int I3DAPI Release();
   virtual I3D_vertex_mesh *I3DAPI LockVertices(unsigned int flags);
   virtual void I3DAPI UnlockVertices();
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_mesh_level *const src);
   virtual unsigned int I3DAPI NumFaces() const;
   virtual I3D_face_group *I3DAPI GetFGroup(int index);
   virtual LS3D_RESULT I3DAPI GetStats(I3D_stats_mesh &stats) const;
                              //add a face group; at the end if 'at_end' or if its material is transparent,
                              //otherwise at the beginning
   virtual void I3DAPI AddFGroup(I3D_face_group *const fg, bool at_end);
   virtual LS3D_RESULT I3DAPI SetVertexMesh(I3D_vertex_mesh *const verts, int num);
   virtual I3D_vertex_mesh *I3DAPI CreateVertexMesh(int num);
   virtual void I3DAPI UpdateBBox();
};

//----------------------------

class I3D_mesh_object{
   friend class I3D_driver;
   friend class I3D_lit_object;
   friend class I3D_object;
   friend class I3D_billboard;
   friend class I3D_emitor;
protected:
   int ref;                   //+0x04
   unsigned int num_lods;     //+0x08
   I3D_mesh_level *lods[MESH_MAX_LODS];   //+0x0c
   I3D_bbox bbox;             //+0x34
   I3D_bsphere bsphere;       //+0x4c, right after bbox: I3D_object::SetMesh copies both as one I3D_bvolume
   int unknown_5c;
   int unknown_60;
   int unknown_64;
   int unknown_68;

private:
   I3D_mesh_object();
                              //inline in LS3DF (only in Release)
   ~I3D_mesh_object(){
      for(unsigned int i = 0; i < num_lods; i++){
         if(lods[i])
            lods[i]->Release();
      }
   }
public:
   virtual int I3DAPI Release();
   virtual I3D_mesh_level *I3DAPI GetLOD(int index) const;
   virtual LS3D_RESULT I3DAPI SetLOD(I3D_mesh_level *const level, int index);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_mesh_object *const src);
   virtual LS3D_RESULT I3DAPI GetStats(I3D_stats_mesh &stats) const;
                              //bounding box and sphere from all LODs
   virtual void I3DAPI UpdateBoundVolume();
   virtual LS3D_RESULT I3DAPI DetachAllMaterials();
                              //same number of LODs with the same number of vertices
   virtual bool I3DAPI IsCompatible(I3D_mesh_object *const mesh) const;
};

#endif   //!GHIDRA_TYPES

#endif

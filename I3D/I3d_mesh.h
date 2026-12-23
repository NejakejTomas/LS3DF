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
#include "I3D\IBManager.h"
#include "I3D\VBManager.h"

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
#ifndef GHIDRA_TYPES
   inline unsigned short &operator [](int i){ return vertex[i]; }
   inline const unsigned short &operator [](int i) const{ return vertex[i]; }
#endif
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

#ifndef GHIDRA_TYPES

class I3D_mesh_level;
class I3D_mesh_object;

//----------------------------

class I3D_face_group{
   friend int __fastcall TestFaceTexel(class I3D_visual*, class I3D_mesh_level*, class I3D_face_group*,
      const struct I3D_triface*, const struct S_vector&, const S_vector&, const S_vector&, const S_vector&,
      const S_vector&, float);
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_driver;
   friend class I3D_mesh_level;
   friend class litLod;       //postProcess reads the faces
   friend class I3D_lit_object;  //Load reads num_faces, next
   friend class I3D_mesh_object;
   friend class I3D_object;   //m_AddFGroups
   friend class I3D_singlemesh;  //m_AddFGroups
   friend class I3D_morph;    //m_AddFGroups
   friend class I3D_particle_element_render; //m_AddFGroups
   friend class I3D_billboard;   //m_AddFGroups
   friend class I3D_part_element_base;   //m_AddFGroups
   friend int __fastcall GetObjectLOD(class I3D_object*, const float&);
   friend void __fastcall TransparencyProcess(void*, unsigned int, I3D_mesh_level*, class I3D_object*, class lod*);
   friend bool __fastcall LightingProcess(void*, unsigned int, I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);
protected:
   I3D_material *material;    //+0x04
   unsigned int num_faces;    //+0x08
   I3D_face_group *next;      //+0x0c, next group of the mesh level
   COMPLETE_IB_STRUCT faces;  //+0x10

private:
   I3D_face_group();
                              //also deletes the following groups
// LS3DF 0x10030960 I3D_face_group::`scalar deleting destructor'
   ~I3D_face_group();
public:
//----------------------------
// Material of the faces.
// LS3DF 0x1002acd0
   I3D_material *const &GetMaterial() const{ return material; }

//----------------------------
// Number of faces (LS3D name).
// LS3DF 0x1002ace0
   const unsigned int &GetNumFaces() const{ return num_faces; }

//----------------------------
// Next face group of the mesh level (LS3D name).
// LS3DF 0x1002acf0
   I3D_face_group *const &GetNextFGroup() const{ return next; }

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
   friend int __fastcall TestFaceTexel(class I3D_visual*, class I3D_mesh_level*, class I3D_face_group*,
      const struct I3D_triface*, const struct S_vector&, const S_vector&, const S_vector&, const S_vector&,
      const S_vector&, float);
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_driver;
   friend class I3D_mesh_object;
   friend I3D_mesh_object *LoadMeshImage();
   friend class litLod;       //postProcess reads fgroups
   friend class I3D_lit_object;  //Load reads num_vertices, num_fgroups, fgroups
   friend class I3D_object;   //m_AddFGroups
   friend class morphBase;    //UpdateMorphLod
   friend class I3D_morph;    //m_AddFGroups
   friend class I3D_particle_element_render; //m_AddFGroups
   friend class I3D_billboard;   //m_AddFGroups
   friend class I3D_part_element_base;   //m_AddFGroups
   friend class I3D_singlemesh;  //GetVertices reads num_vertices
   friend class I3D_projector;   //ProcessRecList reads num_vertices, fgroups
   friend class ShadowVisual;    //ProcessShadow: the same as I3D_projector
   friend int __fastcall GetObjectLOD(class I3D_object*, const float&);
   friend void __fastcall TransparencyProcess(void*, unsigned int, I3D_mesh_level*, class I3D_object*, class lod*);
   friend bool __fastcall LightingProcess(void*, unsigned int, I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const S_matrix&, unsigned int, bool, class lod*);
protected:
   int ref;                   //+0x04
   unsigned int num_vertices; //+0x08
   COMPLETE_VB_STRUCT vertices;  //+0x0c
   unsigned int num_fgroups;  //+0x18
   I3D_face_group *fgroups;   //+0x1c, linked by I3D_face_group::next
   I3D_bbox bbox;             //+0x20
                              //+0x38, the level is used up to this square of the camera distance (divided by
                              // the square of the LOD scale, see GetObjectLOD); <= 0: no limit (name is a guess)
   float lod_range;
   unsigned int level_flags;  //+0x3c, MLF_...
   float env_scale;           //+0x40, 2*sqrt(2) / env tile (name is a guess)

private:
   I3D_mesh_level();
   ~I3D_mesh_level();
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
                              //Insanity3D name; a reference: Renderer.exe's copy 0x47ad50
   const unsigned int &NumFGroups() const{ return num_fgroups; }
                              //Insanity3D name; the others: names ours
   unsigned int NumVertices() const{ return num_vertices; }
   void ClearLevelFlags(unsigned int flags){ level_flags &= ~flags; }
                              //the others follow by GetNextFGroup
   I3D_face_group *GetFirstFGroup() const{ return fgroups; }
};

//----------------------------

class I3D_mesh_object{
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_driver;
   friend class I3D_lit_object;
   friend class litLod;       //Create: UV offset
   friend class I3D_object;
   friend class I3D_billboard;
   friend class I3D_morph;    //m_AddFGroups
   friend class I3D_particle_element_render; //m_AddFGroups
   friend class I3D_part_element_base;   //m_AddFGroups
   friend class I3D_emitor;
   friend class I3D_singlemesh;  //LoadImage: num_lods; UpdateBVolumeProc: bounding volume
   friend I3D_mesh_object *LoadMeshImage();
   friend int __fastcall GetObjectLOD(class I3D_object*, const float&);
protected:
   int ref;                   //+0x04
   unsigned int num_lods;     //+0x08
   I3D_mesh_level *lods[MESH_MAX_LODS];   //+0x0c
   I3D_bbox bbox;             //+0x34
   I3D_bsphere bsphere;       //+0x4c, right after bbox: I3D_object::SetMesh copies both as one I3D_bvolume
   float u_offset, v_offset;  //+0x5c, added to the first UV set (lod::Create, lod::UpdateUV; names are guesses)
   float env_u_offset, env_v_offset;   //+0x64, added to the env UV set (EnvProcess)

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
                              //name ours; a reference: Renderer.exe's copy 0x47ad60
   const unsigned int &NumLods() const{ return num_lods; }
                              //names ours
   float GetVOffset() const{ return v_offset; }
   void SetUVOffset(float u, float v){ u_offset = u; v_offset = v; }
   void SetEnvUVOffset(float u, float v){ env_u_offset = u; env_v_offset = v; }
};

#endif   //!GHIDRA_TYPES

#endif

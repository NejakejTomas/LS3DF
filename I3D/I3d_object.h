// Objects (visuals with a mesh) (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_object.obj.
// Size from the constructor 0x100367b0 (I3D_morph's morphBase starts at +0x21c). Members are known only in part.

#ifndef __I3D_OBJECT_H
#define __I3D_OBJECT_H

#include "I3D\I3d_visual.h"
#include "I3D\VBManager.h"

#ifndef GHIDRA_TYPES

#define I3D_OBJECT_NUM_LODS 10   //number of entries in I3D_object::lods

                              //frame callback message sent when the level of detail of an object changes
                              // (GetObjectLOD; name is a guess)
#define OBJ_CB_LOD_CHANGE     0x0400

                              //lod::Create, lod::UpdateUV flags (names are guesses)
#define LODC_UV_MASK          0x0007   //LODC_UV1, LODC_UV2 or (hardware T&L only) LODC_UV2_B
#define LODC_UV1              0x0001   //one UV set (VF_TLVERTEX, VF_LVERTEX)
#define LODC_UV2              0x0002   //two UV sets (VF_TLVERTEX2, VF_LVERTEX2)
#define LODC_UV2_B            0x0004   //as LODC_UV2 (hardware T&L only)
#define LODC_COPY_POS         0x0100   //copy the positions (hardware T&L only)
#define LODC_SOFTWARE         0x0200   //D3DUSAGE_SOFTWAREPROCESSING (hardware T&L only)
#define LODC_STATIC           0x0400   //not D3DUSAGE_DYNAMIC

class I3D_mesh_level;
class I3D_object;

//----------------------------
                              //one level of detail of an object: its vertices made for rendering (LS3D name;
                              // member names are guesses)
class lod{
   friend class I3D_object;
   friend class I3D_lit_object;
   friend class I3D_singlemesh;  //UpdateLod
   friend class I3D_billboard;   //m_AddFGroups
   friend class I3D_part_element_base;   //m_AddFGroups
   friend class I3D_morph;    //m_AddFGroups
   friend void __fastcall TransparencyProcess(void*, unsigned int, I3D_mesh_level*, I3D_object*, lod*);
   friend bool __fastcall LightingProcess(void*, unsigned int, I3D_mesh_level*, void*, unsigned int, I3D_object*,
      const S_matrix&, unsigned int, bool, lod*);
protected:
                              //sct_change_count of the sector when the vertices were lit; -1 = light again
   int light_change_count;
                              //change_count of the object when the vertices were lit
   int frame_change_count;
   int lights_hash;           //set to -1 by the constructor and by I3D_object::SetLightness (name from LightingProcess)
                              //+0x10, TLVERTEX (TLVERTEX2 with an env texture) made by ProcessVertices; with hardware
                              // T&L LVERTEX (LVERTEX2)
   COMPLETE_VB_STRUCT vertices;
   float u_offset, v_offset;  //+0x1c, UV offset of the mesh added to the first UV set
   float env_u_offset, env_v_offset;   //+0x24, env UV offset of the mesh used for the env UV set
public:
   bool vertices_dirty;       //+0x2c, set by I3D_object::UpdateVertices
private:
                              //the alpha must be written again (I3D_object::SetTransparency)
   bool alpha_dirty;
   unsigned char alpha;       //+0x2e, alpha written into the vertices
public:
   lod();

//----------------------------
// Allocate the vertex buffer (if not done yet) and fill what doesn't depend on the transform: the UV sets (the
// first one moved by the UV offset), with hardware T&L also the positions. flags: LODC_...
   bool Create(unsigned int flags, unsigned int num_verts, unsigned char *pos, unsigned int pos_stride,
      unsigned char *uv, unsigned int uv_stride, unsigned char *uv2, unsigned int uv2_stride, float u_offset,
      float v_offset);

//----------------------------
// Write the first UV set again with a new UV offset. flags: LODC_UV1 or LODC_UV2.
   void UpdateUV(unsigned int flags, unsigned int num_verts, unsigned char *uv, unsigned int uv_stride,
      float u_offset, float v_offset);

// LS3DF 0x10036cb0 lod::`scalar deleting destructor'
   virtual ~lod();
};

//----------------------------

class I3D_mesh_object;

class I3D_object: public I3D_visual{
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_emitor;   //Duplicate takes the mesh
   friend I3D_mesh_object *LoadMeshImage();  //takes the mesh of an earlier frame
   friend class I3D_driver;   //CreateVisual
   friend class I3D_projector;   //ProcessProjector reads curr_lod
   friend class ShadowVisual;    //ProcessShadow: the same as I3D_projector
   friend class I3D_mirror;   //ProcessMirror copies the transparency to the mirrored copy
   friend int __fastcall GetObjectLOD(I3D_object*, const float&);
   friend void __fastcall TransparencyProcess(void*, unsigned int, I3D_mesh_level*, I3D_object*, lod*);
   friend bool __fastcall LightingProcess(void*, unsigned int, I3D_mesh_level*, void*, unsigned int, I3D_object*,
      const S_matrix&, unsigned int, bool, lod*);
protected:
   I3D_mesh_object *mesh;     //+0x1e0
   lod *lods[I3D_OBJECT_NUM_LODS];  //+0x1e4
                              //+0x20c, level of detail chosen by GetObjectLOD; with VISF_0010 the level whose
                              // material is used (name is a guess)
   unsigned int curr_lod;
   float lightness;           //+0x210, SetLightness (name is a guess)
   float transparency;        //+0x214, SetTransparency (name is a guess)
                              //+0x218, 1.0, or less while the last level of detail fades out (name is a guess)
   float lod_fade;

   I3D_object();
// LS3DF 0x10036820 I3D_object::`scalar deleting destructor'
   virtual ~I3D_object();     //LS3D: ??_GI3D_object@@MAEPAXI@Z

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
                              //level of detail used now (name ours)
   inline int GetCurrLOD() const{ return (vis_flags & VISF_0010) ? 0 : curr_lod; }
//----------------------------
// Copy the frame and, from an object visual, its mesh, lightness, flags and bound volumes (only the mesh of an
// emitor).
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
//----------------------------
// Move the mesh vertices (positions and normals of all levels of detail) into world space (world = true; the
// geometry matrix is identity then) or back into the frame's space. The game does this for meshes used by its
// collisions (tree.klz).
   virtual void I3DAPI SetSpace(bool world);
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
                              //lock the vertex buffer of a level of detail and return its first vertex; NULL
                              // without it; 'unused' is not used. Not in LS3D, name is a guess
   virtual void *I3DAPI GetLodVertices(int lod_index, unsigned int unused);
                              //Insanity3D name; a reference: Renderer.exe's copy 0x47ad80
   I3D_mesh_object *const &GetMesh() const{ return mesh; }
                              //the member only, without SetTransparency's work (names ours)
   const float &GetTransparency() const{ return transparency; }
   void SetTransparencyValue(float t){ transparency = t; }
                              //with the flag of a changed particle element
   void ChangeTransparencyValue(float t){
      vis_flags |= VISF_0004;
      transparency = t;
   }
protected:
//----------------------------
// Set lod_fade (fading out of the last level of detail); the levels of detail write their alpha again if it
// changes visibly, as with SetTransparency. I3D_object::m_AddFGroups inlines it (/Ob2),
// I3D_singlemesh::m_AddFGroups (other file) calls it.
   void m_SetLastLodDistTransparency(float fade);   //LS3D: ?m_SetLastLodDistTransparency@I3D_object@@IAEXM@Z
private:

//----------------------------
// Add the face groups of the current level of detail to the render list; makes the vertices of the level first
// (lighting, alpha, env UVs, software transform).
   virtual void m_AddFGroups();
//----------------------------
// Draw one face group added by m_AddFGroups: set the render states of its material (env texture, transparency,
// culling) and draw it; with multipass rendering the env texture and the fog may take extra passes.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

#endif   //!GHIDRA_TYPES

#endif
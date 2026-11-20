// Shadows (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_shadow.obj.
// Virtual methods in LS3DF vtable order (I3D_shadow 0x1009cb40, 29 entries). Signatures from the LS3D mangled
// names. Member names are guesses unless noted.

#ifndef __I3D_SHADOW_H
#define __I3D_SHADOW_H

#include "I3D\I3d_frame.h"
#include "I3D\I3d_visual.h"
#include "C_list.h"
#include "I3D\render.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"

#ifdef GHIDRA_TYPES
struct I3D_frame;             //the C parser knows no class (only a pointer is needed here)
#endif

                              //frame followed by a shadow (follow list entry)
struct S_shadow_follow{
   I3D_frame *frm;
   int num_vertices;          //shadow mesh vertices that follow this frame
};

#ifndef GHIDRA_TYPES

                              //lock level of a shadow or projector (names are ours; what levels 1 and 2 lock is
                              // not known)
enum I3D_LOCK{
   LOCKLEVEL_NONE,
   LOCKLEVEL_1,
   LOCKLEVEL_2,
   LOCKLEVEL_FULL,
};

                              //mesh in a ShadowDef (names are guesses)
struct S_shadow_mesh{
   char *name;
   int num_vertices;
   int num_faces;
};

class I3D_sector;
class I3D_scene;
class ITexture;
struct I3D_triface;
struct LVERTEX;

                              //shared shadow data, reference counted (name from LS3DF's debug message)
class ShadowDef{
public:
   int ref;
   C_list<S_vector> vertices;       //+0x04
   C_list<unsigned short> indices;  //+0x14, 3 per face
   C_list<S_shadow_mesh> meshes;    //+0x24

                              //LS3D has it out of line (??0ShadowDef@@QAE@XZ); inlined in LS3DF's I3D_shadow::Open
   ShadowDef():
      vertices(10),
      indices(64),
      meshes(10)
   {
      ref = 1;
      meshes.reserve(20);
      vertices.reserve(160);
      indices.reserve(240);
   }
                              //throw(): LS3DF has no exception frame for the member destructors
   ~ShadowDef() throw();

//----------------------------
// Decrease the reference count, delete the object at zero.
   void Release(){
      if(--ref < 0)
         dbgPrintf("!! RefCount  this:0x%x  ShadowDef", this);
      else
      if(!ref)
         delete this;
   }
};

                              //I3D_shadow::shadow_flags (names not known)
#define SHDF_0001             0x00000001
#define SHDF_0002             0x00000002
#define SHDF_0004             0x00000004
#define SHDF_0008             0x00000008
#define SHDF_0010             0x00000010
#define SHDF_UPDATE_MASK      0x0000001f  //cleared before each update (UpdateVisual; name is a guess)
#define SHDF_TEXTURE_VALID    0x00000400  //guess: shadow_texture up to date (UpdateShadowTexture)
#define SHDF_DIR_VALID        0x00000800  //light direction up to date (UpdateShadowBox)
#define SHDF_MESH_VALID       0x00001000  //guess (UpdateShadowMesh)
#define SHDF_2000             0x00002000  //UpdateVisual does nothing while set and the shadow is locked (3)
#define SHDF_NO_SHADOW        0x00008000  //guess: no light casts the shadow

class I3D_shadow: public I3D_frame{
   friend class ShadowVisual;
   friend class I3D_driver;   //CreateFrame
   friend class I3D_scene;    //DeleteShadow clears scene
protected:
   bool orthogonal;           //+0x140
   ShadowDef *shadow_def;     //+0x144
   S_vector *vertices;        //+0x148, vertices of the shadow mesh (local)
   S_vector *world_vertices;  //+0x14c
   S_vector2 *proj_vertices;  //+0x150, world_vertices projected by light_matrix
   int num_vertices;          //+0x154
   I3D_triface *faces;        //+0x158, faces of the shadow mesh (names are guesses)
   int num_faces;             //+0x15c
   ITexture *shadow_texture;  //+0x160, made by UpdateShadowTexture
   I3D_bbox proj_bbox;        //+0x164, box of the projected vertices (max.z not used)
   S_vector color;            //+0x17c, each component 0 - 1
   I3D_scene *scene;          //+0x188, scene whose shadow list has the shadow (name is a guess)
   I3D_sector *sector;        //+0x18c, first sector parent
   S_shadow_follow *follow_list; //+0x190, frames with FRMF_SHADOW_FOLLOW
   int num_follow;            //+0x194
   I3D_frame *shadow_visual;  //+0x198, the ShadowVisual; looks along light_dir (name is a guess)
   int texture_size_x;        //+0x19c, guess (SetTextureSize)
   int texture_size_y;        //+0x1a0, guess
   float range;               //+0x1a4
   S_vector light_dir;        //+0x1a8, cleared when the shadow changes
   S_matrix light_matrix;     //+0x1b4, inverse of the matrix looking along light_dir
   I3D_LOCK shadow_lock;      //+0x1f4
   float intensity;           //+0x1f8, 0 = no shadow
   float max_texture_distance;//+0x1fc
   float unknown_200;
   int follow_change_count;   //+0x204, sum of the change counts of the followed frames
   unsigned int shadow_flags; //+0x208, SHDF_*, cleared when the shadow changes
   int light_change_count;    //+0x20c, sector's plus own change count, -1 when the shadow changes
   float reverse_factor;      //+0x210, 0 - 1

private:
   I3D_shadow();

                              //SetTo's helper: add the children of frm (recursive) that are on and are named
                              // like a ShadowDef mesh to SetTo's list. Not named in LS3D; a free function there,
                              // a member here only to reach I3D_frame's protected members (name is ours)
   static void CollectShadowMeshes(I3D_frame *frm);

public:
   static void DeleteFromAnyShadow(I3D_frame *frm);

//----------------------------
// Build the shadow mesh from the children of frm whose names are meshes of shadow_def; the matching frames
// are followed. NULL removes the shadow from its scene.
   void SetTo(I3D_frame *const frm);

//----------------------------
// Draw the projected shadow mesh into shadow_texture (made on the first use). False if there is no shadow.
   bool UpdateShadowTexture();

//----------------------------
// Update the shadow near the camera and link the shadow visual to the scene, or unlink it.
   void UpdateVisual();

//----------------------------
// Unlink the shadow visual from its parent (name is ours; LS3DF has the code three times).
   void UnlinkVisual(){
      if(shadow_visual && shadow_visual->parent)
         shadow_visual->LinkTo(NULL, 0);
   }

                              //Duplicate copies unknown_200 with fld/fstp, which needs an inline getter
   float GetUnknown200() const{ return unknown_200; }

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
                              //cast the shadow onto frm, then link to it
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);
private:
//----------------------------
// Close the shadow, remove it from its scene and the global shadow list, release the shadow visual.
// LS3DF 0x10050b70 I3D_shadow::`scalar deleting destructor'
   virtual ~I3D_shadow();     //LS3D: ??_GI3D_shadow@@EAEPAXI@Z
public:
//----------------------------
// Add the shadow to the scene of its sector when it is not in a scene yet.
   virtual void UpdateV();
   virtual LS3D_RESULT I3DAPI Open(const char *name, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context);
   virtual void I3DAPI Close();
   virtual LS3D_RESULT I3DAPI SetTextureSize(int size_x, int size_y);
   virtual void I3DAPI SetRange(float range);
   virtual LS3D_RESULT I3DAPI SetMaxTextureDistance(float dist);
   virtual void I3DAPI SetShadowLock(I3D_LOCK lock);
   virtual void I3DAPI SetReverseFactor(float factor);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void I3DAPI SetOrthogonal(bool on);

//----------------------------
// Transform the shadow mesh by the followed frames into world_vertices. False if there is nothing to do it with.
   bool UpdateShadowMesh();

//----------------------------
// Find the strongest light of the sector, set intensity, light_dir and light_matrix, project the vertices and
// set up shadow_camera. False if no light makes a shadow.
   bool UpdateShadowBox();
                              //invented (names ours, user's decision, todo): the value passed through two
                              // inline levels gives UpdateShadowBox LS3DF's FPU operand order of a square
   void SetIntensity(float i){ StoreIntensity(i); }
   void StoreIntensity(float i){ intensity = i; }
};

                              //visual drawing a shadow (only what is used so far)
class ShadowVisual: public I3D_visual{
   friend class I3D_shadow;   //constructor sets shadow
protected:
   I3D_shadow *shadow;        //+0x1e0
                              //+0x1e4, shadow geometry made by ProcessShadow: in system memory (vertices,
                              // indices), or in vb and ib when the shadow is locked (3); names are guesses
   LVERTEX *vertices;
   int max_vertices;          //+0x1e8, allocated size of vertices or vb
   int num_vertices;          //+0x1ec, nothing is rendered when 0
   unsigned short *indices;   //+0x1f0
   int max_faces;             //+0x1f4, allocated size of indices or ib, in faces
   int unknown_1f8;           //render_fg[0] is added when not 0
   int unknown_1fc;           //render_fg[1] is added when not 0
   COMPLETE_VB_STRUCT vb;     //+0x200
   COMPLETE_IB_STRUCT ib;     //+0x20c
   RENDER_FG_HELP_STRUCT render_fg[2];  //+0x218
   S_vector unknown_258;
   int unknown_264;
   int unknown_268;
public:
   ShadowVisual();

//----------------------------
// Free the shadow geometry.
// LS3DF 0x10052e70 ShadowVisual::`scalar deleting destructor'
   ~ShadowVisual();

//----------------------------
// Add render_fg to the render list.
   void AddToRenderList();

//----------------------------
// Find the visuals the shadow falls on (recList), clip their faces to the shadow volume and make the shadow
// geometry from them (texture coordinates from x, y; alpha fades with the depth), then add it to the render list.
   void ProcessShadow();
public:
//----------------------------
// Locked shadow (3) whose geometry is ready: add it to the render list. Else add the visual to the shadow visuals
// to process this frame (ProcessShadows) if the shadow texture is valid.
   virtual void m_AddFGroups();
//----------------------------
// Draw part 0 (fg->texture set) or part 1 of the shadow geometry with shadow_texture.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
private:
                              //I3D_frame methods that do nothing for a shadow visual (inline as in LS3D); LS3DF
                              // folds them with the same empty methods of I3D_scene
// LS3DF 0x1004e980
   virtual void I3DAPI SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask){}
// LS3DF 0x10005240
   virtual void I3DAPI SetOn(bool on){}
// LS3DF 0x1004e990
   virtual LS3D_RESULT I3DAPI SetName(const char *name){ return I3D_OK; }
// LS3DF 0x1004e990
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src){ return I3D_OK; }
};

                              //I3d_shadow.cpp (name from LS3D publics)
extern C_list<I3D_shadow*> globalShadowList;

                              //build the shadows of the shadow visuals added to the render list this frame, then
                              // empty the list
void __fastcall ProcessShadows();

#endif   //!GHIDRA_TYPES

#endif

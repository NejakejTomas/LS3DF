// Projectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_projector.obj.
// Base I3D_visual, size 0x264 (operator new in I3D_driver::CreateVisual). The vtable has all 37 slots of LS3DF.
// Signatures from the LS3D mangled names. Member names are guesses unless noted.

#ifndef __I3D_PROJECTOR_H
#define __I3D_PROJECTOR_H

#include "I3D\I3d_visual.h"
#include "I3D\I3d_shadow.h"   //I3D_LOCK
#include "I3D\I3d_material.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"

#ifndef GHIDRA_TYPES

struct LVERTEX;

                              //bit 0: alpha blended instead of additive; bit 2: fade by depth; bit 3: fade by
                              // the distance from the middle (names are ours)
enum PROJECTOR_MODE{
   PRJMODE_ADD = 0,
   PRJMODE_ALPHA = 1,
   PRJMODE_ADD_FADE_DEPTH = 4,
   PRJMODE_ALPHA_FADE_DEPTH = 5,
   PRJMODE_ADD_FADE_MIDDLE = 8,
   PRJMODE_ALPHA_FADE_MIDDLE = 9,
};

                              //MakeProjection flags (names are guesses)
#define MPF_OMNI_SECTOR       0x00000002  //no root: also the scene's "Omni sector" (extra_sectors[1])
#define MPF_NO_MODELS         0x00000004  //don't go into models
#define MPF_OWN_SECTOR        0x00000008  //no root: only the projector's sector; never go into other sectors
#define MPF_NO_CHILDREN       0x00000010  //only the root, not its children

                              //prj_flags (names are guesses)
                              //draw from vb and ib (set by a projector lock and by MakeProjection), else
                              // from vertices and indices
#define PRJF_USE_BUFFERS      0x00000001

class I3D_projector: public I3D_visual{
   friend class I3D_driver;   //CreateVisual
   friend void __fastcall ProcessProjectors();
protected:
   bool orthogonal;           //+0x1e0
   float range;               //+0x1e4, set to 100 by the constructor (name is a guess)
   float alpha;               //+0x1e8, not below 0
   S_vector color;            //+0x1ec, each component 0 - 1
   I3D_LOCK projector_lock;   //+0x1f8
   ITexture *texture;         //+0x1fc
   I3D_material *material;    //+0x200
   PROJECTOR_MODE mode;       //+0x204; PRJMODE_ADD, ..._ADD_...: drawn additive
                              //the projection: triangle lists of 2 parts (render_fg[0] and [1]); the faces
                              // of part 1 follow those of part 0 (names are guesses)
   LVERTEX *vertices;         //+0x208, freed by the destructor
   int alloc_vertices;        //+0x20c, size of vertices or vb (vertices)
   int num_vertices;          //+0x210, 0 = nothing to draw
   unsigned short *indices;   //+0x214, freed by the destructor
   COMPLETE_VB_STRUCT vb;     //+0x218, copy of vertices (drawn with PRJF_USE_BUFFERS)
   COMPLETE_IB_STRUCT ib;     //+0x224, copy of indices
   int alloc_faces;           //+0x230, size of indices or ib (faces)
   int num_faces[2];          //+0x234, faces of each part; render_fg[i] is added to the render list when not 0
                              //+0x23c, [2] render list entries of the projections (freed by the destructor;
                              // name as in ShadowVisual)
   RENDER_FG_HELP_STRUCT *render_fg;
   S_vector sort_pos;         //+0x240, set to a static zero vector by the constructor; sort position of render_fg[1]
   int last_change_count;     //change_count at the last ProcessProjector (-1 after construction)
   int last_num_receivers;    //number of receivers found by the last ProcessProjector
   int last_receivers_sum;    //sum of the change counts of the receivers (0 when the projector changes)
   I3D_sector *sector;        //+0x258, first sector parent (name is a guess); cleared by UpdateV
   unsigned int prj_flags;    //+0x25c, PRJF_...; set to 0 when the projector changes
   float reverse_factor;      //+0x260, 0 - 1

private:
   I3D_projector();

//----------------------------
// Release the texture and material, free the projection buffers.
// LS3DF 0x10045fe0 I3D_projector::`scalar deleting destructor'
   virtual ~I3D_projector();  //LS3D: ??_GI3D_projector@@EAEPAXI@Z
public:
                              //inline: Duplicate copies range with fld/fstp (name is a guess)
   float GetRange() const{ return range; }
                              //faces of both parts of the projection; 0 = projects on nothing (name ours)
   int NumFaces() const{ return num_faces[1] + num_faces[0]; }

//----------------------------
// Copy the frame and the settings of another projector; from an object visual only the material of its
// first face group.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
                              //new vtable slots in LS3DF order (vtable 0x1009c818, +0x70 .. +0x90)
   virtual void I3DAPI SetTexture(ITexture *const tex);
   virtual void I3DAPI SetMaterial(I3D_material *const mat);
   virtual void I3DAPI SetOrthogonal(bool on);
   virtual void I3DAPI SetAlpha(float alpha);
   virtual void I3DAPI SetReverseFactor(float factor);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void I3DAPI SetMode(PROJECTOR_MODE mode);
   virtual void I3DAPI SetProjectorLock(I3D_LOCK lock);

//----------------------------
// Find the visuals in root (NULL = the projector's scene, see MPF_...) that the projector shines on, and project
// the texture onto them. Locks the projector (LOCKLEVEL_FULL).
   virtual void I3DAPI MakeProjection(unsigned int flags, I3D_frame *root);
   virtual void UpdateV();
private:
//----------------------------
// Clip the faces of the receivers (recList) to the view volume of the projector and make the projection from them:
// vertices with texture coordinates and color (by mode), faces of part 0 and 1, render_fg.
   void ProcessRecList();

//----------------------------
// Add render_fg to the render list.
   void AddToRenderList();

//----------------------------
// Find the visuals the projector shines on, update the projections if they changed and add them to the render
// list.
   void ProcessProjector();

                              //read the projector from LoadImageHandle (after the frame data)
   virtual void LoadImage();
public:
//----------------------------
// Add the projector if it is on, has a texture and is near the camera: a locked projection that still has its
// vertex buffer goes straight to the render list, else the projector goes to the list of ProcessProjectors.
   virtual void m_AddFGroups();

//----------------------------
// Draw one part of the projection (fg is render_fg[0] or [1]) over the receivers, without writing the z-buffer.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

                              //project all projectors that were added to the render list this frame, then empty the list
void __fastcall ProcessProjectors();

#endif   //!GHIDRA_TYPES

#endif

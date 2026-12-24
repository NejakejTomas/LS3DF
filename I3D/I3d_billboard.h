// Billboards and lens flares (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_billboard.obj
// (it has both classes). Base I3D_object (mesh at +0x1e0). Only the decompiled methods are declared.
// Member layout from the constructors 0x10005db0 and 0x10009520; member names are not known.

#ifndef __I3D_BILLBOARD_H
#define __I3D_BILLBOARD_H

#include "I3D\I3d_object.h"
#include "C_list.h"

                              //vis_flags; name not known
#define VISF_20000            0x00020000

                              //I3D_billboard::bbrd_mode (names are guesses)
enum BBRD_MODE{
   BBRD_MODE_EYE,             //turn to the eye position
   BBRD_MODE_AXIS,            //turn to the eye position only around rot_axis
   BBRD_MODE_CAMERA,          //rotation of the camera (inv_view_matrix), y and z rows swapped
   BBRD_MODE_CAMERA_LOCAL,    //local matrix times the camera's matrix (inv_view_matrix)
};

#ifndef GHIDRA_TYPES

class I3D_billboard: public I3D_object{
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_driver;   //CreateVisual
   friend class I3D_part_element_base;   //derived from it in LS3DF (not in LS3D); sets both modes
   friend class I3D_emitor;   //Tick sets both modes of new elements
   unsigned int rot_axis;     //+0x21c, 0 = x, 1 = y, 2 = z (name from Insanity3D); 2 after construction
   int bbrd_mode;             //+0x220, BBRD_MODE_... (name is a guess)
   S_matrix bill_matrix;      //+0x224, world matrix turned by ProductBillMatrix (made by m_AddFGroups; name is ours)
   I3D_frame *env_frame;      //+0x264, dummy frame of env mode 5 (EnvProcess): the first dummy among the parent's
                              // children, found by m_AddFGroups (name is ours)

   I3D_billboard();
// LS3DF 0x10005df0 I3D_billboard::`scalar deleting destructor'
   virtual ~I3D_billboard();  //LS3D: ??_GI3D_billboard@@EAEPAXI@Z
public:
//----------------------------
// Does nothing for billboards.
   virtual void I3DAPI SetSpace(bool);

//----------------------------
// Set the mesh, then update the bounding volume.
   virtual void I3DAPI SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods);

//----------------------------
// Copy the frame, the visual's flags and bound volumes, and the mesh of a visual (or of an emitor).
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
//----------------------------
// Make the bounding box a cube from the smallest to the largest coordinate of the mesh's box (the
// billboard turns), with the mesh's sphere.
   virtual void I3DAPI UpdateBoundProc();

//----------------------------
// Read the object, then the billboard's two modes (invalid values are reset).
   virtual void LoadImage();
public:
//----------------------------
// Make the world matrix of the billboard (bbrd_mode, rot_axis) for the eye position pos (world space).
   void ProductBillMatrix(S_vector &pos, S_matrix *mat);

//----------------------------
// Make the vertices of the level of detail (lighting, alpha, env map UVs, software T&L) with the billboard's
// matrix and add its face groups to the render list.
   virtual void m_AddFGroups();

//----------------------------
// Draw one face group of the render list.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

//----------------------------

class I3D_material;

                              //one flare of a lens flare (member names are guesses)
struct S_lensflare_element{
                              //flares of a directional lens flare: distance from the point 2 in front of the
                              // camera toward the lens flare's direction (Draw)
   float line_pos;
   I3D_material *material;
};

                              //I3D_lensflare::lf_flags (name is a guess)
#define LFF_SEEN              0x00000001  //seen in this frame (objEnumProc); Render draws it as visible

//----------------------------

class I3D_lensflare: public I3D_object{
   friend class I3D_driver;   //CreateVisual
   friend void __fastcall objEnumProc(I3D_frame*);   //marks the lens flare as seen
                              //member names are guesses
   float alpha;               //+0x21c, alpha of the flares (1.0)
   float size;                //+0x220, size of the flares in texels (1.0)
   unsigned int lf_flags;     //+0x224, LFF_...
   unsigned int test_interval;   //+0x228, ms between two visibility tests (150)
   unsigned int last_test_time;  //+0x22c, timeGetTime of the last visibility test
   unsigned int last_update_time;   //+0x230, timeGetTime of the last fade step
   float visibility;          //+0x234, fades to target_visibility; 0 = faded out: Render releases the lens flare
   float target_visibility;   //+0x238, 1 = visible, 0 = hidden
   S_vector color;            //+0x23c, fades to target_color
   S_vector target_color;     //+0x248, light let through by the faces between the camera and the flare
   float fade_in_speed;       //+0x254, visibility and color change per second (15.0)
   float fade_out_speed;      //+0x258, (8.0)
   C_list<S_lensflare_element> elements;          //+0x25c
                              //+0x26c, one flare: nearer than near_dist it grows up to near_scale, from
                              // far_dist to max_dist it shrinks to 0, farther it is not drawn
   float near_dist, far_dist;
   float max_dist;            //+0x274 (300.0)
   float near_scale;          //+0x278 (1.0)

   I3D_lensflare();

//----------------------------
// Release the materials of the flares.
// LS3DF 0x10009610 I3D_lensflare::`scalar deleting destructor'
   virtual ~I3D_lensflare();  //LS3D: ??_GI3D_lensflare@@EAEPAXI@Z
public:
                              //names ours
   void SetAlpha(float f){ alpha = f; }
   void SetSize(float f){ size = f; }
   void SetTestInterval(unsigned int t){ test_interval = t; }
   void SetFadeSpeed(float in, float out){ fade_in_speed = in; fade_out_speed = out; }
   const float &GetFadeInSpeed() const{ return fade_in_speed; }
   const float &GetFadeOutSpeed() const{ return fade_out_speed; }
   void SetMaxDist(float f){ max_dist = f; }

//----------------------------
// Does nothing for lens flares.
   virtual void I3DAPI SetSpace(bool);

//----------------------------
// Copy the frame and, from another lens flare, its settings, flares (materials are shared), flags and bound
// volumes. From other visuals only VISF_0040 is taken.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Fade the lens flare in or out (visible = seen in this frame; its visibility is tested by a ray from the
// camera) and draw its flares as screen quads.
   virtual void I3DAPI Draw(bool visible);
private:
//----------------------------
// Read the frame and the flares (material IDs) from the image file; set a small bounding box.
   virtual void LoadImage();

//----------------------------
// Size of the texture of mat (x, y); 64 x 64 without a texture (name is ours).
   static void GetFlareSize(const I3D_material *mat, int tex_size[2]);
};

#endif   //!GHIDRA_TYPES

#endif

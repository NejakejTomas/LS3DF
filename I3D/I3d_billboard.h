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
   BBRD_MODE_CAMERA,          //rotation of the camera (unknown_224), y and z rows swapped
   BBRD_MODE_CAMERA_LOCAL,    //local matrix times the camera's matrix (unknown_224)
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
   int unknown_00;            //4 bytes from the image file
   I3D_material *material;
};

//----------------------------

class I3D_lensflare: public I3D_object{
   friend class I3D_driver;   //CreateVisual
   friend void __fastcall objEnumProc(I3D_frame*);   //marks the lens flare as seen
   float unknown_21c;         //set to 1.0 by the constructor
   float unknown_220;         //1.0
   int unknown_224;
   int unknown_228;           //150
   int unknown_22c, unknown_230;
   float unknown_234;         //0 = faded out: Render releases the lens flare
   float unknown_238;         //1.0
   S_vector unknown_23c;      //(1, 1, 1)
   S_vector unknown_248;      //(1, 1, 1)
   float unknown_254;         //15.0
   float unknown_258;         //8.0
   C_list<S_lensflare_element> elements;          //+0x25c
   int unknown_26c, unknown_270;
   float unknown_274;         //300.0
   float unknown_278;         //1.0

   I3D_lensflare();

//----------------------------
// Release the materials of the flares.
// LS3DF 0x10009610 I3D_lensflare::`scalar deleting destructor'
   virtual ~I3D_lensflare();  //LS3D: ??_GI3D_lensflare@@EAEPAXI@Z
public:
//----------------------------
// Does nothing for lens flares.
   virtual void I3DAPI SetSpace(bool);

//----------------------------
// Copy the frame and, from another lens flare, its settings, flares (materials are shared), flags and bound
// volumes. From other visuals only VISF_0040 is taken.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Draw the lens flare; visible = seen in this frame (mock: draws nothing).
   virtual void I3DAPI Draw(bool visible);
private:
//----------------------------
// Read the frame and the flares (material IDs) from the image file; set a small bounding box.
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif

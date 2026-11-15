// Mirrors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_mirror.obj.
// Only partly known: the base class and the layout before +0x288 are not checked (I3D_visual is a stand-in).
// The vtable order matches LS3DF (SetViewBox before SetColor).

#ifndef __I3D_MIRROR_H
#define __I3D_MIRROR_H

#include "I3D\I3d_visual.h"

                              //mirror_flags; names not known
#define MIRF_0001             0x00000001
#define MIRF_0004             0x00000004
#define MIRF_VISIBLE          0x00000100  //guess; set by TestVisibility: facing the camera
#define MIRF_DRAW             0x00000200  //guess; set by TestVisibility: near enough and mirrors enabled

#ifndef GHIDRA_TYPES

class I3D_scene;
struct I3D_triface;

class I3D_mirror: public I3D_visual{
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_scene;    //DeleteMirror clears scene
   friend class I3D_driver;   //CreateVisual
   friend void __fastcall FindVisualsR(I3D_frame*);
   I3D_scene *scene;          //+0x1e0, scene whose mirror list has the mirror (name is a guess)
                              //+0x1e4, mirrored copies of the visuals; each copy's mirror_src is
                              // its source visual (with a reference); names are guesses
   C_list<I3D_visual*> copies;
                              //+0x1f4, bounding sphere of the view box in world space (ProcessMirror)
   I3D_bsphere view_bsphere;
   float unknown_204;         //square of view_bsphere.radius
   S_matrix inv_view_matrix;  //+0x208, inverse of the view box in world space
   S_matrix mirror_matrix;    //+0x248, reflects world space by the mirror plane
   unsigned int mirror_flags; //+0x288
                              //+0x28c, set by SetViewBox; view_matrix .. num_faces are loaded as one block
   S_matrix view_matrix;
   S_vector color;            //+0x2cc
   float draw_dist;           //+0x2d8, distance up to which the mirror is drawn (name is a guess)
   int num_vertices;          //+0x2dc
   int num_faces;             //+0x2e0
   S_vector *vertices;        //+0x2e4, mirror geometry (local space)
   I3D_triface *faces;        //+0x2e8

   I3D_mirror();

//----------------------------
// Release all copies and their source visuals; the list is not cleared.
   void ReleaseCopies(){
      I3D_visual **copy = copies.begin();
      for(int i = copies.size(); i; i--, copy++){
         ((I3D_frame*)(*copy)->mirror_src)->Release();
         (*copy)->Release();
      }
   }
public:
//----------------------------
// Set MIRF_VISIBLE and MIRF_DRAW for the current camera.
   void TestVisibility();

//----------------------------
// Draw the mirror geometry in one color; the low byte of 'flags' is the transparency, I3DDRAW_NOCULL and
// I3DDRAW_CULL_CW set the cull mode.
   void DrawFaces(const S_vector &color, unsigned int flags);

//----------------------------
// Set the view box: 'matrix' scaled by half the size of 'bbox'; its center is transformed by 'matrix'.
   virtual void I3DAPI SetViewBox(const I3D_bbox &bbox, const S_matrix &matrix);

//----------------------------
// Set the mirror's color; each component is clamped to 0 .. 1.
   virtual void I3DAPI SetColor(const S_vector &color);

//----------------------------
// Release the copies whose source visual is not used or not linked anymore.
   virtual void I3DAPI Tick(int time);

//----------------------------
// Copy the frame and, from a mirror, its view box, geometry, color and draw distance.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);

//----------------------------
// Move the mirror to the scene of the new parent's sector (none if not under a sector) and link it.
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);

//----------------------------
// When the frame changed: mark the bound volume and the copies as changed. Add the mirror to the scene of
// its sector when it is not in a scene yet.
   virtual void UpdateV();
private:
//----------------------------
// Draw the mirror shape for the current camera and make (or update) the mirrored copies of the visuals seen in it;
// returns the number of copies (0: nothing to draw).
   int ProcessMirror();

//----------------------------
// Remove the mirror from its scene, free the geometry and release the copies.
// LS3DF 0x100318f0 I3D_mirror::`scalar deleting destructor'
   virtual ~I3D_mirror();     //LS3D: ??_EI3D_mirror@@EAEPAXI@Z

//----------------------------
// Read the frame, the bound volume, the view box and the geometry from the image file.
   virtual void LoadImage();
};

//----------------------------
// Add the visuals under frm whose bound box is inside the current mirror's view box (recursive).
void __fastcall FindVisualsR(I3D_frame *frm);

#endif   //!GHIDRA_TYPES

#endif

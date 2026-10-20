// Mirrors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_mirror.obj.
// Only partly known: the base class and the layout before +0x288 are not checked (I3D_visual is a stand-in).
// Only the decompiled methods are declared; the vtable order is not done yet.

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

class I3D_mirror: public I3D_visual{
   friend class I3D_scene;    //DeleteMirror clears scene
   int unknown_1dc;
   I3D_scene *scene;          //+0x1e0, scene whose mirror list has the mirror (name is a guess)
   unsigned char unknown_1e4[0x288 - 0x1e4];
   unsigned int mirror_flags; //+0x288
   S_matrix view_matrix;      //+0x28c, set by SetViewBox
   S_vector color;            //+0x2cc
   float draw_dist;           //+0x2d8, distance up to which the mirror is drawn (name is a guess)
public:
//----------------------------
// Set MIRF_VISIBLE and MIRF_DRAW for the current camera.
   void TestVisibility();

//----------------------------
// Set the mirror's color; each component is clamped to 0 .. 1.
   virtual void I3DAPI SetColor(const S_vector &color);

//----------------------------
// Set the view box: 'matrix' scaled by half the size of 'bbox'; its center is transformed by 'matrix'.
   virtual void I3DAPI SetViewBox(const I3D_bbox &bbox, const S_matrix &matrix);
};

#endif   //!GHIDRA_TYPES

#endif

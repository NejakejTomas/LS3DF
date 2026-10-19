// Scene (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_scene.obj.
// Virtual methods in LS3DF vtable order (I3D_scene 0x1009c8f8): LS3D's order without AddRef and DebugDraw.
// Only the new methods up to the decompiled ones are declared; the overrides of I3D_frame's methods are
// not declared yet. Signatures from the LS3D mangled names.

#ifndef __I3D_SCENE_H
#define __I3D_SCENE_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

                              //frm_flags of a frame in the scene's tick list (name is a guess)
#define FRMF_TICK             0x00400000
                              //I3D_sector::sct_flags (names are guesses)
#define SCTF_NO_SUGGEST       0x00000200  //GetSector does not try a suggested sector with this flag
#define SCTF_KEEP_FRAMES      0x00001000  //SetFrameSectorPos does not move frames out of the sector
#define SCTF_KEEP_FRAMES_2    0x00002000

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_camera;
class I3D_animation_set;
class I3D_interpolator;
struct S_vector4;

enum SCN_CALLBACK_MESSAGE{
};
enum I3D_ANIMOPTIONS{
};

typedef unsigned int I3DAPI I3D_SCENE_CALLBACK_PROC(SCN_CALLBACK_MESSAGE, unsigned int, unsigned int);

class I3D_scene: public I3D_frame{
   I3D_SCENE_CALLBACK_PROC *scn_callback;  //+0x140 (member names are guesses)
   unsigned int scn_callback_user;         //+0x144
   C_list<I3D_frame*> tick_frames;         //+0x148, frames ticked by the scene (AddTickFrame)
   unsigned char unknown_158[0x180 - 0x158];
   float viewport_center[2];               //+0x180, names from Insanity3D
   S_matrix m_view_proj;                   //+0x188, view-projection matrix, x and y scaled to the viewport
   unsigned char unknown_1c8[0x208 - 0x1c8];
   float viewport_size_half[2];            //+0x208, y is negative
   I3D_sector *primary_sector;             //+0x210
   unsigned char unknown_214[0x23c - 0x214];
   unsigned int viewport_l, viewport_t, viewport_r, viewport_b;   //+0x23c
   float backdrop_range_n, backdrop_range_f;                     //+0x24c
   unsigned char unknown_254[0x260 - 0x254];
   int num_sectors;                        //+0x260
   I3D_sector *first_sector;               //+0x264, linked by I3D_sector::next_sector

public:
   void SetViewProjMatrix(const S_matrix &m);

   virtual I3D_SCENE_CALLBACK_PROC *I3DAPI SetCallback(I3D_SCENE_CALLBACK_PROC *const cb, unsigned int user);
   virtual LS3D_RESULT I3DAPI Render();
   virtual I3D_frame *I3DAPI FindFrame(const char *name, unsigned int flags) const;
   virtual void I3DAPI AddFrame(I3D_frame *const frm);
   virtual LS3D_RESULT I3DAPI DeleteFrame(I3D_frame *const frm);
   virtual void I3DAPI SetGlobalColor(const S_vector &color);
   virtual float I3DAPI GetLightness(const S_vector &pos, I3D_sector *sct, unsigned int, I3D_frame *const);
   virtual void I3DAPI SetActiveCamera(I3D_camera *cam);
   virtual LS3D_RESULT I3DAPI UnmapScreenPoint(int x, int y, S_vector &pos, S_vector &dir) const;
   virtual LS3D_RESULT I3DAPI TransformPoints(const S_vector *in, S_vector4 *out, unsigned int num) const;
   virtual bool I3DAPI TestVisibility(I3D_frame *frm, I3D_camera *cam);
   virtual LS3D_RESULT I3DAPI SetAnimation(I3D_animation_set *as, unsigned int stage, float blend,
      I3D_ANIMOPTIONS options);
   virtual I3D_animation_set *I3DAPI GetAnimationSet(unsigned int stage) const;
   virtual void I3DAPI StopAnimation(unsigned int stage);
   virtual LS3D_RESULT I3DAPI SetAnimBlend(unsigned int stage, float blend);
   virtual float I3DAPI GetAnimBlend(unsigned int stage) const;
   virtual LS3D_RESULT I3DAPI SetAnimTime(unsigned int stage, int time);
   virtual int I3DAPI GetAnimTime(unsigned int stage) const;
   virtual bool I3DAPI AnimIsOn(unsigned int stage) const;
   virtual int I3DAPI NumInterpolators() const;
   virtual I3D_interpolator *const *I3DAPI GetInterpolators() const;
   virtual void I3DAPI AddTickFrame(I3D_frame *const frm);
   virtual LS3D_RESULT I3DAPI DeleteTickFrame(I3D_frame *const frm);
   virtual I3D_sector *I3DAPI CreateSector();
                              //overloads go into the vtable in reverse order
   virtual I3D_sector *I3DAPI GetSector(const S_vector &pos, I3D_sector *suggest_sector) const;
   virtual I3D_sector *I3DAPI GetSector(const S_vector &pos, I3D_sector **sectors, int num_sectors) const;
   virtual void I3DAPI SetBackdropRange(float range_n, float range_f);
   virtual LS3D_RESULT I3DAPI SetFrameSectorPos(I3D_frame *frm, const S_vector &pos);
                              //not in vtable order yet (slot 65 in LS3DF)
   virtual LS3D_RESULT I3DAPI SetViewport(unsigned int l, unsigned int t, unsigned int r, unsigned int b);
};

#endif   //!GHIDRA_TYPES

#endif

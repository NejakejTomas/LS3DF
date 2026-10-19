// Shadows (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_shadow.obj.
// Virtual methods in LS3DF vtable order (I3D_shadow 0x1009cb40, 29 entries). Signatures from the LS3D mangled
// names. Member names are guesses unless noted.

#ifndef __I3D_SHADOW_H
#define __I3D_SHADOW_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifdef GHIDRA_TYPES
struct I3D_frame;             //the C parser knows no class (only a pointer is needed here)
#endif

                              //frame followed by a shadow (follow list entry)
struct S_shadow_follow{
   I3D_frame *frm;
   int unknown_04;
};

#ifndef GHIDRA_TYPES

                              //empty enums are not valid C (Ghidra parser)
enum I3D_LOCK{
};

                              //shared shadow data, reference counted (name from LS3DF's debug message)
struct ShadowDef{
   int ref;
};

class I3D_shadow: public I3D_frame{
protected:
   bool orthogonal;           //+0x140
   unsigned char unknown_141[0x144 - 0x141];
   ShadowDef *shadow_def;     //+0x144
   unsigned char unknown_148[0x17c - 0x148];
   S_vector color;            //+0x17c, each component 0 - 1
   unsigned char unknown_188[0x190 - 0x188];
   S_shadow_follow *follow_list; //+0x190, frames with FRMF_SHADOW_FOLLOW
   int num_follow;            //+0x194
   unsigned char unknown_198[0x19c - 0x198];
   int texture_size_x;        //+0x19c, guess (SetTextureSize)
   int texture_size_y;        //+0x1a0, guess
   float range;               //+0x1a4
   S_vector unknown_1a8;      //cleared when the shadow changes
   unsigned char unknown_1b4[0x1f4 - 0x1b4];
   I3D_LOCK shadow_lock;      //+0x1f4
   int unknown_1f8;
   float max_texture_distance;//+0x1fc
   float unknown_200;
   int unknown_204;
   int unknown_208;           //set to 0 when the shadow changes
   int unknown_20c;           //set to -1 when the shadow changes
   float reverse_factor;      //+0x210, 0 - 1

public:
   static void DeleteFromAnyShadow(I3D_frame *frm);

                              //Duplicate copies unknown_200 with fld/fstp, which needs an inline getter
   float GetUnknown200() const{ return unknown_200; }

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_shadow();     //LS3D: ??_GI3D_shadow@@EAEPAXI@Z
   virtual void UpdateV();
public:
   virtual LS3D_RESULT I3DAPI Open(const char *name, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context);
   virtual void I3DAPI Close();
   virtual LS3D_RESULT I3DAPI SetTextureSize(int size_x, int size_y);
   virtual void I3DAPI SetRange(float range);
   virtual LS3D_RESULT I3DAPI SetMaxTextureDistance(float dist);
   virtual void I3DAPI SetShadowLock(I3D_LOCK lock);
   virtual void I3DAPI SetReverseFactor(float factor);
   virtual void I3DAPI SetColor(const S_vector &color);
   virtual void I3DAPI SetOrthogonal(bool on);
};

                              //I3d_shadow.cpp (name from LS3D publics)
extern C_list<I3D_shadow*> globalShadowList;

#endif   //!GHIDRA_TYPES

#endif

// Frame: base class of all scene objects (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_frame 0x1009b9b8, 20 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names. Size 0x140 (I3D_visual's second base starts there).
// Flag names are not known (guesses from the method names).

#ifndef __I3D_FRAME_H
#define __I3D_FRAME_H

#include <windows.h>          //LoadImage -> LoadImageA, as in LS3D's mangled name
#include "LS3D.h"

                              //frm_flags
#define FRMF_ON               0x00000001
#define FRMF_WMAT_VALID       0x00000020  //guess
#define FRMF_HR_BOUND_VALID   0x00000040  //guess (DiscardHRBoundVol)
#define FRMF_HR_BOUND_VALID_W 0x00000100  //guess
#define FRMF_CALLBACK_MASK    0x00001e00  //callback messages enabled by SetCallback
#define FRMF_CHANGED          0x00002000  //guess
#define FRMF_SHADOW_FOLLOW    0x00008000  //guess; in a shadow's follow list (I3D_shadow::DeleteFromAnyShadow)
#define FRMF_CHANGED_2        0x40000000  //guess

                              //values from LS3D's FrameType2StringFunc; FRAME_NULL from Insanity3D
enum I3D_FRAME_TYPE{
   FRAME_NULL,
   FRAME_VISUAL,
   FRAME_LIGHT,
   FRAME_CAMERA,
   FRAME_SOUND,
   FRAME_SECTOR,
   FRAME_DUMMY,
   FRAME_TARGET,
   FRAME_USER,
   FRAME_MODEL,
   FRAME_JOINT,
   FRAME_VOLUME,
   FRAME_OCCLUDER,
   FRAME_SCENE,
   FRAME_AREA,
   FRAME_SHADOW,
   FRAME_LANDSCAPE,
   FRAME_EMITOR,
};

                              //EnumFrames callback return value (names from Insanity3D)
enum I3DENUMRET{
   I3DENUMRET_OK,
   I3DENUMRET_SKIPCHILDREN,
   I3DENUMRET_CANCEL,
};

#ifndef GHIDRA_TYPES

class I3D_frame;

typedef I3DENUMRET I3DAPI I3D_ENUMPROC(I3D_frame*, unsigned int user);
typedef unsigned int I3DAPI I3D_FRAME_CALLBACK_PROC(I3D_frame*, LS3D_CALLBACK_MESSAGE, unsigned int, unsigned int);

class I3D_frame{
   friend class I3D_shadow;   //DeleteFromAnyShadow changes other frames' flags
protected:
   int ref;                   //+0x04
   unsigned char unknown_08[0xac - 0x08];
   unsigned int frm_flags;    //+0xac
   unsigned char unknown_b0[0x100 - 0xb0];
   char *name;                //+0x100, NULL = no name
   int unknown_104;
   I3D_FRAME_CALLBACK_PROC *callback;  //+0x108
   int unknown_10c;
   I3D_FRAME_TYPE type;       //+0x110
   float unknown_114;         //multiplies the light ranges (I3D_light::SetRange); meaning not known
   int change_count;          //+0x118, incremented when the frame changes (name not known)
   int num_children;          //+0x11c
   I3D_frame *parent;         //+0x120
   I3D_frame *first_child;    //+0x124, children are a linked list
   int unknown_128;
   I3D_frame *next_sibling;   //+0x12c
   int unknown_130;
   I3D_frame *ff_left;        //+0x134, fast-find tree of the frames (names are guesses)
   I3D_frame *ff_right;       //+0x138
   int unknown_13c;

private:
   void UpdateChildren();
   void OFFD_CountFrames_();
   void AlphabeticalListOfFrames_();
public:
   void DiscardHRBoundVol();
// LS3DF 0x10027570
   const char *GetName() const{ return name ? name : ""; }

   virtual int I3DAPI Release();
   virtual void I3DAPI SetWorldPos(const S_vector &pos);
   virtual void I3DAPI SetWorldPosDir(const S_vector &pos, const S_vector &dir, float roll);
   virtual void I3DAPI SetDir(const S_vector &dir, float roll);
   virtual void I3DAPI SetWorldDir(const S_vector &dir, float roll);
   virtual void I3DAPI Tick(int time);
   virtual void I3DAPI Update();
   virtual void I3DAPI SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask);
   virtual LS3D_RESULT I3DAPI SetProperty(const char *prop);
   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI SetName(const char *name);
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);
   virtual I3D_frame *I3DAPI GetChild(int index) const;
   virtual LS3D_RESULT I3DAPI EnumFrames(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
      const char *mask) const;
   virtual I3D_frame *I3DAPI FindChildFrame(const char *name, unsigned int flags) const;
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
protected:
   virtual ~I3D_frame();      //LS3D: ??_GI3D_frame@@MAEPAXI@Z
public:
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif

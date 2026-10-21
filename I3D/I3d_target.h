// Target frames (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_target.obj.
// Only partly known. Virtual methods in LS3DF vtable order (I3D_target 0x1009cf58, 24 entries); names of the
// last three slots as in Ghidra (Version Tracking), not checked.

#ifndef __I3D_TARGET_H
#define __I3D_TARGET_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

                              //target_flags (names are guesses)
#define TGTF_LOOK_AT          0x00000001  //turn the frames toward the target
#define TGTF_COPY_DIR         0x00000002  //copy the target's direction to the frames
#define TGTF_COPY_POS         0x00000004  //copy the target's position
#define TGTF_COPY_SCALE       0x00000008  //copy the target's scale

#ifndef GHIDRA_TYPES

class I3D_target: public I3D_frame{
   C_list<I3D_frame*> frames; //+0x140, frames in the target (name is a guess)
   unsigned int target_flags; //+0x150, SetTargetFlags

   friend class I3D_driver;
   friend LS3D_RESULT LoadImage(const char*, const _FILETIME*);   //turns the frame IDs in frames into frames
   I3D_target();

public:
//----------------------------
// Find the target whose list contains frm; NULL = none.
   static I3D_target *__fastcall GetTarget(I3D_frame *frm);

//----------------------------
// Remove frm from the first target that contains it.
   static void __fastcall DeleteFromAnyTarget(I3D_frame *frm);

//----------------------------
// Update the frames of the target by target_flags.
   void UpdateFrames();

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x10059590 I3D_target::`scalar deleting destructor'
   virtual ~I3D_target();     //LS3D: ??_EI3D_target@@EAEPAXI@Z
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual void I3DAPI AddToTarget(I3D_frame *frm);
   virtual LS3D_RESULT I3DAPI DeleteFromTarget(I3D_frame *frm);
   virtual void I3DAPI SetTargetFlags(unsigned int flags);
};

                              //all targets (LS3D name)
extern C_list<I3D_target*> globalTargetList;

                              //targets changed in this frame, updated later (LS3D name)
extern C_list<I3D_target*> UpdateTargetList;

#endif   //!GHIDRA_TYPES

#endif

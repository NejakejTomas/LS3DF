// Joint frame (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_joint.obj.
// Minimal stand-in: only what the decompiled methods use. Size and the rest of the layout not known yet.

#ifndef __I3D_JOINT_H
#define __I3D_JOINT_H

#include "I3d_frame.h"

                              //jnt_flags; names not known
#define JNTF_0001             0x00000001  //set by LoadImage, kept by Duplicate
#define JNTF_001C             0x0000001c  //cleared when the frame changed (UpdateV)

#ifndef GHIDRA_TYPES

class I3D_singlemesh;

class I3D_joint: public I3D_frame{
   S_matrix box_matrix;       //+0x140, saved by SaveImage (name is a guess, LS3D SetJointBox)
   float unknown_180;         //saved by SaveImage
   unsigned char unknown_184[0x204 - 0x184];
   unsigned int jnt_flags;    //+0x204
   I3D_singlemesh *smesh;     //+0x208, single mesh using this joint (name is a guess)
public:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual void UpdateV();
private:
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif
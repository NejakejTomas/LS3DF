// Interpolators and interpolator sets (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_interpolator.obj.
// Minimal stand-ins: only what the decompiled methods use. Virtual methods in LS3DF vtable order
// (I3D_interpolator 0x1009ba58: Disable, SetPose, SetPoseBlend, as in LS3D). Signatures from the LS3D mangled names.

#ifndef __I3D_INTERPOLATOR_H
#define __I3D_INTERPOLATOR_H

#include "LS3D.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

class I3D_pose;

class I3D_interpolator{
   friend class I3D_IPolSet;
   I3D_pose *pose;            //+0x04; NULL = no pose set
   float pose_blend;          //+0x08
public:
   virtual LS3D_RESULT I3DAPI Disable(int);
   virtual void I3DAPI SetPose(I3D_pose *const);
   virtual void I3DAPI SetPoseBlend(float blend);
};

//----------------------------

class I3D_IPolSet{
   int unknown_00;
   bool changed;              //+0x04; set when poses change (name is a guess)
   unsigned char unknown_08[0xe8 - 0x08];
   C_list<I3D_interpolator*> interpolators;   //+0xe8
public:
                              //set blend of all interpolators
   void SetPoseBlend(float blend);

//----------------------------
                              //blend of the first interpolator with a pose, 0 if there is none
   float GetPoseBlend() const;

//----------------------------
                              //remove poses from all interpolators
   void ResetAllPoses();
};

#endif   //!GHIDRA_TYPES

#endif

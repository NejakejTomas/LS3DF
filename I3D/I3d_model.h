// Models (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_model.obj.
// Virtual methods in LS3DF vtable order (I3D_model 0x1009c160, 46 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names. VC6 puts overloaded virtual functions into the vtable in
// reverse declaration order (SetPose, SetPoseBlend).

#ifndef __I3D_MODEL_H
#define __I3D_MODEL_H

#include "I3D\I3d_frame.h"
#include "I3D\I3d_scene.h"    //I3D_ANIMOPTIONS
#include "I3D\I3d_interpolator.h"

#define MAX_ANIM_STAGES       8  //SetAnimOptions (name is a guess)

#ifndef GHIDRA_TYPES

class I3D_pose;
class I3D_pose_set;

                              //one animation stage (0x1c bytes; names are guesses)
struct S_anim_stage{
   unsigned char unknown_00[0x10];
   I3D_ANIMOPTIONS options;   //+0x10
   unsigned char unknown_14[0x1c - 0x14];
};

class I3D_model: public I3D_frame{
protected:
   unsigned char unknown_140[0x150 - 0x140];
                              //+0x150: the same pointer is used as animation stages and as the interpolator set
                              // (real type not known yet); NULL = none
   union{
      S_anim_stage *anim_stages; //MAX_ANIM_STAGES entries
      I3D_IPolSet *ipol_set;
   };

   LS3D_RESULT SetName();     //LS3D: ?SetName@I3D_model@@AAE?AW4LS3D_RESULT@@XZ
public:
   virtual LS3D_RESULT I3DAPI SetName(const char *name);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
   virtual ~I3D_model();      //LS3D: ??_GI3D_model@@EAEPAXI@Z
public:
   virtual LS3D_RESULT I3DAPI Open(const char *name, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context);
   virtual void I3DAPI Close();
   virtual void I3DAPI AddFrame(I3D_frame *frm);
   virtual LS3D_RESULT I3DAPI DeleteFrame(I3D_frame *frm);
   virtual LS3D_RESULT I3DAPI SetAnimation(I3D_animation_set *set, unsigned int stage, float blend,
      I3D_ANIMOPTIONS options);
   virtual I3D_animation_set *I3DAPI GetAnimationSet(unsigned int stage) const;
   virtual void I3DAPI StopAnimation(unsigned int stage);
   virtual void I3DAPI StartAnimation(unsigned int stage);
   virtual LS3D_RESULT I3DAPI SetAnimBlend(unsigned int stage, float blend);
   virtual float I3DAPI GetAnimBlend(unsigned int stage) const;
   virtual LS3D_RESULT I3DAPI SetAnimTime(unsigned int stage, int time);
   virtual int I3DAPI GetAnimTime(unsigned int stage) const;
   virtual LS3D_RESULT I3DAPI SetAnimOptions(unsigned int stage, I3D_ANIMOPTIONS options);
   virtual I3D_ANIMOPTIONS I3DAPI GetAnimOptions(unsigned int stage) const;
   virtual bool I3DAPI AnimIsOn(unsigned int stage) const;
   virtual void I3DAPI Tick(int time);
   virtual void I3DAPI Tick(const int *const times);
   virtual LS3D_RESULT I3DAPI SetPose(I3D_frame *const frm, I3D_pose *pose);
   virtual LS3D_RESULT I3DAPI SetPose(const char *name, I3D_pose *pose);
   virtual LS3D_RESULT I3DAPI SetPose(I3D_pose_set *const set);
   virtual LS3D_RESULT I3DAPI SetPoseBlend(float blend);
   virtual LS3D_RESULT I3DAPI SetPoseBlend(float blend, I3D_pose_set *const set);
   virtual float I3DAPI GetPoseBlend() const;
   virtual void I3DAPI ResetAllPoses();
   virtual int I3DAPI NumInterpolators() const;
   virtual I3D_interpolator *const *I3DAPI GetInterpolators() const;
   virtual LS3D_RESULT I3DAPI DuplicateHierarchy(I3D_model *const src);
};

#endif   //!GHIDRA_TYPES

#endif

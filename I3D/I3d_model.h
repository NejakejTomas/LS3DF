// Models (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_model.obj.
// Virtual methods in LS3DF vtable order (I3D_model 0x1009c160, 46 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names. VC6 puts overloaded virtual functions into the vtable in
// reverse declaration order (SetPose, SetPoseBlend).

#ifndef __I3D_MODEL_H
#define __I3D_MODEL_H

#include "I3D\I3d_frame.h"
#include "I3D\I3d_interpolator.h"

#ifndef GHIDRA_TYPES

class I3D_pose;
class I3D_pose_set;

class I3D_animation_set;
class I3D_interpolator;

                              //size 0x158 (operator new in I3D_driver::CreateFrame)
class I3D_model: public I3D_frame{
   friend class I3D_driver;   //CreateFrame
   friend class I3D_IPolSet;  //SetAnimation: frames
protected:
   C_list<I3D_frame*> frames; //+0x140, frames owned by the model
   I3D_IPolSet *ipol_set;     //+0x150, NULL = none
                              //+0x154, name of the loaded file (LS3D: m_fileName), NULL = none; reference
                              // counted: the count is the int before the text
   char *file_name;

private:
   I3D_model();

//----------------------------
// Set the names of all owned frames to "<model name>.<name>" (back to their own names for an empty name).
   LS3D_RESULT SetName();     //LS3D: ?SetName@I3D_model@@AAE?AW4LS3D_RESULT@@XZ
public:
                              //name of the loaded file, "" = none; owned frames (names ours)
   const char *GetFileName() const{ return file_name ? file_name : ""; }
   const C_list<I3D_frame*> &GetFrames() const{ return frames; }

   virtual LS3D_RESULT I3DAPI SetName(const char *name);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x10033460 I3D_model::`scalar deleting destructor'
   virtual ~I3D_model();      //LS3D: ??_GI3D_model@@EAEPAXI@Z
public:
//----------------------------
// Close the model, then load its frames from the file (LoadHierarchy), keep the file name and give the frames
// the model name.
   virtual LS3D_RESULT I3DAPI Open(const char *name, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context);

//----------------------------
// Delete the animations, release all owned frames and forget the file name.
   virtual void I3DAPI Close();

//----------------------------
// Take a reference to the frame, remove it from its old owner and add it to the owned frames.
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

// Interpolators and interpolator sets (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_interpolator.obj.
// Minimal stand-ins: only what the decompiled methods use. Virtual methods in LS3DF vtable order
// (I3D_interpolator 0x1009ba58: Disable, SetPose, SetPoseBlend, as in LS3D). Signatures from the LS3D mangled names.

#ifndef __I3D_INTERPOLATOR_H
#define __I3D_INTERPOLATOR_H

#include <string.h>
                              //invented, never compiled: front-end (IL) size before the precompiled headers
                              // zero_vec, so that its header initializer comes after SetPose(const char*, I3D_pose*) as in LS3DF (docs/layout-matching.md, "padding")
inline void LayoutPadInterpolator(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

#include "LS3D.h"
#include "C_list.h"
#include "I3D\I3d_math.h"
#include "I3D\I3d_pose.h"

#define IPOL_NUM_STAGES       8     //animation stages of an interpolator set

                              //S_ipol_track::flags (names are guesses)
#define IPTF_POS              0x02  //has position keys
#define IPTF_ROT              0x04  //has rotation keys
#define IPTF_SCALE            0x08  //has scale keys
#define IPTF_NOTES            0x10  //note keys: frame callback message IPOL_CB_NOTE
#define IPTF_EVENTS           0x20  //event keys: frame callback message IPOL_CB_EVENT

                              //frame callback messages sent by I3D_interpolator::Update (names are guesses;
                              // the frame needs the same bits in frm_flags)
#define IPOL_CB_NOTE          0x0200
#define IPOL_CB_EVENT         0x1000
#define IPOL_CB_ANIM_FINISH   0x0800   //sent by I3D_IPolSet::Tick when a stage reaches its end

                              //keys of one animation stage: each key list is the key frames (unsigned short),
                              // then the values (S_vector, S_quat, unsigned short note, unsigned int event)
struct S_ipol_track{
   unsigned short *pos_keys;
   unsigned short *rot_keys;
   unsigned short *scale_keys;
   unsigned short *note_keys;
   unsigned short num_pos_keys, num_rot_keys, num_scale_keys, num_note_keys;
   unsigned short flags;      //IPTF_...
   unsigned short unknown_1a;
};

class I3D_animation_set;

enum I3D_ANIMOPTIONS{
   I3DANIMOP_SET = 0,         //name from Insanity3D (value 0)
   I3DANIMOP_UNKNOWN_1 = 1,   //I3D_animation_set's default options; meaning not known
   I3DANIMOP_LOOP = 2,        //name from Insanity3D; value from I3D_IPolSet::Tick
};

                              //animation stage of an interpolator set
struct S_ipol_stage{
   I3D_animation_set *anim_set;
   bool is_on;                //+0x04
   I3D_ANIMOPTIONS options;   //+0x08
   int curr_time;             //+0x0c, milliseconds (40 per key frame)
   int new_time;              //+0x10
   int speed;                 //+0x14, negative = backwards
   float blend;               //+0x18
};

#ifndef GHIDRA_TYPES

class I3D_pose;
class I3D_frame;
class I3D_IPolSet;

class I3D_interpolator{
   friend class I3D_IPolSet;
   I3D_pose *pose;            //+0x04; NULL = no pose set
   float pose_blend;          //+0x08
   S_ipol_track tracks[IPOL_NUM_STAGES];  //+0x0c
   I3D_frame *frame;          //+0xec, the animated frame
   I3D_IPolSet *ipol_set;     //+0xf0, its set (stages)

//----------------------------
// No pose, no keys, no frame.
   I3D_interpolator(I3D_IPolSet *set);

//----------------------------
// Release the pose (called by I3D_IPolSet::Clear).
   ~I3D_interpolator();

//----------------------------
// Animate the frame: blend the keys of all stages and the pose, then send the passed notes.
   void Update();
public:
   I3D_frame *GetFrame() const{ return frame; }   //name ours

//----------------------------
// Switch off the keys of one stage.
   virtual LS3D_RESULT I3DAPI Disable(int stage);

//----------------------------
// Set the pose (NULL = none); marks the set changed.
   virtual void I3DAPI SetPose(I3D_pose *const);
   virtual void I3DAPI SetPoseBlend(float blend);
};

//----------------------------

class I3D_IPolSet{
   I3D_frame *owner;          //model or scene whose frames are animated (name is a guess)
   friend class I3D_interpolator;
   friend class I3D_model;    //animation stages and interpolators (SetAnimBlend, NumInterpolators, ...)
   friend class I3D_scene;    //the same
   bool changed;              //+0x04; set when poses change (name is a guess)
   S_ipol_stage stages[IPOL_NUM_STAGES];   //+0x08
   C_list<I3D_interpolator*> interpolators;   //+0xe8

//----------------------------
// Update the interpolators if the set changed, then handle stages at their end (Tick).
   void UpdateStages();       //name is a guess

//----------------------------
// Delete the interpolators without a pose that have no keys and no running stage.
   void m_releaseUnusedInterpolators();

//----------------------------
// Return the interpolator of the frame; make a new one if there is none (NULL = out of memory).
   I3D_interpolator *GetFrameInterpolator(I3D_frame *const frm);

//----------------------------
// Return the interpolator of the owner's frame with the name (case-sensitive); make a new one if there is
// none (NULL = no such frame or out of memory).
   I3D_interpolator *GetFrameInterpolator(const char *name);
public:
//----------------------------
// Empty set of the owner (LS3D has no constructor of its own: inline). Original bug: changed is not
// initialized.
   I3D_IPolSet(I3D_frame *owner_frame):
      owner(owner_frame),
      interpolators(32)
   {
      memset(stages, 0, sizeof(stages));
   }

//----------------------------
// Clear the set (Clear).
   ~I3D_IPolSet();

//----------------------------
// Delete all interpolators, release the animations and clear the stages.
   void Clear();

//----------------------------
// Move the time of each running stage by its own delta (milliseconds), then update the frames.
   void Tick(const int *const time_deltas);

//----------------------------
// Move the time of all running stages, then update the frames; send IPOL_CB_ANIM_FINISH at the end
// of a stage and loop it or stop it.
   void Tick(int time_delta);

//----------------------------
// Set the animation of the stage (NULL = remove it) and start the stage at time 0; options 0 = the set's
// default options. Gives the keys to the interpolators of the owner's frames with the animations' names.
   LS3D_RESULT SetAnimation(I3D_animation_set *set, unsigned int stage, float blend, I3D_ANIMOPTIONS options);

//----------------------------
// Set the pose of the frame (NULL = none).
   LS3D_RESULT SetPose(I3D_frame *const frm, I3D_pose *pose);

//----------------------------
// Set the pose of the owner's frame with the name; I3DERR_OBJECTNOTFOUND if there is no such frame.
   LS3D_RESULT SetPose(const char *name, I3D_pose *pose);

//----------------------------
// Set each pose of the set to the frame with the pose's link name. Stops at the first missing frame
// (I3DERR_OBJECTNOTFOUND).
   LS3D_RESULT SetPose(I3D_pose_set *const set);

//----------------------------
                              //set blend of all interpolators
   void SetPoseBlend(float blend);

//----------------------------
// Set the pose blend of the frames linked by the poses of the set. Stops at the first missing frame
// (I3DERR_OBJECTNOTFOUND).
   LS3D_RESULT SetPoseBlend(float blend, I3D_pose_set *const set);

//----------------------------
                              //blend of the first interpolator with a pose, 0 if there is none
   float GetPoseBlend() const;

//----------------------------
                              //remove poses from all interpolators
   void ResetAllPoses();
};

#endif   //!GHIDRA_TYPES

#endif

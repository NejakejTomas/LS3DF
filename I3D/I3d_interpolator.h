// Interpolators and interpolator sets (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_interpolator.obj.
// Minimal stand-ins: only what the decompiled methods use. Virtual methods in LS3DF vtable order
// (I3D_interpolator 0x1009ba58: Disable, SetPose, SetPoseBlend, as in LS3D). Signatures from the LS3D mangled names.

#ifndef __I3D_INTERPOLATOR_H
#define __I3D_INTERPOLATOR_H

#include "LS3D.h"
#include "C_list.h"
#include "I3D\I3d_math.h"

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

                              //keys of one animation stage: each key list is the key frames (unsigned short),
                              // then the values (S_vector, S_quat, unsigned short note, unsigned int event)
struct S_ipol_track{
   unsigned short *pos_keys;
   unsigned short *rot_keys;
   unsigned short *scale_keys;
   unsigned short *note_keys;
   unsigned short num_pos_keys, num_rot_keys, num_scale_keys, num_note_keys;
   unsigned int flags;        //IPTF_...
};

class I3D_animation_set;

enum I3D_ANIMOPTIONS{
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
// Animate the frame: blend the keys of all stages and the pose, then send the passed notes.
   void Update();
public:
   virtual LS3D_RESULT I3DAPI Disable(int);
   virtual void I3DAPI SetPose(I3D_pose *const);
   virtual void I3DAPI SetPoseBlend(float blend);
};

//----------------------------

class I3D_IPolSet{
   int unknown_00;
   friend class I3D_interpolator;
   friend class I3D_model;    //animation stages and interpolators (SetAnimBlend, NumInterpolators, ...)
   friend class I3D_scene;    //the same
   bool changed;              //+0x04; set when poses change (name is a guess)
   S_ipol_stage stages[IPOL_NUM_STAGES];   //+0x08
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

// Poses and pose sets (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_pose.obj.
// Layout from LS3DF: I3D_pose constructor 0x10045930, Release 0x10045980, Set* methods;
// I3D_pose_set constructor 0x10045b90.
// Virtual methods in LS3DF vtable order (I3D_pose 0x1009c790: 9 entries, I3D_pose_set 0x1009c7b4: 4 entries);
// LS3DF dropped the AddRefs. Signatures from the LS3D mangled names.

#ifndef __I3D_POSE_H
#define __I3D_POSE_H

#include "LS3D.h"
#include "C_list.h"
#include <string.h>

#ifndef GHIDRA_TYPES

                              //I3D_pose::flags (names are guesses)
enum{
   POSEF_POS = 1,
   POSEF_SCALE = 2,
   POSEF_ROT = 4,
   POSEF_ABS_ROT = 8,
};

class I3D_pose{
   int ref;
   char *name;
   unsigned int flags;        //POSEF_*
   S_vector pos;
   S_vector scale;
   S_quat rot;

   I3D_pose();                //private in LS3D (??0I3D_pose@@AAE@XZ)
                              //private in LS3D (??1I3D_pose@@AAE@XZ); inline in LS3DF (Release)
   ~I3D_pose(){
      delete[] name;
   }
   friend class I3D_driver;
   friend class I3D_pose_set;
   friend class I3D_interpolator; //Update reads the pose
   friend class I3D_IPolSet;  //SetPose, SetPoseBlend: link name

//----------------------------
// Set the link name (a copy of new_name, NULL = none).
// Not inline in LS3D (?SetName@I3D_pose@@QAEXPBD@Z); LS3DF inlines it into I3D_pose_set::AddPose.
   inline void SetName(const char *new_name);
public:
                              //names as Insanity3D's I3D_anim_pose (GetScale1 ours); the inline weight of their
                              // calls gives LS3DF's inline decisions in I3D_interpolator::Update
   inline unsigned int GetFlags() const{ return flags; }
   inline const S_vector &GetPos1() const{ return pos; }
   inline const S_vector &GetScale1() const{ return scale; }

   virtual int I3DAPI Release();
   virtual void I3DAPI Clear();
   virtual void I3DAPI SetPos(const S_vector*);
   virtual void I3DAPI SetScale(const S_vector*);
   virtual void I3DAPI SetRot(const S_quat*);
   virtual void I3DAPI SetAbsRot(const S_quat*);
                              //overloads: VC6 puts them into the vtable in reverse order
   virtual void I3DAPI SetDir(const S_vector*, float);
   virtual void I3DAPI SetDir(const S_vector&, float);
   virtual void I3DAPI SetAbsDir(const S_vector&, float);
};

//----------------------------

class I3D_pose_set{
   int ref;
   C_list<I3D_pose*> poses;

   I3D_pose_set();            //private in LS3D (??0I3D_pose_set@@AAE@XZ)
   ~I3D_pose_set();           //private in LS3D (??1I3D_pose_set@@AAE@XZ)
   friend class I3D_driver;
   friend class I3D_IPolSet;  //SetPose, SetPoseBlend: poses

//----------------------------
// Release all poses. Not inline in LS3D (?ReleasePoses@I3D_pose_set@@AAEXXZ); LS3DF inlines it.
   inline void ReleasePoses();
public:
   virtual int I3DAPI Release();
   virtual void I3DAPI AddPose(I3D_pose*, const char*);
   virtual LS3D_RESULT I3DAPI DeletePose(I3D_pose*);
   virtual const char *I3DAPI GetPoseLink(int index) const;
};

//----------------------------

inline void I3D_pose::SetName(const char *new_name){
   delete[] name;
   if(!new_name)
      return;
   name = new char[strlen(new_name) + 1];
   if(!name){
      dbgPrintf("!! Out of memory  I3D_pose::SetName()");
      return;
   }
   strcpy(name, new_name);
}

//----------------------------

inline void I3D_pose_set::ReleasePoses(){
   I3D_pose **pose = poses.begin();
   for(int i = poses.size(); i--; pose++)
      (*pose)->Release();
}

#endif   //!GHIDRA_TYPES

#endif

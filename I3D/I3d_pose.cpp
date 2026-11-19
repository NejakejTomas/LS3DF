#include "I3d_pose.h"
#include <stddef.h>

//----------------------------

                              //not 100%: LS3DF clears ecx after the ref store, we do it before the vtable store
// LS3DF 0x10045930
I3D_pose::I3D_pose(){
   ref = 1;
   flags = 0;
   pos.Zero();
   scale = UnitVector;
   rot.Identity();
   name = NULL;
}

//----------------------------

// LS3DF 0x10045980
int I3D_pose::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount:0x%x   I3D_pose", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x100459d0
void I3D_pose::Clear(){
   flags = 0;
}

//----------------------------

// LS3DF 0x100459e0
void I3D_pose::SetRot(const S_quat *q){
   if(q){
      rot = *q;
      flags &= ~POSEF_ABS_ROT;
      flags |= POSEF_ROT;
   }else
      flags &= ~POSEF_ROT;
}

//----------------------------

// LS3DF 0x10045a30
void I3D_pose::SetAbsRot(const S_quat *q){
   if(q){
      rot = *q;
      flags &= ~POSEF_ROT;
      flags |= POSEF_ABS_ROT;
   }else
      flags &= ~(POSEF_ROT | POSEF_ABS_ROT);
}

//----------------------------

// LS3DF 0x10045a80
void I3D_pose::SetDir(const S_vector *dir, float roll){
   if(dir){
      rot.SetDir(*dir, roll);
      flags &= ~POSEF_ABS_ROT;
      flags |= POSEF_ROT;
   }else
      flags &= ~(POSEF_ROT | POSEF_ABS_ROT);
}

//----------------------------

// LS3DF 0x10045ac0
void I3D_pose::SetDir(const S_vector &dir, float roll){
   rot.SetDir(dir, roll);
   flags |= POSEF_ROT;
}

//----------------------------

// LS3DF 0x10045ae0
void I3D_pose::SetAbsDir(const S_vector &dir, float roll){
   rot.SetDir(dir, roll);
   flags &= ~POSEF_ROT;
   flags |= POSEF_ABS_ROT;
}

//----------------------------

// LS3DF 0x10045b10
void I3D_pose::SetPos(const S_vector *p){
   if(p){
      pos = *p;
      flags |= POSEF_POS;
   }else
      flags &= ~POSEF_POS;
}

//----------------------------

// LS3DF 0x10045b50
void I3D_pose::SetScale(const S_vector *s){
   if(s){
      scale = *s;
      flags |= POSEF_SCALE;
   }else
      flags &= ~POSEF_SCALE;
}

//----------------------------
                              //inlined in I3D_pose_set::AddPose (/Ob2); the linker drops this copy (LS3D has
                              // it here)
void I3D_pose::SetName(const char *new_name){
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

// LS3DF 0x10045b90
I3D_pose_set::I3D_pose_set():
   poses(32)
{
   ref = 1;
}

//----------------------------

// LS3DF 0x10045bc0
I3D_pose_set::~I3D_pose_set(){
   ReleasePoses();
}

//----------------------------

// LS3DF 0x10045c40
int I3D_pose_set::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount:0x%x    I3D_pose_set", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x10045c80
const char *I3D_pose_set::GetPoseLink(int index) const{
   if(index < poses.size()){
      const char *link = poses[index]->name;
      if(link)
         return link;
   }
   return "";
}

//----------------------------

// LS3DF 0x10045cb0
void I3D_pose_set::AddPose(I3D_pose *pose, const char *link){
   pose->SetName(link);
   poses.push_back(pose);
   ++pose->ref;
}

//----------------------------

// LS3DF 0x10045d80
LS3D_RESULT I3D_pose_set::DeletePose(I3D_pose *pose){
   if(!poses.fast_pop(pose))
      return I3DERR_OBJECTNOTFOUND;
   pose->Release();
   return I3D_OK;
}

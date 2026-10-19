#include <memory.h>
#include "I3D\I3d_singlemesh.h"

//----------------------------

// LS3DF 0x100543b0
I3D_bbox *I3D_singlemesh::GetJointBBox(int joint) const{
   if(joint < unknown_21c){
      const SMeshLod *base_lod = (const SMeshLod*)lods[0];
      if(base_lod){
         S_smesh_joints *joint_data = base_lod->joint_data;
         if(joint_data){
            if(joint < 0)
               return &joint_data->bbox;
            if(joint_data->joints && joint < joint_data->num_joints)
               return &joint_data->joints[joint].bbox;
         }
      }
   }
   return NULL;
}
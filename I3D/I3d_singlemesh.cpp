#include <memory.h>
#include "I3D\I3d_singlemesh.h"

//----------------------------

// LS3DF 0x10054370
void I3D_singlemesh::UpdateVertices(){
   I3D_object::UpdateVertices();
   ++unknown_224;
}

//----------------------------

// LS3DF 0x10054390
void I3D_singlemesh::UpdateVertices(int lod_index){
   I3D_object::UpdateVertices(lod_index);
   ++unknown_224;
}

//----------------------------

// LS3DF 0x100543b0
I3D_bbox *I3D_singlemesh::GetJointBBox(int joint) const{
   if(joint < num_joints){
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

//----------------------------

// LS3DF 0x10054dd0
I3D_joint *I3D_singlemesh::GetVertexJoint(int vertex, int lod_index){
   const SMeshLod *mesh_lod = (const SMeshLod*)lods[lod_index];
   if(mesh_lod && mesh_lod->joint_data){
                              //vertices are stored joint after joint
      I3D_joint *const *jnt = joints;
      const S_smesh_joint *sj = mesh_lod->joint_data->joints;
      for(int i = num_joints; i > 0; i--, jnt++, sj++){
         vertex -= sj->num_verts + sj->num_verts_2;
         if(vertex < 0)
            return *jnt;
      }
   }
   return NULL;
}

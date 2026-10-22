#include <memory.h>
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_mesh.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x10054240
I3D_singlemesh::I3D_singlemesh():
   num_joints(0),
   joints(NULL)
{
   unknown_1d4 = I3D_VISUAL_SINGLEMESH;
   unknown_224 = -300;
   unknown_228 = -400;
}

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

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x10055930
void I3D_singlemesh::m_AddFGroups(){
}

//----------------------------

// LS3DF 0x10056860
void I3D_singlemesh::LoadImage(){
   I3D_object::LoadImage();
   if(!mesh)
      return;
   for(unsigned int i = 0; i < mesh->num_lods; i++){
      SMeshLod **lp = (SMeshLod**)&lods[i];
      int num_joints = 0;
      dtaRead(LoadImageHandle, &num_joints, 1);
      if(!num_joints){
         delete *lp;
         *lp = NULL;
         continue;
      }
      SMeshLod *sl;
      if(*lp)
         sl = *lp;
      else{
         sl = new SMeshLod;
         if(!sl)
            goto out_of_memory;
         *lp = sl;
      }
                              //the joint data: a new one, or the old one without its joints
      S_smesh_joints *jd = sl->joint_data;
      if(jd){
         delete[] jd->joints;
         jd->joints = NULL;
      }else{
         jd = new S_smesh_joints;
         if(!jd)
            goto out_of_memory;
         sl->joint_data = jd;
      }
      dtaRead(LoadImageHandle, &jd->unknown_0c, sizeof(jd->unknown_0c) + sizeof(jd->bbox));
      jd->num_joints = num_joints;
      S_smesh_joint *jnt = new S_smesh_joint[num_joints];
      if(!jnt)
         goto out_of_memory;
      jd->joints = jnt;
      while(num_joints--){
         dtaRead(LoadImageHandle, jnt, offsetof(S_smesh_joint, weights));
         if(jnt->num_verts_2){
            jnt->weights = new float[jnt->num_verts_2];
            if(!jnt->weights){
               dbgPrintf("!! Out of memory I3D_singlemesh::LoadImage() m_vertNum:%d", jnt->num_verts_2);
               ImageErrFlg = I3DERR_OUTOFMEM;
               return;
            }
            dtaRead(LoadImageHandle, jnt->weights, jnt->num_verts_2 * sizeof(float));
         }else
            jnt->weights = NULL;
         jnt++;
      }
   }
   return;
out_of_memory:
   ImageErrFlg = I3DERR_OUTOFMEM;
   ReportError(I3DERR_OUTOFMEM, 3, NULL);
}

//----------------------------

// LS3DF 0x10056af0
SMeshLod::~SMeshLod(){
   if(joint_data)
      joint_data->Release();
   cVBMan.m_Free(vertices);
}

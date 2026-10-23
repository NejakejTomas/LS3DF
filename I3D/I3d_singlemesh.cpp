#include <memory.h>
#include <math.h>
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_joint.h"
#include "I3D\I3d_mesh.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
#include "I3D\render.h"

//----------------------------

// LS3DF 0x10054240
I3D_singlemesh::I3D_singlemesh():
   num_joints(0),
   joints(NULL)
{
   unknown_1d4 = I3D_VISUAL_SINGLEMESH;
   vertex_change_count = -300;
   bound_vertex_change_count = -400;
}

//----------------------------

// LS3DF 0x100542b0
I3D_singlemesh::~I3D_singlemesh(){
   for(int i = 0; i < num_joints; i++){
      if(joints[i])
         joints[i]->smesh = NULL;
   }
   delete[] joints;
   DeleteLods();
}

//----------------------------

// LS3DF 0x10054370
void I3D_singlemesh::UpdateVertices(){
   I3D_object::UpdateVertices();
   ++vertex_change_count;
}

//----------------------------

// LS3DF 0x10054390
void I3D_singlemesh::UpdateVertices(int lod_index){
   I3D_object::UpdateVertices(lod_index);
   ++vertex_change_count;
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

// LS3DF 0x10054400
LS3D_RESULT I3D_singlemesh::DuplicateSinglemeshDef(I3D_singlemesh *const src){
   for(int i = 0; i < I3D_OBJECT_NUM_LODS; i++){
      if(!src->lods[i])
         continue;
      SMeshLod *new_lod = new SMeshLod;
      if(!new_lod){
         ReportError(I3DERR_OUTOFMEM, 3, NULL);
         return I3DERR_OUTOFMEM;
      }
      lods[i] = new_lod;
                              //the joint data are shared
      new_lod->joint_data = ((SMeshLod*)src->lods[i])->joint_data;
      if(new_lod->joint_data)
         ++new_lod->joint_data->ref;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100544d0
LS3D_RESULT I3D_singlemesh::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   DiscardHRBoundVol();
   I3D_frame::Duplicate(src);
   ++vertex_change_count;
   I3D_singlemesh *smesh = (I3D_singlemesh*)src;
   if(smesh->type != FRAME_VISUAL){
      if(smesh->type == FRAME_EMITOR){
         ClearJoints();
         DeleteLods();
         SetMesh(((I3D_emitor*)src)->mesh, true);
      }
      return I3D_OK;
   }
   ClearJoints();
   DeleteLods();
   switch(smesh->unknown_1d4){
   case I3D_VISUAL_SINGLEMESH:
                              //a mirrored copy only shares the mesh
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      lightness = smesh->lightness;
      transparency = smesh->transparency;
      lod_fade = smesh->lod_fade;
      SetMesh(smesh->mesh, false);
      {
         LS3D_RESULT ir = DuplicateSinglemeshDef(smesh);
         if(I3D_FAIL(ir))
            return ir;
      }
      break;
   case I3D_VISUAL_SINGLEMORPH:
                              //the same as for I3D_VISUAL_SINGLEMESH (LS3DF has the code twice)
      if(vis_flags & VISF_MIRROR_COPY)
         goto copy_mesh;
      lightness = smesh->lightness;
      transparency = smesh->transparency;
      lod_fade = smesh->lod_fade;
      SetMesh(smesh->mesh, false);
      {
         LS3D_RESULT ir = DuplicateSinglemeshDef(smesh);
         if(I3D_FAIL(ir))
            return ir;
      }
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
copy_mesh:
      SetMesh(smesh->mesh, false);
      lightness = smesh->lightness;
      transparency = smesh->transparency;
      lod_fade = smesh->lod_fade;
      break;
   default:
      return I3DERR_GENERIC;
   }
   vis_flags = smesh->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = smesh->bound_volume;
   if(smesh->vis_flags & VISF_0040){
      if(!(smesh->vis_flags & VISF_40000))
         smesh->UpdateWBoundProc();
      unknown_184 = smesh->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100547e0
void I3D_singlemesh::UpdateBoundProc(){
   if(bound_vertex_change_count != vertex_change_count)
      UpdateBVolumeProc();
   else
      vis_flags |= VISF_20000;
}

//----------------------------

                              //not 100% (11 bytes): in the sphere center LS3DF loads bbox.min first, we load
                              // half_size first (same result)
// LS3DF 0x10054810
void I3D_singlemesh::UpdateBVolumeProc(){
   bound_vertex_change_count = vertex_change_count;
   if(!joints && !(vis_flags & VISF_MIRROR_COPY))
      DBuild();
   if(!mesh){
      bound_volume.bbox.Invalidate();
      bound_volume.bsphere.radius = 0.0f;
      vis_flags = (vis_flags & ~VISF_40000) | VISF_20000;
      return;
   }
   const SMeshLod *base_lod = (const SMeshLod*)lods[0];
   if(!base_lod){
      bound_volume = (const I3D_bvolume&)mesh->bbox;
      vis_flags = (vis_flags & ~VISF_40000) | VISF_20000;
      return;
   }
   const S_smesh_joints *joint_data = base_lod->joint_data;
   if(!joint_data){
      bound_volume = (const I3D_bvolume&)mesh->bbox;
      vis_flags = (vis_flags & ~VISF_40000) | VISF_20000;
      return;
   }
   I3D_bbox bbox = joint_data->bbox;
   if(joints && joint_data->joints){
                              //add the corners of each joint's box, in the joint's mesh matrix
      I3D_joint **jnt = joints;
      const S_smesh_joint *sj = joint_data->joints;
      for(int i = 0; i < num_joints; i++, jnt++, sj++){
         if(*jnt && sj->bbox.IsValid()){
            const S_vector *verts = BBoxVertices(sj->bbox);
            const S_matrix &m = (*jnt)->GetMeshMatrix();
            for(int j = 8; j--; verts++){
               S_vector v = *verts * m;
               AbsorbVertex(bbox, v);
            }
         }
      }
   }
   bound_volume.bbox = bbox;
   S_vector half_size = (bbox.max - bbox.min) * .5f;
   bound_volume.bsphere.pos = bbox.min + half_size;
   vis_flags = (vis_flags & ~VISF_40000) | VISF_20000;
   bound_volume.bsphere.radius = (float)sqrt(half_size.Square());
   DiscardHRBoundVol();
}

//----------------------------

                              //joints found by DBuild (CollectJoints)
static I3D_joint *found_joints[SMESH_MAX_JOINTS];
static int num_found_joints;

                              //add the joints in the subtree of frm to found_joints (stop when it is full);
                              // LS3DF inlines the first level into DBuild, so it is defined before DBuild (its
                              // out-of-line copy still comes after DBuild; name is ours)
// LS3DF 0x10054d80
static inline void CollectJoints(I3D_frame *frm){
   for(I3D_frame *child = frm->GetFirstChild(); child; child = child->GetNextSibling()){
      if(child->GetType() == FRAME_JOINT){
         if(num_found_joints >= SMESH_MAX_JOINTS)
            return;
         found_joints[num_found_joints++] = (I3D_joint*)child;
      }
      CollectJoints(child);
   }
}

//----------------------------

// LS3DF 0x10054c20
bool I3D_singlemesh::DBuild(){
   for(int i = 0; i < num_joints; i++){
      if(joints[i])
         joints[i]->smesh = NULL;
   }
   num_joints = 0;
   delete[] joints;
   joints = NULL;
   if(!mesh)
      return false;
   num_found_joints = 0;
   CollectJoints(this);
   if(!num_found_joints)
      return false;
   joints = new I3D_joint*[num_found_joints];
   if(!joints){
      ReportError(I3DERR_OUTOFMEM, 3);
      return false;
   }
   num_joints = num_found_joints;
                              //put each joint at its joint_index
   for(i = 0; i < num_joints; i++){
      I3D_joint **jnt = found_joints;
      for(int j = num_joints; j--; jnt++){
         if((*jnt)->joint_index == i){
            joints[i] = *jnt;
            joints[i]->smesh = this;
            break;
         }
      }
   }
   UpdateBVolumeProc();
   if(!(vis_flags & VISF_0040))
      vis_flags &= ~VISF_40000;
   return true;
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

// LS3DF 0x10054e30
POS_NORM *I3D_singlemesh::GetVertices(int lod_index){
   const I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return NULL;
   if(!mlevel->num_vertices)
      return NULL;
   SMeshLod *mesh_lod = (SMeshLod*)lods[lod_index];
   if(!mesh_lod)
      return NULL;
   if(mesh_lod->vertex_change_count != vertex_change_count)
      UpdateLod(lod_index);
   if(!mesh_lod->vertices.vbuf)
      return NULL;
   return (POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index, 0);
}

//----------------------------

//not 100%: other inline decisions (LS3DF calls the second GetMeshMatrix and C_list::push_back in the 2nd and 4th
// C_VBuffer::m_Lock out of line; we inline them all, also with /Ob2); the calls and their order are the same
// LS3DF 0x10054f60
void I3D_singlemesh::UpdateLod(int lod_index){
   if(!joints && !(vis_flags & VISF_MIRROR_COPY))
      DBuild();
   SMeshLod *mesh_lod = (SMeshLod*)lods[lod_index];
   if(!mesh_lod)
      return;
                              //light the vertices again
   mesh_lod->light_change_count = -700;
   mesh_lod->frame_change_count = -600;
   mesh_lod->vertex_change_count = vertex_change_count;
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   S_smesh_joints *joint_data = mesh_lod->joint_data;
   if(!joint_data)
      return;
   if(!mesh_lod->vertices.vbuf){
      if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_NORMAL, D3DUSAGE_SOFTWAREPROCESSING, sizeof(POS_NORM),
         mlevel->num_vertices, mesh_lod->vertices, VF_TRANS, false)){
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
                              //the vertices of no joint are copied only once
      int num_free_verts = joint_data->num_free_verts;
      if(num_free_verts){
         int first = mlevel->num_vertices - num_free_verts;
         LS3DVERTEX *src = (LS3DVERTEX*)mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index + first, 0);
         POS_NORM *dst = (POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index + first, 0);
         for(int i = num_free_verts; i; i--, src++, dst++)
            *dst = *(POS_NORM*)src;
      }
   }
   if(vis_flags & VISF_MIRROR_COPY){
      ((I3D_singlemesh*)unknown_08)->UpdateLod(lod_index);
      return;
   }
   const S_smesh_joint *sj = joint_data->joints;
   I3D_joint **jnt = joints;
   POS_NORM *dst = (POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index, 0);
   LS3DVERTEX *src = (LS3DVERTEX*)mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
                              //LS3DF aligns the stack frame to 16 bytes (and esp, -16); only an aligned local
                              // gives that
   __declspec(align(16)) S_matrix m;
   S_matrix m_rot;
   S_matrix blend_m, blend_m_rot;
   for(int i = num_joints; i; i--, jnt++, sj++){
      if(sj->num_verts_2 || sj->num_verts){
         m = sj->matrix * (*jnt)->GetMeshMatrix();
         m_rot.SetRot(m);
      }
      if(sj->num_verts){
         TransformProcess(dst, src, sj->num_verts, m, m_rot);
         dst += sj->num_verts;
         src += sj->num_verts;
      }
      if(sj->num_verts_2){
         if(!sj->blend_joint){
            blend_m.Identity();
            blend_m_rot.Identity();
         }else{
            blend_m = joints[sj->blend_joint - 1]->GetMeshMatrix();
            blend_m = joint_data->joints[sj->blend_joint - 1].matrix * blend_m;
            blend_m_rot.SetRot(blend_m);
         }
         TransformProcessW(dst, src, sj->num_verts_2, m, m_rot, sj->weights, blend_m, blend_m_rot);
         dst += sj->num_verts_2;
         src += sj->num_verts_2;
      }
   }
}

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x10055930
void I3D_singlemesh::m_AddFGroups(){
   OutputDebugString("void I3D_singlemesh::m_AddFGroups()\n");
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
      dtaRead(LoadImageHandle, &jd->num_free_verts, sizeof(jd->num_free_verts) + sizeof(jd->bbox));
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

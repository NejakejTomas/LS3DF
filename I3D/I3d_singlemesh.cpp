#include <memory.h>
#include <math.h>
#include "I3D\I3d_singlemesh.h"
#include "I3D\I3d_joint.h"
#include "I3D\I3d_mesh.h"
#include "I3D\Load.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"

//----------------------------

// LS3DF 0x10054240
I3D_singlemesh::I3D_singlemesh():
   num_joints(0),
   joints(NULL)
{
   visual_type = I3D_VISUAL_SINGLEMESH;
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
                              //LS3DF has no own code: folded with I3D_billboard::SetSpace (same code)
// LS3DF 0x10005e30
void I3D_singlemesh::SetSpace(bool){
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
   switch(smesh->visual_type){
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
      bound_volume_w = smesh->bound_volume_w;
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

// LS3DF 0x10054810
void I3D_singlemesh::UpdateBVolumeProc(){
   bound_vertex_change_count = vertex_change_count;
   if(!joints)
      if(!(vis_flags & VISF_MIRROR_COPY))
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
   bound_volume.bsphere.radius = (float)sqrt(half_size.x * half_size.x + half_size.y * half_size.y +
      half_size.z * half_size.z);
   DiscardHRBoundVol();
}

//----------------------------

                              //joints found by DBuild (CollectJoints)
static I3D_joint *found_joint_array[SMESH_MAX_JOINTS];   //hash-fitted name
static int num_coll_joint_array;   //hash-fitted name

                              //add the joints in the subtree of frm to found_joint_array (stop when it is full);
                              // LS3DF inlines the first level into DBuild, so it is defined before DBuild (its
                              // out-of-line copy still comes after DBuild; name is ours)
// LS3DF 0x10054d80
static inline void CollectJoints(I3D_frame *frm){
   for(I3D_frame *child = frm->GetFirstChild(); child; child = child->GetNextSibling()){
      if(child->GetType() == FRAME_JOINT){
         if(num_coll_joint_array >= SMESH_MAX_JOINTS)
            return;
         found_joint_array[num_coll_joint_array++] = (I3D_joint*)child;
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
   num_coll_joint_array = 0;
   CollectJoints(this);
   if(!num_coll_joint_array)
      return false;
   joints = new I3D_joint*[num_coll_joint_array];
   if(!joints){
      ReportError(I3DERR_OUTOFMEM, 3);
      return false;
   }
   num_joints = num_coll_joint_array;
                              //put each joint at its joint_index
   for(i = 0; i < num_joints; i++){
      I3D_joint **jnt = found_joint_array;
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

// LS3DF 0x10054f60
void I3D_singlemesh::UpdateLod(int lod_index){
                              //the places of the matrix declarations are a guess (todo): their constructors are
                              // inline calls, and LS3DF's inline decisions (push_back inlined in the 1st and
                              // 3rd m_Lock) need 2 of them before the locks and 1 between the 2nd and 3rd lock;
                              //LS3DF aligns the stack frame to 16 bytes (and esp, -16); only an aligned local
                              // gives that
   __declspec(align(16)) S_matrix m;
   S_matrix m_rot;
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
         for(int i = num_free_verts; i; i--, dst++, src++)
            *dst = *(POS_NORM*)src;
      }
   }
   if(vis_flags & VISF_MIRROR_COPY){
      ((I3D_singlemesh*)mirror_src)->UpdateLod(lod_index);
      return;
   }
   S_matrix blend_m;
   const S_smesh_joint *sj = joint_data->joints;
   I3D_joint **jnt = joints;
   POS_NORM *dst = (POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index, 0);
   LS3DVERTEX *src = (LS3DVERTEX*)mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
   S_matrix blend_m_rot;
   for(int i = num_joints; i; i--, jnt++, sj++){
      if(sj->num_verts_2 || sj->num_verts){
         m = sj->matrix * (*jnt)->GetMeshMatrix();
         m_rot.SetRot(m);
      }
      if(sj->num_verts){
         TransformProcess(dst, src, sj->num_verts, m, m_rot);
         src += sj->num_verts;
         dst += sj->num_verts;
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
         src += sj->num_verts_2;
         dst += sj->num_verts_2;
      }
   }
}

//----------------------------

// LS3DF 0x10055640
void I3D_singlemesh::UpdateVBPos0(void *dst, unsigned int dst_stride, int lod_index){
   I3D_singlemesh *smesh = this;
   while(smesh->vis_flags & VISF_MIRROR_COPY)
      smesh = (I3D_singlemesh*)smesh->mirror_src;
   if(!smesh->joints)
      smesh->DBuild();
   const SMeshLod *mesh_lod = (const SMeshLod*)smesh->lods[lod_index];
   if(!mesh_lod)
      return;
   const S_smesh_joints *joint_data = mesh_lod->joint_data;
   if(!joint_data)
      return;
   int num_free_verts = joint_data->num_free_verts;
   if(!num_free_verts)
      return;
   const I3D_mesh_level *mlevel = smesh->mesh->lods[lod_index];
   if(!mlevel)
      return;
                              //the vertices of no joint are at the end of the level
   int first = mlevel->num_vertices - num_free_verts;
   const I3D_vertex_mesh *src = (const I3D_vertex_mesh*)mlevel->vertices.vbuf->m_Lock(
      mlevel->vertices.base_index + first, 0);
   unsigned char *dst_vert = (unsigned char*)dst + first * dst_stride;
   for(int i = num_free_verts; i; i--, dst_vert += dst_stride, src++)
      *(S_vector*)dst_vert = src->pos;
}

//----------------------------

// LS3DF 0x100557c0
void I3D_singlemesh::UpdateVBPos(void *dst, unsigned int dst_stride, int lod_index){
   I3D_singlemesh *smesh = this;
   while(smesh->vis_flags & VISF_MIRROR_COPY)
      smesh = (I3D_singlemesh*)smesh->mirror_src;
   if(!smesh->joints)
      smesh->DBuild();
   const SMeshLod *mesh_lod = (const SMeshLod*)smesh->lods[lod_index];
   if(!mesh_lod)
      return;
   const S_smesh_joints *joint_data = mesh_lod->joint_data;
   if(!joint_data)
      return;
   const I3D_mesh_level *mlevel = smesh->mesh->lods[lod_index];
   if(!mlevel)
      return;
                              //all vertices but those of no joint
   int num_verts = mlevel->num_vertices - joint_data->num_free_verts;
   if(num_verts <= 0)
      return;
   const POS_NORM *src = (const POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index, 0);
   unsigned char *dst_vert = (unsigned char*)dst;
   for(int i = num_verts; i; i--, dst_vert += dst_stride, src++)
      *(S_vector*)dst_vert = src->pos;
}

//----------------------------

// LS3DF 0x10055930
void I3D_singlemesh::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in the sector of the source and draw
                              // them by this visual
      I3D_visual *src_vis = (I3D_visual*)mirror_src;
      for(I3D_frame *frm = src_vis->GetParent(); true; frm = frm->GetParent()){
         if(!frm){
            AddFGHlpStruct.sector = pCurrentScene->primary_sector;
            break;
         }
         if(frm->GetType() == FRAME_SECTOR){
            AddFGHlpStruct.sector = (I3D_sector*)frm;
            break;
         }
      }
      int first = AddFGHlpStruct.fgroups.count;
      src_vis->m_AddFGroups();
      for(int i = first; i < AddFGHlpStruct.fgroups.count; i++)
         AddFGHlpStruct.fgroups.data[i].vis = this;
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   S_vector dir = bound_volume_w.bsphere.pos - AddFGHlpStruct.cam_pos;
   float dist_2 = dir.Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   if(!mlevel->fgroups)
      return;
   unsigned int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
   lod *lp = lods[lod_index];
   if(!lp)
      return;
   if(lp->vertices_dirty){
      lp->vertices_dirty = false;
      ++vertex_change_count;
   }
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
   if(!lp->vertices.vb){
                              //the positions are copied later (UpdateVBPos0, UpdateVBPos)
      if(!lp->Create(((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1) | LODC_STATIC,
         mlevel->num_vertices, NULL, 0, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0,
         mesh->u_offset, mesh->v_offset)){
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      lp->light_change_count = -1;
      lp->lights_hash = -1;
      lp->frame_change_count = -1;
   }
                              //the last level of detail fades out at the end of its range
                              //original bug (probably): unlike I3D_object::m_AddFGroups the range of the level
                              // before is not halved (see docs/original-bugs.md)
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range;
      float scale = RSLodQuality * world_scale;
      float fade = 1.0f - (dist_2 / (scale * scale) - fade_start) / (mlevel->lod_range - fade_start);
      if(fade > 1.0f)
         fade = 1.0f;
      m_SetLastLodDistTransparency(fade);
   }else
      m_SetLastLodDistTransparency(1.0f);

   bool changed;
   if(lp->frame_change_count != change_count){
      changed = true;
      lp->frame_change_count = change_count;
   }else
      changed = false;
   unsigned int base_index = lp->vertices.base_index;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //locked when needed
   unsigned char *dst = NULL;
                              //(never true here: a mirrored copy returned above)
   if(vis_flags & VISF_MIRROR_COPY)
      vertex_change_count = ((I3D_singlemesh*)mirror_src)->vertex_change_count;
                              //skin the vertices again if the joints moved, copy the positions
   SMeshLod *mesh_lod = (SMeshLod*)lp;
   if(mesh_lod->vertex_change_count != vertex_change_count){
      UpdateLod(lod_index);
      lp->frame_change_count = change_count;
      changed = true;
   }
   if(changed){
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         UpdateVBPos0(dst, (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(LVERTEX2) :
            sizeof(LVERTEX), lod_index);
      }else{
         UpdateVBPos0(dst, (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(TLVERTEX2) :
            sizeof(TLVERTEX), lod_index);
      }
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         UpdateVBPos(dst, (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(LVERTEX2) :
            sizeof(LVERTEX), lod_index);
      }else{
         UpdateVBPos(dst, (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(TLVERTEX2) :
            sizeof(TLVERTEX), lod_index);
      }
   }
                              //skinned positions and normals
   if(!mesh_lod->vertices.vbuf)
      return;
   POS_NORM *skinned = (POS_NORM*)mesh_lod->vertices.vbuf->m_Lock(mesh_lod->vertices.base_index, 0);
                              //lighting
   if(changed || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
      lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
      LightingSetSector(AddFGHlpStruct.sector);
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, skinned, sizeof(POS_NORM),
               this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, skinned, sizeof(POS_NORM),
               this, GetInvGeoMatrix(), 1, changed, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, skinned,
               sizeof(POS_NORM), this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, skinned,
               sizeof(POS_NORM), this, GetInvGeoMatrix(), 1, changed, lp);
      }
   }
   if(lp->alpha_dirty){
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            TransparencyProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, this, lp);
         else
            TransparencyProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, this, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            TransparencyProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, this, lp);
         else
            TransparencyProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, this, lp);
      }
   }
   if(renderCameraChanged || last_render != RenderNumberMinus1 || changed){
                              //env map UVs
      if(mlevel->level_flags & MLF_ENV_TEXTURE){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
            EnvProcess(dst + offsetof(LVERTEX2, u2), sizeof(LVERTEX2), skinned, sizeof(POS_NORM), num_verts,
               AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
               mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
         }else{
            EnvProcess(dst + offsetof(TLVERTEX2, u2), sizeof(TLVERTEX2), skinned, sizeof(POS_NORM), num_verts,
               AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
               mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
         }
      }
                              //software T&L: transform the skinned vertices
      if(!(m_HardwareCaps & HWCAPS_HW_TRANSFORM)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, mesh_lod->vertices.vb, mesh_lod->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mesh_lod->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_ON);
            m_pD3DDevice8->ProcessVertices(mesh_lod->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, mesh_lod->vertices.vb, mesh_lod->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mesh_lod->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_OFF);
            m_pD3DDevice8->ProcessVertices(mesh_lod->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }
                              //vertex fog when the device has no table fog
         if(!(m_HardwareCaps & HWCAPS_TABLE_FOG)){
            if(!dst)
               dst = lp->vertices.vbuf->m_Lock(base_index, 0);
            if(mlevel->level_flags & MLF_ENV_TEXTURE)
               FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
                  sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & HWCAPS_SINGLEPASS));
            else
               FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
                  sizeof(TLVERTEX), num_verts, AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & HWCAPS_SINGLEPASS));
         }
      }
   }
                              //add the face groups to the render list
   RENDER_FG_HELP_STRUCT rfg;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.vis = this;
   rfg.sector = AddFGHlpStruct.sector;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.fgroup = fg;
      I3D_material *mat = fg->GetMaterial();
      if(mat && (mat->GetMatFlags() & MATF_TEXTURE))
         rfg.texture = mat->GetTexture();
      else
         rfg.texture = NULL;
      if(mat && (mat->GetMatFlags() & MATF_ENV_TEXTURE))
         rfg.env_texture = mat->GetEnvTexture();
      else
         rfg.env_texture = NULL;
                              //opaque groups are sorted by texture, transparent ones by depth
      if(!mat || (!rfg.texture && mat->alpha * lod_fade * transparency >= 1.0f)){
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else
      if(!(mat->GetMatFlags() & (MATF_TXT_ALPHA | MATF_80000000)) && !(mat->GetAlpha() * lod_fade * transparency < 1.0f)){
         if(mat->mat_flags & MATF_CKEY)
            rfg.sort_key = ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff) | 0x40000000;
         else
            rfg.sort_key = (rfg.texture ? rfg.texture->uid : 0) & 0x7fff;
         ++AddFGHlpStruct.num_opaque;
      }else{
         rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
         ++AddFGHlpStruct.num_alpha;
      }
      AddFGHlpStruct.fgroups.push_back(rfg);
   }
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
                              //inlined in LS3DF (/Ob2), the linker drops this copy; its place puts the scalar
                              // deleting destructor (vtable) before ~SMeshLod as in LS3DF
SMeshLod::SMeshLod(){
   joint_data = NULL;
   vertices.Clear();
   vertex_change_count = -2000;
}

//----------------------------

// LS3DF 0x10056af0
SMeshLod::~SMeshLod(){
   if(joint_data)
      joint_data->Release();
   cVBMan.m_Free(vertices);
}

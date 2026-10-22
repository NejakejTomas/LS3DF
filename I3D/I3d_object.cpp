#include <memory.h>
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_driver.h"
#include "I3D\Load.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"

//----------------------------

// LS3DF 0x100367b0
I3D_object::I3D_object(){
   vis_flags |= VISF_0800;
   mesh = NULL;
   unknown_20c = 0;
   lightness = 1.0f;
   transparency = 1.0f;
   lod_fade = 1.0f;
   unknown_1d4 = I3D_VISUAL_OBJECT;
   memset(lods, 0, sizeof(lods));
}

//----------------------------

// LS3DF 0x10036840
I3D_object::~I3D_object(){
   DeleteLods();
   if(mesh)
      mesh->Release();
}

//----------------------------

// LS3DF 0x100368e0
void I3D_object::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   if(new_mesh == mesh){
      if(!new_mesh)
         return;
   }else{
      if(!keep_lods)
         DeleteLods();
      else
      if(!new_mesh || !new_mesh->IsCompatible(mesh))
         DeleteLods();
      if(mesh)
         mesh->Release();
      mesh = new_mesh;
      if(!new_mesh){
         bound_volume.bbox.Invalidate();
         bound_volume.bsphere.pos = S_vector(0, 0, 0);
         bound_volume.bsphere.radius = 0;
         return;
      }
      ++new_mesh->ref;
   }
   if(!(vis_flags&VISF_0040))
      bound_volume = (const I3D_bvolume&)new_mesh->bbox;
}

//----------------------------

// LS3DF 0x10036a20
void I3D_object::UpdateVertices(){
   for(int i = 0; i < I3D_OBJECT_NUM_LODS; i++){
      if(lods[i])
         lods[i]->vertices_dirty = true;
   }
}

//----------------------------

// LS3DF 0x10036a50
void I3D_object::UpdateVertices(int lod_index){
   if(lods[lod_index])
      lods[lod_index]->vertices_dirty = true;
}

//----------------------------

// LS3DF 0x10036a70
LS3D_RESULT I3D_object::DetachMesh(){
                              //a shared mesh gets its own copy
   if(!mesh || mesh->ref < 2)
      return I3D_OK;
   I3D_mesh_object *new_mesh = pI3DDriver->CreateMesh();
   if(!new_mesh){
      dbgPrintf("!! Out of memory  I3D_object::DetachMesh()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   LS3D_RESULT ir = new_mesh->Duplicate(mesh);
   if(I3D_FAIL(ir)){
      new_mesh->Release();
      dbgPrintf("!! Can't duplicate mesh  I3D_object::DetachMesh()");
      return ir;
   }
   mesh->Release();
   mesh = new_mesh;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10036b10
LS3D_RESULT I3D_object::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   I3D_object *obj = (I3D_object*)src;
   if(obj->type != FRAME_VISUAL){
      if(obj->type == FRAME_EMITOR){
         SetMesh(((I3D_emitor*)src)->mesh, true);
         vis_flags |= VISF_0800;
      }
      return I3D_OK;
   }
                              //these visuals have the I3D_object part
   switch(obj->unknown_1d4){
   case I3D_VISUAL_PART_BASE:
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_PART_ELEMENT:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      break;
   default:
      return I3DERR_GENERIC;
   }
   SetMesh(obj->mesh, false);
   lightness = obj->lightness;
   transparency = obj->transparency;
   lod_fade = obj->lod_fade;
   vis_flags = obj->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = obj->bound_volume;
   if(obj->vis_flags & VISF_0040){
      if(!(obj->vis_flags & VISF_40000))
         obj->UpdateWBoundProc();
      unknown_184 = obj->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
   vis_flags |= VISF_0800;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10036c70
lod::lod():
   light_change_count(-1),
   frame_change_count(-1),
   unknown_0c(-1)
{
   vertices.Clear();
   vertices_dirty = false;
   alpha_dirty = false;
   alpha = 0xff;
   u_offset = 0;
   v_offset = 0;
   env_u_offset = 0;
   env_v_offset = 0;
}

//----------------------------

// LS3DF 0x10036d00
void lod::UpdateUV(unsigned int flags, unsigned int num_verts, unsigned char *uv, unsigned int uv_stride,
   float new_u_offset, float new_v_offset){
   u_offset = new_u_offset;
   v_offset = new_v_offset;
   unsigned int mode = flags & 3;
   if(m_HardwareCaps & 1){
      switch(mode){
      case LODC_UV1:
         {
            LVERTEX *v = (LVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               for(; num_verts; num_verts--, uv += uv_stride, v++){
                  v->u = new_u_offset + ((float*)uv)[0];
                  v->v = new_v_offset + ((float*)uv)[1];
               }
            }
         }
         break;
      case LODC_UV2:
         {
            LVERTEX2 *v = (LVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               for(; num_verts; num_verts--, uv += uv_stride, v++){
                  v->u = new_u_offset + ((float*)uv)[0];
                  v->v = new_v_offset + ((float*)uv)[1];
               }
            }
         }
         break;
      }
   }else{
      switch(mode){
      case LODC_UV1:
         {
            TLVERTEX *v = (TLVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               for(; num_verts; num_verts--, uv += uv_stride, v++){
                  v->u = new_u_offset + ((float*)uv)[0];
                  v->v = new_v_offset + ((float*)uv)[1];
               }
            }
         }
         break;
      case LODC_UV2:
         {
            TLVERTEX2 *v = (TLVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               for(; num_verts; num_verts--, uv += uv_stride, v++){
                  v->u = new_u_offset + ((float*)uv)[0];
                  v->v = new_v_offset + ((float*)uv)[1];
               }
            }
         }
         break;
      }
   }
}

//----------------------------

// LS3DF 0x10037030
bool lod::Create(unsigned int flags, unsigned int num_verts, unsigned char *pos, unsigned int pos_stride,
   unsigned char *uv, unsigned int uv_stride, unsigned char *uv2, unsigned int uv2_stride, float new_u_offset,
   float new_v_offset){
   u_offset = new_u_offset;
   v_offset = new_v_offset;
   unsigned int fvf = 0;
   unsigned int mode = flags & LODC_UV_MASK;
   unsigned int i;
   if(m_HardwareCaps & 1){
                              //hardware T&L: LVERTEX, LVERTEX2
      if(!vertices.vb){
                              //stride and format stay not set for other modes (as in LS3DF)
         unsigned int stride;
         VERTEX_FORMAT vf;
         switch(mode){
         case LODC_UV1:
            fvf = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
            stride = sizeof(LVERTEX);
            vf = VF_LVERTEX;
            break;
         case LODC_UV2:
         case LODC_UV2_B:
            fvf = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX2;
            stride = sizeof(LVERTEX2);
            vf = VF_LVERTEX2;
            break;
         }
         unsigned int usage = D3DUSAGE_WRITEONLY;
         if(!(flags & LODC_STATIC))
            usage |= D3DUSAGE_DYNAMIC;
         if(flags & LODC_SOFTWARE)
            usage |= D3DUSAGE_SOFTWAREPROCESSING;
         if(!cVBMan.m_Alloc(fvf, usage, stride, num_verts, vertices, vf, false)){
            dbgPrintf("!! Out of memory  lod::Create()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return false;
         }
      }
      switch(mode){
      case LODC_UV1:
         {
            LVERTEX *v = (LVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(flags & LODC_COPY_POS){
               LVERTEX *vp = v;
               for(i = num_verts; i; i--, pos += pos_stride, vp++){
                  vp->x = ((float*)pos)[0];
                  vp->y = ((float*)pos)[1];
                  vp->z = ((float*)pos)[2];
               }
            }
            if(uv){
               for(i = num_verts; i; i--, uv += uv_stride, v++){
                  v->u = new_u_offset + ((float*)uv)[0];
                  v->v = new_v_offset + ((float*)uv)[1];
               }
            }
         }
         break;
      case LODC_UV2:
         {
            LVERTEX2 *v = (LVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(flags & LODC_COPY_POS){
               LVERTEX2 *vp = v;
               for(i = num_verts; i; i--, pos += pos_stride, vp++){
                  vp->x = ((float*)pos)[0];
                  vp->y = ((float*)pos)[1];
                  vp->z = ((float*)pos)[2];
               }
            }
            if(uv){
               LVERTEX2 *vp = v;
               for(i = num_verts; i; i--, uv += uv_stride, vp++){
                  vp->u = new_u_offset + ((float*)uv)[0];
                  vp->v = new_v_offset + ((float*)uv)[1];
               }
            }
            if(uv2){
               for(i = num_verts; i; i--, uv2 += uv2_stride, v++){
                  v->u2 = ((float*)uv2)[0];
                  v->v2 = ((float*)uv2)[1];
               }
            }
         }
         break;
      case LODC_UV2_B:
         {
            LVERTEX2 *v = (LVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(flags & LODC_COPY_POS){
               LVERTEX2 *vp = v;
               for(i = num_verts; i; i--, pos += pos_stride, vp++){
                  vp->x = ((float*)pos)[0];
                  vp->y = ((float*)pos)[1];
                  vp->z = ((float*)pos)[2];
               }
            }
            if(uv){
               LVERTEX2 *vp = v;
               for(i = num_verts; i; i--, uv += uv_stride, vp++){
                  vp->u = new_u_offset + ((float*)uv)[0];
                  vp->v = new_v_offset + ((float*)uv)[1];
               }
            }
            if(uv2){
               for(i = num_verts; i; i--, uv2 += uv2_stride, v++){
                  v->u2 = ((float*)uv2)[0];
                  v->v2 = ((float*)uv2)[1];
               }
            }
         }
         break;
      }
   }else{
                              //software T&L: TLVERTEX, TLVERTEX2 (positions made by ProcessVertices)
      if(!vertices.vb){
         unsigned int stride;
         VERTEX_FORMAT vf;
         switch(mode){
         case LODC_UV1:
            fvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1;
            stride = sizeof(TLVERTEX);
            vf = VF_TLVERTEX;
            break;
         case LODC_UV2:
            fvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX2;
            stride = sizeof(TLVERTEX2);
            vf = VF_TLVERTEX2;
            break;
         }
         unsigned int usage = D3DUSAGE_WRITEONLY | D3DUSAGE_SOFTWAREPROCESSING;
         if(!(flags & LODC_STATIC))
            usage |= D3DUSAGE_DYNAMIC;
         if(!cVBMan.m_Alloc(fvf, usage, stride, num_verts, vertices, vf, false)){
            dbgPrintf("!! Out of memory  lod::Create()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return false;
         }
      }
      switch(mode){
      case LODC_UV1:
         {
            TLVERTEX *v = (TLVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               TLVERTEX *vp = v;
               for(i = num_verts; i; i--, uv += uv_stride, vp++){
                  vp->u = new_u_offset + ((float*)uv)[0];
                  vp->v = new_v_offset + ((float*)uv)[1];
               }
            }
                              //the specular alpha is the fog (FogProcess)
            for(i = num_verts; i; i--, v++)
               v->specular = 0;
         }
         break;
      case LODC_UV2:
         {
            TLVERTEX2 *v = (TLVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
            if(uv){
               TLVERTEX2 *vp = v;
               for(i = num_verts; i; i--, uv += uv_stride, vp++){
                  vp->u = new_u_offset + ((float*)uv)[0];
                  vp->v = new_v_offset + ((float*)uv)[1];
               }
            }
            if(uv2){
               TLVERTEX2 *vp = v;
               for(i = num_verts; i; i--, uv2 += uv2_stride, vp++){
                  vp->u2 = ((float*)uv2)[0];
                  vp->v2 = ((float*)uv2)[1];
               }
            }
            for(i = num_verts; i; i--, v++)
               v->specular = 0;
         }
         break;
      }
   }
   vertices_dirty = false;
   return true;
}

//----------------------------

// LS3DF 0x10037d50
void I3D_object::SetLightness(float new_lightness){
   if(!mesh)
      return;
   if(IsAbsMrgZero(lightness - new_lightness))
      return;
   lightness = new_lightness;
                              //the levels of detail must be lit again
   for(int i = mesh->num_lods; i--; ){
      if(lods[i]){
         lods[i]->light_change_count = -1;
         lods[i]->unknown_0c = -1;
      }
   }
}

//----------------------------

// LS3DF 0x10037dd0
void I3D_object::SetTransparency(float new_transparency){
   if(!mesh)
      return;
                              //no visible change
   if(FloatToInt(transparency * 255.0f) == FloatToInt(new_transparency * 255.0f)){
      transparency = new_transparency;
      return;
   }
   transparency = new_transparency;
   for(int i = mesh->num_lods; i--; ){
      if(lods[i])
         lods[i]->alpha_dirty = true;
   }
}

//----------------------------

// LS3DF 0x10037e60
void I3D_object::ResetLodLighting(){
   if(!mesh)
      return;
   for(int i = mesh->num_lods; i--; ){
      if(lods[i]){
         lods[i]->light_change_count = -1;
         lods[i]->unknown_0c = -1;
      }
   }
}

//----------------------------

inline void I3D_object::m_SetLastLodDistTransparency(float fade){
   if(!mesh)
      return;
   if(FloatToInt(lod_fade * 255.0f) == FloatToInt(fade * 255.0f)){
      lod_fade = fade;
      return;
   }
   lod_fade = fade;
   for(int i = mesh->num_lods; i--; ){
      if(lods[i])
         lods[i]->alpha_dirty = true;
   }
}

//----------------------------

//not 100%: other inline decisions (LS3DF inlines the lod constructor, as with /Ob2, and calls
// C_list::push_back out of line in the first 4 C_VBuffer::m_Lock; we inline it in all 6) and other register
// use (we need ebp); the calls and their order are the same
// LS3DF 0x10038020
void I3D_object::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in the sector of the source and draw
                              // them by this visual
      I3D_visual *src_vis = (I3D_visual*)unknown_08;
      for(I3D_frame *frm = src_vis->parent; ; frm = frm->parent){
         if(!frm){
            AddFGHlpStruct.sector = pCurrentScene->primary_sector;
            break;
         }
         if(frm->type == FRAME_SECTOR){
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
   float dist_2 = (unknown_184.bsphere.pos - AddFGHlpStruct.cam_pos).Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   if(!mlevel->fgroups)
      return;
   unsigned int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
                              //make the vertices of the level of detail
   lod *lp = lods[lod_index];
   bool created = false;
   if(!lp || lp->vertices_dirty || !lp->vertices.vb){
      if(!lp){
         lp = new lod;
         if(!lp){
            dbgPrintf("!! Out of memory    renderObject()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      if(!lp->Create(((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1) | LODC_COPY_POS | LODC_STATIC,
         mlevel->num_vertices, src, sizeof(I3D_vertex_mesh), src + offsetof(I3D_vertex_mesh, u),
         sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset)){
         dbgPrintf("!! Out of memory    renderObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      lods[lod_index] = lp;
      lp->light_change_count = -1;
      lp->unknown_0c = -1;
      created = true;
      if(vis_flags & VISF_0010)
         vis_flags |= VISF_LOD_UV_CHANGED;
   }
                              //the last level of detail fades out in the second half of its range
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range * .5f;
      float scale = RSLodQuality * unknown_114;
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
   if(vis_flags & VISF_LOD_UV_CHANGED){
      vis_flags &= ~VISF_LOD_UV_CHANGED;
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
                              //first UV set from the level whose material is used
      const unsigned char *uv;
      unsigned int uv_stride;
      if(unknown_20c){
                              //a level without vertices keeps only its UVs there (see ~I3D_mesh_level)
         uv = (const unsigned char*)mesh->lods[unknown_20c]->vertices.vbuf;
         uv_stride = sizeof(I3D_text_coor);
      }else{
         uv = src + offsetof(I3D_vertex_mesh, u);
         uv_stride = sizeof(I3D_vertex_mesh);
      }
      unsigned int i;
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE){
            LVERTEX2 *v = (LVERTEX2*)dst;
            for(i = num_verts; i; i--, uv += uv_stride, v++){
               v->u = ((float*)uv)[0];
               v->v = ((float*)uv)[1];
            }
         }else{
            LVERTEX *v = (LVERTEX*)dst;
            for(i = num_verts; i; i--, uv += uv_stride, v++){
               v->u = ((float*)uv)[0];
               v->v = ((float*)uv)[1];
            }
         }
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE){
            TLVERTEX2 *v = (TLVERTEX2*)dst;
            for(i = num_verts; i; i--, uv += uv_stride, v++){
               v->u = ((float*)uv)[0];
               v->v = ((float*)uv)[1];
            }
         }else{
            TLVERTEX *v = (TLVERTEX*)dst;
            for(i = num_verts; i; i--, uv += uv_stride, v++){
               v->u = ((float*)uv)[0];
               v->v = ((float*)uv)[1];
            }
         }
      }
   }
                              //UV animation of the mesh
   if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
      lp->UpdateUV((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1, mlevel->num_vertices,
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), mesh->u_offset, mesh->v_offset);
   }
                              //lighting
   if(changed || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
      lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
      LightingSetSector(AddFGHlpStruct.sector);
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, src, sizeof(I3D_vertex_mesh),
               this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, src, sizeof(I3D_vertex_mesh),
               this, GetInvGeoMatrix(), 1, changed, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, src,
               sizeof(I3D_vertex_mesh), this, GetInvGeoMatrix(), 1, changed, lp);
         else
            LightingProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, src,
               sizeof(I3D_vertex_mesh), this, GetInvGeoMatrix(), 1, changed, lp);
      }
   }
   if(lp->alpha_dirty){
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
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
                              //env map UVs
   if((mlevel->level_flags & MLF_ENV_TEXTURE) && ((mlevel->level_flags & MLF_ENV_MODE_MASK) < 2 || created) &&
      (last_render != RenderNumberMinus1 || changed || renderCameraChanged ||
      !IsAbsMrgZero(mesh->env_u_offset - lp->env_u_offset) || !IsAbsMrgZero(mesh->env_v_offset - lp->env_v_offset))){
      lp->env_u_offset = mesh->env_u_offset;
      lp->env_v_offset = mesh->env_v_offset;
      if(!dst)
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      if(m_HardwareCaps & 1){
         EnvProcess(dst + offsetof(LVERTEX2, u2), sizeof(LVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
            AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
            mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
      }else{
         EnvProcess(dst + offsetof(TLVERTEX2, u2), sizeof(TLVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
            AddFGHlpStruct.cam_pos, GetMatrix(), mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
            mlevel->level_flags & MLF_ENV_MODE_MASK, NULL);
      }
   }
                              //software T&L: transform the vertices
   if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
      if(frm_flags & FRMF_CLIP){
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)1);
      }else{
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)0);
      }
      m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
                              //vertex fog when the device has no table fog
      if(!(m_HardwareCaps & 4)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
            (mlevel->level_flags & MLF_ENV_TEXTURE) ? sizeof(TLVERTEX2) : sizeof(TLVERTEX), num_verts,
            AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & 0x80));
      }
   }
                              //add the face groups to the render list
   RENDER_FG_HELP_STRUCT rfg;
   rfg.sector = AddFGHlpStruct.sector;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.vis = this;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.fgroup = fg;
      I3D_material *mat = fg->material;
                              //with VISF_0010 the textures of the level chosen by GetObjectLOD
      if(mat && (mat->mat_flags & MATF_TEXTURE)){
         if(vis_flags & VISF_0010)
            rfg.texture = mesh->lods[unknown_20c]->fgroups->material->GetTexture();
         else
            rfg.texture = mat->GetTexture();
      }else
         rfg.texture = NULL;
      if(mat && (mat->mat_flags & MATF_ENV_TEXTURE)){
         if(vis_flags & VISF_0010)
            rfg.env_texture = mesh->lods[unknown_20c]->fgroups->material->GetEnvTexture();
         else
            rfg.env_texture = mat->GetEnvTexture();
      }else
         rfg.env_texture = NULL;
                              //opaque groups are sorted by texture, transparent ones by depth
      if(!mat || (!rfg.texture && mat->alpha * lod_fade * transparency >= 1.0f)){
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else
      if(!(mat->mat_flags & (MATF_TXT_ALPHA | MATF_80000000)) && mat->alpha * lod_fade * transparency >= 1.0f){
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

                              //mock: draws nothing
// LS3DF mock 0x10039280
void I3D_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
}

//----------------------------

// LS3DF 0x1003a400
void I3D_object::LoadImage(){
   I3D_frame::LoadImage();
   I3D_mesh_object *mo = LoadMeshImage();
   SetMesh(mo, false);
   if(mo)
      mo->Release();
}

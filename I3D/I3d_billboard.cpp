#include "IGraph\IGraph_i.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"
#include <assert.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern LS3D_RESULT ImageErrFlg;
extern const char *ImageFileName;
extern int LoadMaterialu;     //number of loaded materials
extern I3D_material *LoadMaterialy[];  //loaded materials; material IDs start at 1

                              //bounding box of a loaded lens flare (half size) and its sphere radius
#define LENSFLARE_BOX_SIZE    .05f
#define LENSFLARE_SPHERE_RADIUS .01f

//----------------------------

// LS3DF 0x10005db0
I3D_billboard::I3D_billboard():
   bbrd_mode(0),
   env_frame(NULL)
{
   visual_type = I3D_VISUAL_BILLBOARD;
   rot_axis = 2;
}

//----------------------------

// LS3DF 0x10005e10
I3D_billboard::~I3D_billboard(){
}

//----------------------------

                              //the same empty function is SetSpace of I3D_lensflare, I3D_morph and
                              // I3D_singlemesh (folded by the linker)
// LS3DF 0x10005e30
void I3D_billboard::SetSpace(bool){
}

//----------------------------

// LS3DF 0x10005e40
void I3D_billboard::UpdateBoundProc(){
   vis_flags |= VISF_20000;
   const I3D_mesh_object *mo = mesh;
   if(mo && mo->bbox.IsValid()){
                              //smallest and largest coordinate of the box
      float min_coord = mo->bbox.min.x;
      const float *coord = &mo->bbox.min.y;
      for(int i = 2; i; i--, coord++){
         if(min_coord > *coord)
            min_coord = *coord;
      }
      float max_coord = mo->bbox.max.x;
      coord = &mo->bbox.max.y;
      for(i = 2; i; i--, coord++){
         if(max_coord < *coord)
            max_coord = *coord;
      }
      bound_volume.bbox.min = S_vector(min_coord, min_coord, min_coord);
      bound_volume.bbox.max = S_vector(max_coord, max_coord, max_coord);
      bound_volume.bsphere = mo->bsphere;
   }else
                              //the mesh's box and sphere follow each other
      bound_volume = *(const I3D_bvolume*)&mo->bbox;
}

//----------------------------

// LS3DF 0x10005f40
void I3D_billboard::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lods){
   I3D_object::SetMesh(new_mesh, keep_lods);
   UpdateBoundProc();
}

//----------------------------

// LS3DF 0x10005f60
LS3D_RESULT I3D_billboard::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
                              //a visual has the same members up to the object part
   I3D_billboard *vis = (I3D_billboard*)src;
   if(vis->type != FRAME_VISUAL){
      if(vis->type == FRAME_EMITOR)
         SetMesh(((I3D_emitor*)src)->mesh, true);
      return I3D_OK;
   }
   vis_flags = vis->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = vis->bound_volume;
   if(vis->vis_flags & VISF_0040){
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      unknown_184 = vis->unknown_184;
   }else
      vis_flags &= ~VISF_40000;

   switch(vis->visual_type){
   case I3D_VISUAL_BILLBOARD:
      rot_axis = vis->rot_axis;
      bbrd_mode = vis->bbrd_mode;
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      break;
   default:
      return I3DERR_GENERIC;
   }
   SetMesh(vis->mesh, false);
   return I3D_OK;
}

//----------------------------
                              //normalize (a, b); too short: a becomes 1 or -1 by its sign, or b if a is 0
inline void Normalize2(float &a, float &b){
   float sq = a * a + b * b;
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
   if(sq < MRG_ZERO){
      if(a != 0.0f)
         a = (a < 0.0f) ? -1.0f : 1.0f;
      else
         b = (b < 0.0f) ? -1.0f : 1.0f;
      return;
   }
   float inv_mag = 1.0f / (float)sqrt(sq);
   a = a * inv_mag;
   b = inv_mag * b;
}

                              //normalize (v.x, v.z) (v.y not changed); too short: as S_vector::Normalize
inline void NormalizeXZ(S_vector &v){
   float sq = v.z * v.z + v.x * v.x;
   if(fabs(sq - 1.0f) < MRG_ZERO)
      return;
   if(sq < MRG_ZERO){
      if(v.x != 0.0f)
         v.x = (v.x < 0.0f) ? -1.0f : 1.0f;
      else
      if(v.z != 0.0f)
         v.z = (v.z < 0.0f) ? -1.0f : 1.0f;
      return;
   }
   float inv_mag = 1.0f / (float)sqrt(sq);
   v.x = v.x * inv_mag;
   v.z = inv_mag * v.z;
}

                              //__asm: LS3DF copies the rows taken over from the geometry matrix with hand-written
                              // rep movsd blocks (pushf, cld, ..., popf)
                              //copy row 3 (position) of m to mat
#define COPY_ROW_3(mat, m) __asm{\
   __asm pushf\
   __asm cld\
   __asm mov esi, m\
   __asm add esi, 48\
   __asm mov edi, mat\
   __asm add edi, 48\
   __asm mov ecx, 4\
   __asm rep movsd\
   __asm popf\
}

                              //not 100%: LS3D and LS3DF have an ebp frame and keep this in [ebp-4] (no ebx);
                              // our build has no frame and keeps this in ebp. What gives the frame is not known:
                              // an asm label without a jump does nothing, a jump has bytes LS3DF doesn't have
                              // (docs/codegen.md, "Open problems")
// LS3DF 0x10006090
void I3D_billboard::ProductBillMatrix(S_vector &pos, S_matrix *mat){
   switch(bbrd_mode){
   case BBRD_MODE_EYE:
      switch(rot_axis){
      case 2:
         {
            S_vector loc = pos * GetInvGeoMatrix();
            S_vector dir = loc;
            NormalizeXZ(dir);
            S_vector elev;
            elev.x = (float)sqrt(loc.z * loc.z + loc.x * loc.x);
            elev.y = loc.y;
            Normalize2(elev.x, elev.y);
            const S_matrix &m = GetGeoMatrix();
            mat->m[0][0] = dir.x * m.m[2][0] - dir.z * m.m[0][0];
            mat->m[0][1] = dir.x * m.m[2][1] - dir.z * m.m[0][1];
            mat->m[0][2] = dir.x * m.m[2][2] - dir.z * m.m[0][2];
            mat->m[0][3] = dir.x * m.m[2][3] - dir.z * m.m[0][3];
            mat->m[1][0] = elev.x * m.m[1][0] - (dir.x * m.m[0][0] + dir.z * m.m[2][0]) * elev.y;
            mat->m[1][1] = elev.x * m.m[1][1] - (dir.z * m.m[2][1] + dir.x * m.m[0][1]) * elev.y;
            mat->m[1][2] = elev.x * m.m[1][2] - (dir.z * m.m[2][2] + dir.x * m.m[0][2]) * elev.y;
            mat->m[1][3] = elev.x * m.m[1][3] - (dir.z * m.m[2][3] + dir.x * m.m[0][3]) * elev.y;
            mat->m[2][0] = -(elev.y * m.m[1][0]) - (dir.x * m.m[0][0] + dir.z * m.m[2][0]) * elev.x;
            mat->m[2][1] = -(elev.y * m.m[1][1]) - (dir.z * m.m[2][1] + dir.x * m.m[0][1]) * elev.x;
            mat->m[2][2] = -(elev.y * m.m[1][2]) - (dir.z * m.m[2][2] + dir.x * m.m[0][2]) * elev.x;
            mat->m[2][3] = -(elev.y * m.m[1][3]) - (dir.z * m.m[2][3] + dir.x * m.m[0][3]) * elev.x;
            COPY_ROW_3(mat, m);
         }
         break;
      case 1:
         {
            S_vector loc = pos * GetInvGeoMatrix();
            S_vector elev((float)sqrt(loc.z * loc.z + loc.x * loc.x), loc.y, 0.0f);
            Normalize2(elev.x, elev.y);
            S_vector dir = loc;
            NormalizeXZ(dir);
            const S_matrix &m = GetGeoMatrix();
            mat->m[0][0] = (dir.z * m.m[2][0] + dir.x * m.m[0][0]) * elev.y - elev.x * m.m[1][0];
            mat->m[0][1] = (dir.x * m.m[0][1] + dir.z * m.m[2][1]) * elev.y - elev.x * m.m[1][1];
            mat->m[0][2] = (dir.x * m.m[0][2] + dir.z * m.m[2][2]) * elev.y - elev.x * m.m[1][2];
            mat->m[0][3] = (dir.x * m.m[0][3] + dir.z * m.m[2][3]) * elev.y - elev.x * m.m[1][3];
            mat->m[1][0] = elev.y * m.m[1][0] + (dir.z * m.m[2][0] + dir.x * m.m[0][0]) * elev.x;
            mat->m[1][1] = elev.y * m.m[1][1] + (dir.x * m.m[0][1] + dir.z * m.m[2][1]) * elev.x;
            mat->m[1][2] = elev.y * m.m[1][2] + (dir.x * m.m[0][2] + dir.z * m.m[2][2]) * elev.x;
            mat->m[1][3] = elev.y * m.m[1][3] + (dir.x * m.m[0][3] + dir.z * m.m[2][3]) * elev.x;
            mat->m[2][0] = dir.x * m.m[2][0] - dir.z * m.m[0][0];
            mat->m[2][1] = dir.x * m.m[2][1] - dir.z * m.m[0][1];
            mat->m[2][2] = dir.x * m.m[2][2] - dir.z * m.m[0][2];
            mat->m[2][3] = dir.x * m.m[2][3] - dir.z * m.m[0][3];
            COPY_ROW_3(mat, m);
         }
         break;
      case 0:
         {
            S_vector loc = pos * GetInvGeoMatrix();
            S_vector dir = loc;
            NormalizeXZ(dir);
            S_vector elev;
            elev.x = (float)sqrt(loc.z * loc.z + loc.x * loc.x);
            elev.y = loc.y;
            Normalize2(elev.x, elev.y);
            const S_matrix &m = GetGeoMatrix();
            mat->m[0][0] = elev.y * m.m[1][0] + (dir.x * m.m[0][0] + dir.z * m.m[2][0]) * elev.x;
            mat->m[0][1] = elev.y * m.m[1][1] + (dir.x * m.m[0][1] + dir.z * m.m[2][1]) * elev.x;
            mat->m[0][2] = elev.y * m.m[1][2] + (dir.x * m.m[0][2] + dir.z * m.m[2][2]) * elev.x;
            mat->m[0][3] = elev.y * m.m[1][3] + (dir.x * m.m[0][3] + dir.z * m.m[2][3]) * elev.x;
            mat->m[1][0] = elev.x * m.m[1][0] - (dir.x * m.m[0][0] + dir.z * m.m[2][0]) * elev.y;
            mat->m[1][1] = elev.x * m.m[1][1] - (dir.x * m.m[0][1] + dir.z * m.m[2][1]) * elev.y;
            mat->m[1][2] = elev.x * m.m[1][2] - (dir.x * m.m[0][2] + dir.z * m.m[2][2]) * elev.y;
            mat->m[1][3] = elev.x * m.m[1][3] - (dir.x * m.m[0][3] + dir.z * m.m[2][3]) * elev.y;
            mat->m[2][0] = dir.x * m.m[2][0] - dir.z * m.m[0][0];
            mat->m[2][1] = dir.x * m.m[2][1] - dir.z * m.m[0][1];
            mat->m[2][2] = dir.x * m.m[2][2] - dir.z * m.m[0][2];
            mat->m[2][3] = dir.x * m.m[2][3] - dir.z * m.m[0][3];
            COPY_ROW_3(mat, m);
         }
         break;
      }
      break;
   case BBRD_MODE_AXIS:
      switch(rot_axis){
      case 0:
         {
            const S_matrix &m_inv = GetInvGeoMatrix();
            S_vector elev;
            elev.y = m_inv.m[2][1] * pos.z + m_inv.m[1][1] * pos.y + m_inv.m[0][1] * pos.x + m_inv.m[3][1];
            elev.z = m_inv.m[2][2] * pos.z + m_inv.m[1][2] * pos.y + m_inv.m[0][2] * pos.x + m_inv.m[3][2];
            Normalize2(elev.z, elev.y);
            const S_matrix &m = GetGeoMatrix();
                              //rows 0 and 3
            __asm{
               pushf
               cld
               mov esi, m
               mov edi, mat
               mov ecx, 4
               rep movsd
               add esi, 32
               add edi, 32
               mov ecx, 4
               rep movsd
               popf
            }
            mat->m[1][0] = elev.y * m.m[2][0] - elev.z * m.m[1][0];
            mat->m[1][1] = elev.y * m.m[2][1] - elev.z * m.m[1][1];
            mat->m[1][2] = elev.y * m.m[2][2] - elev.z * m.m[1][2];
            mat->m[1][3] = elev.y * m.m[2][3] - elev.z * m.m[1][3];
            mat->m[2][0] = -(elev.y * m.m[1][0]) - elev.z * m.m[2][0];
            mat->m[2][1] = -(elev.y * m.m[1][1]) - elev.z * m.m[2][1];
            mat->m[2][2] = -(elev.y * m.m[1][2]) - elev.z * m.m[2][2];
            mat->m[2][3] = -(elev.y * m.m[1][3]) - elev.z * m.m[2][3];
         }
         break;
      case 1:
         {
            const S_matrix &m_inv = GetInvGeoMatrix();
            S_vector dir;
            dir.x = m_inv.m[0][0] * pos.x + m_inv.m[2][0] * pos.z + m_inv.m[1][0] * pos.y + m_inv.m[3][0];
            dir.z = m_inv.m[0][2] * pos.x + m_inv.m[2][2] * pos.z + m_inv.m[1][2] * pos.y + m_inv.m[3][2];
            NormalizeXZ(dir);
            const S_matrix &m = GetGeoMatrix();
            mat->m[0][0] = dir.x * m.m[2][0] - dir.z * m.m[0][0];
            mat->m[0][1] = dir.x * m.m[2][1] - dir.z * m.m[0][1];
            mat->m[0][2] = dir.x * m.m[2][2] - dir.z * m.m[0][2];
            mat->m[0][3] = dir.x * m.m[2][3] - dir.z * m.m[0][3];
                              //rows 1 and 3
            __asm{
               pushf
               cld
               mov esi, m
               add esi, 16
               mov edi, mat
               add edi, 16
               mov ecx, 4
               rep movsd
               add esi, 16
               add edi, 16
               mov ecx, 4
               rep movsd
               popf
            }
            mat->m[2][0] = -(dir.x * m.m[0][0]) - dir.z * m.m[2][0];
            mat->m[2][1] = -(dir.x * m.m[0][1]) - dir.z * m.m[2][1];
            mat->m[2][2] = -(dir.x * m.m[0][2]) - dir.z * m.m[2][2];
            mat->m[2][3] = -(dir.x * m.m[0][3]) - dir.z * m.m[2][3];
         }
         break;
      case 2:
         {
            const S_matrix &m_inv = GetInvGeoMatrix();
            S_vector elev;
            elev.x = pos.x * m_inv.m[0][0] + m_inv.m[2][0] * pos.z + m_inv.m[1][0] * pos.y + m_inv.m[3][0];
            elev.y = m_inv.m[0][1] * pos.x + m_inv.m[2][1] * pos.z + m_inv.m[1][1] * pos.y + m_inv.m[3][1];
            Normalize2(elev.x, elev.y);
            const S_matrix &m = GetGeoMatrix();
            mat->m[0][0] = elev.y * m.m[0][0] - (elev.x * m.m[1][0]);
            mat->m[0][1] = elev.y * m.m[0][1] - elev.x * m.m[1][1];
            mat->m[0][2] = elev.y * m.m[0][2] - elev.x * m.m[1][2];
            mat->m[0][3] = elev.y * m.m[0][3] - elev.x * m.m[1][3];
            mat->m[1][0] = elev.x * m.m[0][0] + elev.y * m.m[1][0];
            mat->m[1][1] = elev.x * m.m[0][1] + elev.y * m.m[1][1];
            mat->m[1][2] = elev.x * m.m[0][2] + elev.y * m.m[1][2];
            mat->m[1][3] = elev.x * m.m[0][3] + elev.y * m.m[1][3];
                              //rows 2 and 3
            __asm{
               pushf
               cld
               mov esi, m
               add esi, 32
               mov edi, mat
               add edi, 32
               mov ecx, 8
               rep movsd
               popf
            }
         }
         break;
      }
      break;
   case BBRD_MODE_CAMERA:
      {
         *mat = AddFGHlpStruct.camera->unknown_224;
         S_vector sc;
         if(!parent)
            sc = scale;
         else
            sc = GetMatrix().GetScale();
         S_vector up = (*mat)(1);
         (S_vector&)mat->m[0] *= sc.x;
         mat->m[1][0] = sc.y * mat->m[2][0];
         mat->m[1][1] = sc.y * mat->m[2][1];
         mat->m[1][2] = sc.y * mat->m[2][2];
         (S_vector&)mat->m[2] = up * sc.z;
         (S_vector&)mat->m[3] = GetMatrix()(3);
      }
      break;
   case BBRD_MODE_CAMERA_LOCAL:
      *mat = GetLocalMatrix() * AddFGHlpStruct.camera->unknown_224;
      (S_vector&)mat->m[3] = GetMatrix()(3);
      break;
   }
}

//----------------------------

//not 100%: other inline decision: LS3DF calls C_list::push_back out of line in the first
// C_VBuffer::m_Lock, we inline it. More own weight (up to 300 `((void)0);`) doesn't change it;
// about 100 more stores of inline consumption do (6 calls of a 16-store inline test helper give
// LS3DF's calls), so the original has many more inline calls here than our source. Not it:
// `~bill_matrix` once or per call
// LS3DF 0x100073c0
void I3D_billboard::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: take the modes of the source, add its groups in its sector and
                              // draw them by this visual
      I3D_billboard *src_vis = (I3D_billboard*)unknown_08;
      rot_axis = src_vis->rot_axis;
      bbrd_mode = src_vis->bbrd_mode;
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
      ProductBillMatrix(AddFGHlpStruct.cam_pos, &bill_matrix);
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   S_vector dir = unknown_184.bsphere.pos - AddFGHlpStruct.cam_pos;
   float dist_2 = dir.Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   unsigned int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
                              //make the vertices of the level of detail
   lod *lp = lods[lod_index];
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
   }
                              //the last level of detail fades out; unlike I3D_object the range of the level
                              // before it is added whole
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
                              //locked when needed
   unsigned char *dst = NULL;
   unsigned int base_index = lp->vertices.base_index;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //UV animation of the mesh
   if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
      lp->UpdateUV((mlevel->level_flags & MLF_ENV_TEXTURE) ? LODC_UV2 : LODC_UV1, mlevel->num_vertices,
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), mesh->u_offset, mesh->v_offset);
   }
   ProductBillMatrix(AddFGHlpStruct.cam_pos, &bill_matrix);
                              //lighting; the billboard turns with the camera
   if(changed || renderCameraChanged || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
      lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
      LightingSetSector(AddFGHlpStruct.sector);
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
                              //LS3DF copies the matrix twice and inverts the second copy into the first
      S_matrix m_inv = bill_matrix;
      S_matrix m = bill_matrix;
      m_inv.Inverse(m);
      if(m_HardwareCaps & 1){
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(LVERTEX2, diffuse), sizeof(LVERTEX2), mlevel, src, sizeof(I3D_vertex_mesh),
               this, m_inv, 1, changed || renderCameraChanged, lp);
         else
            LightingProcess(dst + offsetof(LVERTEX, diffuse), sizeof(LVERTEX), mlevel, src, sizeof(I3D_vertex_mesh),
               this, m_inv, 1, changed || renderCameraChanged, lp);
      }else{
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            LightingProcess(dst + offsetof(TLVERTEX2, diffuse), sizeof(TLVERTEX2), mlevel, src,
               sizeof(I3D_vertex_mesh), this, m_inv, 1, changed || renderCameraChanged, lp);
         else
            LightingProcess(dst + offsetof(TLVERTEX, diffuse), sizeof(TLVERTEX), mlevel, src,
               sizeof(I3D_vertex_mesh), this, m_inv, 1, changed || renderCameraChanged, lp);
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
   if(mlevel->level_flags & MLF_ENV_TEXTURE){
                              //mode 5 maps into the space of the first dummy among the parent's children
      if((mlevel->level_flags & MLF_ENV_MODE_MASK) == 5 && !env_frame && parent){
         env_frame = parent->GetChild(0);
         while(env_frame && env_frame->GetType() != FRAME_DUMMY)
            env_frame = env_frame->GetNextSibling();
      }
      if(last_render != RenderNumberMinus1 || changed || renderCameraChanged ||
         !IsAbsMrgZero(mesh->env_u_offset - lp->env_u_offset) || !IsAbsMrgZero(mesh->env_v_offset - lp->env_v_offset)){
         lp->env_u_offset = mesh->env_u_offset;
         lp->env_v_offset = mesh->env_v_offset;
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         if(m_HardwareCaps & 1){
            EnvProcess(dst + offsetof(LVERTEX2, u2), sizeof(LVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
               AddFGHlpStruct.cam_pos, bill_matrix, mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
               mlevel->level_flags & MLF_ENV_MODE_MASK, env_frame);
         }else{
            EnvProcess(dst + offsetof(TLVERTEX2, u2), sizeof(TLVERTEX2), src, sizeof(I3D_vertex_mesh), num_verts,
               AddFGHlpStruct.cam_pos, bill_matrix, mlevel->env_scale, lp->env_u_offset, lp->env_v_offset,
               mlevel->level_flags & MLF_ENV_MODE_MASK, env_frame);
         }
      }
   }
                              //software T&L: transform the vertices
   if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
      if(frm_flags & FRMF_CLIP){
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&bill_matrix);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)1);
         m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
      }else{
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&bill_matrix);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)0);
         m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
      }
                              //vertex fog when the device has no table fog
      if(!(m_HardwareCaps & 4)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         if(mlevel->level_flags & MLF_ENV_TEXTURE)
            FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
               sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & 0x80));
         else
            FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
               sizeof(TLVERTEX), num_verts, AddFGHlpStruct.sector->fog_light, !(m_HardwareCaps & 0x80));
      }
   }
                              //add the face groups to the render list
   RENDER_FG_HELP_STRUCT rfg;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.vis = this;
   rfg.sector = AddFGHlpStruct.sector;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->GetNextFGroup()){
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
      if(!(mat->mat_flags & (MATF_TXT_ALPHA | MATF_80000000)) && !(mat->alpha * lod_fade * transparency < 1.0f)){
         if(mat->GetMatFlags() & MATF_CKEY)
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

                              //m_RenderFGroup: texture stage states of stage 0 set back at the end
#define RFG_RESET_TEXCOORDINDEX  1
#define RFG_RESET_ADDRESSU       2
#define RFG_RESET_ADDRESSV       4

                              //env type of a material (ENV_TYPE_...)
#define MAT_ENV_TYPE(mat) (((mat)->mat_flags >> MATF_ENV_TYPE_SHIFT) & 7)

                              //rot_axis value with which the billboard is drawn without z writes (LoadImage
                              // allows only 0 to 2; name is ours)
#define BBRD_AXIS_NO_ZWRITE   4

                              //color tests by the bits of the components (macros: an inline function changes
                              // the inline decisions)
#define IS_BLACK(c) (!*(const int*)&(c).x && !*(const int*)&(c).y && !*(const int*)&(c).z)
#define HAS_ZERO_COMPONENT(c) (!*(const int*)&(c).x || !*(const int*)&(c).y || !*(const int*)&(c).z)

                              //the asserts (ours) give the function LS3DF's inline budget (docs/codegen.md,
                              // "Inlining")
// LS3DF 0x100083b0
void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   assert(fg);
   assert(mesh);
   I3D_face_group *fgroup = fg->fgroup;
   assert(fgroup);
   I3D_material *mat = fgroup->material;
                              //vertices made by m_AddFGroups; a mirrored copy uses the ones of its source
   lod *lp;
   unsigned int num_verts;
   if(vis_flags & VISF_MIRROR_COPY){
      I3D_billboard *src = (I3D_billboard*)unknown_08;
      assert(src);
      assert(src->curr_lod < I3D_OBJECT_NUM_LODS);
      assert(mesh->lods[src->curr_lod]);
      lp = src->lods[src->curr_lod];
      setNewCullState(D3DCULL_NONE);
      num_verts = mesh->lods[src->curr_lod]->num_vertices;
   }else{
      assert(curr_lod < I3D_OBJECT_NUM_LODS);
      assert(mesh->lods[curr_lod]);
      lp = lods[curr_lod];
      setNewCullState((mat && (mat->mat_flags & MATF_2SIDED)) ? D3DCULL_NONE : D3DCULL_CCW);
      num_verts = mesh->lods[curr_lod]->num_vertices;
   }
   assert(lp);
   assert(lp->vertices.vbuf);
   assert(lp->vertices.vb);
   assert(num_verts);
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
   unsigned int reset = 0;    //RFG_RESET_...
   assert(m_pD3DDevice8);
   setNewAlphaOp(D3DTOP_MODULATE);

   if(m_HardwareCaps & 0x80){
                              //single pass rendering: the env texture on stage 1 (on stage 0 without a texture)
      if(!mat){
         setNewColorOp(m_Modulate2X);
         setNewColorOp1(D3DTOP_DISABLE);
         setNewAlphaState((ALPHA_STATE)0);
         m_pD3DDevice8->SetTexture(0, NULL);
      }else{
         if(fg->env_texture){
            if(fg->texture){
               switch(MAT_ENV_TYPE(mat)){
               case ENV_TYPE_FACTOR_ALPHA:
                  assert(mat->env_alpha >= 0.0f && mat->env_alpha <= 1.0f);
                  setNewColorOp1(D3DTOP_BLENDFACTORALPHA);
                  m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
                  break;
               case ENV_TYPE_CURRENT_ALPHA: setNewColorOp1(D3DTOP_BLENDCURRENTALPHA); break;
               case ENV_TYPE_MODULATE: setNewColorOp1(D3DTOP_MODULATE); break;
               case ENV_TYPE_MODULATE2X: setNewColorOp1(m_Modulate2X); break;
               case ENV_TYPE_ADD: setNewColorOp1(D3DTOP_ADD); break;
               default: assert(0); dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
               }
               assert(fg->env_texture->d3d_texture);
               m_pD3DDevice8->SetTexture(1, fg->env_texture->d3d_texture);
            }else{
                              //only the env texture: on stage 0 with the second UV set
               switch(MAT_ENV_TYPE(mat)){
               case ENV_TYPE_FACTOR_ALPHA:
                  assert(mat->env_alpha >= 0.0f && mat->env_alpha <= 1.0f);
                  setNewColorOp(D3DTOP_BLENDFACTORALPHA);
                  m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
                  break;
               case ENV_TYPE_CURRENT_ALPHA: setNewColorOp(D3DTOP_BLENDCURRENTALPHA); break;
               case ENV_TYPE_MODULATE: setNewColorOp(D3DTOP_MODULATE); break;
               case ENV_TYPE_MODULATE2X: setNewColorOp(m_Modulate2X); break;
               case ENV_TYPE_ADD: setNewColorOp(D3DTOP_ADD); break;
               default: assert(0); dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
               }
               assert(fg->env_texture->d3d_texture);
               m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
               m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
               setNewColorOp1(D3DTOP_DISABLE);
               reset = RFG_RESET_TEXCOORDINDEX;
            }
         }else
            setNewColorOp1(D3DTOP_DISABLE);
                              //texture addressing, transparency and culling of the material
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset |= RFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= RFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)1);
         }else
         if((mat->mat_flags & MATF_TXT_ALPHA) || lod_fade * transparency * mat->alpha < 1.0f){
            setNewAlphaState((ALPHA_STATE)1);
                              //additive with an emissive color, unless a diffuse component is 0
            if(IS_BLACK(mat->emissive) || HAS_ZERO_COMPONENT(mat->diffuse))
               setNewBlendState((BLEND_STATE)0);
            else
               setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState((ALPHA_STATE)3);
            setNewBlendState((BLEND_STATE)0);
         }else
            setNewAlphaState((ALPHA_STATE)0);

         if(fg->texture){
            setNewColorOp(m_Modulate2X);
            assert(fg->texture->d3d_texture);
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
         }else
         if(!fg->env_texture){
            setNewColorOp(m_Modulate2X);
            m_pD3DDevice8->SetTexture(0, NULL);
         }
      }
      if(m_HardwareCaps & 1)
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&bill_matrix);
      if(rot_axis == BBRD_AXIS_NO_ZWRITE)
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
      assert(lp->vertices.vbuf->m_Stride);
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      assert(fgroup->faces.ib);
      assert(fgroup->num_faces);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
   }else{
                              //multipass rendering: the env texture (without a texture) and the fog in passes of
                              // their own
      setNewColorOp1(D3DTOP_DISABLE);
      unsigned int base_index = lp->vertices.base_index;
      C_VBuffer *vbuf = lp->vertices.vbuf;
      assert(vbuf);
      if(m_CurrFogState == 1)
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
      if(!mat){
         setNewColorOp(m_Modulate2X);
         setNewAlphaState((ALPHA_STATE)0);
         m_pD3DDevice8->SetTexture(0, NULL);
      }else{
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset |= RFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= RFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)1);
         }else
         if((mat->mat_flags & MATF_TXT_ALPHA) || lod_fade * transparency * mat->alpha < 1.0f){
            setNewAlphaState((ALPHA_STATE)1);
                              //additive with an emissive color, unless a diffuse component is 0
            if(IS_BLACK(mat->emissive) || HAS_ZERO_COMPONENT(mat->diffuse))
               setNewBlendState((BLEND_STATE)0);
            else
               setNewBlendState((BLEND_STATE)1);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState((ALPHA_STATE)3);
            setNewBlendState((BLEND_STATE)0);
         }else
            setNewAlphaState((ALPHA_STATE)0);

         if(fg->texture){
            setNewColorOp(m_Modulate2X);
            assert(fg->texture->d3d_texture);
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
         }else
                              //no env texture, or the device can't do its type (m_ProblemFlags 0x10, 0x20,
                              // 0x40: no BLENDFACTORALPHA, BLENDCURRENTALPHA, ADD)
         if(!fg->env_texture ||
            ((m_ProblemFlags & 0x10) &&
            (mat->mat_flags & MATF_ENV_TYPE_MASK) == (ENV_TYPE_FACTOR_ALPHA << MATF_ENV_TYPE_SHIFT)) ||
            ((m_ProblemFlags & 0x20) &&
            (mat->mat_flags & MATF_ENV_TYPE_MASK) == (ENV_TYPE_CURRENT_ALPHA << MATF_ENV_TYPE_SHIFT)) ||
            ((m_ProblemFlags & 0x40) &&
            (mat->mat_flags & MATF_ENV_TYPE_MASK) == (ENV_TYPE_ADD << MATF_ENV_TYPE_SHIFT))){
            setNewColorOp(m_Modulate2X);
            m_pD3DDevice8->SetTexture(0, NULL);
         }else{
                              //only the env texture: on stage 0 with the second UV set
            switch(MAT_ENV_TYPE(mat)){
            case ENV_TYPE_FACTOR_ALPHA:
               assert(mat->env_alpha >= 0.0f && mat->env_alpha <= 1.0f);
               setNewColorOp(D3DTOP_BLENDFACTORALPHA);
               m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
               break;
            case ENV_TYPE_CURRENT_ALPHA: setNewColorOp(D3DTOP_BLENDCURRENTALPHA); break;
            case ENV_TYPE_MODULATE: setNewColorOp(D3DTOP_MODULATE); break;
            case ENV_TYPE_MODULATE2X: setNewColorOp(m_Modulate2X); break;
            case ENV_TYPE_ADD: setNewColorOp(D3DTOP_ADD); break;
            default: assert(0); dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
            }
            assert(fg->env_texture->d3d_texture);
            m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
            reset |= RFG_RESET_TEXCOORDINDEX;
         }
      }
      assert(vbuf->m_Stride);
      SetVertexFormat(vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, vbuf->m_Stride);
      assert(fgroup->faces.ib);
      assert(fgroup->num_faces);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
                              //env texture over the texture: second pass, blended with the frame buffer
      if(fg->env_texture && !(reset & RFG_RESET_TEXCOORDINDEX) &&
         (mat->mat_flags & MATF_ENV_TYPE_MASK) > (ENV_TYPE_CURRENT_ALPHA << MATF_ENV_TYPE_SHIFT)){
         assert(fg->env_texture->d3d_texture);
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
         setNewAlphaState((ALPHA_STATE)1);
         switch(MAT_ENV_TYPE(mat)){
         case ENV_TYPE_MODULATE: setNewBlendState((BLEND_STATE)3); break;
         case ENV_TYPE_MODULATE2X: setNewBlendState((BLEND_STATE)4); break;
         case ENV_TYPE_ADD: setNewBlendState((BLEND_STATE)2); break;
         default: assert(0); dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
         }
         m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
         reset |= RFG_RESET_TEXCOORDINDEX;
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
            fgroup->num_faces);
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
      }
                              //fog pass: the fog color blended by the fog of the vertices (specular alpha, see
                              // FogProcess), which is swapped into the diffuse alpha for this pass
      if(m_CurrFogState == 1){
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
         setNewAlphaOp(D3DTOP_SELECTARG2);
         setNewColorOp(D3DTOP_SELECTARG2);
         m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, m_CurrFogColor);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)0);

         unsigned short *indices = (unsigned short*)fgroup->GetFaces();
         BYTE *verts = vbuf->m_Lock(base_index, 0);
         if(vbuf->m_VertexFormat == VF_TLVERTEX2)
            SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
               sizeof(TLVERTEX2), indices, fgroup->num_faces, 0);
         else
            SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
               sizeof(TLVERTEX), indices, fgroup->num_faces, 0);
         fgroup->UnlockFaces();
         vbuf->m_Unlock();
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
            fgroup->num_faces);
                              //swap the alphas back
         indices = (unsigned short*)fgroup->GetFaces();
         verts = vbuf->m_Lock(base_index, 0);
         if(vbuf->m_VertexFormat == VF_TLVERTEX2)
            SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
               sizeof(TLVERTEX2), indices, fgroup->num_faces, 1);
         else
            SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
               sizeof(TLVERTEX), indices, fgroup->num_faces, 1);
         fgroup->UnlockFaces();
         vbuf->m_Unlock();
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
         m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
      }
   }
   if(rot_axis == BBRD_AXIS_NO_ZWRITE)
      m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
   if(reset & RFG_RESET_TEXCOORDINDEX)
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
   if(reset & RFG_RESET_ADDRESSU)
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   if(reset & RFG_RESET_ADDRESSV)
      m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
}

//----------------------------

// LS3DF 0x100094d0
void I3D_billboard::LoadImage(){
   I3D_object::LoadImage();
                              //the mode is 4 bytes, the axis 1 byte in the file
   dtaRead(LoadImageHandle, &rot_axis, 5);
   if(rot_axis > 2){
      rot_axis = 0;
      bbrd_mode = 2;
   }
   if(bbrd_mode > 3)
      bbrd_mode = 1;
}

//----------------------------

                              //the members are set in the body, not in the initializer list (LS3DF's store
                              // order and its unused temporary vectors on the stack come from that)
// LS3DF 0x10009520
I3D_lensflare::I3D_lensflare():
   elements(16)
{
   visual_type = I3D_VISUAL_LENSF;
   lf_flags = 0;
   test_interval = 150;
   last_test_time = 0;
   last_update_time = 0;
   visibility = 0;
   target_visibility = 1.0f;
   target_color = S_vector(1.0f, 1.0f, 1.0f);
   size = 1.0f;
   alpha = 1.0f;
   color = S_vector(1.0f, 1.0f, 1.0f);
   fade_in_speed = 15.0f;
   fade_out_speed = 8.0f;
   near_dist = 0;
   far_dist = 0;
   max_dist = 300.0f;
   near_scale = 1.0f;
}

//----------------------------

// LS3DF 0x10009630
I3D_lensflare::~I3D_lensflare(){
                              //the extra 'if' gives LS3DF's instruction order
   int num = elements.size();
   if(num){
      for(S_lensflare_element *elem = elements.begin(); num; num--, elem++){
         if(elem->material)
            elem->material->Release();
      }
   }
}

//----------------------------
                              //LS3DF has no own code: folded with I3D_billboard::SetSpace (same code)
// LS3DF 0x10005e30
void I3D_lensflare::SetSpace(bool){
}

//----------------------------

                              //not 100%: esi and edi swapped in the whole function; in the inlined
                              // C_list::operator= our copy loop counts in eax, LS3DF in the num register
// LS3DF 0x100096e0
LS3D_RESULT I3D_lensflare::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   I3D_lensflare *lf = (I3D_lensflare*)src;
   if(lf->GetType() != FRAME_VISUAL)
      return I3D_OK;
   if(lf->GetVisFlags() & VISF_0040)
      vis_flags |= VISF_0040;
   if(lf->GetVisualType() != I3D_VISUAL_LENSF)
      return I3D_OK;
   test_interval = lf->test_interval;
   near_scale = lf->near_scale;
   size = lf->size;
   fade_in_speed = lf->fade_in_speed;
   fade_out_speed = lf->fade_out_speed;
   max_dist = lf->max_dist;
   near_dist = lf->near_dist;
   far_dist = lf->far_dist;
   elements = lf->elements;
   vis_flags = lf->GetVisFlags() & VISF_DUPLICATE_MASK;
   bound_volume = lf->bound_volume;
   if(lf->GetVisFlags() & VISF_0040){
      if(!(lf->GetVisFlags() & VISF_40000))
         lf->UpdateWBoundProc();
      unknown_184 = lf->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
                              //the copied flares share the materials
   int num = elements.size();
   if(num){
      for(S_lensflare_element *element = elements.begin(); num; num--, element++){
         if(element->material)
            ++element->material->ref;
      }
   }
   return I3D_OK;
}

//----------------------------

                              //texel callback of the visibility test: filters the color by transparent faces
                              // (T&l.cpp)
int I3DAPI TexelCallback(const S_vector&, float, I3D_frame*, void *user, void *data);

                              //move value toward target by step, without passing it (name is ours)
static inline void MoveToward(float &value, float target, float step){
   if(value < target){
      value += step;
      if(value >= target)
         value = target;
   }else
   if(value > target){
      value -= step;
      if(value <= target)
         value = target;
   }
}

                              //project p (world space) to screen coordinates in p.x, p.y; false = behind the
                              // camera (name is ours)
static inline bool ProjectToScreen(S_vector &p){
   const S_matrix &m = *pViewProjMatrix;
   float w = p.z * m.m[2][3] + p.y * m.m[1][3] + p.x * m.m[0][3] + m.m[3][3];
   if(w <= 0.0f)
      return false;
   float inv_w = 1.0f / w;
   p *= m;
   p.x = (p.x * inv_w + 1.0f) * (m_D3DViewPort8.Width * .5f) + m_D3DViewPort8.X;
   p.y = (1.0f - p.y * inv_w) * (m_D3DViewPort8.Height * .5f) + m_D3DViewPort8.Y;
   return true;
}

                              //D3D color of a flare (name is ours)
static inline unsigned int FlareColor(float alpha, const S_vector &color){
   return (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 | FloatToInt(color.y * 255.0f))
      << 8) | FloatToInt(color.z * 255.0f);
}

inline void I3D_lensflare::GetFlareSize(const I3D_material *mat, int &size_x, int &size_y){
   if(!mat->texture){
      size_x = 64;
      size_y = 64;
   }else{
      size_x = mat->texture->size_x;
      size_y = mat->texture->size_y;
   }
}

                              //not 100%: other register use (LS3DF keeps the position in
                              // registers), stack layout and float operand order; behavior checked
                              // against LS3DF
// LS3DF 0x10009890
void I3D_lensflare::Draw(bool visible){
   S_vector pos = GetMatrix()(3);
   S_vector cam_pos = pCurrentCamera->GetMatrix()(3);
   if(!elements.size())
      return;
                              //ray of the visibility test: one flare: to its position (not drawn beyond
                              // max_dist); more flares: 1000 into the lens flare's direction (its position)
   S_vector dir;
   float dist;
   {
      if(elements.size() == 1){
         dir = pos - cam_pos;
         dist = (float)sqrt(dir.Square());
         if(dist > max_dist){
            visibility = 0.0f;
            return;
         }
      }else{
         dir = pos;
         dir.Normalize();
         dir = dir * 1000.0f;
      }
      unsigned int time = timeGetTime();
      if(visible){
         if(time - last_test_time >= test_interval){
                                 //the faces on the way filter target_color (TexelCallback); hidden when no light
                                 // gets through
            target_color = S_vector(1.0f, 1.0f, 1.0f);
            last_test_time = time;
            target_visibility = 1.0f;
            if(pCurrentScene->TestColGeo(cam_pos, dir, TCF_EXTRA_SECTOR_3 | TCF_EXTRA_SECTOR_2 | TCF_FIRST_HIT |
               TCF_COLORKEY | TCF_IGNORE_NEARER, NULL, NULL, NULL, &target_color, TexelCallback, parent, 0))
               if(IsMrgZeroLess(target_color.Square()))
                  target_visibility = 0.0f;
         }
      }else
         target_visibility = 0.0f;
                                 //the brightest channel at most 1
      {
         float max_channel = max(target_color.x, max(target_color.y, target_color.z));
         if(max_channel > 1.0)
            target_color *= 1.0f / max_channel;
                                    //fade the visibility and the color
         if(time != last_update_time){
            float speed = IsMrgZeroLess(target_visibility) ? fade_out_speed : fade_in_speed;
            float step = (float)(time - last_update_time) * speed * .001f;
            last_update_time = time;
            MoveToward(visibility, target_visibility, step);
            MoveToward(color.x, target_color.x, step);
            MoveToward(color.y, target_color.y, step);
            MoveToward(color.z, target_color.z, step);
         }
      }
   }
   bool hidden = IsMrgZeroLess(visibility);
   if(!hidden){
      if(1 == elements.size()){
         if(!(vis_flags & VISF_40000))
            UpdateWBoundProc();
         I3D_material *mat = elements[0].material;
         pos = unknown_184.bsphere.pos;
         int size_x, size_y;
         GetFlareSize(mat, size_x, size_y);
         float scale;
         if(dist < near_dist){
            scale = (1.0f - dist / near_dist) * near_scale;
            if(1.0f > scale)
               scale = 1.0f;
         }else
         if(dist > far_dist)
            scale = 1.0f - (dist - far_dist) / (max_dist - far_dist);
         else
            scale = 1.0f;
         float flare_size = size * visibility;
         float h = (float)size_y * flare_size * scale;
         float w = (float)size_x * flare_size * scale;
         if(!ProjectToScreen(pos)){
            visibility = 0.0f;
            return;
         }
         float x0 = pos.x - w * .5f, y0 = pos.y - h * .5f, x1 = w * .5f + pos.x, y1 = h * .5f + pos.y;
         TLVERTEX verts[4];
         unsigned int diffuse = FlareColor(alpha * visibility, color);
         verts[0].x = x0;
         verts[0].y = y0;
         verts[0].z = 0.0f;
         verts[0].rhw = 1.0f;
         verts[0].diffuse = diffuse;
         verts[0].specular = 0;
         verts[0].u = 0.0f;
         verts[0].v = 0.0f;
         verts[1].x = x1;
         verts[1].y = y0;
         verts[1].z = 0.0f;
         verts[1].rhw = 1.0f;
         verts[1].diffuse = diffuse;
         verts[1].specular = 0;
         verts[1].u = 1.0f;
         verts[1].v = 0.0f;
         verts[2].x = x0;
         verts[2].y = y1;
         verts[2].z = 0.0f;
         verts[2].rhw = 1.0f;
         verts[2].diffuse = diffuse;
         verts[2].specular = 0;
         verts[2].u = 0.0f;
         verts[2].v = 1.0f;
         verts[3].x = x1;
         verts[3].y = y1;
         verts[3].z = 0.0f;
         verts[3].rhw = 1.0f;
         verts[3].diffuse = diffuse;
         verts[3].specular = 0;
         verts[3].u = 1.0f;
         verts[3].v = 1.0f;
         m_pD3DDevice8->SetTexture(0, mat->texture ? mat->GetTexture()->d3d_texture : NULL);
         SetVertexFormat(VF_TLVERTEX);
         m_pD3DDevice8->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TLVERTEX));
      }else{
         pos.Normalize();
         S_vector cam_dir = pCurrentCamera->GetWorldDir();
         float half_fov = pCurrentCamera->fov * .5f;
         float glow;
         glow = (float)((1.0 - acos(cam_dir.Dot(pos)) / half_fov) * .8 + .2f);
         if(glow < 0.0)
            glow = 0.0f;
         S_vector center;
         center = cam_dir * 2.0f + cam_pos;
         for(int i = elements.size(); i--; ){
            S_vector p = pos * elements[i].line_pos + center;
            I3D_material *mat = elements[i].material;
            int size_x, size_y;
            GetFlareSize(mat, size_x, size_y);
            float flare_size = visibility * size;
            float h = (float)size_y * flare_size;
            float w = (float)size_x * flare_size;
            if(!i){
               w = w * (glow + 1.0f);
               h *= glow + 1.0f;
            }
            w = w * (glow + 1.0f);
            h *= glow + 1.0f;
            if(ProjectToScreen(p)){
               float x0 = p.x - (w * .5f), y0 = p.y - (h * .5f), x1 = p.x + w * .5f, y1 = p.y + .5f * h;
               TLVERTEX verts[4];
               unsigned int diffuse;
               diffuse = FlareColor(!i ? visibility * alpha : (glow * alpha) * visibility, color);
               verts[0].x = x0;
               verts[0].y = y0;
               verts[0].z = 0.0f;
               verts[0].rhw = 1.0f;
               verts[0].diffuse = diffuse;
               verts[0].specular = 0;
               verts[0].u = 0.0f;
               verts[0].v = 0.0f;
               verts[1].x = x1;
               verts[1].y = y0;
               verts[1].z = 0.0f;
               verts[1].rhw = 1.0f;
               verts[1].diffuse = diffuse;
               verts[1].specular = 0;
               verts[1].u = 1.0f;
               verts[1].v = 0.0f;
               verts[2].x = x0;
               verts[2].y = y1;
               verts[2].z = 0.0f;
               verts[2].rhw = 1.0f;
               verts[2].diffuse = diffuse;
               verts[2].specular = 0;
               verts[2].u = 0.0f;
               verts[2].v = 1.0f;
               verts[3].x = x1;
               verts[3].y = y1;
               verts[3].z = 0.0f;
               verts[3].rhw = 1.0f;
               verts[3].diffuse = diffuse;
               verts[3].specular = 0;
               verts[3].u = 1.0f;
               verts[3].v = 1.0f;
               if(mat->texture)
                  m_pD3DDevice8->SetTexture(0, mat->GetTexture()->d3d_texture);
               else
                  m_pD3DDevice8->SetTexture(0, NULL);
               SetVertexFormat(VF_TLVERTEX);
               m_pD3DDevice8->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, verts, sizeof(TLVERTEX));
            }
         }
         return;
      }
   }
}

//----------------------------

// LS3DF 0x1000ac90
void I3D_lensflare::LoadImage(){
   I3D_frame::LoadImage();
   int num_elements = 0;
   dtaRead(LoadImageHandle, &num_elements, 1);
   if(!num_elements)
      return;
   while(num_elements--){
      S_lensflare_element element;
      dtaRead(LoadImageHandle, &element.line_pos, sizeof(element.line_pos));
                              //the material ID is 2 bytes in the file
      int mat_id = 0;
      dtaRead(LoadImageHandle, &mat_id, 2);
      if(mat_id > LoadMaterialu){
         dbgPrintf("!! Invalid material ID:%d  materialu:%d  I3D_lensflare::LoadImage() %s",
            mat_id, LoadMaterialu, ImageFileName);
         ImageErrFlg = I3DERR_FILECORRUPTED;
         element.material = NULL;
      }else{
         element.material = LoadMaterialy[mat_id - 1];
         ++element.material->ref;
      }
      elements.push_back(element);
   }
   bound_volume.bsphere.radius = LENSFLARE_SPHERE_RADIUS;
   bound_volume.bbox.min = S_vector(-LENSFLARE_BOX_SIZE, -LENSFLARE_BOX_SIZE, -LENSFLARE_BOX_SIZE);
   bound_volume.bbox.max = S_vector(LENSFLARE_BOX_SIZE, LENSFLARE_BOX_SIZE, LENSFLARE_BOX_SIZE);
}

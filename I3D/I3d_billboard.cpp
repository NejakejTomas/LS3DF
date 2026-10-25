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
   unknown_1d4 = I3D_VISUAL_BILLBOARD;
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

   switch(vis->unknown_1d4){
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
            mat->m[0][0] = elev.y * m.m[0][0] - elev.x * m.m[1][0];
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

//not 100% (58% of the instructions): as I3D_object::m_AddFGroups, LS3DF calls
// C_list::push_back out of line in the first C_VBuffer::m_Lock (we inline it), keeps this
// on the stack (we need ebp), its sector search loop is not rotated, and it has 4
// TransparencyProcess calls (we merge 2); the calls and their order are the same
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
      for(I3D_frame *frm = src_vis->GetParent(); ; frm = frm->GetParent()){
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
   float dist_2 = (unknown_184.bsphere.pos - AddFGHlpStruct.cam_pos).Square();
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
   float fade = 1.0f;
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range;
      float scale = RSLodQuality * unknown_114;
      fade = 1.0f - (dist_2 / (scale * scale) - fade_start) / (mlevel->lod_range - fade_start);
      if(fade > 1.0f)
         fade = 1.0f;
   }
   m_SetLastLodDistTransparency(fade);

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
      }else{
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&bill_matrix);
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
      rfg.texture = (mat && (mat->mat_flags & MATF_TEXTURE)) ? mat->GetTexture() : NULL;
      rfg.env_texture = (mat && (mat->mat_flags & MATF_ENV_TEXTURE)) ? mat->GetEnvTexture() : NULL;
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

//not 100% (74% of the instructions): other register use, frame 4 bytes smaller; other
// inline decisions in the multipass part (in the env switch LS3DF calls setNewColorOp only
// for ENV_TYPE_MODULATE2X and ENV_TYPE_ADD, we for all 5 types), as in
// I3D_object::m_RenderFGroup; the D3D calls and their order are the same
// LS3DF 0x100083b0
void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   I3D_face_group *fgroup = fg->fgroup;
   I3D_material *mat = fgroup->material;
                              //vertices made by m_AddFGroups; a mirrored copy uses the ones of its source
   lod *lp;
   unsigned int num_verts;
   if(vis_flags & VISF_MIRROR_COPY){
      I3D_billboard *src = (I3D_billboard*)unknown_08;
      lp = src->lods[src->unknown_20c];
      setNewCullState(D3DCULL_NONE);
      num_verts = mesh->lods[src->unknown_20c]->num_vertices;
   }else{
      lp = lods[unknown_20c];
      setNewCullState((mat && (mat->mat_flags & MATF_2SIDED)) ? D3DCULL_NONE : D3DCULL_CCW);
      num_verts = mesh->lods[unknown_20c]->num_vertices;
   }
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
   unsigned int reset = 0;    //RFG_RESET_...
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
            D3DTEXTUREOP op = D3DTOP_ADD;
            if(fg->texture){
               switch(MAT_ENV_TYPE(mat)){
               case ENV_TYPE_FACTOR_ALPHA:
                  setNewColorOp1(D3DTOP_BLENDFACTORALPHA);
                  m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
                  break;
               case ENV_TYPE_MODULATE: setNewColorOp1(D3DTOP_MODULATE); break;
               case ENV_TYPE_CURRENT_ALPHA:
                  op = D3DTOP_BLENDCURRENTALPHA;
               case ENV_TYPE_ADD:
                  setNewColorOp1(op);
                  break;
               case ENV_TYPE_MODULATE2X: setNewColorOp1(m_Modulate2X); break;
               default: dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
               }
               m_pD3DDevice8->SetTexture(1, fg->env_texture->d3d_texture);
            }else{
                              //only the env texture: on stage 0 with the second UV set
               switch(MAT_ENV_TYPE(mat)){
               case ENV_TYPE_FACTOR_ALPHA:
                  setNewColorOp(D3DTOP_BLENDFACTORALPHA);
                  m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
                  break;
               case ENV_TYPE_CURRENT_ALPHA:
                  op = D3DTOP_BLENDCURRENTALPHA;
               case ENV_TYPE_ADD:
                  setNewColorOp(op);
                  break;
               case ENV_TYPE_MODULATE2X: setNewColorOp(m_Modulate2X); break;
               case ENV_TYPE_MODULATE: setNewColorOp(D3DTOP_MODULATE); break;
               default: dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
               }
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
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
   }else{
                              //multipass rendering: the env texture (without a texture) and the fog in passes of
                              // their own
      setNewColorOp1(D3DTOP_DISABLE);
      unsigned int base_index = lp->vertices.base_index;
      C_VBuffer *vbuf = lp->vertices.vbuf;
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
               setNewColorOp(D3DTOP_BLENDFACTORALPHA);
               m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, (BYTE)(mat->env_alpha * 255.0f) << 24);
               break;
            case ENV_TYPE_CURRENT_ALPHA: setNewColorOp(D3DTOP_BLENDCURRENTALPHA); break;
            case ENV_TYPE_MODULATE: setNewColorOp(D3DTOP_MODULATE); break;
            case ENV_TYPE_MODULATE2X: setNewColorOp(m_Modulate2X); break;
            case ENV_TYPE_ADD: setNewColorOp(D3DTOP_ADD); break;
            default: dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
            }
            m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
            reset |= RFG_RESET_TEXCOORDINDEX;
         }
      }
      SetVertexFormat(vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, vbuf->m_Stride);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
                              //env texture over the texture: second pass, blended with the frame buffer
      if(fg->env_texture && !(reset & RFG_RESET_TEXCOORDINDEX) &&
         (mat->mat_flags & MATF_ENV_TYPE_MASK) > (ENV_TYPE_CURRENT_ALPHA << MATF_ENV_TYPE_SHIFT)){
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
         setNewAlphaState((ALPHA_STATE)1);
         switch(MAT_ENV_TYPE(mat)){
         case ENV_TYPE_MODULATE: setNewBlendState((BLEND_STATE)3); break;
         case ENV_TYPE_MODULATE2X: setNewBlendState((BLEND_STATE)4); break;
         case ENV_TYPE_ADD: setNewBlendState((BLEND_STATE)2); break;
         default: dbgPrintf("renderBillboard() - Undefined environment blend type: %i !!", MAT_ENV_TYPE(mat));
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
         SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
            (vbuf->m_VertexFormat == VF_TLVERTEX2) ? sizeof(TLVERTEX2) : sizeof(TLVERTEX), indices,
            fgroup->num_faces, 0);
         fgroup->UnlockFaces();
         vbuf->m_Unlock();
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
            fgroup->num_faces);
                              //swap the alphas back
         indices = (unsigned short*)fgroup->GetFaces();
         verts = vbuf->m_Lock(base_index, 0);
         SwapBytes(verts + offsetof(TLVERTEX, diffuse) + 3, verts + offsetof(TLVERTEX, specular) + 3,
            (vbuf->m_VertexFormat == VF_TLVERTEX2) ? sizeof(TLVERTEX2) : sizeof(TLVERTEX), indices,
            fgroup->num_faces, 1);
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
   unknown_1d4 = I3D_VISUAL_LENSF;
   unknown_224 = 0;
   unknown_228 = 150;
   unknown_22c = 0;
   unknown_230 = 0;
   unknown_234 = 0;
   unknown_238 = 1.0f;
   unknown_248 = S_vector(1.0f, 1.0f, 1.0f);
   unknown_220 = 1.0f;
   unknown_21c = 1.0f;
   unknown_23c = S_vector(1.0f, 1.0f, 1.0f);
   unknown_254 = 15.0f;
   unknown_258 = 8.0f;
   unknown_26c = 0;
   unknown_270 = 0;
   unknown_274 = 300.0f;
   unknown_278 = 1.0f;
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

                              //not 100%: LS3DF inlines C_list::operator= but calls the reserve in it (LS3DF
                              // 0x1000af20, inline budget?), we inline both; register use differs from there
// LS3DF 0x100096e0
LS3D_RESULT I3D_lensflare::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   I3D_lensflare *lf = (I3D_lensflare*)src;
   if(lf->type != FRAME_VISUAL)
      return I3D_OK;
   if(lf->vis_flags & VISF_0040)
      vis_flags |= VISF_0040;
   if(lf->unknown_1d4 != I3D_VISUAL_LENSF)
      return I3D_OK;
   unknown_228 = lf->unknown_228;
   unknown_278 = lf->unknown_278;
   unknown_220 = lf->unknown_220;
   unknown_254 = lf->unknown_254;
   unknown_258 = lf->unknown_258;
   unknown_274 = lf->unknown_274;
   unknown_26c = lf->unknown_26c;
   unknown_270 = lf->unknown_270;
   elements = lf->elements;
   vis_flags = lf->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = lf->bound_volume;
   if(lf->vis_flags & VISF_0040){
      if(!(lf->vis_flags & VISF_40000))
         lf->UpdateWBoundProc();
      unknown_184 = lf->unknown_184;
   }else
      vis_flags &= ~VISF_40000;
                              //the copied flares share the materials
   S_lensflare_element *element = elements.begin();
   for(int i = elements.size(); i; i--, element++){
      if(element->material)
         ++element->material->ref;
   }
   return I3D_OK;
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x10009890
void I3D_lensflare::Draw(bool visible){
   OutputDebugString("void I3D_lensflare::Draw(bool visible)\n");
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
      dtaRead(LoadImageHandle, &element.unknown_00, sizeof(element.unknown_00));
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

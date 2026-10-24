#include "IGraph\IGraph_i.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_camera.h"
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
   unknown_264(0)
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

                              //mock: adds nothing to the render list
// LS3DF mock 0x100073c0
void I3D_billboard::m_AddFGroups(){
   OutputDebugString("void I3D_billboard::m_AddFGroups()\n");
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x100083b0
void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_billboard::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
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

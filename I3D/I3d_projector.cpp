#include "I3D\I3d_projector.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\render.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_singlemesh.h"
#include "I3D\clipping.h"
#include "IGraph\IGraph_i.h"
#include "IGraph\ITexture.h"
#include <math.h>

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern LS3D_RESULT ImageErrFlg;
extern const char *ImageFileName;
extern int LoadMaterialu;     //number of loaded materials
extern I3D_material *LoadMaterialy[];  //loaded materials; material IDs start at 1

//----------------------------

// LS3DF 0x10045e30
I3D_projector::I3D_projector(){
   visual_type = I3D_VISUAL_PROJECTOR;
   orthogonal = true;
   texture = NULL;
   bound_volume.bbox = I3D_bbox(S_vector(-1.0f, -1.0f, 0.0f), S_vector(1.0f, 1.0f, 1.0f));
   material = NULL;
   range = 100.0f;
   alpha = 1.0f;
   reverse_factor = .5f;
   vertices = NULL;
   alloc_vertices = 0;
   num_vertices = 0;
   indices = NULL;
   alloc_faces = 0;
   num_faces[0] = 0;
   num_faces[1] = 0;
   render_fg = NULL;
   projector_lock = LOCKLEVEL_NONE;
                              //sphere around the box
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, .5f);
   bound_volume.bsphere.radius = (float)sqrt(1.0 + 1.0 + .5 * .5);
   sort_pos = zero_vec;
   color = UnitVector;
   mode = PRJMODE_ADD;
   last_change_count = -1;
   last_num_receivers = 0;
   last_receivers_sum = 0;
   sector = 0;
   prj_flags = 0;
                              //both buffers in one memset (two Clear calls give other code)
   memset(&vb, 0, sizeof(vb) + sizeof(ib));
}

//----------------------------

// LS3DF 0x10046000
I3D_projector::~I3D_projector(){
   if(texture)
      texture->Release();
   if(material)
      material->Release();
   delete[] vertices;
   delete[] indices;
   delete[] render_fg;
   cVBMan.m_Free(vb);
   cIBMan.m_Free(ib);
}

//----------------------------

// LS3DF 0x100460c0
LS3D_RESULT I3D_projector::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   I3D_projector *prj = (I3D_projector*)src;
   if(prj->type != FRAME_VISUAL)
      return I3D_OK;
   switch(prj->visual_type){
   case I3D_VISUAL_PROJECTOR:
      SetTexture(prj->texture);
      SetMaterial(prj->material);
      SetOrthogonal(prj->orthogonal);
      range = prj->GetRange();
      SetColor(prj->color);
      SetAlpha(prj->alpha);
      SetReverseFactor(prj->reverse_factor);
      SetMode(prj->mode);
      SetProjectorLock(prj->projector_lock);
      delete[] render_fg;
      render_fg = NULL;
      sector = NULL;
      break;
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      {
                              //the material of the first face group of the first level
         I3D_mesh_object *mo = ((I3D_object*)src)->mesh;
         if(mo){
            I3D_mesh_level *level = mo->GetLOD(0);
            if(level){
               I3D_face_group *fg = level->GetFGroup(0);
               if(fg)
                  SetMaterial(fg->GetMaterial());
            }
         }
      }
      break;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10046240
void I3D_projector::SetTexture(ITexture *const tex){
   if(texture != tex){
      if(texture)
         texture->Release();
      texture = tex;
      if(tex)
         tex->AddRef();
   }
}

//----------------------------

// LS3DF 0x10046270
void I3D_projector::SetMaterial(I3D_material *const mat){
   if(material != mat){
      if(material)
         material->Release();
      material = mat;
      if(mat)
         ++mat->ref;
   }
}

//----------------------------

// LS3DF 0x100462a0
void I3D_projector::SetOrthogonal(bool on){
   orthogonal = on;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x100462c0
void I3D_projector::SetColor(const S_vector &c){
   color = c;
   if(color.x < 0.0f)
      color.x = 0.0f;
   else
   if(color.x > 1.0f)
      color.x = 1.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   else
   if(color.y > 1.0f)
      color.y = 1.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   else
   if(color.z > 1.0f)
      color.z = 1.0f;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x100463a0
void I3D_projector::SetAlpha(float a){
   alpha = a;
   if(a < 0.0f)
      alpha = 0.0f;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x100463f0
void I3D_projector::SetReverseFactor(float factor){
   reverse_factor = factor;
   if(factor < 0.0f)
      reverse_factor = 0.0f;
   else
   if(factor > 1.0f)
      reverse_factor = 1.0f;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x10046460
void I3D_projector::SetMode(PROJECTOR_MODE m){
   mode = m;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x10046480
void I3D_projector::SetProjectorLock(I3D_LOCK lock){
   projector_lock = lock;
   prj_flags = 0;
   last_receivers_sum = 0;
}

//----------------------------

// LS3DF 0x100464a0
void I3D_projector::UpdateV(){
   if(!(vis_flags & VISF_0040) && (frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))){
      vis_flags &= ~VISF_1C0000;
      sector = 0;
   }
}

//----------------------------

//----------------------------

// LS3DF 0x100464d0
void I3D_projector::AddToRenderList(){
   if(num_faces[0]){
      render_fg[0].sector = AddFGHlpStruct.sector;
      ITexture *tex;
      if(texture)
         tex = texture;
      else
         tex = material->GetTexture();
      render_fg[0].texture = tex;
      render_fg[0].sort_key = 0xbfffffff;
      AddFGHlpStruct.fgroups.push_back(render_fg[0]);
      ++AddFGHlpStruct.num_alpha;
   }
   if(num_faces[1]){
      render_fg[1].sector = AddFGHlpStruct.sector;
      ITexture *tex;
      if(texture)
         tex = texture;
      else
         tex = material->GetTexture();
                              //LS3DF sets render_fg[0] here (as ShadowVisual::AddToRenderList)
      render_fg[0].texture = tex;
                              //sorted by the distance from the camera's view plane
      const S_frustum_planes &fp = pCurrentCamera->frustum[I3D_FRUSTUM_NORMAL];
      float dist = sort_pos.z * fp.normals[0].z + sort_pos.y * fp.normals[0].y +
         sort_pos.x * fp.normals[0].x + fp.d[0];
      render_fg[1].sort_key = (FloatToInt(dist * 100.0f) & 0x3fffffff) | 0x80000000;
      AddFGHlpStruct.fgroups.push_back(render_fg[1]);
      ++AddFGHlpStruct.num_alpha;
   }
}

                              //projectors to process this frame (LS3DF 0x101b4614; filled by m_AddFGroups)
// LS3DF 0x10046730 `dynamic initializer for 'projector_list''
static C_list<I3D_projector*> projector_list(32);

//----------------------------

// LS3DF 0x10046780
void I3D_projector::m_AddFGroups(){
   if(!(frm_flags & FRMF_ON))
      return;
                              //nothing to project without a texture
   if(!texture){
      if(!material || !material->GetTexture())
         return;
   }
   if(!sector){
      I3D_frame *frm = parent;
      do{
         if(!frm)
            return;
         if(frm->type == FRAME_SECTOR)
            break;
         frm = frm->parent;
      }while(true);
      sector = (I3D_sector*)frm;
   }
                              //only near the camera
   float max_dist = FOVDistCorrection * range;
   const S_vector &cam_pos = pCurrentCamera->GetMatrix()(3);
   const S_vector &pos = GetMatrix()(3);
   S_vector dir = pos - cam_pos;
   if((dir.x * dir.x + dir.z * dir.z) + dir.y * dir.y > max_dist * max_dist)
      return;
   if(prj_flags & PRJF_USE_BUFFERS){
      if(!num_vertices)
         return;
      if(vb.vb){
                              //locked projection: draw the projection made before
         AddToRenderList();
         return;
      }
                              //the vertex buffer is gone: project again
      prj_flags &= ~PRJF_USE_BUFFERS;
   }
   projector_list.push_back(this);
}

//----------------------------

// LS3DF 0x10046930
void __fastcall ProcessProjectors(){
   I3D_projector **projector = projector_list.begin();
   for(int i = projector_list.size(); i; i--, projector++)
      (*projector)->ProcessProjector();
   projector_list.reset();
}

//----------------------------

#define MAX_PROJECTOR_RECEIVERS  0x200

                              //visuals that the current projector shines on (LS3DF 0x101b4630; LS3D name)
static int num_receivers;     //LS3DF 0x101b4608
I3D_object *recList[MAX_PROJECTOR_RECEIVERS];  //LS3D type; also used by ShadowVisual::ProcessShadow

                              //projector vertex: position and texture coordinates of the projection
#define PRJ_VERTEX_ORTHO() \
   (S_vector&)vtx->x = *src; \
   vtx->u = (src->x + 1.0f) * .5f; \
   vtx->v = .5f - src->y * .5f

                              //(original bug: about z = 0 the second line sets u again instead of v)
#define PRJ_VERTEX_PERSP() \
   (S_vector&)vtx->x = *src; \
   if(IsMrgZeroLess(src->z)){ \
      vtx->u = (src->x > 0.0f) ? 1.0f : 0.0f; \
      vtx->u = (src->y > 0.0f) ? 0.0f : 1.0f; \
   }else{ \
      float f = .5f / src->z; \
      vtx->u = f * src->x + .5f; \
      vtx->v = .5f - f * src->y; \
   }

                              //fade of the projection: by the depth (modes 4, 5) or toward both ends (8, 9)
#define PRJ_FADE_DEPTH() \
   float fade = (1.0f - src->z) * alpha; \
   if(fade > 1.0f) \
      fade = 1.0f; \
   else \
   if(fade < 0.0f) \
      fade = 0.0f

#define PRJ_FADE_MIDDLE() \
   float fade = (.5 - fabs(src->z - .5f)) * alpha * 2.0f; \
   if(fade > 1.0f) \
      fade = 1.0f; \
   else \
   if(fade < 0.0f) \
      fade = 0.0f

                              //diffuse color from a, r, g, b (0 - 255); a = 0xffffffff gives alpha 255
#define PRJ_ARGB(a, r, g, b) (((((a) << 8) | (r)) << 8 | (g)) << 8 | (b))

                              //modes 4, 8: the fade darkens the color (drawn additive)
#define PRJ_COLOR_FADE() \
   vtx->diffuse = PRJ_ARGB(0xffffffff, FloatToInt(fade * color.x * 255.0f), FloatToInt(fade * color.y * 255.0f), \
      FloatToInt(fade * color.z * 255.0f))

                              //modes 5, 9: the fade is the alpha
#define PRJ_ALPHA_FADE() \
   vtx->diffuse = PRJ_ARGB(FloatToInt(fade * 255.0f), FloatToInt(color.x * 255.0f), FloatToInt(color.y * 255.0f), \
      FloatToInt(color.z * 255.0f))

//----------------------------
// LS3DF 0x10046960
void I3D_projector::ProcessRecList(){

   BeginClipping();
                              //renderState[RS_PROJECTOR_OFFSET]: offset of the projection off the faces (a float)
   int offset = renderState[RS_PROJECTOR_OFFSET];
   if(mode == PRJMODE_ADD || mode == PRJMODE_ADD_FADE_DEPTH || mode == PRJMODE_ADD_FADE_MIDDLE)
      SetClipParams(GetInvGeoMatrix(), GetGeoMatrix(), orthogonal, I3DIntAsFloat(offset), 0.0f, reverse_factor);
   else
      SetClipParams(GetInvGeoMatrix(), GetGeoMatrix(), orthogonal, I3DIntAsFloat(offset), I3DIntAsFloat(offset),
         reverse_factor);
                              //clip the receivers whose bounding box reaches into the view volume
   I3D_object **rec = recList;
   for(int num_left = num_receivers; num_left; num_left--, rec++){
      I3D_visual *vis = *rec;
      if(!(vis->vis_flags & VISF_20000))
         vis->UpdateBoundProc();
      const S_vector *corner = BBoxVertices(vis->bound_volume.bbox);
      S_matrix m = (*rec)->GetMatrix() * GetInvGeoMatrix();
                              //a bit for each side of each plane of the volume where a corner is
      unsigned int sides = 0;
      for(int j = 8; j; j--, corner++){
         S_vector v = *corner * m;
         if(v.x < 1.0f)
            sides |= 1;
         if(v.x > -1.0f)
            sides |= 2;
         if(v.y < 1.0f)
            sides |= 4;
         if(v.y > -1.0f)
            sides |= 8;
         if(v.z > 0.0f)
            sides |= 0x10;
         if(v.z < 1.0f)
            sides |= 0x20;
      }
      if(sides != 0x3f)
         continue;
      I3D_object *obj = (I3D_object*)*rec;
      if(!obj->mesh)
         continue;
      I3D_mesh_level *level = obj->mesh->GetLOD(obj->GetCurrLOD());
      if(!level)
         continue;
      obj = (I3D_object*)*rec;
      if(obj->visual_type == I3D_VISUAL_SINGLEMESH || obj->visual_type == I3D_VISUAL_SINGLEMORPH){
                              //skinned vertices
         if(obj->vis_flags & VISF_0040){
            ClipMesh(((I3D_singlemesh*)*rec)->GetVertices((*rec)->GetCurrLOD()), level->num_vertices, level->fgroups,
               level->NumFaces(), obj->vis_flags & VISF_PROJECTOR_2);
         }else{
            const S_matrix &m_geo = (*rec)->GetGeoMatrix();
            ClipMesh(((I3D_singlemesh*)*rec)->GetVertices((*rec)->GetCurrLOD()), level->num_vertices, level->fgroups,
               level->NumFaces(), (*rec)->vis_flags & VISF_PROJECTOR_2, m_geo);
         }
      }else{
         if(obj->vis_flags & VISF_0040)
            ClipMesh((LS3DVERTEX*)level->LockVertices(0), level->num_vertices, level->fgroups, level->NumFaces(),
               obj->vis_flags & VISF_PROJECTOR_2);
         else
            ClipMesh((LS3DVERTEX*)level->LockVertices(0), level->num_vertices, level->fgroups, level->NumFaces(),
               (*rec)->vis_flags & VISF_PROJECTOR_2, (*rec)->GetGeoMatrix());
      }
   }
   if(!ClippedVertNum){
      num_vertices = 0;
      return;
   }
                              //the vertices: in vb when locked, else in system memory
   LVERTEX *vtx;
   if(projector_lock){
      if(vertices){
         delete[] vertices;
         vertices = NULL;
         alloc_vertices = 0;
         delete[] indices;
         indices = NULL;
         alloc_faces = 0;
      }
      if(alloc_vertices < ClippedVertNum || !vb.vb){
         cVBMan.m_Free(vb);
         alloc_vertices = ClippedVertNum + 8;
         if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_SOFTWAREPROCESSING, sizeof(LVERTEX),
            alloc_vertices, vb, VF_LVERTEX, false)){
            alloc_vertices = 0;
            vb.vbuf = NULL;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessRecList()  ClippedVertNum:%d", ClippedVertNum);
            return;
         }
      }
      vtx = (LVERTEX*)vb.vbuf->m_Lock(vb.base_index, 0);
   }else{
      if(vb.vbuf){
         cVBMan.m_Free(vb);
         vb.vbuf = NULL;
         alloc_vertices = 0;
         cIBMan.m_Free(ib);
         ib.ibuffer = NULL;
         alloc_faces = 0;
      }
      if(alloc_vertices < ClippedVertNum){
         delete[] vertices;
         alloc_vertices = ClippedVertNum + 16;
         if(alloc_vertices < 100)
            alloc_vertices = 100;
         vertices = new LVERTEX[alloc_vertices];
         if(!vertices){
            alloc_vertices = 0;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessRecList()  ClippedVertNum:%d", ClippedVertNum);
            return;
         }
      }
      vtx = vertices;
   }
   num_vertices = ClippedVertNum;
   const S_vector *src = pClippedVerts;
   int i;
   if(orthogonal){
      switch(mode){
      case PRJMODE_ADD_FADE_DEPTH:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_ORTHO();
            PRJ_FADE_DEPTH();
            PRJ_COLOR_FADE();
         }
         break;
      case PRJMODE_ADD_FADE_MIDDLE:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_ORTHO();
            PRJ_FADE_MIDDLE();
            PRJ_COLOR_FADE();
         }
         break;
      case PRJMODE_ALPHA_FADE_DEPTH:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_ORTHO();
            PRJ_FADE_DEPTH();
            PRJ_ALPHA_FADE();
         }
         break;
      case PRJMODE_ALPHA_FADE_MIDDLE:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_ORTHO();
            PRJ_FADE_MIDDLE();
            PRJ_ALPHA_FADE();
         }
         break;
      default:
         {
                              //original bug: alpha under 1 is not scaled to 0 - 255
            unsigned int diffuse = PRJ_ARGB(FloatToInt((alpha < 1.0f) ? alpha : 255.0f), FloatToInt(color.x * 255.0f),
               FloatToInt(color.y * 255.0f), FloatToInt(color.z * 255.0f));
            for(i = num_vertices; i; i--, vtx++, src++){
               PRJ_VERTEX_ORTHO();
               vtx->diffuse = diffuse;
            }
         }
         break;
      }
   }else{
      switch(mode){
      case PRJMODE_ADD_FADE_DEPTH:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_PERSP();
            PRJ_FADE_DEPTH();
            PRJ_COLOR_FADE();
         }
         break;
      case PRJMODE_ADD_FADE_MIDDLE:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_PERSP();
            PRJ_FADE_MIDDLE();
            PRJ_COLOR_FADE();
         }
         break;
      case PRJMODE_ALPHA_FADE_DEPTH:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_PERSP();
            PRJ_FADE_DEPTH();
            PRJ_ALPHA_FADE();
         }
         break;
      case PRJMODE_ALPHA_FADE_MIDDLE:
         for(i = num_vertices; i; i--, vtx++, src++){
            PRJ_VERTEX_PERSP();
            PRJ_FADE_MIDDLE();
            PRJ_ALPHA_FADE();
         }
         break;
      default:
         {
                              //original bug: alpha under 1 is not scaled to 0 - 255
            unsigned int diffuse = PRJ_ARGB(FloatToInt((alpha < 1.0f) ? alpha : 255.0f), FloatToInt(color.x * 255.0f),
               FloatToInt(color.y * 255.0f), FloatToInt(color.z * 255.0f));
            for(i = num_vertices; i; i--, vtx++, src++){
               PRJ_VERTEX_PERSP();
               vtx->diffuse = diffuse;
            }
         }
         break;
      }
   }
                              //the faces: part 0 (opaque materials), then part 1 (transparent ones)
   unsigned short *face_vi;
   if(projector_lock){
      if(alloc_faces < ClippedFaceNum + ClippedFaceNumA){
         alloc_faces = ClippedFaceNum + ClippedFaceNumA + 4;
         if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, alloc_faces * 3, ib)){
            alloc_faces = 0;
            ib.ibuffer = NULL;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessRecList()  ClippedFaceNum+ClippedFaceNumA:%d",
               ClippedFaceNum + ClippedFaceNumA);
            return;
         }
      }
      face_vi = ib.ibuffer->m_Lock(ib.base_index, 0);
   }else{
      if(alloc_faces < ClippedFaceNumA + ClippedFaceNum){
         delete[] indices;
         alloc_faces = ClippedFaceNumA + ClippedFaceNum + 16;
         if(alloc_faces < 100)
            alloc_faces = 100;
         indices = new unsigned short[alloc_faces * 3];
         if(!indices){
            alloc_faces = 0;
            dbgPrintf("!! Out of memory  I3D_shadow::ProcessRecList()  ClippedFaceNum+ClippedFaceNumA:%d",
               ClippedFaceNum + ClippedFaceNumA);
            return;
         }
      }
      face_vi = indices;
   }
   memcpy(face_vi, pClippedFaces, ClippedFaceNum * sizeof(I3D_triface));
   num_faces[0] = ClippedFaceNum;
   memcpy(face_vi + ClippedFaceNum * 3, pClippedFacesA, ClippedFaceNumA * sizeof(I3D_triface));
   num_faces[1] = ClippedFaceNumA;
                              //sort position of part 1 (original bug: ClippedVertACnt is never counted, so this
                              // is never done)
   if(ClippedVertACnt > 0){
      const S_matrix &m_geo = GetGeoMatrix();
      S_vector center = ClippedVertAPos * (1.0f / (float)ClippedVertACnt);
      sort_pos = center * m_geo;
   }
   if(!render_fg){
      render_fg = new RENDER_FG_HELP_STRUCT[2];
      if(!render_fg){
                              //original bug: num_vertices stays set (AddToRenderList uses render_fg)
         alloc_vertices = 0;
         dbgPrintf("!! Out of memory  I3D_projector::ProcessRecList()");
         return;
      }
      render_fg[0].clip = 1;
      render_fg[0].vis = this;
      render_fg[0].fgroup = NULL;
      render_fg[1].clip = 1;
      render_fg[1].vis = this;
      render_fg[1].fgroup = NULL;
      render_fg[1].texture = NULL;
   }
}

//----------------------------

// LS3DF 0x10048060
void I3D_projector::ProcessProjector(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      ++change_count;
   if(projector_lock)
      prj_flags |= PRJF_USE_BUFFERS;
   num_receivers = 0;
   I3D_object **receiver = recList;
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   const unsigned int sector_group_bits = sector->group_bits;
                              //find the visuals in the render list that the projector shines on
   const RENDER_FG_HELP_STRUCT *fg = AddFGHlpStruct.fgroups.data;
   I3D_visual *vis = NULL;
   for(int i = AddFGHlpStruct.fgroups.count; i--; fg++){
                              //the same visual often comes in a row
      if(vis == fg->vis)
         continue;
      vis = fg->vis;
      if(!vis)
         continue;
      switch(vis->visual_type){
      case I3D_VISUAL_LIT_OBJECT:
      case I3D_VISUAL_MORPH:
      case I3D_VISUAL_SINGLEMESH:
      case I3D_VISUAL_SINGLEMORPH:
      case I3D_VISUAL_OBJECT:
         break;
      default:
         continue;
      }
      if(!(vis->vis_flags & VISF_PROJECTOR_1))
         continue;
      if(fg->sector != sector && !(fg->sector->group_bits & sector_group_bits))
         continue;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
                              //the world boxes must overlap
      if(!(vis->bound_volume_w.bbox.min.x > bound_volume_w.bbox.max.x) &&
         !(vis->bound_volume_w.bbox.min.y > bound_volume_w.bbox.max.y) &&
         !(vis->bound_volume_w.bbox.min.z > bound_volume_w.bbox.max.z) &&
         !(vis->bound_volume_w.bbox.max.x < bound_volume_w.bbox.min.x) &&
         !(vis->bound_volume_w.bbox.max.y < bound_volume_w.bbox.min.y) &&
         !(vis->bound_volume_w.bbox.max.z < bound_volume_w.bbox.min.z)){
         *receiver++ = (I3D_object*)vis;
         if(++num_receivers >= MAX_PROJECTOR_RECEIVERS){
            dbgPrintf("!! Maximum projector receivers reached:%d", MAX_PROJECTOR_RECEIVERS);
            break;
         }
      }
   }
   if(!num_receivers){
      num_vertices = 0;
      return;
   }
                              //the projections must be made again if the receivers changed
   int receivers_sum = 0;
   receiver = recList;
   for(int j = num_receivers; j--; receiver++){
      I3D_visual *vis = *receiver;
      int extra = (vis->vis_flags & VISF_0010) ? 0 : ((I3D_object*)vis)->curr_lod;
      receivers_sum += vis->change_count + extra;
   }
   if(last_change_count != change_count || num_receivers != last_num_receivers ||
      receivers_sum != last_receivers_sum){
      last_change_count = change_count;
      last_num_receivers = num_receivers;
      last_receivers_sum = receivers_sum;
      ProcessRecList();
      AddToRenderList();
   }else{
      if(!num_vertices)
         return;
      AddToRenderList();
   }
}

//----------------------------

                              //state of MakeProjection for FindReceiversR (names are guesses)
static unsigned int mp_flags; //LS3DF 0x101b45f8, MPF_...
static const I3D_bbox *mproj_bbox;  //LS3DF 0x101b460c, world box of the projector (hash-fitted name)
static I3D_sector *mp_sector; //LS3DF 0x101b4610, sector of the projector
static I3D_object **mp_rec; //LS3DF 0x101b4624, next free entry in recList (hash-fitted name)
static unsigned int pr_group_mask;  //LS3DF 0x101b4628, group bits of mp_sector (hash-fitted name)

void FindReceiversR(I3D_frame *frm);

// LS3DF 0x100482c0
void I3D_projector::MakeProjection(unsigned int flags, I3D_frame *root){
   if(!sector){
      I3D_frame *frm = parent;
      do{
         if(!frm)
            return;
         if(frm->type == FRAME_SECTOR)
            break;
         frm = frm->parent;
      }while(true);
      sector = (I3D_sector*)frm;
   }
   mp_sector = sector;
   projector_lock = LOCKLEVEL_FULL;
   prj_flags |= PRJF_USE_BUFFERS;
   num_receivers = 0;
   mp_rec = recList;
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   mproj_bbox = &bound_volume_w.bbox;
   mp_flags = flags;
   pr_group_mask = sector->group_bits;
   if(root)
      FindReceiversR(root);
   else
   if(flags & MPF_OWN_SECTOR)
      FindReceiversR(sector);
   else{
                              //the whole scene
      I3D_scene *scene = sector->scene;
      if(!scene){
         num_vertices = 0;
         return;
      }
      FindReceiversR(scene->primary_sector);
      if(flags & MPF_OMNI_SECTOR)
         FindReceiversR(scene->extra_sectors[1]);
   }
   if(!num_receivers){
      num_vertices = 0;
      return;
   }
   ProcessRecList();
}

//----------------------------
// Add the visuals in frm's subtree that the projector shines on to recList (name is ours).
// LS3DF 0x100483e0
void FindReceiversR(I3D_frame *frm){
   if(!frm->IsOn())
      return;
   const I3D_bbox &bbox = frm->GetHRBoundVolW().bbox;
                              //the world boxes must overlap
   if(bbox.min.x > mproj_bbox->max.x || bbox.min.y > mproj_bbox->max.y || bbox.min.z > mproj_bbox->max.z ||
      bbox.max.x < mproj_bbox->min.x || bbox.max.y < mproj_bbox->min.y || bbox.max.z < mproj_bbox->min.z)
      return;
   switch(frm->GetType()){
   case FRAME_VISUAL:
      {
         I3D_visual *vis = (I3D_visual*)frm;
         switch(vis->visual_type){
         case I3D_VISUAL_LIT_OBJECT:
         case I3D_VISUAL_MORPH:
         case I3D_VISUAL_SINGLEMESH:
         case I3D_VISUAL_SINGLEMORPH:
         case I3D_VISUAL_OBJECT:
            if(!(vis->vis_flags & VISF_PROJECTOR_1))
               break;
            if(!(vis->vis_flags & VISF_40000))
               vis->UpdateWBoundProc();
            if(!(vis->bound_volume_w.bbox.min.x > mproj_bbox->max.x) &&
               !(vis->bound_volume_w.bbox.min.y > mproj_bbox->max.y) &&
               !(vis->bound_volume_w.bbox.min.z > mproj_bbox->max.z) &&
               !(vis->bound_volume_w.bbox.max.x < mproj_bbox->min.x) &&
               !(vis->bound_volume_w.bbox.max.y < mproj_bbox->min.y) &&
               !(vis->bound_volume_w.bbox.max.z < mproj_bbox->min.z)){
               *mp_rec++ = (I3D_object*)vis;
               if(++num_receivers >= MAX_PROJECTOR_RECEIVERS)
                  dbgPrintf("!! Maximum projector receivers reached:%d", MAX_PROJECTOR_RECEIVERS);
            }
            break;
         }
      }
      break;
   case FRAME_SECTOR:
                              //other sectors only if they share a group bit
      if(frm != mp_sector){
         if(mp_flags & MPF_OWN_SECTOR)
            return;
         if(!(((I3D_sector*)frm)->group_bits & pr_group_mask))
            return;
      }
      break;
   case FRAME_MODEL:
      if(mp_flags & MPF_NO_MODELS)
         return;
      break;
   }
   if(!(mp_flags & MPF_NO_CHILDREN)){
      for(I3D_frame *child = frm->GetFirstChild(); child; child = child->GetNextSibling())
         FindReceiversR(child);
   }
}

//----------------------------

// LS3DF 0x100485f0
void I3D_projector::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   if(!num_vertices)
      return;
   setNewColorOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
   setNewAlphaState(ALPHASTATE_BLEND);
   if(mode == PRJMODE_ADD || mode == PRJMODE_ADD_FADE_DEPTH || mode == PRJMODE_ADD_FADE_MIDDLE)
      setNewBlendState(BLENDSTATE_ADD);
   else{
      setNewBlendState(BLENDSTATE_ALPHA);
      setNewAlphaOp(D3DTOP_MODULATE);
   }
   setNewCullState(D3DCULL_CCW);
   setNewClipState(CLIPSTATE_ON);
   if(texture)
      m_pD3DDevice8->SetTexture(0, texture->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, material->GetTexture()->d3d_texture);
   pGlobalIGraph->SetWorldMatrix(GetMatrix());
   setNewZBias(RSProjValue);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                              //part 0 is the entry with a texture (AddToRenderList sets only render_fg[0].texture)
   if(prj_flags & PRJF_USE_BUFFERS){
      SetVertexFormat(VF_LVERTEX);
      if(fg->texture){
         m_pD3DDevice8->SetStreamSource(0, vb.vb, sizeof(LVERTEX));
         m_pD3DDevice8->SetIndices(ib.ib, vb.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_vertices, ib.base_index, num_faces[0]);
      }else{
                              //unlike the other path, part 1 moves the base vertex, not the first index
         m_pD3DDevice8->SetStreamSource(0, vb.vb, sizeof(LVERTEX));
         m_pD3DDevice8->SetIndices(ib.ib, vb.base_index + num_faces[0] * 3);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_vertices, ib.base_index, num_faces[1]);
      }
   }else{
      if(fg->texture)
         pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, indices, num_faces[0], vertices,
            ST_LVERTEX);
      else
         pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, indices + num_faces[0] * 3,
            num_faces[1], vertices, ST_LVERTEX);
   }
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

//----------------------------
// LS3DF 0x10048960
void I3D_projector::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &orthogonal, 1);
   dtaRead(LoadImageHandle, &mode, 1);
   int mat_id = 0;
   dtaRead(LoadImageHandle, &mat_id, 2);
   if(mat_id > LoadMaterialu){
      dbgPrintf("!! Invalid material ID:%d  materialu:%d  I3D_projector::LoadImage() %s",
         mat_id, LoadMaterialu, ImageFileName);
      ImageErrFlg = I3DERR_FILECORRUPTED;
      return;
   }
   material = LoadMaterialy[mat_id - 1];
   ++material->ref;
}

//----------------------------

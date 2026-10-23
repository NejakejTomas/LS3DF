#include "I3D\I3d_projector.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\render.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_camera.h"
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

                              //LS3DF 0x101b45fc; its dynamic initializer (0x10048040) comes after
                              // ProcessRecList in LS3DF, so the original defines it there (name is a guess)
static S_vector projector_zero_vector(0.0f, 0.0f, 0.0f);

//----------------------------

// LS3DF 0x10045e30
I3D_projector::I3D_projector(){
   unknown_1d4 = I3D_VISUAL_PROJECTOR;
   orthogonal = true;
   texture = NULL;
   bound_volume.bbox = I3D_bbox(S_vector(-1.0f, -1.0f, 0.0f), S_vector(1.0f, 1.0f, 1.0f));
   material = NULL;
   range = 100.0f;
   alpha = 1.0f;
   reverse_factor = .5f;
   vertices = NULL;
   unknown_20c = 0;
   num_vertices = 0;
   indices = NULL;
   unknown_230 = 0;
   num_faces[0] = 0;
   num_faces[1] = 0;
   render_fg = NULL;
   projector_lock = (I3D_LOCK)0;
                              //sphere around the box
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, .5f);
   bound_volume.bsphere.radius = (float)sqrt(1.0 + 1.0 + .5 * .5);
   unknown_240 = projector_zero_vector;
   color = UnitVector;
   mode = (PROJECTOR_MODE)0;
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
   switch(prj->unknown_1d4){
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
      float dist = unknown_240.z * fp.normals[0].z + unknown_240.y * fp.normals[0].y +
         unknown_240.x * fp.normals[0].x + fp.d[0];
      render_fg[1].sort_key = (FloatToInt(dist * 100.0f) & 0x3fffffff) | 0x80000000;
      AddFGHlpStruct.fgroups.push_back(render_fg[1]);
      ++AddFGHlpStruct.num_alpha;
   }
}

                              //projectors to process this frame (LS3DF 0x101b4614; filled by m_AddFGroups)
static C_list<I3D_projector*> projector_list(32);

//----------------------------

                              //not 100%: the search of the sector parent, as in MakeProjection; the rest is the
                              // same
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
      I3D_frame *frm;
      for(frm = parent; ; frm = frm->parent){
         if(!frm)
            return;
         if(frm->type == FRAME_SECTOR)
            break;
      }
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
static I3D_visual *recList[MAX_PROJECTOR_RECEIVERS];

// LS3DF 0x10048060
void I3D_projector::ProcessProjector(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      ++change_count;
   if(projector_lock)
      prj_flags |= PRJF_USE_BUFFERS;
   num_receivers = 0;
   I3D_visual **receiver = recList;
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
      switch(vis->unknown_1d4){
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
      if(!(vis->unknown_184.bbox.min.x > unknown_184.bbox.max.x) &&
         !(vis->unknown_184.bbox.min.y > unknown_184.bbox.max.y) &&
         !(vis->unknown_184.bbox.min.z > unknown_184.bbox.max.z) &&
         !(vis->unknown_184.bbox.max.x < unknown_184.bbox.min.x) &&
         !(vis->unknown_184.bbox.max.y < unknown_184.bbox.min.y) &&
         !(vis->unknown_184.bbox.max.z < unknown_184.bbox.min.z)){
         *receiver++ = vis;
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
      int extra = (vis->vis_flags & VISF_0010) ? 0 : ((I3D_object*)vis)->unknown_20c;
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
static const I3D_bbox *mp_bbox;  //LS3DF 0x101b460c, world box of the projector
static I3D_sector *mp_sector; //LS3DF 0x101b4610, sector of the projector
static I3D_visual **mp_receiver; //LS3DF 0x101b4624, next free entry in recList
static unsigned int mp_group_bits;  //LS3DF 0x101b4628, group bits of mp_sector

void FindReceiversR(I3D_frame *frm);

                              //not 100%: the search of the sector parent is VC6's usual loop with the test at
                              // the bottom; LS3DF tests at the top and jumps back (as in I3D_shadow::UpdateV)
// LS3DF 0x100482c0
void I3D_projector::MakeProjection(unsigned int flags, I3D_frame *root){
   if(!sector){
      I3D_frame *frm;
      for(frm = parent; ; frm = frm->parent){
         if(!frm)
            return;
         if(frm->type == FRAME_SECTOR)
            break;
      }
      sector = (I3D_sector*)frm;
   }
   mp_sector = sector;
   projector_lock = (I3D_LOCK)3;
   prj_flags |= PRJF_USE_BUFFERS;
   num_receivers = 0;
   mp_receiver = recList;
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   mp_bbox = &unknown_184.bbox;
   mp_flags = flags;
   mp_group_bits = sector->group_bits;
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
                              //byte read as in LS3DF
   if(!(*(unsigned char*)&frm->frm_flags & FRMF_ON))
      return;
   const I3D_bbox &bbox = frm->GetHRBoundVolW().bbox;
                              //the world boxes must overlap
   if(bbox.min.x > mp_bbox->max.x || bbox.min.y > mp_bbox->max.y || bbox.min.z > mp_bbox->max.z ||
      bbox.max.x < mp_bbox->min.x || bbox.max.y < mp_bbox->min.y || bbox.max.z < mp_bbox->min.z)
      return;
   switch(frm->type){
   case FRAME_VISUAL:
      {
         I3D_visual *vis = (I3D_visual*)frm;
         switch(vis->unknown_1d4){
         case I3D_VISUAL_LIT_OBJECT:
         case I3D_VISUAL_MORPH:
         case I3D_VISUAL_SINGLEMESH:
         case I3D_VISUAL_SINGLEMORPH:
         case I3D_VISUAL_OBJECT:
            if(!(vis->vis_flags & VISF_PROJECTOR_1))
               break;
            if(!(vis->vis_flags & VISF_40000))
               vis->UpdateWBoundProc();
            if(!(vis->unknown_184.bbox.min.x > mp_bbox->max.x) &&
               !(vis->unknown_184.bbox.min.y > mp_bbox->max.y) &&
               !(vis->unknown_184.bbox.min.z > mp_bbox->max.z) &&
               !(vis->unknown_184.bbox.max.x < mp_bbox->min.x) &&
               !(vis->unknown_184.bbox.max.y < mp_bbox->min.y) &&
               !(vis->unknown_184.bbox.max.z < mp_bbox->min.z)){
               *mp_receiver++ = vis;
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
         if(!(((I3D_sector*)frm)->group_bits & mp_group_bits))
            return;
      }
      break;
   case FRAME_MODEL:
      if(mp_flags & MPF_NO_MODELS)
         return;
      break;
   }
   if(!(mp_flags & MPF_NO_CHILDREN)){
      for(I3D_frame *child = frm->first_child; child; child = child->next_sibling)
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
   setNewAlphaState((ALPHA_STATE)1);
   if(mode == 0 || mode == 4 || mode == 8)
      setNewBlendState((BLEND_STATE)2);
   else{
      setNewBlendState((BLEND_STATE)0);
      setNewAlphaOp(D3DTOP_MODULATE);
   }
   setNewCullState(D3DCULL_CCW);
   setNewClipState((CLIP_STATE)1);
   if(texture)
      m_pD3DDevice8->SetTexture(0, texture->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, material->GetTexture()->d3d_texture);
   pGlobalIGraph->SetWorldMatrix(GetMatrix());
   setNewZBias(projector_rs54);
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

                              //mock: does nothing; the real code projects the texture onto the visuals. Out of
                              // address order: defined before ProcessProjector, VC6 drops the call to the empty
                              // function
// LS3DF mock 0x10046960
void I3D_projector::ProcessRecList(){
   OutputDebugString("void I3D_projector::ProcessRecList()\n");
}

//----------------------------

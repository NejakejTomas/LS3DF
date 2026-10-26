#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_dummy.h"
#include "I3D\I3d_portal.h"
#include "IGraph\IGraph.h"
#include "IGraph\IGraph_i.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_interpolator.h"
#include "I3D\I3d_shadow.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_billboard.h"
#include "ISnd\IS_driver.h"
#include "ISnd\IS_3Dlistener.h"
#include "eax\eax.h"
#include "IGraph\ITexture.h"
#include "I3D\Load.h"
#include "I3D\render.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"

                              //LS3D publics (defined elsewhere)
extern const S_matrix *pViewProjMatrix;
extern int renderState[];     //I3d_driver.cpp
extern int driverTickTime;    //I3d_driver.cpp

                              //I3D_light::mode flag: the light lights the GetLightness points (name not known)
#define LIGHT_MODE_0040       0x40
                              //I3D_light::ltype values used by GetLightness (Insanity3D names, LS3DF values)
#define LIGHT_POINT           1
#define LIGHT_DIRECTIONAL     3
#define LIGHT_AMBIENT         4
                              //TestColGeo flags used by GetLightness (names not known)
#define COLF_LIGHT_TEST       0x21000000
#define COLF_DIRECTIONAL      0x00040000

                              //scene statics (names are guesses)
static int num_scenes;        //LS3DF 0x101b4f10, scenes that exist
static ITexture *snow_texture;   //LS3DF 0x101b4f18, "Snow.tga", made by the first scene
static COMPLETE_VB_STRUCT ws_vertices;   //LS3DF 0x101b4efc, vertices of the weather system
static I3D_scene *ws_colors_scene;  //LS3DF 0x101b4f08, scene whose colors and UVs are in ws_vertices
static int ws_num_allocated;  //LS3DF 0x101b4f0c, elements ws_vertices has room for
static int ws_num_drawn;      //LS3DF 0x101b4f14, elements filled into ws_vertices by m_UpdateWeatherSystem
                              //sectors near the camera (m_UpdateWeatherSystem)
// LS3DF 0x10048a00 `dynamic initializer for 'ws_sectors''
static C_list<I3D_sector*> ws_sectors;   //LS3DF 0x101b4e4c
                              //not used by LS3DF (only constructed and destroyed); element type and name not
                              // known (4-byte elements: grow step 32)
// LS3DF 0x10048a50 `dynamic initializer for 'unused_list''
static C_list<void*> unused_list;  //LS3DF 0x101b4e60
// LS3DF 0x10048aa0 `dynamic initializer for 'default_sound_props''
static S_sector_sound_properties default_sound_props;   //LS3DF 0x101b4e78
                              //vertices of one weather element: 4 triangles around its position
#define WE_NUM_VERTICES       12

//----------------------------

// LS3DF 0x10048ab0
I3D_scene::I3D_scene():
   tick_frames(32),
   shadows(32),
   mirrors(32),
   frames(32),
   lensflares(32),
   ws_elements(1),
   ws_dummies(1)
{
   type = FRAME_SCENE;
   ipol_set = NULL;
   scn_callback_user = 0;
   scn_callback = NULL;
   bg_color = S_vector(0.0f, .5f, .4f);
   backdrop_range_n = 1.0f;
   backdrop_range_f = 10000.0f;
   current_camera = NULL;
   num_portals = 0;
   portal_ring = NULL;
   portal_version = 0;
   num_sectors = 0;
   first_sector = NULL;
   sector_version = 0;
   num_occluders = 0;
   occluder_ring = NULL;
   unknown_274 = false;
   occl_lists_dirty = false;
   num_areas = 0;
   area_ring = NULL;
   areas_changed = false;
   listener = NULL;
   frm_flags |= FRMF_POS_LOCKED;
                              //box of the special sectors
   static const I3D_bbox sector_bbox(S_vector(-10000.0f, -10000.0f, -10000.0f),
      S_vector(10000.0f, 10000.0f, 10000.0f));
                              //special sectors (not checked for NULL)
   primary_sector = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   primary_sector->I3D_frame::SetName("Primary sector");
   primary_sector->scene = this;
   primary_sector->sct_flags |= SCTF_NO_SUGGEST;
   primary_sector->frm_flags |= FRMF_POS_LOCKED;
   primary_sector->SetHRBBox(sector_bbox);

   extra_sectors[0] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[0]->I3D_frame::SetName("Backdrop sector");
   extra_sectors[0]->scene = this;
   extra_sectors[0]->sct_flags |= SCTF_KEEP_FRAMES;
   extra_sectors[0]->frm_flags |= FRMF_POS_LOCKED;
   extra_sectors[0]->SetHRBBox(sector_bbox);

   extra_sectors[1] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[1]->I3D_frame::SetName("Omni sector");
   extra_sectors[1]->scene = this;
   extra_sectors[1]->sct_flags |= SCTF_KEEP_FRAMES_2;
   extra_sectors[1]->frm_flags |= FRMF_POS_LOCKED;

   extra_sectors[2] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[2]->I3D_frame::SetName("Near sector");
   extra_sectors[2]->scene = this;
   extra_sectors[2]->sct_flags |= SCTF_NEAR;
   extra_sectors[2]->frm_flags |= FRMF_POS_LOCKED;

   SetRect((RECT*)&viewport_l, 0, 0, pGlobalIGraph->Scrn_sx(), pGlobalIGraph->Scrn_sy());
   ++num_scenes;
   ws_flags = 0;
   WeatherSystemReset();
   if(!snow_texture)
      pGlobalIGraph->CreateITexture("Snow.tga", NULL, 2, &snow_texture);
   default_sound_props.SetupDefaults();
}

//----------------------------

// LS3DF 0x10048ed0
I3D_scene::~I3D_scene(){
   Close();
   if(current_camera){
      current_camera->scene = NULL;
      current_camera->curr_sector = NULL;
      current_camera->Release();
      current_camera = NULL;
   }
   if(primary_sector)
      primary_sector->Release();
   if(extra_sectors[0])
      extra_sectors[0]->Release();
   if(extra_sectors[1])
      extra_sectors[1]->Release();
   if(extra_sectors[2])
      extra_sectors[2]->Release();
   delete listener;
   if(--num_scenes <= 0){
      if(snow_texture){
         snow_texture->Release();
         snow_texture = NULL;
      }
      if(ws_vertices.vb){
         cVBMan.m_Free(ws_vertices);
         ws_vertices.Clear();
      }
   }
   pI3DDriver->scenes.fast_pop(this);
}

//----------------------------

// LS3DF 0x10049120
I3D_SCENE_CALLBACK_PROC *I3D_scene::SetCallback(I3D_SCENE_CALLBACK_PROC *const cb, unsigned int user){
   if(!cb)
      scn_callback_user = 0;
   else
      scn_callback_user = user;
   I3D_SCENE_CALLBACK_PROC *old_cb = scn_callback;
   scn_callback = cb;
   return old_cb;
}

//----------------------------

// LS3DF 0x10049160
LS3D_RESULT I3D_scene::Render(){
   return pI3DDriver->Render(this);
}

// LS3DF 0x10049180
LS3D_RESULT I3D_scene::EnumFrames(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
   const char *mask) const{
   LS3D_RESULT ir = primary_sector->EnumFrames(proc, user, flags, mask);
   if(ir < I3D_OK)
      return ir;
   if(flags&ENUMF_EXTRA_SECTOR_1){
      ir = extra_sectors[0]->EnumFrames(proc, user, flags, mask);
      if(ir < I3D_OK)
         return ir;
   }
   if(flags&ENUMF_EXTRA_SECTOR_2){
      ir = extra_sectors[1]->EnumFrames(proc, user, flags, mask);
      if(ir < I3D_OK)
         return ir;
   }
   if(flags&ENUMF_EXTRA_SECTOR_3)
      ir = extra_sectors[2]->EnumFrames(proc, user, flags, mask);
   return ir;
}

//----------------------------

// LS3DF 0x10049210
I3D_frame *I3D_scene::FindFrame(const char *name, unsigned int flags) const{
   I3D_frame *frm = primary_sector->GetChildFrame(name, flags);
   if(frm)
      return frm;
   if(flags&ENUMF_EXTRA_SECTOR_1){
      frm = extra_sectors[0]->GetChildFrame(name, flags);
      if(frm)
         return frm;
   }
   if(flags&ENUMF_EXTRA_SECTOR_2){
      frm = extra_sectors[1]->GetChildFrame(name, flags);
      if(frm)
         return frm;
   }
   if(flags&ENUMF_EXTRA_SECTOR_3){
      frm = extra_sectors[2]->GetChildFrame(name, flags);
      if(frm)
         return frm;
   }
   return NULL;
}

//----------------------------

                              //the owner test compares with frm, not with this (bug of the original?)
// LS3DF 0x10049290
void I3D_scene::AddFrame(I3D_frame *const frm){
   if(frm->owner == frm)
      return;
   ++frm->ref;
   frm->DeleteFromOwner();
   frm->owner = this;
   frames.push_back(frm);
   if(frm->type == FRAME_EMITOR){
                              //like AddTickFrame, but the flag is set only for a new entry
      if(tick_frames.exist(frm))
         return;
      tick_frames.push_back(frm);
      frm->frm_flags |= FRMF_TICK;
   }
}
//----------------------------

// LS3DF 0x10049400
LS3D_RESULT I3D_scene::DeleteFrame(I3D_frame *const frm){
   if(frames.fast_pop(frm)){
      frm->owner = NULL;
      if(frm->frm_flags&FRMF_TICK){
         frm->frm_flags &= ~FRMF_TICK;
         tick_frames.fast_pop(frm);
      }
      if(frm->ref > 0)
         frm->Release();
      return I3D_OK;
   }
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x10049520
void I3D_scene::SetGlobalColor(const S_vector &color){
   I3D_sector *sct = primary_sector;
   int i = sct->lights.size();
   I3D_light **lights = &sct->lights[0];
   while(i--)
      lights[i]->SetColor(color);
}

//----------------------------

// LS3DF 0x10049560
float I3D_scene::GetLightness(const S_vector &pos, I3D_sector *sct, unsigned int flags, I3D_frame *const frm){
   if(!sct){
      sct = GetSector(pos, NULL);
      if(!sct)
         return 0.0f;
   }
   float ambient = 0.0f;
   float light = 0.0f;
   I3D_light *const *lights = &sct->lights[0];
   for(int i = sct->lights.size(); i--; ){
      I3D_light *lp = lights[i];
      if(!(lp->frm_flags&FRMF_ON))
         continue;
      if(!(lp->mode&LIGHT_MODE_0040))
         continue;
                              //brightness of the light color
      float l = lp->scaled_color.x * .3f + lp->scaled_color.y * .6f + lp->scaled_color.z * .1f;
      switch(lp->ltype){
      case LIGHT_AMBIENT:
         ambient += l;
         break;

      case I3DLIGHT_SPOT:
         {
                              //cone
            S_vector dir = pos - lp->world_pos;
            dir.Normalize();
            float cos_angle = dir.Dot(lp->world_dir);
            if(cos_angle <= lp->cos_cone_out)
               break;
            if(cos_angle <= lp->cos_cone_in)
               l *= (cos_angle - lp->cos_cone_out) * lp->cone_k;
         }
                              //flow...
      case LIGHT_POINT:
         {
                              //range
            float dist = (pos - lp->world_pos).Magnitude();
            if(dist >= lp->range_f)
               break;
            if(dist > lp->range_n)
               l *= (lp->range_f - dist) / (lp->range_f - lp->range_n);
         }
                              //flow...
      default:
         if(flags&1){
                              //shadow: is anything between the point and the light?
            S_vector dir;
            unsigned int col_flags = COLF_LIGHT_TEST;
            if(lp->ltype == LIGHT_DIRECTIONAL){
               dir = S_vector(-lp->world_dir.x, -lp->world_dir.y, -lp->world_dir.z);
               col_flags = COLF_LIGHT_TEST | COLF_DIRECTIONAL;
            }else
               dir = lp->world_pos - pos;
            if(TestColGeo(pos, dir, col_flags, NULL, NULL, NULL, NULL, NULL, frm, 0))
               break;
         }
         light += l;
         break;

      case 0: case 5: case 6: case 7:
         break;
      }
   }
   float ret = light + ambient;
   if(ret < 0.0f)
      return 0.0f;
   return (ret < 1.0) ? ret : 1.0;
}

//----------------------------

// LS3DF 0x100499a0
void I3D_scene::SetActiveCamera(I3D_camera *cam){
   if(current_camera == cam)
      return;
   if(current_camera){
      current_camera->scene = NULL;
      current_camera->curr_sector = NULL;
      current_camera->Release();
   }
   current_camera = cam;
   if(cam){
      cam->ref++;
      current_camera->scene = this;
      const S_matrix &m = current_camera->GetMatrix();
      current_camera->curr_sector = GetSector(*(const S_vector*)m.m[3], NULL);
   }
}

//----------------------------

// LS3DF 0x10049a30
LS3D_RESULT I3D_scene::UnmapScreenPoint(int x1, int y1, S_vector &pos, S_vector &dir) const{
   if(!current_camera)
      return I3DERR_NOTINITIALIZED;
                              //screen position relative to the screen center (-1 .. 1)
   float half_sx = pGlobalIGraph->Scrn_sx() * .5f;
   float half_sy = pGlobalIGraph->Scrn_sy() * .5f;
   float x = ((float)x1 - half_sx) / half_sx;
   float y = ((float)y1 - half_sy) / half_sy;
   if(current_camera->orthogonal){
                              //orthogonal camera: start on the screen plane, look along the camera's z axis
      float s = 1.0f / current_camera->ortho_scale;
      pos = S_vector(x * s, -(y / current_camera->aspect_ratio * s), 0.0f) * current_camera->GetMatrix();
      S_vector cam_dir = (const S_vector&)current_camera->GetMatrix().m[2];
      cam_dir.Normalize();
      dir = cam_dir;
   }else{
                              //perspective camera: start at the camera
      pos = (const S_vector&)current_camera->GetMatrix().m[3];
                              //point on the near plane in camera space
      S_vector near_point(x * current_camera->near_half_x, -(y * current_camera->near_half_y),
         current_camera->range_n);
      S_matrix m = current_camera->unknown_224;
      dir = near_point.RotateByMatrix(m);
      dir.Normalize();
   }
   return I3D_OK;
}
//----------------------------

                              //not 100%: in out->x * rhw LS3DF loads out->x first, we load rhw first
                              // (4 bytes; operand order of the products did not change it)
// LS3DF 0x10049e60
LS3D_RESULT I3D_scene::TransformPoints(const S_vector *in, S_vector4 *out, unsigned int num) const{
   if(!current_camera)
      return I3DERR_NOTINITIALIZED;
   const S_matrix &m_view = current_camera->view_proj;
   float size_half_x = pGlobalIGraph->Scrn_sx() * .5;
   float size_half_y = pGlobalIGraph->Scrn_sy() * .5;
   for(; num; num--, in++, out++){
      float w = pViewProjMatrix->m[0][3] * in->x + pViewProjMatrix->m[1][3] * in->y +
         pViewProjMatrix->m[2][3] * in->z + pViewProjMatrix->m[3][3];
      if(IsAbsMrgZero(w))
         out->w = 1e+16f;
      else
         out->w = 1.0 / w;
      (S_vector&)*out = *in * m_view;
      const float &rhw = out->w;
      out->x = (out->x * rhw + 1.0f) * size_half_x;
      out->y = (1.0f - out->y * rhw) * size_half_y;
   }
   return I3D_OK;
}

//----------------------------

//not 100%: same code; LS3DF keeps the count from the search for the push_back compare and uses edi in
// the search loop, we read the count again
// LS3DF 0x10049f90
void I3D_scene::AddTickFrame(I3D_frame *const frm){
   if(!tick_frames.exist(frm))
      tick_frames.push_back(frm);
   frm->frm_flags |= FRMF_TICK;
}

//----------------------------

// LS3DF 0x1004a050
LS3D_RESULT I3D_scene::DeleteTickFrame(I3D_frame *const frm){
   if(tick_frames.fast_pop(frm)){
      frm->frm_flags &= ~FRMF_TICK;
      return I3D_OK;
   }
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x1004a0e0
void I3D_scene::Tick(int time){
   for(int i = 0; i < tick_frames.size(); i++){
      I3D_frame *frm = tick_frames[i];
      frm->Tick(time);
                              //the frame removed itself from the list, the last one took its place
      if(frm != tick_frames[i])
         --i;
   }
   if(ipol_set)
      ipol_set->Tick(time);
}

//----------------------------

// LS3DF 0x1004a140
I3D_sector *I3D_scene::CreateSector(){
   I3D_sector *sct = new I3D_sector;
   if(!sct)
      return NULL;
   sct->AddToRemoveFromSceneRing(this);
   return sct;
}

//----------------------------

// LS3DF 0x1004a1d0
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector *suggest_sector) const{
   if(suggest_sector && !(suggest_sector->sct_flags&SCTF_NO_SUGGEST)){
      if(suggest_sector->CheckPoint(pos))
         return suggest_sector;
   }
   I3D_sector *sct = first_sector;
   for(int i = num_sectors; i--; sct = sct->next_sector){
      if(sct->CheckPoint(pos))
         return sct;
   }
   return primary_sector;
}

//----------------------------

// LS3DF 0x1004a240
I3D_sector *I3D_scene::GetSector(const S_vector &pos, I3D_sector **sectors, int num_sectors) const{
   for(int i = num_sectors; i--; ){
      if(sectors[i]->CheckPoint(pos))
         return sectors[i];
   }
   return primary_sector;
}

//----------------------------

// LS3DF 0x1004a280
LS3D_RESULT I3D_scene::SetFrameSectorPos(I3D_frame *frm, const S_vector &pos){
                              //find the sector the frame is in
   I3D_frame *prnt;
   for(prnt = frm->parent; prnt; prnt = prnt->parent){
      if(prnt->type == FRAME_SECTOR){
         unsigned int sct_flags = ((I3D_sector*)prnt)->sct_flags;
         if(sct_flags&SCTF_KEEP_FRAMES)
            return I3D_OK;
         if(sct_flags&SCTF_KEEP_FRAMES_2)
            return I3D_OK;
         break;
      }
   }
   I3D_sector *sct = GetSector(pos, NULL);
   if(prnt == sct)
      return I3D_OK;
   return frm->LinkTo(sct, 1);
}

//----------------------------

                              //not 100%: LS3DF has MakeReadySectors inlined (as LS3D); this file compiled
                              // with /Ob2 matches (other functions of the file stay the same)
// LS3DF 0x1004a300
LS3D_RESULT I3D_scene::Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context){
   Close();
   if(!fname)
      return I3D_OK;
   LS3D_RESULT ret = LoadHierarchy(fname, flags, cb, context, primary_sector);
   if(current_camera)
      current_camera->Update();
   MakeReadySectors();
   return ret;
}

//----------------------------

// LS3DF 0x1004a390
void I3D_scene::Close(){
   CloseTextureManager();
   primary_sector->next_visible = NULL;
   extra_sectors[0]->next_visible = NULL;
   extra_sectors[1]->next_visible = NULL;
   extra_sectors[2]->next_visible = NULL;
   CurrentActiveAreaList.clear();
                              //each DeleteSound removes the first sound from the list
   for(int i = primary_sector->sound_list.size(); i; i--)
      primary_sector->DeleteSound(primary_sector->sound_list[0]);
   for(i = lensflares.size(); i--; )
      lensflares[i]->Release();
   lensflares.clear();
   pI3DDriver->sound_fade_sectors.clear();
   tick_frames.clear();
   delete ipol_set;
   ipol_set = NULL;
                              //release the owned frames
   I3D_frame **frm = frames.begin();
   for(i = frames.size(); i; i--, frm++){
      (*frm)->owner = NULL;
      (*frm)->Release();
   }
   frames.reset();
   if(current_camera)
      current_camera->curr_sector = NULL;
   pCurrentCamera = NULL;
   primary_sector->fog_light = NULL;
   extra_sectors[0]->fog_light = NULL;
   pLastCameraSector = NULL;
   pPrevLastCameraSector = NULL;
   primary_sector->sct_flags |= SCTF_SOUND_CHANGED;
   primary_sector->sound_blend = 0;
   primary_sector->sound_blend_time = 0;
   primary_sector->sound_props.SetupDefaults();
   m_pD3DDevice8->ResourceManagerDiscardBytes(0);
   cVBMan.m_FreeAllUnusedVBuffers();
   cIBMan.m_FreeAllUnusedIBuffers();
                              //the shadows stay, without the scene
   I3D_shadow **shd = shadows.begin();
   for(i = shadows.size(); i; i--)
      (*shd++)->scene = NULL;
   shadows.reset();
}

//----------------------------

// LS3DF 0x1004a5a0
void I3D_scene::AddShadow(I3D_shadow *const shd){
   if(shd->scene == this)
      return;
   shadows.push_back(shd);
   shd->scene = this;
}

//----------------------------

// LS3DF 0x1004a640
LS3D_RESULT I3D_scene::DeleteShadow(I3D_shadow *const shd){
   if(shadows.fast_pop(shd)){
      shd->scene = NULL;
      return I3D_OK;
   }
   dbgPrintf("!! frame not found in the list  pS:0x%x   I3D_scene::DeleteShadow(", shd);
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x1004a6f0
void I3D_scene::AddMirror(I3D_mirror *const mir){
   if(mir->scene == this)
      return;
   mirrors.push_back(mir);
   mir->scene = this;
}

//----------------------------

// LS3DF 0x1004a790
LS3D_RESULT I3D_scene::DeleteMirror(I3D_mirror *const mir){
   if(mirrors.fast_pop(mir)){
      mir->scene = NULL;
      return I3D_OK;
   }
   dbgPrintf("!! frame not found in the list  pM:0x%x   I3D_scene::DeleteMirror(", mir);
   return I3DERR_OBJECTNOTFOUND;
}

//----------------------------

// LS3DF 0x1004a840
void I3D_scene::SetBackdropRange(float range_n, float range_f){
   backdrop_range_n = range_n;
   backdrop_range_f = range_f;
}

//----------------------------

// LS3DF 0x1004a880
void I3D_scene::MakeReadySectors(){
   struct EnumHelp{
// LS3DF 0x1004a8c0
      static I3DENUMRET I3DAPI I3D_EnumProc(I3D_frame *frm, unsigned int){
         ((I3D_sector*)frm)->MakeReady();
         return I3DENUMRET_OK;
      }
   };
   EnumFrames(EnumHelp::I3D_EnumProc, 0, ENUMF_SECTOR, NULL);
   int i = num_portals;
   I3D_portal *prt = portal_ring;
   while(i--){
      prt->UpdatePortal();
      prt = prt->ring_prev;
   }
}

//----------------------------

static bool space_world;      //LS3DF 0x101b4e5c, parameter of SetSpace for SetSpaceR (name is a guess)

//----------------------------
// Call SetSpace(space_world) on the objects and lit objects in the hierarchy of frm. Frames with FRMF_TARGET or
// FRMF_INTERPOLATED, models and volumes are skipped with their children. Name is a guess.
// LS3DF 0x1004a950
inline void __fastcall SetSpaceR(I3D_frame *frm){
   if(frm->frm_flags & (FRMF_TARGET | FRMF_INTERPOLATED))
      return;
   if(frm->type == FRAME_VOLUME || frm->type == FRAME_MODEL)
      return;
                              //original bug: the lit object test doesn't check that frm is a visual
   I3D_visual *vis = (I3D_visual*)frm;
   if((frm->type == FRAME_VISUAL && vis->unknown_1d4 == I3D_VISUAL_OBJECT) ||
      vis->unknown_1d4 == I3D_VISUAL_LIT_OBJECT)
      vis->SetSpace(space_world);
   for(I3D_frame *child = frm->first_child; child; child = child->next_sibling)
      SetSpaceR(child);
}

//----------------------------

// LS3DF 0x1004a8d0
void I3D_scene::SetSpace(bool world){
   space_world = world;
   SetSpaceR(primary_sector);
}

//----------------------------

// LS3DF 0x1004a9c0
LS3D_RESULT I3D_scene::SetViewport(unsigned int l, unsigned int t, unsigned int r, unsigned int b){
   viewport_l = l;
   viewport_t = t;
   viewport_r = r;
   viewport_b = b;
   viewport_size_half[0] = (r - l) * .5f;
   viewport_size_half[1] = (int)(t - b) * .5f;
   viewport_center[0] = (int)l + viewport_size_half[0];
   viewport_center[1] = (int)t - viewport_size_half[1];
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004aa50
void I3D_scene::SetViewProjMatrix(const S_matrix &m){
   m_view_proj = m;
   for(int i = 0; i < 4; i++){
      m_view_proj.m[i][0] = viewport_size_half[0] * m.m[i][0];
      m_view_proj.m[i][1] = m.m[i][1] * viewport_size_half[1];
   }
}

//----------------------------

                              //clamp v to the range min .. max
#define CLAMP(v, min, max) if(v < min) v = min; else if(v > max) v = max

// LS3DF 0x1004aaa0
void I3D_scene::m_UpdateSoundProperties(I3D_sector *sct, I3D_sector *prev_sct, float blend){
   if(!listener)
      return;
   const S_sector_sound_properties &sct_props = sct->sound_props;
   bool is_full = false;
   S_sector_sound_properties ssp;
   if(IsAbsMrgZero(1.0 - blend)){
      is_full = true;
      ssp = sct_props;
   }else
   if(!prev_sct)
      ssp.MakeBlend(default_sound_props, sct_props, blend, true);
   else
      ssp.MakeBlend(prev_sct->sound_props, sct_props, blend, true);

   if(pISndDriver->flags & ISNDF_EAX3){
                              //update at most every 100 ms, unless the sector's properties are used fully
      static DWORD last_time = timeGetTime();
      DWORD time = timeGetTime();
      if(is_full || time - last_time > 100){
         S_eax3_listener_properties props;
         props.ulEnvironment = EAX_ENVIRONMENT_UNDEFINED;
         props.ulFlags = EAXLISTENERFLAGS_DEFAULT;
         props.flEnvironmentSize = 7.5f;
         props.lRoomLF = (long)(ssp.unknown_00 * 10000.0f - 10000.0f);
         CLAMP(props.lRoomLF, -10000, 0);
         props.lRoomHF = (long)(ssp.unknown_04 * 10000.0f - 10000.0f);
         CLAMP(props.lRoomHF, -10000, 0);
         props.flDecayTime = ssp.unknown_08 * .001f;
         CLAMP(props.flDecayTime, .1f, 20.0f);
         props.flDecayHFRatio = ssp.unknown_0c * 1.9f + .1f;
         CLAMP(props.flDecayHFRatio, .1f, 2.0f);
         props.lReflections = (long)(ssp.unknown_10 * 11000.0f - 10000.0f);
         CLAMP(props.lReflections, -10000, 1000);
         props.flReflectionsDelay = ssp.unknown_14 * .001f;
         CLAMP(props.flReflectionsDelay, 0.0f, .3f);
         props.lReverb = (long)(ssp.unknown_18 * 12000.0f - 10000.0f);
         CLAMP(props.lReverb, -10000, 2000);
         props.flReverbDelay = ssp.unknown_1c * .001f;
         CLAMP(props.flReverbDelay, 0.0f, .1f);
         props.flEnvironmentDiffusion = ssp.unknown_20;
         CLAMP(props.flEnvironmentDiffusion, 0.0f, 1.0f);
         props.flDecayLFRatio = ssp.unknown_28 * 1.9f + .1f;
         CLAMP(props.flDecayLFRatio, .1f, 2.0f);
         props.lRoom = (long)(ssp.unknown_2c * 10000.0f - 10000.0f);
         CLAMP(props.lRoom, -10000, 0);
         props.flEchoTime = ssp.unknown_30 * .001f;
         CLAMP(props.flEchoTime, .075f, .25f);
         props.flEchoDepth = ssp.unknown_34;
         CLAMP(props.flEchoDepth, 0.0f, 1.0f);
         props.flModulationTime = ssp.unknown_38 * .001f;
         CLAMP(props.flModulationTime, .04f, 4.0f);
         props.flModulationDepth = ssp.unknown_3c;
         CLAMP(props.flModulationDepth, 0.0f, 1.0f);
         props.flRoomRolloffFactor = ssp.unknown_40 * 10.0f;
         CLAMP(props.flRoomRolloffFactor, 0.0f, 10.0f);
         props.flAirAbsorptionHF = ssp.unknown_44 * 100.0f - 100.0f;
         CLAMP(props.flAirAbsorptionHF, -100.0f, 0.0f);
         props.flHFReference = ssp.unknown_48 * 19000.0f + 1000.0f;
         CLAMP(props.flHFReference, 1000.0f, 20000.0f);
         props.flLFReference = ssp.unknown_4c * 980.0f + 20.0f;
         CLAMP(props.flLFReference, 20.0f, 1000.0f);
         props.vReflectionsPan = ssp.unknown_50;
         props.vReverbPan = ssp.unknown_5c;
         listener->SetEAX3Property(DSPROPERTY_EAXLISTENER_ALLPARAMETERS, &props, sizeof(props));
         last_time = time;
      }
   }
   if(prev_sct)
      prev_sct->sct_flags &= ~SCTF_SOUND_CHANGED;
   sct->sct_flags &= ~SCTF_SOUND_CHANGED;
}

//----------------------------

// LS3DF 0x1004b0f0
LS3D_RESULT I3D_scene::SetAnimation(I3D_animation_set *as, unsigned int stage, float blend,
   I3D_ANIMOPTIONS options){

   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   if(!ipol_set){
      ipol_set = new I3D_IPolSet(this);
      if(!ipol_set){
         dbgPrintf("!! Out of memory  I3D_scene::SetAnimation()");
         return I3DERR_OUTOFMEM;
      }
   }
   return ipol_set->SetAnimation(as, stage, blend, options);
}

//----------------------------

// LS3DF 0x1004b1b0
I3D_animation_set *I3D_scene::GetAnimationSet(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return NULL;
   if(!ipol_set)
      return NULL;
   return ipol_set->stages[stage].anim_set;
}

//----------------------------

// LS3DF 0x1004b1e0
void I3D_scene::StopAnimation(unsigned int stage){
   if(stage < IPOL_NUM_STAGES && ipol_set)
      ipol_set->stages[stage].is_on = false;
}

//----------------------------

// LS3DF 0x1004b210
LS3D_RESULT I3D_scene::SetAnimBlend(unsigned int stage, float blend){
   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   I3D_IPolSet *set = ipol_set;
   if(!set)
      return I3DERR_OBJECTNOTFOUND;
   float clamped_blend = blend;
   if(blend < 0.0f)
      clamped_blend = 0.0f;
   else
   if(blend > 1.0f)
      clamped_blend = 1.0f;
   set->stages[stage].blend = clamped_blend;
   set->changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004b290
float I3D_scene::GetAnimBlend(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return 0.0f;
   if(!ipol_set)
      return 0.0f;
   return ipol_set->stages[stage].blend;
}

//----------------------------

// LS3DF 0x1004b2d0
LS3D_RESULT I3D_scene::SetAnimTime(unsigned int stage, int time){
   if(stage >= IPOL_NUM_STAGES)
      return I3DERR_INVALIDPARAMS;
   I3D_IPolSet *set = ipol_set;
   if(!set)
      return I3DERR_OBJECTNOTFOUND;
   set->stages[stage].curr_time = time;
   set->stages[stage].new_time = time;
   set->changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004b310
int I3D_scene::GetAnimTime(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return 0;
   if(!ipol_set)
      return 0;
   return ipol_set->stages[stage].curr_time;
}

//----------------------------

// LS3DF 0x1004b340
bool I3D_scene::AnimIsOn(unsigned int stage) const{
   if(stage >= IPOL_NUM_STAGES)
      return false;
   if(!ipol_set)
      return false;
   return ipol_set->stages[stage].is_on;
}

//----------------------------

// LS3DF 0x1004b370
int I3D_scene::NumInterpolators() const{
   if(!ipol_set)
      return 0;
   return ipol_set->interpolators.size();
}

//----------------------------

// LS3DF 0x1004b390
I3D_interpolator *const *I3D_scene::GetInterpolators() const{
   if(!ipol_set)
      return NULL;
   return ipol_set->interpolators.begin();
}

//----------------------------

                              //not 100%: we copy the matrix returned by RotateZMatrix into another temporary
                              // (rep movs, 0x40 bytes more stack), LS3DF passes it on directly; the rest
                              // differs by register use only
// LS3DF 0x1004b3b0
void I3D_scene::WeatherSystemReset(){
   unsigned int keep_flags = ws_flags & WSF_0001;
   if(ws_flags & WSF_0040){
      ws_flags = WSF_0040;
      ws_param_5 = .002f;
      ws_param_6 = .3f;
      ws_param_7 = .15f;
   }else{
      ws_flags = 0;
      ws_param_5 = .025f;
      ws_param_6 = 1.5f;
      ws_param_7 = .03f;
   }
   ws_flags |= keep_flags | WSF_0002 | WSF_0004;
   ws_param_8 = 25.0f;
   ws_param_9 = 12.0f;
   ws_param_10 = 1000;
   ws_unknown_2c4 = 3000;
   ws_dir = S_vector(0.0f, -1.0f, 0.0f) * RotateZMatrix(.2f);
   ws_color_1 = 0x80606060;
   ws_color_2 = 0x606060;
   ws_dir_2 = ws_dir;
   ws_matrix.SetDir(ws_dir_2);
   ws_elements.reset();
   ws_length = (float)sqrt(ws_param_9 * ws_param_9 + ws_param_8 * ws_param_8);
}

//----------------------------

                              //not 100%: the code order matches, but VC6's inline budget comes out differently:
                              // LS3DF calls GetNormal, Dot, operator-, Magnitude and the S_vector constructor
                              // out of line and inlines Normalize and Square; our build does other ones (1504
                              // bytes, LS3DF 1697)
// LS3DF 0x1004b510
void __fastcall m_PrepareDummyStruct(DUMMY_STRUCT *ds, I3D_dummy *dmy){
   S_matrix m = dmy->GetMatrix();
   ds->dummy = dmy;
   ds->change_count = dmy->change_count;
   const I3D_bbox &bb = dmy->bbox;
                              //corners of the box in world space
   S_vector p_max = bb.max * m;
   S_vector p_min = bb.min * m;
   S_vector p2;
   p2 = S_vector(bb.min.x, bb.max.y, bb.min.z) * m;
   S_vector p3;
   p3 = S_vector(bb.max.x, bb.max.y, bb.min.z) * m;
   S_vector p4;
   p4 = S_vector(bb.max.x, bb.min.y, bb.min.z) * m;
   {
      S_vector half = (p_max - p_min) * .5f;
      ds->center = half + p_min;
      ds->radius_2 = half.Square();
   }
                              //side planes
   S_plane pl;
   pl.normal.GetNormal(p4, p3, p2);
   pl.normal.Normalize();
   pl.d = -pl.normal.Dot(p4);
   ds->planes[0] = pl;
   pl.normal.GetNormal(p4, p_max, p3);
   pl.normal.Normalize();
   pl.d = -pl.normal.Dot(p4);
   ds->planes[1] = pl;
   pl.normal.GetNormal(p3, p_max, p2);
   pl.normal.Normalize();
   pl.d = -pl.normal.Dot(p3);
   ds->planes[2] = pl;
   ds->size[0] = (p3 - p_max).Magnitude();
   ds->size[1] = (p2 - p3).Magnitude();
   ds->size[2] = (p3 - p4).Magnitude();
}
//----------------------------

// LS3DF 0x1004bbc0
void I3D_scene::WeatherSystemAddDummy(I3D_dummy *dummy){
   if(dummy->frm_flags&FRMF_WEATHER_DUMMY)
      return;
   for(int i = ws_dummies.size(); i--; ){
      if(ws_dummies[i].dummy == dummy)
         return;
   }
   DUMMY_STRUCT ds;
   m_PrepareDummyStruct(&ds, dummy);
   ws_dummies.push_back(ds);
   dummy->frm_flags |= FRMF_WEATHER_DUMMY;
}

//----------------------------

// LS3DF 0x1004bc30
void I3D_scene::WeatherSystemDelDummy(I3D_dummy *dummy){
   for(int i = ws_dummies.size(); i--; ){
      if(ws_dummies[i].dummy == dummy){
         ws_dummies.fast_remove(i);
         break;
      }
   }
   dummy->frm_flags &= ~FRMF_WEATHER_DUMMY;
}

//----------------------------

// LS3DF 0x1004bcc0
unsigned int I3D_scene::WeatherSystemGetDummyCnt(){
   return ws_dummies.size();
}

//----------------------------

// LS3DF 0x1004bcd0
DUMMY_STRUCT *I3D_scene::WeatherSystemGetDumies(){
   return ws_dummies.begin();
}

//----------------------------

                              //the color doubled per channel (up to 0xff), alpha kept: for devices without
                              // D3DTOP_MODULATE2X (m_ProblemFlags 4); name is ours
static inline unsigned int DoubleColor(unsigned int c){
   unsigned int r = (c >> 15) & 0x1fe;
   if(r > 255)
      r = 255;
   unsigned int g = (c >> 7) & 0x1fe;
   if(g > 255)
      g = 255;
   unsigned int b = (c & 0xff) * 2;
   if(b > 255)
      b = 255;
   return (((r << 8) | g) << 8) | b | (c & 0xff000000);
}

                              //what SetWeatherSystemParam updates after the change
#define WS_UPDATE_COLORS      1           //the colors in ws_vertices
#define WS_UPDATE_SHAPES      2           //the corners of the elements

                              //not 100%: we copy the matrix returned by RotateZMatrix twice
                              // (codegen.md, "Open problems"), so the stack frame is 0x80 bytes
                              // bigger and all stack offsets differ
// LS3DF 0x1004bce0
void I3D_scene::SetWeatherSystemParam(WS_PARAM param, unsigned int value){
                              //float values come as their bits (I3DIntAsFloat)
   int update;
   switch(param){
   case WS_PARAM_FLAG_0001:
      if(value)
         ws_flags |= WSF_0001;
      else
         ws_flags &= ~WSF_0001;
      return;
   case WS_PARAM_FLAG_0002:
      if(value)
         ws_flags |= WSF_0002;
      else
         ws_flags &= ~WSF_0002;
      return;
   case WS_PARAM_FLAG_0004:
      if(value)
         ws_flags |= WSF_0004;
      else
         ws_flags &= ~WSF_0004;
      return;
   case WS_PARAM_COLOR_1:
      ws_color_1 = value;
      update = WS_UPDATE_COLORS;
      break;
   case WS_PARAM_COLOR_2:
      ws_color_2 = value;
      update = WS_UPDATE_COLORS;
      break;
   case WS_PARAM_5:
      ws_param_5 = I3DIntAsFloat(value) * .001f;
      return;
   case WS_PARAM_6:
      ws_param_6 = I3DIntAsFloat(value);
      update = WS_UPDATE_SHAPES;
      break;
   case WS_PARAM_7:
      ws_param_7 = I3DIntAsFloat(value) * .5f;
      update = WS_UPDATE_SHAPES;
      break;
   case WS_PARAM_8:
      ws_param_8 = I3DIntAsFloat(value);
      ws_length = (float)sqrt(I3DIntAsFloat(value) * I3DIntAsFloat(value) + ws_param_9 * ws_param_9);
      return;
   case WS_PARAM_9:
      ws_param_9 = I3DIntAsFloat(value);
      ws_length = (float)sqrt(I3DIntAsFloat(value) * I3DIntAsFloat(value) + ws_param_8 * ws_param_8);
      return;
   case WS_PARAM_10:
      ws_param_10 = value;
                              //more elements than ws_vertices has room for: m_UpdateWeatherSystem allocates it
                              // again
      if(ws_num_allocated < (int)value){
         ws_num_allocated = value;
         cVBMan.m_Free(ws_vertices);
         ws_vertices.Clear();
      }
      if(ws_elements.size() > ws_param_10)
         ws_elements.set_count(ws_param_10);
      return;
   case WS_PARAM_DIR_X:
      ws_dir.x = I3DIntAsFloat(value);
      return;
   case WS_PARAM_DIR_Y:
      ws_dir.y = I3DIntAsFloat(value);
      return;
   case WS_PARAM_DIR_Z:
      ws_dir.z = I3DIntAsFloat(value);
      return;
   case WS_PARAM_FLAG_0040:
      if(value == 1)
         ws_flags |= WSF_0040;
      else
         ws_flags &= ~WSF_0040;
      update = WS_UPDATE_SHAPES;
      break;
   case WS_PARAM_15:
      if(value == 1)
         ws_flags |= WSF_0200;
      else
      if(value == 2)
         ws_flags |= WSF_0400;
      else
         ws_flags &= ~(WSF_0200 | WSF_0400);
      return;
   default:
      return;
   }

   switch(update){
   case WS_UPDATE_COLORS:{
      if(!ws_vertices.vb)
         return;
      unsigned int color_1, color_2;
      if(m_ProblemFlags & 4){
         color_1 = DoubleColor(ws_color_1);
         color_2 = DoubleColor(ws_color_2);
      }else{
         color_1 = ws_color_1;
         color_2 = ws_color_2;
      }
                              //color_1 in the middle of each triangle, color_2 on the corners
      LVERTEX *verts = (LVERTEX*)ws_vertices.vbuf->m_Lock(ws_vertices.base_index, 0);
      for(int i = ws_param_10; i; i--, verts += WE_NUM_VERTICES){
         verts[0].diffuse = color_2;
         verts[1].diffuse = color_2;
         verts[2].diffuse = color_1;
         verts[3].diffuse = color_2;
         verts[4].diffuse = color_2;
         verts[5].diffuse = color_1;
         verts[6].diffuse = color_2;
         verts[7].diffuse = color_2;
         verts[8].diffuse = color_1;
         verts[9].diffuse = color_2;
         verts[10].diffuse = color_2;
         verts[11].diffuse = color_1;
      }
      ws_colors_scene = this;
   }break;
   case WS_UPDATE_SHAPES:{
      if(!ws_elements.size())
         return;
      WE_STRUCT *we = ws_elements.begin();
      for(int i = ws_elements.size(); i; i--, we++){
         S_matrix m = RotateZMatrix(we->angle);
         we->corners[1] = S_vector(-ws_param_7, 0.0f, 0.0f) * m;
         we->corners[2] = S_vector(ws_param_7, 0.0f, 0.0f) * m;
         if(ws_flags & WSF_0040){
            we->corners[0] = S_vector(0.0f, 0.0f, ws_param_6 * -.5f) * m;
            we->corners[3] = S_vector(0.0f, 0.0f, ws_param_6 * .5f) * m;
         }else{
            we->corners[0] = S_vector(0.0f, 0.0f, -ws_param_6) * m;
            we->corners[3] = S_vector(0.0f, 0.0f, ws_param_6 * (1.0f / 6.0f)) * m;
         }
      }
   }break;
   }
}

//----------------------------

                              //not 100%: for WS_PARAM_FLAG_0040 LS3DF reads the flags as a byte (movzx), we
                              // read a dword; all code after it is shifted by one byte
// LS3DF 0x1004c4d0
unsigned int I3D_scene::GetWeatherSystemParam(WS_PARAM param){
   float f;
   switch(param){
   case WS_PARAM_FLAG_0001: return ws_flags & WSF_0001;
   case WS_PARAM_FLAG_0002: return ws_flags & WSF_0002;
   case WS_PARAM_FLAG_0004: return ws_flags & WSF_0004;
   case WS_PARAM_COLOR_1: return ws_color_1;
   case WS_PARAM_COLOR_2: return ws_color_2;
                              //float values are returned as their bits
   case WS_PARAM_5: f = ws_param_5 * 1000.0f; return *(unsigned int*)&f;
   case WS_PARAM_6: f = ws_param_6; return *(unsigned int*)&f;
   case WS_PARAM_8: f = ws_param_8; return *(unsigned int*)&f;
   case WS_PARAM_9: f = ws_param_9; return *(unsigned int*)&f;
   case WS_PARAM_7: f = ws_param_7 * 2.0f; return *(unsigned int*)&f;
   case WS_PARAM_10: return ws_param_10;
   case WS_PARAM_DIR_X: f = ws_dir.x; return *(unsigned int*)&f;
   case WS_PARAM_DIR_Y: f = ws_dir.y; return *(unsigned int*)&f;
   case WS_PARAM_DIR_Z: f = ws_dir.z; return *(unsigned int*)&f;
   case WS_PARAM_FLAG_0040: return (ws_flags & WSF_0040) >> 6;
   case WS_PARAM_15:
      if(ws_flags & WSF_0200)
         return 1;
      return (ws_flags & WSF_0400) >> 9;
   }
   return (unsigned int)-1;
}

//----------------------------

                              //new random position of an element in the box around the camera (area size
                              // ws_param_8 in x and z, ws_param_9 in y); name is ours
static inline S_vector RandomElementPos(const S_vector &cam_pos, float size, float height){
   S_vector pos = cam_pos - S_vector(size, height, size);
   pos.x += RandFloat() * size * 2.0f;
   pos.y += RandFloat() * height * 2.0f;
   pos.z += RandFloat() * size * 2.0f;
   return pos;
}

                              //name is ours
static inline void SetVertexPos(LVERTEX &v, const S_vector &pos){
   v.x = pos.x;
   v.y = pos.y;
   v.z = pos.z;
}

                              //point inside the box of the dummy (between its 3 side planes and the opposite
                              // sides); name is ours
static inline bool IsInDummyBox(const DUMMY_STRUCT &ds, const S_vector &p){
   float d = p.Dot(ds.planes[0].normal) + ds.planes[0].d;
   if(d < 0.0f || d > ds.size[0])
      return false;
   d = p.Dot(ds.planes[1].normal) + ds.planes[1].d;
   if(d < 0.0f || d > ds.size[1])
      return false;
   d = p.Dot(ds.planes[2].normal) + ds.planes[2].d;
   if(d < 0.0f || d > ds.size[2])
      return false;
   return true;
}

                              //not 100%: the RotateZMatrix/RotateYMatrix copies as in
                              // SetWeatherSystemParam (bigger frame), other inline decisions and
                              // register use; behavior checked against LS3DF
// LS3DF 0x1004c660
void I3D_scene::m_UpdateWeatherSystem(){
   if(!(ws_flags & WSF_0001) || !(primary_sector->sct_flags & SCTF_VISIBLE) || !ws_param_10){
      ws_num_drawn = 0;
      return;
   }
                              //time since the last update
   static int last_time = driverTickTime;
   unsigned int time_delta = driverTickTime - last_time;
   last_time = driverTickTime;
   ws_num_drawn = 0;
                              //cosine of half the view angle over the screen diagonal
   float cos_view = (float)cos((float)sqrt(pCurrentCamera->aspect_ratio * pCurrentCamera->aspect_ratio + 1.0f) *
      pCurrentCamera->fov * .5f);
   S_vector cam_pos = pCurrentCamera->GetMatrix()(3);
   S_vector cam_dir = pCurrentCamera->GetMatrix()(2);
   cam_dir.Normalize();
                              //movement of the camera since the last update
   static S_vector last_cam_pos = pCurrentCamera->GetMatrix()(3);
   S_vector cam_move = last_cam_pos - cam_pos;
   last_cam_pos = cam_pos;

   if(ws_flags & WSF_0040){
                              //snow: the direction turns around y
      ws_dir_2 = ws_dir * RotateYMatrix(driverTickTime * .0007f);
   }else{
                              //rain: the drops slant against the camera movement in x and z
      S_vector dir;
      if(IsMrgZeroLess(cam_move.x * cam_move.x + cam_move.z * cam_move.z))
         dir = ws_dir;
      else{
         dir = ws_dir * (float)time_delta * ws_param_5;
         dir.x += cam_move.x;
         dir.z += cam_move.z;
         dir.Normalize();
      }
                              //blend the direction in slowly
      if(!IsMrgZeroLess((ws_dir_2 - dir).Square())){
         float blend = (float)time_delta * .01f;
         if(blend > 1.0f)
            blend = 1.0f;
         ws_dir_2 = dir * blend + ws_dir_2 * (1.0f - blend);
      }
   }
                              //from the position to the end of a rain drop (sector and dummy tests)
   S_vector tail = -ws_dir_2 * ws_param_6;
   ws_matrix.SetDir(ws_dir_2);

   if(!ws_vertices.vb || ws_param_10 > ws_num_allocated){
      ws_num_allocated = ws_param_10;
      if(ws_vertices.vb){
         cVBMan.m_Free(ws_vertices);
         ws_vertices.Clear();
      }
      if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_WRITEONLY, sizeof(LVERTEX),
         ws_param_10 * WE_NUM_VERTICES, ws_vertices, VF_LVERTEX, false)){
         dbgPrintf("WeatherSystem ERROR !!! VB creating !");
         return;
      }
      ws_colors_scene = NULL;
   }
                              //create the missing elements
   int num_elements = ws_elements.size();
   if(num_elements < ws_param_10){
      ws_elements.reserve(ws_param_10);
      for(int i = num_elements; i < ws_param_10; i++){
         WE_STRUCT we;
         we.pos = RandomElementPos(cam_pos, ws_param_8, ws_param_9);
         we.min_y = cam_pos.y - ws_param_9;
         we.angle = RandFloat() * PI;
         S_matrix m = RotateZMatrix(we.angle);
         we.corners[1] = S_vector(-ws_param_7, 0.0f, 0.0f) * m;
         we.corners[2] = S_vector(ws_param_7, 0.0f, 0.0f) * m;
         if(ws_flags & WSF_0040){
            we.corners[0] = S_vector(0.0f, 0.0f, ws_param_6 * -.5f) * m;
            we.corners[3] = S_vector(0.0f, 0.0f, ws_param_6 * .5f) * m;
         }else{
            we.corners[0] = S_vector(0.0f, 0.0f, -ws_param_6) * m;
            we.corners[3] = S_vector(0.0f, 0.0f, ws_param_6 * (1.0f / 6.0f)) * m;
         }
                              //any value of the full unsigned range
         we.time_offset = (unsigned int)(RandFloat() * 4294967296.0f);
         ws_elements.push_back(we);
      }
   }

   LVERTEX *verts = (LVERTEX*)ws_vertices.vbuf->m_Lock(ws_vertices.base_index, 0);
   if(ws_colors_scene != this){
                              //colors and UVs: color_1 and UV (.5, .5) in the middle of each triangle, color_2
                              // and the UV of the quad corner on the corners
      unsigned int color_1, color_2;
      if(m_ProblemFlags & 4){
         color_1 = DoubleColor(ws_color_1);
         color_2 = DoubleColor(ws_color_2);
      }else{
         color_1 = ws_color_1;
         color_2 = ws_color_2;
      }
      LVERTEX *v = verts;
      for(int i = ws_param_10; i; i--, v += WE_NUM_VERTICES){
         v[0].diffuse = color_2;
         v[0].u = 0.0f;
         v[0].v = 0.0f;
         v[1].diffuse = color_2;
         v[1].u = 1.0f;
         v[1].v = 0.0f;
         v[2].diffuse = color_1;
         v[2].u = .5f;
         v[2].v = .5f;
         v[3].diffuse = color_2;
         v[3].u = 1.0f;
         v[3].v = 0.0f;
         v[4].diffuse = color_2;
         v[4].u = 1.0f;
         v[4].v = 1.0f;
         v[5].diffuse = color_1;
         v[5].u = .5f;
         v[5].v = .5f;
         v[6].diffuse = color_2;
         v[6].u = 1.0f;
         v[6].v = 1.0f;
         v[7].diffuse = color_2;
         v[7].u = 0.0f;
         v[7].v = 1.0f;
         v[8].diffuse = color_1;
         v[8].u = .5f;
         v[8].v = .5f;
         v[9].diffuse = color_2;
         v[9].u = 0.0f;
         v[9].v = 1.0f;
         v[10].diffuse = color_2;
         v[10].u = 0.0f;
         v[10].v = 0.0f;
         v[11].diffuse = color_1;
         v[11].u = .5f;
         v[11].v = .5f;
      }
      ws_colors_scene = this;
   }
   float speed = ws_param_5;
                              //sectors near the camera: elements inside them are not drawn
   ws_sectors.reset();
   if(ws_flags & WSF_0002){
      ws_sectors.reserve(num_sectors);
      I3D_sector *sct = first_sector;
      for(int i = num_sectors; i; i--, sct = sct->next_sector){
         I3D_bsphere bsphere = sct->GetHRBoundVolW().bsphere;
         float radius = bsphere.radius + ws_length;
         if((cam_pos - bsphere.pos).Square() < radius * radius)
            ws_sectors.push_back(sct);
      }
   }

   float time = (float)time_delta;
   WE_STRUCT *we = ws_elements.begin();
   for(int i = ws_param_10; i; i--, we++){
      S_vector pos = ws_dir * time * speed + we->pos;
      S_vector to_pos = pos - cam_pos;
      if(pos.y <= we->min_y || to_pos.Square() >= ws_length * ws_length){
                              //fell out of the area: start again at a random place
         pos = RandomElementPos(cam_pos, ws_param_8, ws_param_9);
         we->min_y = cam_pos.y - ws_param_9;
         to_pos = pos - cam_pos;
      }
      if(ws_flags & WSF_0040){
                              //snow sways in x and z
         unsigned int t = driverTickTime + we->time_offset;
         pos.x = (float)(pos.x - sin(t * .002f) * .004f);
         pos.z = (float)(sin((t + 500) * .002f) * .004f + pos.z);
      }
      we->pos = pos;
                              //not in front of the camera, or outside the view
      if(cam_dir.Dot(to_pos) <= 0.0f)
         continue;
      to_pos.Normalize();
      if(cam_dir.Dot(to_pos) <= cos_view)
         continue;

      S_vector end = tail + pos;
      if(ws_sectors.size() > 0){
         if(GetSector(pos, ws_sectors.begin(), ws_sectors.size()) != primary_sector ||
            GetSector(end, ws_sectors.begin(), ws_sectors.size()) != primary_sector){
            we->min_y = WE_RESTART_Y;
            continue;
         }
      }
      if(ws_flags & WSF_0004){
                              //elements in a dummy's box are not drawn (e.g. under a roof)
         int j;
         for(j = ws_dummies.size(); j--; ){
            DUMMY_STRUCT &ds = ws_dummies[j];
            if(ds.change_count != ds.dummy->change_count)
               m_PrepareDummyStruct(&ds, ds.dummy);
            if(((ds.center - pos).Square() <= ds.radius_2 || (ds.center - end).Square() <= ds.radius_2) &&
               (IsInDummyBox(ds, pos) || IsInDummyBox(ds, end)))
               break;
         }
         if(j >= 0){
            we->min_y = WE_RESTART_Y;
            continue;
         }
      }
                              //4 triangles from the corners to the position
      S_vector c0 = pos + we->corners[0] * ws_matrix;
      S_vector c1 = pos + we->corners[1] * ws_matrix;
      S_vector c2 = pos + we->corners[2] * ws_matrix;
      S_vector c3 = pos + we->corners[3] * ws_matrix;
      SetVertexPos(verts[0], c1);
      SetVertexPos(verts[1], c0);
      SetVertexPos(verts[2], pos);
      SetVertexPos(verts[3], c0);
      SetVertexPos(verts[4], c2);
      SetVertexPos(verts[5], pos);
      SetVertexPos(verts[6], c2);
      SetVertexPos(verts[7], c3);
      SetVertexPos(verts[8], pos);
      SetVertexPos(verts[9], c3);
      SetVertexPos(verts[10], c1);
      SetVertexPos(verts[11], pos);
      verts += WE_NUM_VERTICES;
      ++ws_num_drawn;
   }
}

//----------------------------

// LS3DF 0x1004ddd0
void I3D_scene::m_RenderWeatherSystem(){
   if(!ws_num_drawn)
      return;
   if(!(ws_flags & WSF_0001))
      return;
                              //fog of the primary sector's fog light
   const I3D_light *lp = primary_sector->fog_light;
   if(lp && renderState[RS_FOG]){
      switch(lp->ltype){
      case I3DLIGHT_FOG:{
         float end = pCurrentCamera->range_f * lp->range_f_scaled;
         float start = end * lp->range_n_scaled;
         setNewFogState((FOG_STATE)1, (FOG_TYPE)0, start, end, D3D_COLOR(lp->color));
      }break;
      case I3DLIGHT_FOG_EXP:
         setNewFogState((FOG_STATE)1, (FOG_TYPE)1, lp->range_n, 0.0f, D3D_COLOR(lp->color));
         break;
      case I3DLIGHT_FOG_EXP2:
         setNewFogState((FOG_STATE)1, (FOG_TYPE)2, lp->range_n, 0.0f, D3D_COLOR(lp->color));
         break;
      }
   }
   setNewColorOp(m_Modulate2X);
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
   setNewClipState((CLIP_STATE)1);
   setNewAlphaState((ALPHA_STATE)1);
   setNewBlendState((BLEND_STATE)0);
   if((ws_flags & WSF_0040) && snow_texture)
      m_pD3DDevice8->SetTexture(0, snow_texture->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, NULL);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
   setNewCullState(D3DCULL_NONE);
   pGlobalIGraph->SetWorldMatrix(identity_matrix);
   SetVertexFormat(VF_LVERTEX);
   m_pD3DDevice8->SetStreamSource(0, ws_vertices.vb, sizeof(LVERTEX));
   m_pD3DDevice8->DrawPrimitive(D3DPT_TRIANGLELIST, ws_vertices.base_index, ws_num_drawn * 4);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

//----------------------------

// LS3DF 0x1004e550
bool I3D_scene::TestVisibility(I3D_frame *frm, I3D_camera *cam){
   if(!frm || !cam)
      return false;
   const I3D_bvolume *bvol;
   if(frm->type == FRAME_VISUAL){
      I3D_visual *vis = (I3D_visual*)frm;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
      bvol = &vis->unknown_184;
   }else{
      if(!(frm->frm_flags & FRMF_HR_BOUND_VALID_W))
         frm->UpdateHRBoundVolW();
      bvol = &frm->hr_bound_w;
   }
                              //bounding sphere against the near and far clipping planes, then against
                              // the 4 side planes of the view frustum
   float radius = bvol->bsphere.radius;
   const S_vector &pos = bvol->bsphere.pos;
   const S_frustum_planes &fp = cam->frustum[I3D_FRUSTUM_NORMAL];
   float dist = ((const S_vector&)fp.normals[0]).Dot(pos) + fp.d[0];
   if(radius + dist < cam->range_n)
      return false;
   if(dist - radius > cam->range_f)
      return false;
   radius = -radius;
   if(fp.normals[1].x * pos.x + fp.normals[1].y * pos.y + fp.normals[1].z * pos.z + fp.d[1] < radius)
      return false;
   if(fp.normals[2].x * pos.x + fp.normals[2].y * pos.y + fp.normals[2].z * pos.z + fp.d[2] < radius)
      return false;
   if(fp.normals[3].x * pos.x + fp.normals[3].y * pos.y + fp.normals[3].z * pos.z + fp.d[3] < radius)
      return false;
   if(fp.normals[4].x * pos.x + fp.normals[4].y * pos.y + fp.normals[4].z * pos.z + fp.d[4] < radius)
      return false;
   return true;
}

//----------------------------

// LS3DF 0x1004e970
void I3D_scene::Update(){
}

//----------------------------

                              //LS3DF's SetCallback (I3D_frame version) and unknown_108 are the same code (folded
                              // by the linker)
// LS3DF 0x1004e980
void I3D_scene::SetDir(const S_vector &dir, float roll){
}

//----------------------------
                              //LS3DF has no own code: folded with SetDir (same code)
// LS3DF 0x1004e980
void I3D_scene::SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask){
}

//----------------------------
                              //LS3DF has no own code: folded with I3D_frame::Tick (same code)
// LS3DF 0x10005240
void I3D_scene::SetOn(bool on){
}

//----------------------------

                              //LS3DF's Duplicate is the same code (folded by the linker)
// LS3DF 0x1004e990
LS3D_RESULT I3D_scene::SetName(const char *name){
   return I3D_OK;
}

//----------------------------
                              //LS3DF has no own code: folded with SetName (same code)
// LS3DF 0x1004e990
LS3D_RESULT I3D_scene::Duplicate(I3D_frame *const src){
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004e9a0
LS3D_RESULT I3D_scene::LinkTo(I3D_frame *frm, unsigned int flags){
   return I3DERR_UNSUPPORTED;
}

//----------------------------
                              //LS3DF has no own code: folded with SetDir (same code)
// LS3DF 0x1004e980
void I3D_scene::unknown_108(unsigned int, unsigned int){
}

//----------------------------

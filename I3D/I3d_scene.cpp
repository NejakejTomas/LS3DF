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
#include "I3D\I3d_scene.h"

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

                              //names of the special sectors (arrays: LS3D has no string symbols for them; names are
                              // guesses)
static char primary_sector_name[] = "Primary sector";    //LS3DF 0x100a85b8
static char backdrop_sector_name[] = "Backdrop sector";  //LS3DF 0x100a85c8
static char omni_sector_name[] = "Omni sector";          //LS3DF 0x100a85d8
static char near_sector_name[] = "Near sector";          //LS3DF 0x100a85e4
                              //scene statics (hash-fitted names)
static int scene_count;        //LS3DF 0x101b4f10, scenes that exist
static ITexture *snow_image;   //LS3DF 0x101b4f18, "Snow.tga", made by the first scene
static COMPLETE_VB_STRUCT ws_vertex_list;   //LS3DF 0x101b4efc, vertices of the weather system
static I3D_scene *ws_filled_scene;  //LS3DF 0x101b4f08, scene whose colors and UVs are in ws_vertex_list
static int weather_allocated;  //LS3DF 0x101b4f0c, elements ws_vertex_list has room for
static int weather_used;      //LS3DF 0x101b4f14, elements filled into ws_vertex_list by m_UpdateWeatherSystem
                              //sectors near the camera (m_UpdateWeatherSystem)
// LS3DF 0x10048a00 `dynamic initializer for 'near_sectors''
static C_list<I3D_sector*> near_sectors;   //LS3DF 0x101b4e4c
                              //not used by LS3DF (only constructed and destroyed); element type and name not
                              // known (4-byte elements: grow step 32)
// LS3DF 0x10048a50 `dynamic initializer for 'scene_ptr_list''
static C_list<void*> scene_ptr_list;  //LS3DF 0x101b4e60
// LS3DF 0x10048aa0 `dynamic initializer for 'init_sound_settings''
static S_sector_sound_properties init_sound_settings;   //LS3DF 0x101b4e78
                              //not used in LS3DF (hash-fitted name)
int unused_ws_flag;           //LS3DF 0x101b4ef8
                              //vertices of one weather element: 4 triangles around its position
#define WE_NUM_VERTICES       12

//----------------------------

                              //invented, adds no code or data: each instance of a template class with a static
                              // member counts in the numbers of the static guards ($S25 -> $S72), which give them
                              // LS3DF's place in .bss (docs/layout-matching.md)
template<int n> struct S_layout_pad{
   static int count;
   enum{ N = S_layout_pad<n - 1>::N };
};
template<int n> int S_layout_pad<n>::count = 0;
template<> struct S_layout_pad<0>{ enum{ N = 0 }; };
enum{ LAYOUT_PAD = S_layout_pad<47>::N };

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
   static const I3D_bbox world_sector_box(S_vector(-10000.0f, -10000.0f, -10000.0f),
      S_vector(10000.0f, 10000.0f, 10000.0f));
                              //special sectors (not checked for NULL)
   primary_sector = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   primary_sector->I3D_frame::SetName(primary_sector_name);
   primary_sector->scene = this;
   primary_sector->sct_flags |= SCTF_NO_SUGGEST;
   primary_sector->frm_flags |= FRMF_POS_LOCKED;
   primary_sector->SetHRBBox(world_sector_box);

   extra_sectors[0] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[0]->I3D_frame::SetName(backdrop_sector_name);
   extra_sectors[0]->scene = this;
   extra_sectors[0]->sct_flags |= SCTF_KEEP_FRAMES;
   extra_sectors[0]->frm_flags |= FRMF_POS_LOCKED;
   extra_sectors[0]->SetHRBBox(world_sector_box);

   extra_sectors[1] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[1]->I3D_frame::SetName(omni_sector_name);
   extra_sectors[1]->scene = this;
   extra_sectors[1]->sct_flags |= SCTF_KEEP_FRAMES_2;
   extra_sectors[1]->frm_flags |= FRMF_POS_LOCKED;

   extra_sectors[2] = (I3D_sector*)pI3DDriver->CreateFrame(FRAME_SECTOR);
   extra_sectors[2]->I3D_frame::SetName(near_sector_name);
   extra_sectors[2]->scene = this;
   extra_sectors[2]->sct_flags |= SCTF_NEAR;
   extra_sectors[2]->frm_flags |= FRMF_POS_LOCKED;

   SetRect((RECT*)&viewport_l, 0, 0, pGlobalIGraph->Scrn_sx(), pGlobalIGraph->Scrn_sy());
   ++scene_count;
   ws_flags = 0;
   WeatherSystemReset();
   if(!snow_image)
      pGlobalIGraph->CreateITexture("Snow.tga", NULL, 2, &snow_image);
   init_sound_settings.SetupDefaults();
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
   if(--scene_count <= 0){
      if(snow_image){
         snow_image->Release();
         snow_image = NULL;
      }
      if(ws_vertex_list.vb){
         cVBMan.m_Free(ws_vertex_list);
         ws_vertex_list.Clear();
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
      S_matrix m = current_camera->inv_view_matrix;
      dir = near_point.RotateByMatrix(m);
      dir.Normalize();
   }
   return I3D_OK;
}
//----------------------------

// LS3DF 0x10049e60
LS3D_RESULT I3D_scene::TransformPoints(const S_vector *in, S_vector4 *out, unsigned int num) const{
   if(!current_camera)
      return I3DERR_NOTINITIALIZED;
   const S_matrix &m_view = current_camera->view_proj;
   float size_half_x = pGlobalIGraph->Scrn_sx() * .5;
   float size_half_y = pGlobalIGraph->Scrn_sy() * .5;
   for(; num; num--, in++, out++){
      float &rhw = out->w;
      float w = pViewProjMatrix->m[0][3] * in->x + pViewProjMatrix->m[1][3] * in->y +
         pViewProjMatrix->m[2][3] * in->z + pViewProjMatrix->m[3][3];
      if(IsAbsMrgZero(w))
         rhw = 1e+16f;
      else
         rhw = 1.0 / w;
      (S_vector&)*out = *in * m_view;
      out->x = (out->x * rhw + 1.0f) * size_half_x;
      out->y = (1.0f - out->y * rhw) * size_half_y;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10049f90
void I3D_scene::AddTickFrame(I3D_frame *const frm){
   C_list<I3D_frame*> &list = tick_frames;
   if(!list.exist(frm))
      list.push_back(frm);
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
                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header's zero_vec initializer comes after SetBackdropRange as in LS3DF (the
                              // original has ~1.1K more IL before it; docs/layout-matching.md)
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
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

static bool use_world_space;      //LS3DF 0x101b4e5c, parameter of SetSpace for SetSpaceR (name is a guess)

//----------------------------
// Call SetSpace(use_world_space) on the objects and lit objects in the hierarchy of frm. Frames with FRMF_TARGET or
// FRMF_INTERPOLATED, models and volumes are skipped with their children. Name is a guess.
// LS3DF 0x1004a950
inline void __fastcall SetSpaceR(I3D_frame *frm){
   if(frm->GetFrameFlags() & (FRMF_TARGET | FRMF_INTERPOLATED))
      return;
   if(frm->GetType() == FRAME_VOLUME || frm->GetType() == FRAME_MODEL)
      return;
                              //original bug: the lit object test doesn't check that frm is a visual
   I3D_visual *vis = (I3D_visual*)frm;
   if((frm->GetType() == FRAME_VISUAL && vis->visual_type == I3D_VISUAL_OBJECT) ||
      vis->visual_type == I3D_VISUAL_LIT_OBJECT)
      vis->SetSpace(use_world_space);
   for(I3D_frame *child = frm->GetFirstChild(); child; child = child->GetNextSibling())
      SetSpaceR(child);
}

//----------------------------

// LS3DF 0x1004a8d0
void I3D_scene::SetSpace(bool world){
   use_world_space = world;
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
      ssp.MakeBlend(init_sound_settings, sct_props, blend, true);
   else
      ssp.MakeBlend(prev_sct->sound_props, sct_props, blend, true);

   if(pISndDriver->flags & ISNDF_EAX3){
                              //update at most every 100 ms, unless the sector's properties are used fully
      static DWORD last_frame_time = timeGetTime();  //hash-fitted name
      DWORD time = timeGetTime();
      if(is_full || time - last_frame_time > 100){
         S_eax3_listener_properties props;
         props.ulEnvironment = EAX_ENVIRONMENT_UNDEFINED;
         props.ulFlags = EAXLISTENERFLAGS_DEFAULT;
         props.flEnvironmentSize = 7.5f;
         props.lRoomLF = (long)(ssp.room_level_lf * 10000.0f - 10000.0f);
         CLAMP(props.lRoomLF, -10000, 0);
         props.lRoomHF = (long)(ssp.room_level_hf * 10000.0f - 10000.0f);
         CLAMP(props.lRoomHF, -10000, 0);
         props.flDecayTime = ssp.decay_time * .001f;
         CLAMP(props.flDecayTime, .1f, 20.0f);
         props.flDecayHFRatio = ssp.decay_hf_ratio * 1.9f + .1f;
         CLAMP(props.flDecayHFRatio, .1f, 2.0f);
         props.lReflections = (long)(ssp.reflections * 11000.0f - 10000.0f);
         CLAMP(props.lReflections, -10000, 1000);
         props.flReflectionsDelay = ssp.reflections_delay * .001f;
         CLAMP(props.flReflectionsDelay, 0.0f, .3f);
         props.lReverb = (long)(ssp.reverb * 12000.0f - 10000.0f);
         CLAMP(props.lReverb, -10000, 2000);
         props.flReverbDelay = ssp.reverb_delay * .001f;
         CLAMP(props.flReverbDelay, 0.0f, .1f);
         props.flEnvironmentDiffusion = ssp.env_diffusion;
         CLAMP(props.flEnvironmentDiffusion, 0.0f, 1.0f);
         props.flDecayLFRatio = ssp.decay_lf_ratio * 1.9f + .1f;
         CLAMP(props.flDecayLFRatio, .1f, 2.0f);
         props.lRoom = (long)(ssp.room_level * 10000.0f - 10000.0f);
         CLAMP(props.lRoom, -10000, 0);
         props.flEchoTime = ssp.echo_time * .001f;
         CLAMP(props.flEchoTime, .075f, .25f);
         props.flEchoDepth = ssp.echo_depth;
         CLAMP(props.flEchoDepth, 0.0f, 1.0f);
         props.flModulationTime = ssp.modulation_time * .001f;
         CLAMP(props.flModulationTime, .04f, 4.0f);
         props.flModulationDepth = ssp.modulation_depth;
         CLAMP(props.flModulationDepth, 0.0f, 1.0f);
         props.flRoomRolloffFactor = ssp.room_rolloff_factor * 10.0f;
         CLAMP(props.flRoomRolloffFactor, 0.0f, 10.0f);
         props.flAirAbsorptionHF = ssp.air_absorption_hf * 100.0f - 100.0f;
         CLAMP(props.flAirAbsorptionHF, -100.0f, 0.0f);
         props.flHFReference = ssp.hf_reference * 19000.0f + 1000.0f;
         CLAMP(props.flHFReference, 1000.0f, 20000.0f);
         props.flLFReference = ssp.lf_reference * 980.0f + 20.0f;
         CLAMP(props.flLFReference, 20.0f, 1000.0f);
         props.vReflectionsPan = ssp.reflections_pan;
         props.vReverbPan = ssp.reverb_pan;
         listener->SetEAX3Property(DSPROPERTY_EAXLISTENER_ALLPARAMETERS, &props, sizeof(props));
         last_frame_time = time;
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

// LS3DF 0x1004b3b0
void I3D_scene::WeatherSystemReset(){
   unsigned int keep_flags = ws_flags & WSF_ON;
   if(ws_flags & WSF_SNOW){
      ws_flags = WSF_SNOW;
      ws_speed = .002f;
      ws_elem_length = .3f;
      ws_elem_half_width = .15f;
   }else{
      ws_flags = 0;
      ws_speed = .025f;
      ws_elem_length = 1.5f;
      ws_elem_half_width = .03f;
   }
   ws_flags |= keep_flags | WSF_SECTORS | WSF_DUMMIES;
   ws_area_size = 25.0f;
   ws_area_height = 12.0f;
   ws_num_elements = 1000;
   ws_unknown_2c4 = 3000;
   ws_dir = S_vector(0.0f, -1.0f, 0.0f) * RotateZMatrix(.2f);
   ws_color_1 = 0x80606060;
   ws_color_2 = 0x606060;
   ws_dir_2 = ws_dir;
   ws_matrix.SetDir(ws_dir_2);
   ws_elements.reset();
   ws_area_radius = (float)sqrt(GetAreaHeight() * GetAreaHeight() + GetAreaSize() * GetAreaSize());
}

//----------------------------

// LS3DF 0x1004b510
void __fastcall m_PrepareDummyStruct(DUMMY_STRUCT *ds, I3D_dummy *dmy){
   S_matrix m = dmy->GetMatrix();
   ds->dummy = dmy;
   ds->change_count = dmy->change_count;
   const I3D_bbox &bb = dmy->bbox;
                              //corners of the box in world space: max, min and the three corners of
                              // the min.z side next to (max.x, max.y)
   S_vector p_max = bb.max * m;
   S_vector p_min = bb.min * m;
   S_vector corner[3];
   corner[0] = S_vector(bb.min.x, bb.max.y, bb.min.z) * m;
   corner[1] = S_vector(bb.max.x, bb.max.y, bb.min.z) * m;
   corner[2] = S_vector(bb.max.x, bb.min.y, bb.min.z) * m;
   {
      S_vector half = (p_max - p_min) * .5f;
      ds->center = half + p_min;
      ds->radius_2 = half.Square();
   }
                              //side planes
   ds->planes[0] = S_plane(corner[2], corner[1], corner[0]);
   ds->planes[1] = S_plane(corner[2], p_max, corner[1]);
   ds->planes[2] = S_plane(corner[1], p_max, corner[0]);
   ds->size[0] = (corner[1] - p_max).Magnitude();
   ds->size[1] = (corner[0] - corner[1]).Magnitude();
   ds->size[2] = (corner[1] - corner[2]).Magnitude();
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
                              // D3DTOP_MODULATE2X (IGPROB_NO_MODULATE2X); name is ours
static inline unsigned int DoubleColor(unsigned int c){
   unsigned int a = c & 0xff000000;
   unsigned int r = (c >> 15) & 0x1fe;
   if(r > 255)
      r = 255;
   unsigned int g = (c >> 7) & 0x1fe;
   if(g > 255)
      g = 255;
   unsigned int b = (c & 0xff) * 2;
   if(b > 255)
      b = 255;
   return (((r << 8) | g) << 8) | b | a;
}

                              //what SetWeatherSystemParam updates after the change
#define WS_UPDATE_COLORS      1           //the colors in ws_vertex_list
#define WS_UPDATE_SHAPES      2           //the corners of the elements

// LS3DF 0x1004bce0
void I3D_scene::SetWeatherSystemParam(WS_PARAM param, unsigned int value){
                              //float values come as their bits (I3DIntAsFloat)
   int update;
   switch(param){
   case WS_PARAM_ON:
      if(value)
         ws_flags |= WSF_ON;
      else
         ws_flags &= ~WSF_ON;
      return;
   case WS_PARAM_SECTORS:
      if(value)
         ws_flags |= WSF_SECTORS;
      else
         ws_flags &= ~WSF_SECTORS;
      return;
   case WS_PARAM_DUMMIES:
      if(value)
         ws_flags |= WSF_DUMMIES;
      else
         ws_flags &= ~WSF_DUMMIES;
      return;
   case WS_PARAM_COLOR_1:
      update = WS_UPDATE_COLORS;
      ws_color_1 = value;
      break;
   case WS_PARAM_COLOR_2:
      update = WS_UPDATE_COLORS;
      ws_color_2 = value;
      break;
   case WS_PARAM_SPEED:
      ws_speed = I3DIntAsFloat(value) * .001f;
      return;
   case WS_PARAM_ELEM_LENGTH:
      ws_elem_length = I3DIntAsFloat(value);
      update = WS_UPDATE_SHAPES;
      break;
                              //the new value as a reference, the other one as double: gives LS3DF's x87 code
                              // (a guess, docs/todo-after-matching.md)
   case WS_PARAM_AREA_SIZE:{
      ws_area_size = I3DIntAsFloat(value);
      double height = GetAreaHeight();
      const float &size = GetAreaSize();
      ws_area_radius = (float)sqrt(size * size + height * height);
   }return;
   case WS_PARAM_AREA_HEIGHT:{
      ws_area_height = I3DIntAsFloat(value);
      const float &height = GetAreaHeight();
      double size = GetAreaSize();
      ws_area_radius = (float)sqrt(size * size + height * height);
   }return;
   case WS_PARAM_ELEM_WIDTH:
      ws_elem_half_width = I3DIntAsFloat(value) * .5f;
      update = WS_UPDATE_SHAPES;
      break;
   case WS_PARAM_NUM_ELEMENTS:
      ws_num_elements = value;
                              //more elements than ws_vertex_list has room for: m_UpdateWeatherSystem allocates it
                              // again
      if(weather_allocated < (int)value){
         weather_allocated = value;
         cVBMan.m_Free(ws_vertex_list);
         ws_vertex_list.Clear();
      }
      if(ws_elements.size() > ws_num_elements)
         ws_elements.set_count(ws_num_elements);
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
   case WS_PARAM_SNOW:
      if(value == 1){
         ws_flags |= WSF_SNOW;
         update = WS_UPDATE_SHAPES;
      }else{
         ws_flags &= ~WSF_SNOW;
         update = WS_UPDATE_SHAPES;
      }
      break;
   case WS_PARAM_15:
      switch(value){
      case 1: ws_flags |= WSF_0200; break;
      case 2: ws_flags |= WSF_0400; break;
      default: ws_flags &= ~(WSF_0200 | WSF_0400);
      }
      return;
   default:
      return;
   }

   switch(update){
   case WS_UPDATE_COLORS:{
      if(!ws_vertex_list.vb)
         return;
      unsigned int color_1, color_2;
      if(m_ProblemFlags & IGPROB_NO_MODULATE2X){
         color_1 = DoubleColor(ws_color_1);
         color_2 = DoubleColor(ws_color_2);
      }else{
         color_1 = ws_color_1;
         color_2 = ws_color_2;
      }
                              //color_1 in the middle of each triangle, color_2 on the corners
      LVERTEX *verts = (LVERTEX*)ws_vertex_list.vbuf->m_Lock(ws_vertex_list.base_index, 0);
      for(int i = ws_num_elements; i; i--, verts += WE_NUM_VERTICES){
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
      ws_filled_scene = this;
   }break;
   case WS_UPDATE_SHAPES:{
      if(!ws_elements.size())
         return;
      WE_STRUCT *we = ws_elements.begin();
      for(int i = ws_elements.size(); i; i--, we++){
         S_matrix m = RotateZMatrix(we->angle);
         we->corners[1] = S_vector(-ws_elem_half_width, 0.0f, 0.0f) * m;
         we->corners[2] = S_vector(ws_elem_half_width, 0.0f, 0.0f) * m;
         if(ws_flags & WSF_SNOW){
            we->corners[0] = S_vector(0.0f, 0.0f, ws_elem_length * -.5f) * m;
            we->corners[3] = S_vector(0.0f, 0.0f, ws_elem_length * .5f) * m;
         }else{
            we->corners[0] = S_vector(0.0f, 0.0f, -ws_elem_length) * m;
            we->corners[3] = S_vector(0.0f, 0.0f, ws_elem_length * (1.0f / 6.0f)) * m;
         }
      }
   }break;
   }
}

//----------------------------

// LS3DF 0x1004c4d0
unsigned int I3D_scene::GetWeatherSystemParam(WS_PARAM param){
   float f;
   switch(param){
   case WS_PARAM_ON: return ws_flags & WSF_ON;
   case WS_PARAM_SECTORS: return ws_flags & WSF_SECTORS;
   case WS_PARAM_DUMMIES: return ws_flags & WSF_DUMMIES;
   case WS_PARAM_COLOR_1: return ws_color_1;
   case WS_PARAM_COLOR_2: return ws_color_2;
                              //float values are returned as their bits
   case WS_PARAM_SPEED: f = ws_speed * 1000.0f; return *(unsigned int*)&f;
   case WS_PARAM_ELEM_LENGTH: f = ws_elem_length; return *(unsigned int*)&f;
   case WS_PARAM_AREA_SIZE: f = ws_area_size; return *(unsigned int*)&f;
   case WS_PARAM_AREA_HEIGHT: f = ws_area_height; return *(unsigned int*)&f;
   case WS_PARAM_ELEM_WIDTH: f = ws_elem_half_width * 2.0f; return *(unsigned int*)&f;
   case WS_PARAM_NUM_ELEMENTS: return ws_num_elements;
   case WS_PARAM_DIR_X: f = ws_dir.x; return *(unsigned int*)&f;
   case WS_PARAM_DIR_Y: f = ws_dir.y; return *(unsigned int*)&f;
   case WS_PARAM_DIR_Z: f = ws_dir.z; return *(unsigned int*)&f;
   case WS_PARAM_SNOW:
      if(ws_flags & WSF_SNOW)
         return 1;
      return 0;
   case WS_PARAM_15:
      if(ws_flags & WSF_0200)
         return 1;
      return (ws_flags & WSF_0400) >> 9;
   }
   return (unsigned int)-1;
}

//----------------------------

// LS3DF 0x1004c660
void I3D_scene::m_UpdateWeatherSystem(){
   if(!(ws_flags & WSF_ON) || !(primary_sector->sct_flags & SCTF_VISIBLE) || !ws_num_elements){
      weather_used = 0;
      return;
   }
                              //time since the last update
   static int move_tick = driverTickTime;  //hash-fitted name
   unsigned int time_delta = driverTickTime - move_tick;
   move_tick = driverTickTime;
   weather_used = 0;
                              //cosine of half the view angle over the screen diagonal
   float cos_view = (float)cos((float)sqrt(pCurrentCamera->GetAspectRatio() * pCurrentCamera->GetAspectRatio() + 1.0f) *
      pCurrentCamera->fov * .5f);
   S_vector cam_pos = pCurrentCamera->GetMatrix()(3);
   S_vector cam_dir = pCurrentCamera->GetWorldDir();
                              //movement of the camera since the last update
   static S_vector last_cam_pos = pCurrentCamera->GetMatrix()(3);
                              //normalized but not used (LS3D and LS3DF compute it)
   S_vector move_dir = cam_pos - last_cam_pos;
   S_vector cam_move = last_cam_pos - cam_pos;
                              //only the movement in x and z slants the rain
   cam_move.y = 0.0f;
   last_cam_pos = cam_pos;
   move_dir.Normalize();

   if(ws_flags & WSF_SNOW){
                              //snow: the direction turns around y
      S_matrix m = RotateYMatrix(driverTickTime * .0007f);
      ws_dir_2 = ws_dir * m;
   }else{
                              //rain: the drops slant against the camera movement in x and z
      S_vector dir;
      if(!IsMrgZeroLess(cam_move.z * cam_move.z + cam_move.x * cam_move.x)){
         S_vector d = ws_dir * (float)time_delta * ws_speed + cam_move;
                              //LS3DF normalizes the copy (reads d, writes dir)
         dir = d;
         dir.Normalize();
      }else
         dir = ws_dir;
                              //blend the direction in slowly
      if(!IsMrgZeroLess((ws_dir_2 - dir).Square())){
         float blend = min(1.0f, (float)time_delta * .01f);
         ws_dir_2 = dir * blend + ws_dir_2 * (1.0f - blend);
      }
   }
                              //from the position to the end of a rain drop (sector and dummy tests)
   S_vector tail = -ws_dir_2 * ws_elem_length;
   ws_matrix.SetDir(ws_dir_2);

   if(!ws_vertex_list.vb || ws_num_elements > weather_allocated){
      weather_allocated = ws_num_elements;
      if(ws_vertex_list.vb){
         cVBMan.m_Free(ws_vertex_list);
         ws_vertex_list.Clear();
      }
      if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_WRITEONLY, sizeof(LVERTEX),
         ws_num_elements * WE_NUM_VERTICES, ws_vertex_list, VF_LVERTEX, false)){
         dbgPrintf("WeatherSystem ERROR !!! VB creating !");
         return;
      }
      ws_filled_scene = NULL;
   }
                              //create the missing elements
   int num_elements = ws_elements.size();
   if(num_elements < ws_num_elements){
      ws_elements.reserve(ws_num_elements);
      for(int i = ws_num_elements; i > num_elements; i--){
         WE_STRUCT we;
                              //random position in the box around the camera (area size ws_area_size in x
                              // and z, ws_area_height in y)
         we.pos = cam_pos - S_vector(ws_area_size, ws_area_height, ws_area_size);
         we.pos.x += RandFloat() * ws_area_size * 2.0f;
         we.pos.y += RandFloat() * ws_area_height * 2.0f;
         we.pos.z += RandFloat() * ws_area_size * 2.0f;
         we.min_y = cam_pos.y - ws_area_height;
         we.angle = RandFloat() * PI;
         S_matrix m = RotateZMatrix(we.angle);
         we.corners[1] = S_vector(-ws_elem_half_width, 0.0f, 0.0f) * m;
         we.corners[2] = S_vector(ws_elem_half_width, 0.0f, 0.0f) * m;
         if(ws_flags & WSF_SNOW){
            we.corners[0] = S_vector(0.0f, 0.0f, ws_elem_length * -.5f) * m;
            we.corners[3] = S_vector(0.0f, 0.0f, ws_elem_length * .5f) * m;
         }else{
            we.corners[0] = S_vector(0.0f, 0.0f, -ws_elem_length) * m;
            we.corners[3] = S_vector(0.0f, 0.0f, ws_elem_length * (1.0f / 6.0f)) * m;
         }
                              //any value of the full unsigned range
         we.time_offset = (unsigned int)(RandFloat() * 4294967296.0f);
         ws_elements.push_back(we);
      }
   }

   LVERTEX *verts = (LVERTEX*)ws_vertex_list.vbuf->m_Lock(ws_vertex_list.base_index, 0);
   if(ws_filled_scene != this){
                              //colors and UVs: color_1 and UV (.5, .5) in the middle of each triangle, color_2
                              // and the UV of the quad corner on the corners
      unsigned int color_1, color_2;
      if(m_ProblemFlags & IGPROB_NO_MODULATE2X){
         color_1 = DoubleColor(ws_color_1);
         color_2 = DoubleColor(ws_color_2);
      }else{
         color_1 = ws_color_1;
         color_2 = ws_color_2;
      }
      LVERTEX *v = verts;
      for(int i = ws_num_elements; i; i--, v += WE_NUM_VERTICES){
         v[0].diffuse = color_2;
         v[1].diffuse = color_2;
         v[2].diffuse = color_1;
         v[3].diffuse = color_2;
         v[4].diffuse = color_2;
         v[5].diffuse = color_1;
         v[6].diffuse = color_2;
         v[7].diffuse = color_2;
         v[8].diffuse = color_1;
         v[9].diffuse = color_2;
         v[10].diffuse = color_2;
         v[11].diffuse = color_1;
         v[0].u = 0.0f;
         v[0].v = 0.0f;
         v[1].u = 1.0f;
         v[1].v = 0.0f;
         v[2].u = .5f;
         v[2].v = .5f;
         v[3].u = 1.0f;
         v[3].v = 0.0f;
         v[4].u = 1.0f;
         v[4].v = 1.0f;
         v[5].u = .5f;
         v[5].v = .5f;
         v[6].u = 1.0f;
         v[6].v = 1.0f;
         v[7].u = 0.0f;
         v[7].v = 1.0f;
         v[8].u = .5f;
         v[8].v = .5f;
         v[9].u = 0.0f;
         v[9].v = 1.0f;
         v[10].u = 0.0f;
         v[10].v = 0.0f;
         v[11].u = .5f;
         v[11].v = .5f;
      }
      ws_filled_scene = this;
   }
   float speed = ws_speed;
                              //sectors near the camera: elements inside them are not drawn
   near_sectors.reset();
   if(ws_flags & WSF_SECTORS){
      near_sectors.reserve(num_sectors);
      I3D_sector *sct = first_sector;
      for(int i = num_sectors; i; i--, sct = sct->next_sector){
         I3D_bsphere bsphere = sct->GetHRBoundVolW().bsphere;
         S_vector d = cam_pos - bsphere.pos;
         float radius = bsphere.radius + ws_area_radius;
         if(d.Square() < radius * radius)
            near_sectors.push_back(sct);
      }
   }

   WE_STRUCT *we = ws_elements.begin();
   for(int i = ws_num_elements; i; i--, we++){
      S_vector pos = ws_dir * (float)time_delta * speed + we->pos;
      S_vector to_pos = pos - cam_pos;
                              //not used: a guess. LS3DF's operand order in both cam_dir.Dot(to_pos) needs
                              // to_pos.x named in the source and one more local (docs/codegen.md)
      float to_pos_x = to_pos.x;
      if(pos.y <= we->min_y || to_pos.Square() >= ws_area_radius * ws_area_radius){
                              //fell out of the area: start again at a random place
         pos = cam_pos - S_vector(ws_area_size, ws_area_height, ws_area_size);
         pos.x += RandFloat() * ws_area_size * 2.0f;
         pos.y += RandFloat() * ws_area_height * 2.0f;
         pos.z += RandFloat() * ws_area_size * 2.0f;
         we->min_y = cam_pos.y - ws_area_height;
         to_pos = pos - cam_pos;
      }
      if(ws_flags & WSF_SNOW){
                              //snow sways in x and z
         pos.x = (float)(pos.x - sin((driverTickTime + we->time_offset) * .002f) * .004f);
         pos.z = (float)(sin((driverTickTime + we->time_offset + 500) * .002f) * .004f + pos.z);
      }
      we->pos = pos;
                              //not in front of the camera, or outside the view
      if(cam_dir.Dot(to_pos) <= 0.0f)
         continue;
      to_pos.Normalize();
      if(cam_dir.Dot(to_pos) <= cos_view)
         continue;

      S_vector end = tail + pos;
      if(near_sectors.size() > 0){
         if(GetSector(pos, near_sectors.begin(), near_sectors.size()) != primary_sector){
            we->min_y = WE_RESTART_Y;
            continue;
         }
         if(GetSector(end, near_sectors.begin(), near_sectors.size()) != primary_sector){
            we->min_y = WE_RESTART_Y;
            continue;
         }
      }
      if(ws_flags & WSF_DUMMIES){
                              //elements in a dummy's box are not drawn (e.g. under a roof)
         int j;
         for(j = ws_dummies.size(); j--; ){
            DUMMY_STRUCT &ds = ws_dummies[j];
            if(ds.change_count != ds.dummy->change_count)
               m_PrepareDummyStruct(&ds, ds.dummy);
            if((ds.center - pos).Square() > ds.radius_2 && (ds.center - end).Square() > ds.radius_2)
               continue;
                              //position or end inside the box: between its 3 side planes and the
                              // opposite sides
            float d = pos.DistanceToPlane(ds.planes[0]);
            if(!(d < 0.0f || d > ds.size[0])){
               d = pos.DistanceToPlane(ds.planes[1]);
               if(!(d < 0.0f || d > ds.size[1])){
                  d = pos.DistanceToPlane(ds.planes[2]);
                  if(!(d < 0.0f || d > ds.size[2]))
                     break;
               }
            }
            d = end.DistanceToPlane(ds.planes[0]);
            if(!(d < 0.0f || d > ds.size[0])){
               d = end.DistanceToPlane(ds.planes[1]);
               if(!(d < 0.0f || d > ds.size[1])){
                  d = end.DistanceToPlane(ds.planes[2]);
                  if(!(d < 0.0f || d > ds.size[2]))
                     break;
               }
            }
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
                              //vector copies (LS3DF: 3 moves through a pointer per vertex)
      (S_vector&)verts[0] = c1;
      (S_vector&)verts[1] = c0;
      (S_vector&)verts[2] = pos;
      (S_vector&)verts[3] = c0;
      (S_vector&)verts[4] = c2;
      (S_vector&)verts[5] = pos;
      (S_vector&)verts[6] = c2;
      (S_vector&)verts[7] = c3;
      (S_vector&)verts[8] = pos;
      (S_vector&)verts[9] = c3;
      (S_vector&)verts[10] = c1;
      (S_vector&)verts[11] = pos;
      verts += WE_NUM_VERTICES;
      ++weather_used;
   }
}

//----------------------------

// LS3DF 0x1004ddd0
void I3D_scene::m_RenderWeatherSystem(){
   if(!weather_used)
      return;
   if(!(ws_flags & WSF_ON))
      return;
                              //fog of the primary sector's fog light
   const I3D_light *lp = primary_sector->fog_light;
   if(lp && renderState[RS_FOG]){
      switch(lp->ltype){
      case I3DLIGHT_FOG:{
         float end = pCurrentCamera->range_f * lp->range_f_scaled;
         float start = end * lp->range_n_scaled;
         setNewFogState(FOGSTATE_ON, FOGTYPE_LINEAR, start, end, D3D_COLOR(lp->color));
      }break;
      case I3DLIGHT_FOG_EXP:
         setNewFogState(FOGSTATE_ON, FOGTYPE_EXP, lp->range_n, 0.0f, D3D_COLOR(lp->color));
         break;
      case I3DLIGHT_FOG_EXP2:
         setNewFogState(FOGSTATE_ON, FOGTYPE_EXP2, lp->range_n, 0.0f, D3D_COLOR(lp->color));
         break;
      }
   }
   setNewColorOp(m_Modulate2X);
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
   setNewClipState(CLIPSTATE_ON);
   setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   if((ws_flags & WSF_SNOW) && snow_image)
      m_pD3DDevice8->SetTexture(0, snow_image->d3d_texture);
   else
      m_pD3DDevice8->SetTexture(0, NULL);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
   setNewCullState(D3DCULL_NONE);
   pGlobalIGraph->SetWorldMatrix(*(S_matrix*)I3D_identity_matrix);
   SetVertexFormat(VF_LVERTEX);
   m_pD3DDevice8->SetStreamSource(0, ws_vertex_list.vb, sizeof(LVERTEX));
   m_pD3DDevice8->DrawPrimitive(D3DPT_TRIANGLELIST, ws_vertex_list.base_index, weather_used * 4);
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
      bvol = &vis->bound_volume_w;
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

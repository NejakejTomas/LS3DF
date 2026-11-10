// Rendering: I3D_driver::Render and its helpers (LS3DF.dll, game 1.2). The file name follows LS3D's render.obj.
// Member names of the help structs are not known (guesses).

#include <assert.h>
#include "IGraph\IGraph_i.h"
#include "I3D\render.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_sound.h"
#include "I3D\I3d_area.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_shadow.h"
#include "I3D\I3d_projector.h"
#include "I3D\I3d_landscape.h"
#include "I3D\I3d_portal.h"
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "IGraph\ITexture.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"
#include "ISnd\IS_3Dlistener.h"

                              //areas the camera is in (LS3D name)
// LS3DF 0x10061cd0 `dynamic initializer for 'CurrentActiveAreaList''
C_list<I3D_area*> CurrentActiveAreaList(32);   //LS3DF 0x101c4ce4
                              //sounds of the areas the camera left (LS3D name)
// LS3DF 0x10061d20 `dynamic initializer for 'SoundsForDeactivation''
C_list<I3D_sound*> SoundsForDeactivation(32);  //LS3DF 0x101c4c40
I3D_camera *pCurrentCamera;   //LS3DF 0x101c4cf8
                              //sectors of the camera (LS3D names)
I3D_sector *pPrevLastCameraSector;  //LS3DF 0x101c4cfc
I3D_sector *pLastCameraSector;      //LS3DF 0x101c4d00

                              //render frame counter (written by the render code at LS3DF 0x10062030; place in
                              // the data section not checked)
unsigned int RenderNumber;    //LS3DF 0x100afc24
unsigned int RenderNumberMinus1; //LS3DF 0x100bfda0, RenderNumber - 1
                              //LS3D names (place in the data section not checked)
I3D_scene *pCurrentScene;     //LS3DF 0x101c4cf4
float FOVDistCorrection;      //LS3DF 0x101c4ca0
float RSLodQuality;           //LS3DF 0x101c4ca4
const S_matrix *pViewProjMatrix; //LS3DF 0x101c4cd0 (LS3D: const S_matrix *const, written by a cast)
float FOVDistCorrection2;     //LS3DF 0x101c4cd4
bool renderCameraChanged;     //LS3DF 0x101c4ce0
                              //names are guesses
static bool render_weather;   //LS3DF 0x101c4cd8, true in the main pass: the weather system is drawn too
static int render_state_38;   //LS3DF 0x101c4cdc, renderState[RS_UNKNOWN_38] (read by nothing)
static bool in_scene_callback;   //LS3DF 0x101c4d14, the scene callback is running
static bool in_render;        //LS3DF 0x101c4d15, Render is running

bool RecomputeAllGeometry = true;   //LS3DF 0x100a93f0 (LS3D public; place in the data section not checked)

// LS3DF 0x10061d70 `dynamic initializer for 'AddFGHlpStruct''
_MM_ALIGN16 ADD_FG_HELP_STRUCT AddFGHlpStruct;   //LS3DF 0x101c4c60
// LS3DF 0x10061dd0 `dynamic initializer for 'AddPrtEHlpStruct''
ADD_PRTE_HELP_STRUCT AddPrtEHlpStruct; //LS3DF 0x101c4cb0

//----------------------------

// LS3DF 0x10061da0
ADD_FG_HELP_STRUCT::~ADD_FG_HELP_STRUCT(){
   sort_list.Free();
   fgroups.Free();
}

//----------------------------

// LS3DF 0x10061e00
ADD_PRTE_HELP_STRUCT::~ADD_PRTE_HELP_STRUCT(){
   sort_list.Free();
   elements.Free();
}

//----------------------------

                              //first level of detail whose range reaches dist; beyond the range of the last
                              // level num_lods (nothing is drawn); name is ours (inline in GetObjectLOD)
inline int FindLevel(I3D_mesh_object *mesh, float dist){
   int last = mesh->num_lods - 1;
   int i;
   for(i = 0; i < last; i++){
      if(mesh->lods[i] && dist <= mesh->lods[i]->lod_range)
         return i;
   }
   I3D_mesh_level *mlevel = mesh->lods[i];
   if(mlevel && mlevel->lod_range > 0.0f && dist > mlevel->lod_range)
      return mesh->num_lods;
   return i;
}

//not 100%: other registers (LS3DF keeps the mesh in edi and num_lods in ecx; we: ebp, esi); the code shape
// matches. LS3DF's loop counter is lod_index itself (as in LS3D, which has the loop in place): the loop written
// in place with a goto past the last-level test gives LS3DF's blocks and size, but other registers
// (116 of 180 instructions, now 130)
// LS3DF 0x10061e30
int GetObjectLOD(I3D_object *obj, const float &dist_2){
   I3D_mesh_object *mesh = obj->mesh;
   int lod_index;
   if(mesh->num_lods == 1){
      I3D_mesh_level *mlevel = mesh->lods[0];
      if(!mlevel)
         return 0;
      if(mlevel->lod_range <= 0.0f)
         return 0;
      float scale = RSLodQuality * obj->world_scale;
      if(dist_2 / (scale * scale) > mlevel->lod_range)
         lod_index = 1;
      else
         lod_index = 0;
   }else{
      float scale = RSLodQuality * obj->world_scale;
      lod_index = FindLevel(mesh, dist_2 / (scale * scale));
   }
   if(lod_index != obj->curr_lod && (obj->frm_flags & OBJ_CB_LOD_CHANGE))
      obj->callback(obj, (LS3D_CALLBACK_MESSAGE)OBJ_CB_LOD_CHANGE, obj->curr_lod, lod_index);
   if(obj->vis_flags & VISF_0010){
                              //the level of detail chooses only the material (drawn is level 0)
      int last = mesh->num_lods - 1;
      if(lod_index <= last){
         if(renderState[RS_LOD_LOWER] && lod_index < last)
            ++lod_index;
                              //texture not loaded yet: use the first other level whose texture is ready
         ITexture *tex = mesh->lods[lod_index]->fgroups->material->GetTexture();
         if(tex && !tex->IsAvailable()){
            int i;
            for(i = 0; i < last; i++){
               if(i != lod_index && (mesh->lods[i]->fgroups->material->GetTexture()->flags & TEXTF_CREATED))
                  break;
            }
            lod_index = (i < last) ? i : last;
         }
         if(obj->curr_lod != lod_index){
            obj->curr_lod = lod_index;
            obj->vis_flags |= VISF_LOD_UV_CHANGED;
         }
         return 0;
      }
   }else
      obj->curr_lod = lod_index;
   return lod_index;
}

//----------------------------

// LS3DF 0x10062010
LS3D_RESULT I3D_driver::initRender(){
   CloseParticle();
   InitParticle();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10062020
void I3D_driver::closeRender(){
   CloseParticle();
}

//----------------------------
// Render helpers (inline: LS3DF has their code in Render; names are ours).

                              //add the frames of the sector that are visible in this frame to the render list;
                              // the near sector's entries get the camera's sector (for the fog)
inline void I3D_driver::m_AddSectorFrames(I3D_sector *sct){

   AddFGHlpStruct.sector = sct == pCurrentScene->extra_sectors[2] ? pCurrentCamera->curr_sector : sct;
   for(I3D_frame *frm = sct->next_visible; frm; frm = frm->next_visible){
      if(frm->last_render == RenderNumber)
         objEnumProc(frm);
   }
}

//----------------------------
                              //set the fog of a fog light; other light types change nothing
                              //(a macro: LS3DF has this code in place, with other inline decisions than an
                              // inline function gives)
#define SET_FOG_LIGHT(lp) \
   switch((lp)->GetLightType()){ \
   case I3DLIGHT_FOG:{ \
         float end = (lp)->range_f_scaled * pCurrentCamera->range_f; \
         float start = end * (lp)->range_n_scaled; \
         setNewFogState((FOG_STATE)1, (FOG_TYPE)0, start, end, D3D_COLOR((lp)->color)); \
      }break; \
   case I3DLIGHT_FOG_EXP: \
      setNewFogState((FOG_STATE)1, (FOG_TYPE)1, (lp)->range_n, 0.0f, D3D_COLOR((lp)->color)); \
      break; \
   case I3DLIGHT_FOG_EXP2: \
      setNewFogState((FOG_STATE)1, (FOG_TYPE)2, (lp)->range_n, 0.0f, D3D_COLOR((lp)->color)); \
      break; \
   }

                              //set the fog for a visual: lp is the fog light of its sector; no fog without it, with
                              // RS_FOG off or for visuals with VISF_NO_FOG
#define SET_FGROUP_FOG(lp, vis) \
   if(!(lp) || !renderState[RS_FOG] || ((vis)->GetVisFlags() & VISF_NO_FOG)) \
      setNewFogState((FOG_STATE)0, (FOG_TYPE)0, 0.0f, 0.0f, 0); \
   else{ \
      SET_FOG_LIGHT(lp) \
   }

//----------------------------
                              //draw the sorted render list: the opaque entries in sort order, then the alpha
                              // entries in reverse order; in the main pass the weather system is drawn after each
                              // part
inline void I3D_driver::m_DrawRenderList(){

                              //the asserts are ours: LS3DF's inline decisions need 26 of them here (24 to 28
                              // give LS3DF's calls; todo)
   assert(pCurrentScene);
   assert(pCurrentCamera);
   assert(m_pD3DDevice8);
   assert(AddFGHlpStruct.num_opaque >= 0);
   assert(AddFGHlpStruct.num_alpha >= 0);
   assert(AddFGHlpStruct.num_opaque + AddFGHlpStruct.num_alpha == AddFGHlpStruct.fgroups.count);
   assert(AddFGHlpStruct.sort_list.Count() == (unsigned int)AddFGHlpStruct.fgroups.count);
   assert(!AddFGHlpStruct.fgroups.count || AddFGHlpStruct.fgroups.data);
   assert(!AddFGHlpStruct.sort_list.Count() || AddFGHlpStruct.num_opaque <= AddFGHlpStruct.fgroups.count);
   assert(AddFGHlpStruct.camera == pCurrentCamera);
   int i;
   for(i = 0; i < AddFGHlpStruct.num_opaque; i++){
      assert(AddFGHlpStruct.sort_list[i] < (unsigned int)AddFGHlpStruct.fgroups.count);
      RENDER_FG_HELP_STRUCT *fg = &AddFGHlpStruct.fgroups.data[AddFGHlpStruct.sort_list[i]];
      assert(fg->vis);
      assert(!(fg->sort_key & 0x80000000));
      assert(fg->clip == 0 || fg->clip == 1);
      const I3D_light *lp = NULL;
      if(fg->sector)
         lp = fg->sector->GetFogLight();
      assert(!lp || lp->GetLightType() >= I3DLIGHT_FOG);
      assert(!lp || lp->GetLightType() <= I3DLIGHT_FOG_EXP2);
      assert(m_pD3DDevice8);
      assert(pCurrentCamera);
      SET_FGROUP_FOG(lp, fg->vis);
      if(fg->clip)
         setNewClipState((CLIP_STATE)1);
      else
         setNewClipState((CLIP_STATE)0);
                              //VISF_ZBIAS -> z-bias 2
      setNewZBias((fg->vis->GetVisFlags() >> 7) & 2);
      fg->vis->m_RenderFGroup(fg);
   }
   if(render_weather && !in_scene_callback)
      pCurrentScene->m_RenderWeatherSystem();
   if(AddFGHlpStruct.num_alpha){
      for(i = AddFGHlpStruct.fgroups.count - 1; i >= AddFGHlpStruct.num_opaque; i--){
         assert(AddFGHlpStruct.sort_list[i] < (unsigned int)AddFGHlpStruct.fgroups.count);
         RENDER_FG_HELP_STRUCT *fg = &AddFGHlpStruct.fgroups.data[AddFGHlpStruct.sort_list[i]];
         assert(fg->vis);
         assert(fg->sort_key & 0x80000000);
         assert(fg->clip == 0 || fg->clip == 1);
         assert(fg->sector);
         const I3D_light *lp = fg->sector->GetFogLight();
         assert(!lp || lp->GetLightType() >= I3DLIGHT_FOG);
         assert(!lp || lp->GetLightType() <= I3DLIGHT_FOG_EXP2);
         assert(m_pD3DDevice8);
         SET_FGROUP_FOG(lp, fg->vis);
         if(fg->clip)
            setNewClipState((CLIP_STATE)1);
         else
            setNewClipState((CLIP_STATE)0);
         setNewZBias((fg->vis->GetVisFlags() >> 7) & 2);
         fg->vis->m_RenderFGroup(fg);
      }
   }
   if(render_weather)
      pCurrentScene->m_RenderWeatherSystem();
}

//----------------------------
                              //D3D clear flags for the z-buffer, with stencil if the hardware has it
#define CLEAR_ZB_FLAGS (((m_HardwareCaps & 0x10) | 8) >> 2)

//----------------------------

                              //not 100% (3708 of 3765 instructions); open: the camera pointer of the FOV block
                              // and the changed flag (LS3DF: ecx, al; we: eax, cl) with the zero register of the
                              // render list reset, the last-sector register (ecx), 'shl' in the first inlined
                              // push_back, 'push edx' in the fog-off calls of the opaque loops, one fog product
                              // order, setNewAlphaOp before the last callback (LS3DF calls it)
// LS3DF 0x10062030
LS3D_RESULT I3D_driver::Render(I3D_scene *const scene){

                              //the asserts are ours: they give LS3DF's inline weight (todo)
   assert(this);
   assert(pI3DDriver == this);
   assert(m_pD3DDevice8);
   assert(pGlobalIGraph);
   assert(pPERender);
   assert(renderState);
   if(!scene)
      return I3DERR_GENERIC;
   if(!I3DIsInit)
      return I3DERR_NOTINITIALIZED;
   {
                              //__asm: no C++ way to read the FPU status and control word in VC6
      unsigned int fpu;
      __asm fnstsw word ptr fpu
      if(fpu & 0x80)          //exception summary bit
         dbgPrintf("!! FPU exception flag set on entry I3D_driver::Render()  status:0x%x", (unsigned short)fpu);
                              //clear the FPU precision and rounding bits: 24 bit precision, round to nearest
      __asm fnstcw word ptr fpu
      fpu &= 0xf0ff;
      __asm fldcw word ptr fpu
   }
   if(in_render && !in_scene_callback){
      dbgPrintf("!! Rendering is NOT reentrant   Render()");
      return I3DERR_GENERIC;
   }
   in_render = true;
   pCurrentScene = scene;
   RenderNumberMinus1 = scene->last_render;
   RenderNumber = ++scene->last_render;

   pCurrentCamera = scene->current_camera;
   if(!pCurrentCamera){
                              //no camera: only clear the screen
      unsigned int clear_flags = (renderState[RS_CLEAR] != 0);
      pGlobalIGraph->ResetRenderProps();
      if(renderState[RS_CLEAR_ZB])
         clear_flags |= CLEAR_ZB_FLAGS;
      m_pD3DDevice8->Clear(0, NULL, clear_flags, D3D_COLOR(scene->bg_color), 1.0f, 0);
      if(!in_scene_callback)
         in_render = false;
      return I3DERR_GENERIC;
   }
   pCurrentCamera->UpdateSector();
   unsigned int clear_flags;
   if(in_scene_callback)
      clear_flags = 0;
   else{
      clear_flags = (renderState[RS_CLEAR] != 0);
      pGlobalIGraph->ResetRenderProps();
   }
   if(renderState[RS_CLEAR_ZB])
      clear_flags |= CLEAR_ZB_FLAGS;
                              //viewport of the scene (D3DVIEWPORT8 starts with X, Y, Width, Height)
   RECT rc;
   rc.left = scene->viewport_l;
   rc.top = scene->viewport_t;
   rc.right = scene->viewport_r - rc.left;
   rc.bottom = scene->viewport_b - rc.top;
   if(!EqualRect(&rc, (RECT*)&m_D3DViewPort8)){
      CopyRect((RECT*)&m_D3DViewPort8, &rc);
      if(FAILED(m_pD3DDevice8->SetViewport(&m_D3DViewPort8))){
         if(!in_scene_callback)
            in_render = false;
         return I3DERR_NOTINITIALIZED;
      }
   }
   if(clear_flags)
      m_pD3DDevice8->Clear(0, NULL, clear_flags, D3D_COLOR(scene->bg_color), 1.0f, 0);
   if(!in_scene_callback){
      if(FAILED(m_pD3DDevice8->BeginScene())){
         if(!in_scene_callback)
            in_render = false;
         return I3DERR_GENERIC;
      }
      if(scene->scn_callback_user & 1){
                              //callback before rendering (it may render other scenes)
         I3D_camera *cam = pCurrentCamera;
         in_scene_callback = true;
         scene->scn_callback((SCN_CALLBACK_MESSAGE)0, 0, 0);
         pCurrentCamera = cam;
         in_scene_callback = false;
         pGlobalIGraph->ResetRenderProps();
      }
   }
                              //one expression: LS3DF keeps the quotient on the FPU stack (fst) and multiplies
                              // it by the stored value (LS3D has the same code)
   FOVDistCorrection2 = (FOVDistCorrection = (PI * .5f) / pCurrentCamera->fov) * FOVDistCorrection;
   RSLodQuality = *(float*)&renderState[RS_LOD_SCALE];
   render_state_38 = renderState[RS_UNKNOWN_38];
   RSLodQuality *= FOVDistCorrection;

   if(pCurrentCamera->change_count == pCurrentCamera->last_change_count &&
      pCurrentCamera->curr_sector->change_count == pCurrentCamera->last_sector_change_count &&
      !RecomputeAllGeometry)
      renderCameraChanged = false;
   else
      renderCameraChanged = true;
   RecomputeAllGeometry = false;
   if(renderCameraChanged){
      pCurrentCamera->last_change_count = pCurrentCamera->change_count;
      pCurrentCamera->last_sector_change_count = pCurrentCamera->curr_sector->change_count;
      if(!in_scene_callback && scene->listener){
                              //the listener follows the camera
         scene->listener->SetPos(pCurrentCamera->GetMatrix()(3));
         scene->listener->SetDir(pCurrentCamera->GetMatrix()(2), pCurrentCamera->GetMatrix()(1));
         scene->listener->Update();
      }
   }
   if(!in_scene_callback){
                              //sounds of the areas: switch them on in the areas the camera is in
      unsigned int time = timeGetTime();
      if(scene->area_ring){
         I3D_area *area;
         const S_vector cam_pos = pCurrentCamera->GetMatrix()(3);
         area = scene->area_ring;
         int i;
         for(i = scene->num_areas; i; i--, area = area->ring_next){
            if(!renderCameraChanged && area->change_count == area->last_change_count)
               continue;
            area->last_change_count = area->change_count;
            if(area->CheckPoint(cam_pos)){
               CurrentActiveAreaList.add_unique(area);
            }else{
               CurrentActiveAreaList.fast_pop(area);
               for(int j = area->sounds.size(); j--; ){
                  I3D_sound *snd = area->sounds[j];
                  if(snd->sound_state != SNDSTATE_3)
                     if(!(snd->snd_flags & SNDF_OUT_AREA))
                        SoundsForDeactivation.push_back(snd);
               }
            }
         }
         I3D_area **active = CurrentActiveAreaList.begin();
         for(i = CurrentActiveAreaList.size(); i; i--, active++){
            for(int j = (*active)->sounds.size(); j--; ){
               I3D_sound *snd = (*active)->sounds[j];
               SoundsForDeactivation.fast_pop(snd);
               if(!(snd->snd_flags & SNDF_IN_AREA)){
                  if(snd->sound_state == SNDSTATE_3)
                     snd->m_SetState(SNDSTATE_4);
                  snd->snd_flags = (snd->snd_flags & ~SNDF_OUT_AREA) | SNDF_IN_AREA;
                  snd->area_switch_time = time;
                  if(snd->area_fade < 0.0f){
                     snd->area_fade = 0.0f;
                     snd->area_fade_time = (*active)->switch_fade_time;
                  }
               }
            }
         }
                              //sounds of the areas left: switch them off
                              //original bug (also in LS3D): the fade time comes from 'area' as the area loop left
                              // it (the first area of the ring), not from the area the sound is in
         for(i = SoundsForDeactivation.size(); i--; ){
            I3D_sound *snd = SoundsForDeactivation[i];
            snd->area_switch_time = time;
            unsigned int flags = snd->snd_flags;
            if(flags & SNDF_IN_AREA){
               snd->snd_flags = (flags & ~SNDF_IN_AREA) | SNDF_OUT_AREA;
               if(snd->area_fade < 0.0f){
                  snd->area_fade = 1.0f;
                  snd->area_fade_time = area->switch_fade_time;
               }
            }else{
               snd->snd_flags |= SNDF_OUT_AREA;
               snd->area_fade = 1.0f;
               snd->area_fade_time = area->switch_fade_time;
            }
         }
         SoundsForDeactivation.reset();
      }
                              //sounds of the sectors: on in the camera's sector; the sound properties of the
                              // sector left fade out, of the sector entered fade in
      if(!pLastCameraSector){
         I3D_sector *sct = pCurrentCamera->curr_sector;
         if(sct){
            pLastCameraSector = sct;
            pLastCameraSector->sct_flags &= ~SCTF_SOUND_FADE_OUT;
            pLastCameraSector->sound_blend_time = time;
            if(!sound_fade_sectors.exist(pLastCameraSector))
               sound_fade_sectors.push_back(pLastCameraSector);
            for(int i = pLastCameraSector->sound_list.size(); i--; ){
               I3D_sound *snd = pLastCameraSector->sound_list[i];
               if(!(snd->snd_flags & SNDF_IN_SECTOR)){
                  snd->fade_sector = pLastCameraSector;
                  if(snd->sound_state == SNDSTATE_3)
                     snd->m_SetState(SNDSTATE_4);
                  snd->snd_flags |= SNDF_IN_SECTOR;
               }
            }
         }
      }else
      if(pCurrentCamera->curr_sector != pLastCameraSector){
         pPrevLastCameraSector = pLastCameraSector;
         int i;
         for(i = pLastCameraSector->sound_list.size(); i--; ){
            I3D_sound *snd = pLastCameraSector->sound_list[i];
            if((snd->snd_flags & SNDF_IN_SECTOR) && !pCurrentCamera->curr_sector->sound_list.exist(snd)){
               snd->fade_sector = pLastCameraSector;
               snd->snd_flags &= ~SNDF_IN_SECTOR;
            }
         }
         pLastCameraSector->sct_flags |= SCTF_SOUND_FADE_OUT;
         pLastCameraSector->sound_blend_time = time;
         if(!sound_fade_sectors.exist(pLastCameraSector))
            sound_fade_sectors.push_back(pLastCameraSector);
         pLastCameraSector = pCurrentCamera->curr_sector;
         pLastCameraSector->sct_flags &= ~SCTF_SOUND_FADE_OUT;
         pLastCameraSector->sound_blend_time = time;
         if(!sound_fade_sectors.exist(pLastCameraSector))
            sound_fade_sectors.push_back(pLastCameraSector);
         for(i = 0; i < pLastCameraSector->sound_list.size(); i++){
            I3D_sound *snd = pLastCameraSector->sound_list[i];
            if(!(snd->snd_flags & SNDF_IN_SECTOR)){
               snd->fade_sector = pLastCameraSector;
               if(snd->sound_state == SNDSTATE_3)
                  snd->m_SetState(SNDSTATE_4);
               snd->snd_flags |= SNDF_IN_SECTOR;
            }
         }
      }
                              //update the sounds that are on
      int i;
      for(i = sounds.size(); i--; ){
         I3D_sound *snd = sounds[i];
         if(!(snd->frm_flags & FRMF_ON) || snd->sound_state == SNDSTATE_STOPPED)
            continue;
         if(snd->change_count != snd->unknown_14c){
                              //(meaning of unknown_14c and of the flags not known)
            snd->change_count = snd->unknown_14c;
            snd->snd_flags |= 0x83;
            snd->m_UpdateSound();
         }else{
            if(!renderCameraChanged && !snd->fade_sector && snd->snd_flags <= 0)
               continue;
            snd->m_UpdateSound();
         }
      }
                              //fade the sound properties of the sectors
      for(i = 0; i < sound_fade_sectors.size(); i++){
         I3D_sector *sct = sound_fade_sectors[i];
         int delta = time - sct->sound_blend_time;
         if(delta <= 0)
            continue;
         float step = (1.0 / sct->sound_props.unknown_24) * delta;
         sct->sound_blend_time = time;
         if(sct->sct_flags & SCTF_SOUND_FADE_OUT){
            if(IsMrgZeroLess(sct->sound_blend)){
               sound_fade_sectors.fast_remove(i);
               i--;
               continue;
            }
            sct->sound_blend = max(sct->sound_blend - step, 0.0);
         }else{
            if(IsMrgZeroLess(1.0 - sct->sound_blend)){
               sound_fade_sectors.fast_remove(i);
               i--;
               continue;
            }
            sct->sound_blend = min(step + sct->sound_blend, 1.0);
         }
         if(sct == pLastCameraSector && pPrevLastCameraSector)
            scene->m_UpdateSoundProperties(sct, pPrevLastCameraSector, sct->sound_blend);
      }
      if(pCurrentCamera->curr_sector->sct_flags & SCTF_SOUND_CHANGED)
         scene->m_UpdateSoundProperties(pCurrentCamera->curr_sector, NULL, 1.0f);
                              //with hardware T&L (meaning not checked)
      if(m_HardwareCaps & 1){
         I3D_mirror **mir = scene->mirrors.begin();
         for(i = scene->mirrors.size(); i; i--, mir++)
            (*mir)->Tick(0);
      }
   }
                              //the render list
   AddPrtEHlpStruct.Clear();
   AddFGHlpStruct.Clear();
   AddFGHlpStruct.camera = pCurrentCamera;
   AddFGHlpStruct.cam_pos = pCurrentCamera->GetMatrix()(3);
   AddFGHlpStruct.scene = scene;
   AddFGHlpStruct.sector = NULL;
   if(renderState[RS_USESHADOWS]){
      I3D_shadow **shd = scene->shadows.begin();
      for(int i = scene->shadows.size(); i; i--){
         (*shd)->UpdateVisual();
         shd++;
      }
   }
   pViewProjMatrix = &pCurrentCamera->view_proj;
   ProcessPortals(scene);
   ProcessOccluders(scene);

   if(!in_scene_callback && renderState[RS_DRAWVISUALS]){
      if(scene->primary_sector->sct_flags & SCTF_VISIBLE){
                              //the backdrop: sorted by the distance, without z-buffer
         pViewProjMatrix = &pCurrentCamera->view_proj_backdrop;
         scene->SetViewProjMatrix(*pViewProjMatrix);
         m_pD3DDevice8->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&pCurrentCamera->view_matrix_backdrop);
         m_pD3DDevice8->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&pCurrentCamera->m_proj_backdrop);
         m_AddSectorFrames(scene->extra_sectors[0]);
         int num = AddFGHlpStruct.fgroups.count;
         AddFGHlpStruct.sort_list.Reserve(num);
         while(num--){
            I3D_visual *vis = AddFGHlpStruct.fgroups.data[num].vis;
            if(!(vis->vis_flags & VISF_40000))
               vis->UpdateWBoundProc();
            S_vector pos = vis->bound_volume_w.bsphere.pos;
                              //Dot, not Square: LS3DF's operand order
            AddFGHlpStruct.sort_list.Add(num, -FloatToInt(pos.Dot(pos) * 65536.0f));
         }
         AddFGHlpStruct.sort_list.Sort();
         cVBMan.m_UnlockAllVBuffers();
         cIBMan.m_UnlockAllIBuffers();
         m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
         m_DrawRenderList();
         AddFGHlpStruct.Clear();
         AddPrtEHlpStruct.Clear();
      }
      if(renderState[RS_USEZB]){
         if(pCurrentCamera->orthogonal)
            m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
         else
            m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, ZBufferEnable);
      }

      int num_mirrors = scene->mirrors.size();
      if(num_mirrors){
                              //the mirrors: render the mirrored scene of each visible mirror, then draw the
                              // mirror faces into the z-buffer (over the rendered image: black, alpha 0xfe)
         bool any_visible = false;
         pViewProjMatrix = &pCurrentCamera->view_proj;
         scene->SetViewProjMatrix(*pViewProjMatrix);
         m_pD3DDevice8->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&pCurrentCamera->view_matrix);
         m_pD3DDevice8->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&pCurrentCamera->m_proj);
         I3D_mirror **mir = scene->mirrors.begin();
         for(int n = num_mirrors; n; n--, mir++){
            (*mir)->TestVisibility();
            if(((*mir)->mirror_flags & MIRF_VISIBLE)){
               any_visible = true;
               if(((*mir)->mirror_flags & MIRF_DRAW) && (*mir)->ProcessMirror()){
                  m_CullMode = D3DCULL_CW;
                  setNewCullState(D3DCULL_NONE);
                  cVBMan.m_UnlockAllVBuffers();
                  cIBMan.m_UnlockAllIBuffers();
                  {
                     int num = AddFGHlpStruct.fgroups.count;
                     AddFGHlpStruct.sort_list.Reserve(num);
                     while(num--)
                        AddFGHlpStruct.sort_list.Add(num, AddFGHlpStruct.fgroups.data[num].sort_key);
                     AddFGHlpStruct.sort_list.Sort();
                  }
                  m_DrawRenderList();
                  AddPrtEHlpStruct.Clear();
                  AddFGHlpStruct.Clear();
               }
            }
         }
         m_CullMode = D3DCULL_CCW;
         setNewCullState(D3DCULL_NONE);
         if(any_visible){
            m_pD3DDevice8->Clear(0, NULL, CLEAR_ZB_FLAGS, 0, 1.0f, 0);
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 0);
            I3D_mirror **mir = scene->mirrors.begin();
            for(int i = scene->mirrors.size(); i; i--, mir++){
               if(!((*mir)->mirror_flags & MIRF_VISIBLE))
                  continue;
               if((*mir)->mirror_flags & MIRF_DRAW)
                  (*mir)->DrawFaces(zero_vector, 0xfe);
               else
                  (*mir)->DrawFaces((*mir)->color, 0);
            }
            m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
            setNewAlphaState((ALPHA_STATE)1);
         }
      }
   }
                              //the scene
   pViewProjMatrix = &pCurrentCamera->view_proj;
   scene->SetViewProjMatrix(*pViewProjMatrix);
   m_pD3DDevice8->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&pCurrentCamera->view_matrix);
   m_pD3DDevice8->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&pCurrentCamera->m_proj);
   if(renderState[RS_USEZB]){
      if(pCurrentCamera->orthogonal)
         m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, ZBufferEnable);
   }
   if(renderState[RS_DRAWVISUALS]){
      I3D_sector *sct = scene->first_sector;
      for(int i = scene->num_sectors; i; i--, sct = sct->next_sector){
         if(sct->sct_flags & SCTF_VISIBLE)
            m_AddSectorFrames(sct);
      }
      if(scene->primary_sector->sct_flags & SCTF_VISIBLE)
         m_AddSectorFrames(scene->primary_sector);
      m_AddSectorFrames(scene->extra_sectors[1]);
   }
   if(renderState[RS_UNKNOWN_51])
      ProcessProjectors();
   if(renderState[RS_USESHADOWS])
      ProcessShadows();
   if(landscapes.size() > 0){
                              //landscapes, with the fog of the primary sector
      I3D_light *fog_light = scene->primary_sector->fog_light;
      if(fog_light && renderState[RS_FOG]){
         SET_FOG_LIGHT(fog_light);
      }
      for(int i = landscapes.size(); i--; ){
         landscapes[i]->m_Reset();
         landscapes[i]->m_Tessellate();
         landscapes[i]->m_Render();
      }
   }
   scene->m_UpdateWeatherSystem();
   cVBMan.m_UnlockAllVBuffers();
   cIBMan.m_UnlockAllIBuffers();
   pPERender->m_AddFGroups();
   {
      int num = AddFGHlpStruct.fgroups.count;
      AddFGHlpStruct.sort_list.Reserve(num);
      while(num--)
         AddFGHlpStruct.sort_list.Add(num, AddFGHlpStruct.fgroups.data[num].sort_key);
      AddFGHlpStruct.sort_list.Sort();
   }
   render_weather = true;
   m_DrawRenderList();
   render_weather = false;

   if(!in_scene_callback){
      setNewAlphaOp(D3DTOP_MODULATE);
      setNewColorOp(D3DTOP_MODULATE);
      setNewColorOp1(D3DTOP_DISABLE);
      setNewAlphaState((ALPHA_STATE)1);
      setNewBlendState((BLEND_STATE)0);
      setNewClipState((CLIP_STATE)1);
      if(scene->scn_callback_user & 2){
                              //callback after the scene, before the near sector
         I3D_camera *cam = pCurrentCamera;
         in_scene_callback = true;
         setNewZBias(0);
         scene->scn_callback((SCN_CALLBACK_MESSAGE)1, 0, 0);
         pCurrentCamera = cam;
         pCurrentScene = scene;
         in_scene_callback = false;
      }
      if(scene->extra_sectors[2]->first_child && renderState[RS_DRAWVISUALS]){
                              //the near sector: own projection, the z-buffer cleared first
         AddFGHlpStruct.Clear();
         AddPrtEHlpStruct.Clear();
         m_pD3DDevice8->Clear(0, NULL, CLEAR_ZB_FLAGS, 0, 1.0f, 0);
         pViewProjMatrix = &pCurrentCamera->view_proj_near;
         scene->SetViewProjMatrix(*pViewProjMatrix);
         m_pD3DDevice8->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&pCurrentCamera->m_proj_near);
         m_AddSectorFrames(scene->extra_sectors[2]);
         {
            int num = AddFGHlpStruct.fgroups.count;
            AddFGHlpStruct.sort_list.Reserve(num);
            while(num--)
               AddFGHlpStruct.sort_list.Add(num, AddFGHlpStruct.fgroups.data[num].sort_key);
            AddFGHlpStruct.sort_list.Sort();
         }
         cVBMan.m_UnlockAllVBuffers();
         cIBMan.m_UnlockAllIBuffers();
         m_DrawRenderList();
         pViewProjMatrix = &pCurrentCamera->view_proj;
         scene->SetViewProjMatrix(*pViewProjMatrix);
         m_pD3DDevice8->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&pCurrentCamera->m_proj);
      }
      if(scene->lensflares.size()){
                              //lens flares seen in this frame (objEnumProc) and the ones fading out; a lens flare
                              // that faded out is released
         m_pD3DDevice8->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
         setNewColorOp(D3DTOP_MODULATE);
         setNewAlphaOp(D3DTOP_MODULATE);
         setNewColorOp1(D3DTOP_DISABLE);
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)1);
         setNewFogState((FOG_STATE)0, (FOG_TYPE)0, 0.0f, 0.0f, 0);
         setNewClipState((CLIP_STATE)1);
         for(int i = 0; i < scene->lensflares.size(); i++){
            I3D_lensflare *lf = scene->lensflares[i];
            if(lf->lf_flags & LFF_SEEN){
               lf->Draw(true);
               lf->lf_flags &= ~LFF_SEEN;
            }else{
               lf->Draw(false);
               if(IsAbsMrgZero(lf->visibility)){
                  lf->Release();
                  scene->lensflares.fast_remove(i);
                  i--;
               }
            }
         }
      }
      if(!in_scene_callback){
         if(scene->scn_callback_user & 4){
                              //callback at the end
            setNewAlphaOp(D3DTOP_MODULATE);
            setNewColorOp(D3DTOP_MODULATE);
            setNewColorOp1(D3DTOP_DISABLE);
            setNewAlphaState((ALPHA_STATE)1);
            setNewBlendState((BLEND_STATE)0);
            setNewClipState((CLIP_STATE)1);
            setNewFogState((FOG_STATE)0, (FOG_TYPE)0, 0.0f, 0.0f, 0);
            in_scene_callback = true;
            setNewZBias(0);
            scene->scn_callback((SCN_CALLBACK_MESSAGE)2, 0, 0);
            in_scene_callback = false;
         }
         m_pD3DDevice8->EndScene();
         in_render = false;
      }
   }
   pCurrentScene = NULL;
   return I3D_OK;
}

//----------------------------
                              //add a visible visual to the render lists: particle elements with a sort key to
                              // AddPrtEHlpStruct, lens flares to the scene's list, others by m_AddFGroups (LS3D
                              // name; LS3D's objEnumProc walks the visible list itself, LS3DF's Render does that)
// LS3DF 0x10065560
void __fastcall objEnumProc(I3D_frame *frm){
   I3D_visual *vis = (I3D_visual*)frm;
   if(vis->owner)
      vis->owner->last_render = RenderNumber;
   if(m_ProblemFlags & 2)
      vis->frm_flags |= FRMF_CLIP;
   switch(vis->visual_type){
   case I3D_VISUAL_PROJECTOR:
      if(renderState[RS_UNKNOWN_51])
         break;
      return;
   case I3D_VISUAL_PART_BASE:
   case I3D_VISUAL_PART_ELEMENT:
      {
         I3D_part_element_base *pe = (I3D_part_element_base*)vis;
         if(pe->pe_flags & 0x600){
            unsigned int sort_key = (unsigned short)pe->sort_id << 16;
            if(pe->pe_flags & 3)
               sort_key |= FloatToInt(pe->view_depth);
            RENDER_PRTE_HELP_STRUCT hs;
            hs.vis = vis;
            hs.sort_key = sort_key;
            AddPrtEHlpStruct.elements.push_back(hs);
            return;
         }
      }
      vis->m_AddFGroups();
      return;
   case I3D_VISUAL_LENSF:
      {
                              //added to the scene's lens flares once
         I3D_lensflare *lf = (I3D_lensflare*)vis;
         if(!AddFGHlpStruct.scene->lensflares.exist(lf)){
            lf->ref++;
            AddFGHlpStruct.scene->lensflares.push_back(lf);
            lf->last_test_time = 0;
            lf->last_update_time = timeGetTime();
         }
         lf->lf_flags |= LFF_SEEN;
      }
      return;
   }
   vis->m_AddFGroups();
}

//----------------------------

// LS3DF 0x10065770
void I3D_driver::m_PrecacheFrames(I3D_frame *frm){
   for(; frm; frm = frm->next_sibling){
      if(!(frm->frm_flags & FRMF_ON))
         continue;
      if(frm->type == FRAME_VISUAL){
         I3D_visual *vis = (I3D_visual*)frm;
         if((vis->vis_flags & VISF_0800) && ((I3D_object*)vis)->mesh){
            I3D_object *obj = (I3D_object*)vis;
                              //the camera is put above the object, between the ranges of the level and of
                              // the one before it
            float prev_dist = 0.0f;
                              //VISF_0010: only level 0 is drawn
            int num_lods = 1;
            if(!(vis->vis_flags & VISF_0010))
               num_lods = obj->mesh->num_lods;
            for(int i = 0; i < num_lods; i++){
               if(!(vis->vis_flags & VISF_40000))
                  vis->UpdateWBoundProc();
               AddFGHlpStruct.cam_pos = vis->bound_volume_w.bsphere.pos;
               RSLodQuality = 1.0f / vis->world_scale;
               float dist = (float)sqrt(sqrt(obj->mesh->GetLOD(i)->lod_range));
               AddFGHlpStruct.cam_pos.z += (dist + prev_dist) * .5f;
               vis->m_AddFGroups();
               prev_dist = dist;
            }
         }else{
            if(!(vis->vis_flags & VISF_40000))
               vis->UpdateWBoundProc();
            AddFGHlpStruct.cam_pos = vis->bound_volume_w.bsphere.pos;
            RSLodQuality = 1.0f / vis->world_scale;
            vis->m_AddFGroups();
         }
                              //the entries are not drawn
         AddFGHlpStruct.fgroups.Clear();
      }
      m_PrecacheFrames(frm->first_child);
   }
}

//----------------------------

// LS3DF 0x100658f0
void I3D_driver::PrecacheScene(I3D_scene *scene){
                              //sector of the render list entries (its fog light is used)
   I3D_sector *sct = (I3D_sector*)CreateFrame(FRAME_SECTOR);
   AddFGHlpStruct.Clear();
   AddFGHlpStruct.scene = scene;
   AddFGHlpStruct.sector = sct;
   AddFGHlpStruct.camera = scene->current_camera;
   m_PrecacheFrames(scene->primary_sector->first_child);
   m_PrecacheFrames(scene->extra_sectors[1]->first_child);
   m_PrecacheFrames(scene->extra_sectors[0]->first_child);
   m_PrecacheFrames(scene->extra_sectors[2]->first_child);
   sct->Release();
   AddFGHlpStruct.Clear();
}

//----------------------------
                              //LS3DF calls the constructors from the dynamic initializers; with /Ob2 our build
                              // inlines them (the original source was heavier, reason not known)
#pragma auto_inline(off)

// LS3DF 0x100659a0
ADD_FG_HELP_STRUCT::ADD_FG_HELP_STRUCT(){
   fgroups.Init(0x400);
   sort_list.Init();
   unknown_0c = 0;
}

//----------------------------

// LS3DF 0x100659d0
ADD_PRTE_HELP_STRUCT::ADD_PRTE_HELP_STRUCT(){
   elements.Init(0x2000);
   sort_list.Init();
}

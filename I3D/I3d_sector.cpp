#include "I3D\I3d_sector.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_sound.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_portal.h"
#include "I3D\I3d_occluder.h"
#include "I3D\I3d_model.h"
#include "I3D\I3d_driver.h"
#include "I3D\Load.h"
#include <string.h>
#include <math.h>
#include <new>                //operator delete throw(): ~I3D_sector has fewer exception states, as in LS3DF

                              //from Insanity3D's Rules.h (no shared header yet)
template<class T> const T &Max(const T &t1, const T &t2){ return t1>t2 ? t1 : t2; }
template<class T> const T &Min(const T &t1, const T &t2){ return t1<t2 ? t1 : t2; }

                              //here, not in I3d_portal.cpp: LS3D and LS3DF have both after I3d_projector's globals
int portalVersion;            //LS3DF 0x101b4f28
int sectorVersion;            //LS3DF 0x101b4f2c

//----------------------------

// LS3DF 0x1004e9b0
void S_sector_sound_properties::SetupDefaults(){
   memset(this, 0, sizeof(*this));
   room_level_lf = 1.0f;
   room_level_hf = .99f;
   decay_time = 1490;
   decay_hf_ratio = .38421053f;
   reflections = .67254543f;
   reflections_delay = 7;
   reverb = .85f;
   reverb_delay = 10;
   env_diffusion = 1.0f;
   decay_lf_ratio = .47368422f;
   room_level = 0.0f;
   reflections_pan.Zero();
   reverb_pan.Zero();
   echo_time = 250;
   echo_depth = 0.0f;
   modulation_time = 250;
   modulation_depth = 0.0f;
   room_rolloff_factor = 0.0f;
   air_absorption_hf = .95f;
   hf_reference = .21052632f;
   lf_reference = .23469388f;
   switch_fade_time = 500;
}

//----------------------------

                              //v * f; v is taken by value: LS3DF copies the vector to the stack first
static inline S_vector Scale(S_vector v, float f){ return S_vector(v.x * f, v.y * f, v.z * f); }

//----------------------------

// LS3DF 0x1004ea50
void S_sector_sound_properties::MakeBlend(const S_sector_sound_properties &ssp1, const S_sector_sound_properties &ssp2,
   float b2, bool use_eax){

   float b1 = (1.0f - b2);
   if(use_eax){
      room_level_lf = b1 * ssp1.room_level_lf + b2 * ssp2.room_level_lf;
      room_level_hf = b1 * ssp1.room_level_hf + b2 * ssp2.room_level_hf;
      decay_time = (int)(b1 * ssp1.decay_time + b2 * ssp2.decay_time);
      decay_hf_ratio = b1 * ssp1.decay_hf_ratio + b2 * ssp2.decay_hf_ratio;
      reflections = b1 * ssp1.reflections + b2 * ssp2.reflections;
      reflections_delay = (int)(b1 * ssp1.reflections_delay + b2 * ssp2.reflections_delay);
      reverb = b1 * ssp1.reverb + b2 * ssp2.reverb;
      reverb_delay = (int)(b1 * ssp1.reverb_delay + b2 * ssp2.reverb_delay);
      env_diffusion = b1 * ssp1.env_diffusion + b2 * ssp2.env_diffusion;
      decay_lf_ratio = b1 * ssp1.decay_lf_ratio + b2 * ssp2.decay_lf_ratio;
      room_level = b1 * ssp1.room_level + b2 * ssp2.room_level;
      reflections_pan = Scale(ssp1.reflections_pan, b1) + Scale(ssp2.reflections_pan, b2);
      reverb_pan = Scale(ssp1.reverb_pan, b1) + Scale(ssp2.reverb_pan, b2);
      echo_time = (int)(b1 * ssp1.echo_time + b2 * ssp2.echo_time);
      echo_depth = b1 * ssp1.echo_depth + b2 * ssp2.echo_depth;
      modulation_time = (int)(b1 * ssp1.modulation_time + b2 * ssp2.modulation_time);
      modulation_depth = b1 * ssp1.modulation_depth + b2 * ssp2.modulation_depth;
      room_rolloff_factor = b1 * ssp1.room_rolloff_factor + b2 * ssp2.room_rolloff_factor;
      air_absorption_hf = b1 * ssp1.air_absorption_hf + b2 * ssp2.air_absorption_hf;
      hf_reference = b1 * ssp1.hf_reference + b2 * ssp2.hf_reference;
      lf_reference = b1 * ssp1.lf_reference + b2 * ssp2.lf_reference;
   }
   switch_fade_time = (int)(b1 * ssp1.switch_fade_time + b2 * ssp2.switch_fade_time);
}

//----------------------------

// LS3DF 0x1004ed30
I3D_sector::I3D_sector():
   lights(32),
   sound_list(32),
   portals(32),
   connected_portals(32)
{
   type = FRAME_SECTOR;
   scene = NULL;
   num_bound_verts = 0;
   bound_verts = NULL;
   num_bound_faces = 0;
   bound_faces = NULL;
   sct_flags = 0x801;         //meaning not known
   num_ch_planes = 0;
   ch_planes = NULL;
   sct_change_count = 0;
   fog_light = NULL;
   num_fog_lights = 0;
   next_sector = prev_sector = NULL;
   first_occluder = NULL;
   bound_occluder = NULL;
   frm_flags |= 0x80000;      //meaning not known
   sound_blend = 0;
   sound_blend_time = 0;
   sound_props.SetupDefaults();
   frm_flags |= FRMF_08000000;
   group_bits = 0;
   ++sectorVersion;
}

//----------------------------

// LS3DF 0x1004ee80
I3D_sector::~I3D_sector(){
   ++sectorVersion;
   AddToRemoveFromSceneRing(NULL);
   if(bound_occluder){
      bound_occluder->sector = NULL;
      bound_occluder = NULL;
   }
   I3D_light **light = lights.begin();
   for(int i = lights.size(); i; i--, light++)
      (*light)->light_sectors.fast_pop(this);
   lights.clear();
                              //each call removes the first sound
   for(i = sound_list.size(); i; i--)
      DeleteSound(sound_list[0]);
   sound_list.clear();
   delete[] ch_planes;
   I3D_portal **prt;
   for(prt = portals.begin(); prt != portals.end(); prt++){
      I3D_portal *portal = *prt;
      if(portal->connect_sector)
         portal->connect_sector->connected_portals.fast_pop(portal);
      delete portal;
   }
   portals.clear();
   for(prt = connected_portals.begin(); prt != connected_portals.end(); prt++){
      I3D_portal *portal = *prt;
      portal->connect_sector = NULL;
   }
   connected_portals.clear();
   delete[] bound_verts;
   delete[] bound_faces;
}

//----------------------------
// LS3DF 0x1004f230
LS3D_RESULT I3D_sector::SetName(const char *name){
   if(!name)
      return I3D_frame::SetName(name);
                              //sector names get the prefix "sector "
   static char sector_name[64] = "sector ";
   strncpy(sector_name + 7, name, 54);
   return I3D_frame::SetName(sector_name);
}

//----------------------------
                              //not used in LS3DF, name and meaning not known
int unknown_100a8720 = 1;     //LS3DF 0x100a8720

//----------------------------

// LS3DF 0x1004f260
void I3D_sector::AddToRemoveFromSceneRing(I3D_scene *scn){
   if(scene == scn)
      return;
   if(scene && prev_sector){
      --scene->num_sectors;
      if(scene->first_sector == this)
         scene->first_sector = next_sector;
      if(prev_sector == this)
         scene->first_sector = NULL;
      else{
         prev_sector->next_sector = next_sector;
         next_sector->prev_sector = prev_sector;
      }
      scene->portal_version = 0;
      scene = NULL;
   }
   scene = scn;
   if(scn){
      if(!scn->first_sector){
         prev_sector = this;
         next_sector = this;
         scn->first_sector = this;
      }else{
                              //insert before the scene's first sector
         scn->first_sector->prev_sector->next_sector = this;
         prev_sector = scn->first_sector->prev_sector;
         next_sector = scn->first_sector;
         scn->first_sector->prev_sector = this;
      }
      ++scn->num_sectors;
      scene->portal_version = 0;
      if(bound_occluder && bound_occluder->GetParent() == this)
         bound_occluder->LinkTo(scene->primary_sector, 1);
   }
   ++sectorVersion;
   for(I3D_portal **pp = portals.begin(); pp != portals.end(); pp++)
      (*pp)->AddToSceneRing(scene);
}

//----------------------------

// LS3DF 0x1004f3d0
void I3D_sector::AddLight(I3D_light *lp){
   if(lights.exist(lp))
      return;
   if(lp->ltype >= 5 && lp->ltype <= 7){
                              //fog light
      ++num_fog_lights;
      if(lp->frm_flags & FRMF_ON)
         fog_light = lp;
   }
   ++sct_change_count;
   lights.push_back(lp);
   if(!lp->light_sectors.exist(this))
      lp->light_sectors.push_back(this);
}

//----------------------------

// LS3DF 0x1004f550
LS3D_RESULT I3D_sector::DeleteLight(I3D_light *lp){
   if(!lights.exist(lp))
      return I3DERR_OBJECTNOTFOUND;
   if(lp->ltype >= 5 && lp->ltype <= 7){
                              //fog light: pick another one that is on
      --num_fog_lights;
      fog_light = NULL;
      if(num_fog_lights){
         for(int i = 0; i < lights.size(); i++){
            I3D_light *lp1 = lights[i];
            if((lp1->frm_flags & FRMF_ON) && I3D_light::IsFogType(lp1->ltype)){
               fog_light = lights[i];
               break;
            }
         }
      }
   }
   ++sct_change_count;
   lp->light_sectors.fast_pop(this);
   lights.fast_pop(lp);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1004f6d0
void I3D_sector::UpdateV(){
   UpdateCHPlanesW();
   I3D_portal **portal = portals.begin();
   for(int i = portals.end() - portal; i--; portal++)
      (*portal)->UpdatePortal();
}

//----------------------------

// LS3DF 0x1004f710
void I3D_sector::UpdateCHPlanesW(){
   if(!(sct_flags & SCTF_READY))
      return;
   if(ch_planes)
      delete[] ch_planes;
   C_list<S_plane> planes(8);
   int i = num_bound_faces;
   const unsigned short *face = bound_faces;
   const S_matrix &m = GetMatrix();
   S_vector v0, v1, v2;
   for(; i; i--){
      v0 = bound_verts[*face++] * m;
      v1 = bound_verts[*face++] * m;
      v2 = bound_verts[*face++] * m;
      S_plane pl;
      pl = S_plane(v0, v1, v2);
                              //add the plane only once
      bool found = false;
      for(const S_plane *p = planes.begin(); p < planes.end(); p++){
         if(fabs(p->d - pl.d) < .001 && fabs(p->normal.x - pl.normal.x) < .001 &&
            fabs(p->normal.y - pl.normal.y) < .001 && fabs(p->normal.z - pl.normal.z) < .001){
            found = true;
            break;
         }
      }
      if(!found)
         planes.push_back(pl);
   }
   num_ch_planes = planes.size();
   ch_planes = new S_plane[num_ch_planes];
   if(!ch_planes){
      dbgPrintf(" !! Out of memory !!  I3D_sector::UpdateCHPlanesW() [1]");
      return;
   }
   S_plane *dst = ch_planes;
   for(const S_plane *src = planes.begin(); src < planes.end(); src++)
      *dst++ = *src;
}

//----------------------------

// LS3DF 0x1004fb40
void I3D_sector::MakeReady(){
   if(sct_flags & SCTF_READY)
      return;
   sct_flags |= SCTF_READY;
   if(!num_bound_verts)
      return;
   if(sct_flags & SCTF_OCCLUDER){
                              //occluder made of the bounding mesh
      I3D_occluder *occ = (I3D_occluder*)pI3DDriver->CreateFrame(FRAME_OCCLUDER);
      if(!occ)
         dbgPrintf(" !! Out of memory !!  I3D_sector::MakeReady() [2]");
      else{
         occ->Build(bound_verts, num_bound_verts, bound_faces, num_bound_faces, 0xc);
         if(!owner)
            dbgPrintf("!!+ Sector has no owner. I3D_sector::MakeReady() this:0x%x %s", this, GetName());
         else{
            if(owner->type == FRAME_SCENE)
               ((I3D_scene*)owner)->AddFrame(occ);
            else
               ((I3D_model*)owner)->AddFrame(occ);
            occ->Release();
         }
         if(scene){
                              //same world matrix as the sector, in the scene's primary sector
            occ->f_matrix = GetMatrix();
            occ->scale = occ->f_matrix.GetScale();
            occ->frm_flags = (occ->frm_flags & ~(FRMF_0008 | FRMF_WMAT_VALID)) | FRMF_0004 | FRMF_0010 |
               FRMF_CHANGED_2;
            occ->LinkTo(scene->primary_sector, 0);
         }else
            occ->LinkTo(this, 0);
         occ->Update();
         bound_occluder = occ;
         occ->sector = this;
      }
   }
   UpdateV();
}

//----------------------------

// LS3DF 0x1004fcc0
bool I3D_sector::CheckPoint(const S_vector &pos){
   if(!(frm_flags & FRMF_HR_BOUND_VALID_W))
      UpdateHRBoundVolW();
   const I3D_bbox &bbox = hr_bound_w.bbox;
   if(!bbox.IsValid())
      return false;
   if(bbox.min.x > pos.x || bbox.max.x < pos.x || bbox.min.y > pos.y || bbox.max.y < pos.y ||
      bbox.min.z > pos.z || bbox.max.z < pos.z)
      return false;
                              //inside of all planes of the convex hull
   int num = num_ch_planes;
   const S_plane *pl = ch_planes;
   while(num--){
      if(pl->normal.z * pos.z + pl->normal.y * pos.y + pl->normal.x * pos.x + pl->d < -1e-8f)
         return false;
      pl++;
   }
   return true;
}

//----------------------------

                              //clamp a float value passed as unsigned int to 0 - 1
inline unsigned int ClampUnitFloat(unsigned int u){
   float f = *(float*)&u;
   float r = Min(1.0f, Max(0.0f, f));
   return *(unsigned int*)&r;
}

//----------------------------

                              //shorten a vector to length 1 if it is longer
inline void ClampUnitVector(S_vector &v){
   float mag = v.Magnitude();
   if(mag > 1.0f)
      v *= 1.0f / mag;
}

                              //index of the member in S_sector_sound_properties (names are ours)
static const int SSD_ROOM_LEVEL_LF = 0;
static const int SSD_ROOM_LEVEL_HF = 1;
static const int SSD_DECAY_TIME = 2;
static const int SSD_DECAY_HF_RATIO = 3;
static const int SSD_REFLECTIONS = 4;
static const int SSD_REFLECTIONS_DELAY = 5;
static const int SSD_REVERB = 6;
static const int SSD_REVERB_DELAY = 7;
static const int SSD_ENV_DIFFUSION = 8;
static const int SSD_SWITCH_FADE_TIME = 9;
static const int SSD_DECAY_LF_RATIO = 10;
static const int SSD_ROOM_LEVEL = 11;
static const int SSD_ECHO_TIME = 12;
static const int SSD_ECHO_DEPTH = 13;
static const int SSD_MODULATION_TIME = 14;
static const int SSD_MODULATION_DEPTH = 15;
static const int SSD_ROOM_ROLLOFF_FACTOR = 16;
static const int SSD_AIR_ABSORPTION_HF = 17;
static const int SSD_HF_REFERENCE = 18;
static const int SSD_LF_REFERENCE = 19;
static const int SSD_REFLECTIONS_PAN = 20;
static const int SSD_REVERB_PAN = 21;
static const int SSD_NUM = 22;

//----------------------------

// LS3DF 0x1004fdb0
LS3D_RESULT I3D_sector::SetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index, unsigned int data){
   if(index >= SSD_NUM)
      return I3DERR_INVALIDPARAMS;
   switch(index){
   case SSD_ROOM_LEVEL_LF: case SSD_ROOM_LEVEL_HF: case SSD_DECAY_HF_RATIO: case SSD_REFLECTIONS: case SSD_REVERB:
   case SSD_ENV_DIFFUSION: case SSD_DECAY_LF_RATIO: case SSD_ROOM_LEVEL: case SSD_ECHO_DEPTH: case SSD_MODULATION_DEPTH:
   case SSD_ROOM_ROLLOFF_FACTOR: case SSD_AIR_ABSORPTION_HF: case SSD_HF_REFERENCE: case SSD_LF_REFERENCE:
                              //float values 0 - 1
      data = ClampUnitFloat(data);
      break;
   case SSD_DECAY_TIME: data = Max(100, Min(20000, (int)data)); break;
   case SSD_REFLECTIONS_DELAY: data = Max(0, Min(300, (int)data)); break;
   case SSD_REVERB_DELAY: data = Max(0, Min(100, (int)data)); break;
   case SSD_ECHO_TIME: data = Max(75, Min(250, (int)data)); break;
   case SSD_MODULATION_TIME: data = Max(39, Min(4000, (int)data)); break;
   case SSD_REFLECTIONS_PAN:
      {
                              //vectors, at most 1 long
         S_vector v = *(const S_vector*)data;
         ClampUnitVector(v);
         sound_props.reflections_pan = v;
         sct_flags |= SCTF_SOUND_CHANGED;
         return I3D_OK;
      }
   case SSD_REVERB_PAN:
      {
         S_vector v = *(const S_vector*)data;
         ClampUnitVector(v);
         sound_props.reverb_pan = v;
         sct_flags |= SCTF_SOUND_CHANGED;
         return I3D_OK;
      }
   }
   ((unsigned int*)&sound_props)[index] = data;
   sct_flags |= SCTF_SOUND_CHANGED;
   return I3D_OK;
}

//----------------------------
// LS3DF 0x10050140
unsigned int I3D_sector::GetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index) const{
   switch(index){
   case SSD_REFLECTIONS_PAN: return (unsigned int)&sound_props.reflections_pan;
   case SSD_REVERB_PAN: return (unsigned int)&sound_props.reverb_pan;
   }
   return ((const unsigned int*)&sound_props)[index];
}

//----------------------------

// LS3DF 0x10050180
void I3D_sector::AddSound(I3D_sound *sp){
   if(sound_list.exist(sp))
      return;
   sound_list.push_back(sp);
   if(!sp->sound_sectors.exist(this))
      sp->sound_sectors.push_back(this);
                              //meaning not known: switch the sound on again
   if(sp->frm_flags & FRMF_ON)
      sp->SetOn(true);
}

//----------------------------

// LS3DF 0x100502f0
LS3D_RESULT I3D_sector::DeleteSound(I3D_sound *sp){
   if(!sound_list.exist(sp))
      return I3DERR_OBJECTNOTFOUND;
   if(sp->sound_sectors.fast_pop(this)){
                              //meaning not known: switch the sound off if the camera is in this sector
      if(scene && scene->current_camera && scene->current_camera->curr_sector == this &&
         sp->sound_sectors.size() > 0)
         sp->SetOn(false);
   }
   sound_list.fast_pop(sp);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10050430
LS3D_RESULT I3D_sector::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   const I3D_sector *sct = (const I3D_sector*)src;
   if(sct->sct_flags & SCTF_READY){
                              //"duplicating a ready sector - explain" (Czech)
      dbgPrintf("!! Duplikace pripraveneho sectoru - vysvetli dlouhy@illusionsoftworks.cz");
   }else{
      delete[] bound_verts;
      bound_verts = NULL;
      delete[] bound_faces;
      num_bound_verts = 0;
      bound_faces = NULL;
      num_bound_faces = 0;

      num_bound_verts = sct->num_bound_verts;
      if(num_bound_verts){
         bound_verts = new S_vector[num_bound_verts];
         if(!bound_verts){
            dbgPrintf(" !! Out of memory !!  I3D_sector::DuplicateSector()");
            num_bound_verts = 0;
            return I3DERR_OUTOFMEM;
         }
         int i;
         const S_vector *src_verts = sct->bound_verts;
         S_vector *dst_verts = bound_verts;
         for(i = num_bound_verts; i--; )
            *dst_verts++ = *src_verts++;
         num_bound_faces = sct->num_bound_faces;
         if(num_bound_faces){
            bound_faces = new unsigned short[num_bound_faces * 3];
            if(!bound_faces){
               dbgPrintf(" !! Out of memory !!  I3D_sector::DuplicateSector() [2]");
               num_bound_faces = 0;
               return I3DERR_OUTOFMEM;
            }
            const unsigned short *src_faces = sct->bound_faces;
            unsigned short *dst_faces = bound_faces;
            for(i = num_bound_faces * 3; i--; )
               *dst_faces++ = *src_faces++;
         }
      }
   }
   sct_flags = (sct->sct_flags & (SCTF_OCCLUDER | SCTF_0100)) | SCTF_SOUND_CHANGED;
   group_bits = sct->group_bits;
   return I3D_OK;
}

//----------------------------
                              //LS3DF has no own code: folded with the other empty functions (linker)
// LS3DF 0x10088540
void I3D_sector::SaveImage(){
}

//----------------------------

                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after LoadImage as in LS3DF (docs/layout-matching.md, "padding")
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
// LS3DF 0x100505c0
void I3D_sector::LoadImage(){
   I3D_frame::LoadImage();
                              //sct_flags, group_bits and the sizes of the bounding mesh
   dtaRead(LoadImageHandle, &sct_flags, (char*)&bound_verts - (char*)&sct_flags);
   bound_verts = new S_vector[num_bound_verts];
   bound_faces = new unsigned short[num_bound_faces * 3];
   if(!bound_verts || !bound_faces){
      delete[] bound_verts;
      bound_verts = NULL;
      delete[] bound_faces;
      bound_faces = NULL;
      dbgPrintf("!! Out of memory  I3D_sector::LoadImage() %s  %s", GetName(), ImageFileName);
      ImageErrFlg = I3DERR_OUTOFMEM;
      return;
   }
   dtaRead(LoadImageHandle, bound_verts, num_bound_verts * sizeof(S_vector));
   dtaRead(LoadImageHandle, bound_faces, num_bound_faces * 3 * sizeof(unsigned short));
   I3D_bbox bbox;
   dtaRead(LoadImageHandle, &bbox, sizeof(bbox));
   SetHRBBox(bbox);
                              //portals
   int num_portals = 0;
   dtaRead(LoadImageHandle, &num_portals, 1);
   portals.reserve(num_portals);
   while(num_portals--){
      I3D_portal *prt = new I3D_portal;
      if(!prt){
         dbgPrintf("!! Out of memory  I3D_sector::LoadImage() %s  %s", GetName(), ImageFileName);
         ImageErrFlg = I3DERR_OUTOFMEM;
         return;
      }
      prt->sector = this;
      prt->LoadImage();
      portals.push_back(prt);
   }
}

//----------------------------
// LS3DF 0x100508b0
void I3D_sector::SetGroupBits(unsigned int bits){
   group_bits = bits;
   ++sct_change_count;
}

//----------------------------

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

                              //from Insanity3D's Rules.h (no shared header yet)
template<class T> const T &Max(const T &t1, const T &t2){ return t1>t2 ? t1 : t2; }
template<class T> const T &Min(const T &t1, const T &t2){ return t1<t2 ? t1 : t2; }

int sectorVersion;            //LS3DF 0x101b4f2c (the file it belongs to is not checked)

//----------------------------

                              //not 100%: LS3DF loads the constant 250 into ecx just before its first use,
                              // we load it right after the memset
// LS3DF 0x1004e9b0
void S_sector_sound_properties::SetupDefaults(){
   memset(this, 0, sizeof(*this));
   unknown_00 = 1.0f;
   unknown_04 = .99f;
   unknown_08 = 1490;
   unknown_0c = .38421053f;
   unknown_10 = .67254543f;
   unknown_14 = 7;
   unknown_18 = .85f;
   unknown_1c = 10;
   unknown_20 = 1.0f;
   unknown_28 = .47368422f;
   unknown_2c = 0.0f;
   unknown_50.x = 0.0f;
   unknown_50.y = 0.0f;
   unknown_50.z = 0.0f;
   unknown_5c.x = 0.0f;
   unknown_5c.y = 0.0f;
   unknown_5c.z = 0.0f;
   unknown_30 = 250;
   unknown_34 = 0.0f;
   unknown_38 = 250;
   unknown_3c = 0.0f;
   unknown_40 = 0.0f;
   unknown_44 = .95f;
   unknown_48 = .21052632f;
   unknown_4c = .23469388f;
   unknown_24 = 500;
}

//----------------------------

                              //v * f; v is taken by value: LS3DF copies the vector to the stack first
static inline S_vector Scale(S_vector v, const float &f){ return v * f; }

//----------------------------

                              //not 100%: in the vector lines LS3DF schedules a few fmul/fstp/mov instructions
                              // differently (same instructions)
// LS3DF 0x1004ea50
void S_sector_sound_properties::MakeBlend(const S_sector_sound_properties &p0, const S_sector_sound_properties &p1,
   float blend, bool all){

   float blend_inv = 1.0f - blend;
   if(all){
      unknown_00 = p0.unknown_00 * blend_inv + p1.unknown_00 * blend;
      unknown_04 = p0.unknown_04 * blend_inv + p1.unknown_04 * blend;
      unknown_08 = (int)(p0.unknown_08 * blend_inv + p1.unknown_08 * blend);
      unknown_0c = p0.unknown_0c * blend_inv + p1.unknown_0c * blend;
      unknown_10 = p0.unknown_10 * blend_inv + p1.unknown_10 * blend;
      unknown_14 = (int)(p0.unknown_14 * blend_inv + p1.unknown_14 * blend);
      unknown_18 = p0.unknown_18 * blend_inv + p1.unknown_18 * blend;
      unknown_1c = (int)(p0.unknown_1c * blend_inv + p1.unknown_1c * blend);
      unknown_20 = p0.unknown_20 * blend_inv + p1.unknown_20 * blend;
      unknown_28 = p0.unknown_28 * blend_inv + p1.unknown_28 * blend;
      unknown_2c = p0.unknown_2c * blend_inv + p1.unknown_2c * blend;
      unknown_50 = Scale(p0.unknown_50, blend_inv) + Scale(p1.unknown_50, blend);
      unknown_5c = Scale(p0.unknown_5c, blend_inv) + Scale(p1.unknown_5c, blend);
      unknown_30 = (int)(p0.unknown_30 * blend_inv + p1.unknown_30 * blend);
      unknown_34 = p0.unknown_34 * blend_inv + p1.unknown_34 * blend;
      unknown_38 = (int)(p0.unknown_38 * blend_inv + p1.unknown_38 * blend);
      unknown_3c = p0.unknown_3c * blend_inv + p1.unknown_3c * blend;
      unknown_40 = p0.unknown_40 * blend_inv + p1.unknown_40 * blend;
      unknown_44 = p0.unknown_44 * blend_inv + p1.unknown_44 * blend;
      unknown_48 = p0.unknown_48 * blend_inv + p1.unknown_48 * blend;
      unknown_4c = p0.unknown_4c * blend_inv + p1.unknown_4c * blend;
   }
   unknown_24 = (int)(p0.unknown_24 * blend_inv + p1.unknown_24 * blend);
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

                              //not 100%: LS3DF inlines DeleteSound (defined later in this file; /Ob2?) and
                              // calls C_list::exist and fast_pop out of line in it (0x100508d0, 0x10005d20),
                              // so its stack and registers differ; we call DeleteSound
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
   for(prt = connected_portals.begin(); prt != connected_portals.end(); prt++)
      (*prt)->connect_sector = NULL;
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

                              //not 100%: LS3DF calls S_vector::GetNormal out of line (inline budget) and so
                              // allocates registers and stack differently; same logic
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
      pl.normal.GetNormal(v0, v1, v2);
      pl.normal.Normalize();
      pl.d = -v0.Dot(pl.normal);
                              //add the plane only once
      const S_plane *p;
      for(p = planes.begin(); p < planes.end(); p++){
         if(fabs(p->d - pl.d) < .001 && fabs(p->normal.x - pl.normal.x) < .001 &&
            fabs(p->normal.y - pl.normal.y) < .001 && fabs(p->normal.z - pl.normal.z) < .001)
            break;
      }
      if(p < planes.end())
         continue;
      planes.push_back(pl);
   }
   num_ch_planes = planes.size();
   ch_planes = new S_plane[num_ch_planes];
   if(!ch_planes){
      dbgPrintf(" !! Out of memory !!  I3D_sector::UpdateCHPlanesW() [1]");
      return;
   }
   for(const S_plane *src = planes.begin(); src < planes.end(); src++)
      ch_planes[src - planes.begin()] = *src;
}

//----------------------------

                              //not 100%: register choice differs (EBP pushed before the first test, Build's
                              // arguments loaded into other registers); same logic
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
      if(!occ){
         dbgPrintf(" !! Out of memory !!  I3D_sector::MakeReady() [2]");
         UpdateV();
         return;
      }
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

                              //not 100%: in the vector cases LS3DF stores the copied x after the first fmul
                              // (instruction order only)
// LS3DF 0x1004fdb0
LS3D_RESULT I3D_sector::SetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index, unsigned int data){
   if(index >= 22)
      return I3DERR_INVALIDPARAMS;
   switch(index){
   case 0: case 1: case 3: case 4: case 6: case 8: case 10: case 11: case 13: case 15: case 16: case 17:
   case 18: case 19:
                              //float values 0 - 1
      data = ClampUnitFloat(data);
      break;
   case 2: data = Max(100, Min(20000, (int)data)); break;
   case 5: data = Max(0, Min(300, (int)data)); break;
   case 7: data = Max(0, Min(100, (int)data)); break;
   case 12: data = Max(75, Min(250, (int)data)); break;
   case 14: data = Max(39, Min(4000, (int)data)); break;
   case 20:
      {
                              //vectors, at most 1 long
         S_vector v = *(const S_vector*)data;
         float mag = v.Magnitude();
         if(mag > 1.0f)
            v *= 1.0f / mag;
         sound_props.unknown_50 = v;
         sct_flags |= SCTF_SOUND_CHANGED;
         return I3D_OK;
      }
   case 21:
      {
         S_vector v = *(const S_vector*)data;
         float mag = v.Magnitude();
         if(mag > 1.0f)
            v *= 1.0f / mag;
         sound_props.unknown_5c = v;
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
   case 20: return (unsigned int)&sound_props.unknown_50;
   case 21: return (unsigned int)&sound_props.unknown_5c;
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
   sct_flags = (sct->sct_flags & 0x140) | SCTF_SOUND_CHANGED;
   group_bits = sct->group_bits;
   return I3D_OK;
}

//----------------------------
                              //LS3DF has no own code: folded with the other empty functions (linker)
// LS3DF 0x10088540
void I3D_sector::SaveImage(){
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

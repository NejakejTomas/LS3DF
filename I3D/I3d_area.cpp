#include "I3D\I3d_area.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sound.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_driver.h"
#include <string.h>
#include <new>                //operator delete throw(): ~I3D_area has fewer exception states, as in LS3DF

//----------------------------

// LS3DF 0x100051a0
I3D_area::I3D_area():
   sounds(32)
{
   ring_prev = ring_next = NULL;
   num_verts = 0;
   verts = NULL;
   world_verts = NULL;
   num_planes = 0;
   faces = NULL;
   planes = NULL;
   scene = NULL;
   type = FRAME_AREA;
   frm_flags |= 0x40000;      //meaning not known
   last_change_count = 0;
   switch_fade_time = 500;
}


//----------------------------

// LS3DF 0x100052b0
I3D_area::~I3D_area(){
                              //each call removes the first sound
   for(int i = sounds.size(); i; i--)
      DeleteSound(sounds[0]);
   sounds.clear();
   delete[] verts;
   delete[] world_verts;
   delete[] faces;
   delete[] planes;
   AddToRemoveFromSceneRing(NULL);
}

//----------------------------

// LS3DF 0x10005440
void I3D_area::AddToRemoveFromSceneRing(I3D_scene *scn){
   if(scene && ring_prev){
                              //remove from the ring of the old scene
      if(scene->area_ring == this)
         scene->area_ring = ring_next;
      if(ring_prev == this)
         scene->area_ring = NULL;
      else{
         ring_prev->ring_next = ring_next;
         ring_next->ring_prev = ring_prev;
      }
      --scene->num_areas;
      scene->areas_changed = true;
      scene = NULL;
   }
   if(scn){
      scene = scn;
      if(!scn->area_ring){
         ring_prev = this;
         ring_next = this;
         scn->area_ring = this;
      }else{
                              //insert before the ring's first area
         scn->area_ring->ring_prev->ring_next = this;
         ring_prev = scene->area_ring->ring_prev;
         ring_next = scene->area_ring;
         scene->area_ring->ring_prev = this;
      }
      ++scene->num_areas;
      scene->areas_changed = true;
   }
}

//----------------------------

// LS3DF 0x10005550
LS3D_RESULT I3D_area::LinkTo(I3D_frame *frm, unsigned int flags){
   if(frm == parent)
      return I3D_OK;
   AddToRemoveFromSceneRing(NULL);
   if(frm){
      I3D_scene *scn;
      I3D_frame *frm_owner = frm->owner;
      if(frm_owner && frm_owner->type == FRAME_SCENE)
         scn = (I3D_scene*)frm_owner;
      else{
                              //take the scene of the first sector up the tree
         scn = NULL;
         I3D_frame *frm_up = frm;
         do{
            if(frm_up->type == FRAME_SECTOR)
               scn = ((I3D_sector*)frm_up)->scene;
            else
               frm_up = frm_up->parent;
         }while(!scn);
      }
      AddToRemoveFromSceneRing(scn);
   }
   I3D_frame::LinkTo(frm, flags);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100055d0
void I3D_area::UpdateV(){
   if(!num_verts)
      return;
   const S_vector *vert = verts;
   S_vector *world_vert = world_verts;
   int i;
   for(i = num_verts; i--; )
      *world_vert++ = *vert++ * GetMatrix();

   const unsigned short *face = faces;
   S_plane *plane = planes;
   for(i = num_planes; i--; face += 3, plane++)
      *plane = S_plane(world_verts[face[0]], world_verts[face[1]], world_verts[face[2]]);
}

//----------------------------

// LS3DF 0x10005820
LS3D_RESULT I3D_area::Duplicate(I3D_frame *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   LS3D_RESULT ret = I3D_frame::Duplicate(src);
   if(src->type != FRAME_AREA)
      return ret;
   const I3D_area *area = (I3D_area*)src;
   Build(area->verts, area->num_verts, area->faces, area->num_planes, sizeof(S_vector));
   return ret;
}

//----------------------------

// LS3DF 0x10005880
LS3D_RESULT I3D_area::Build(const S_vector *src_verts, unsigned int src_num_verts,
   const unsigned short *src_faces, unsigned int num_faces, unsigned int vert_stride){

   delete[] verts;
   delete[] world_verts;
   delete[] faces;
   delete[] planes;
   verts = new S_vector[src_num_verts];
   world_verts = new S_vector[src_num_verts];
   faces = new unsigned short[num_faces * 3];
   planes = new S_plane[num_faces];
   if(!verts || !world_verts || !faces || !planes){
      dbgPrintf("!! Out of memory  I3D_area::Build()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   num_verts = src_num_verts;
   const S_vector *src_vert = src_verts;
   for(unsigned int i = 0; i < src_num_verts; i++){
      verts[i] = *src_vert;
      src_vert = (const S_vector*)((const char*)src_vert + vert_stride);
   }
   num_planes = num_faces;
   memcpy(faces, src_faces, num_faces * 3 * sizeof(unsigned short));
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100059d0
bool I3D_area::CheckPoint(const S_vector &pos){
   const S_plane *pl = planes;
   for(int i = num_planes; i--; pl++){
      if(pl->normal.Dot(pos) + pl->d > 0.0f)
         return false;
   }
   return true;
}

//----------------------------

// LS3DF 0x10005a30
void I3D_area::AddSound(I3D_sound *sp){
   last_change_count = -1;
   if(sounds.exist(sp))
      return;
   sounds.push_back(sp);
   if(!sp->sound_areas.exist(this))
      sp->sound_areas.push_back(this);
}

//----------------------------

// LS3DF 0x10005b90
LS3D_RESULT I3D_area::DeleteSound(I3D_sound *sp){
   last_change_count = -1;
   if(!sounds.exist(sp))
      return I3DERR_OBJECTNOTFOUND;
   sp->sound_areas.fast_pop(this);
   sounds.fast_pop(sp);
   return I3D_OK;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadArea1(int a, int b){
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = LayoutIcfPadArea1(a, b);
   a = a * b + 3;
   a = a * b + 5;
   a = a * b + 7;
   a = a * b + 9;
   a = a * b + 11;
   a = a * b + 13;
   a = a * b + 15;
   a = a * b + 17;
   a = a * b + 19;
   a = a * b + 21;
   a = a * b + 23;
   a = a * b + 25;
   a = a * b + 27;
   a = a * b + 29;
   a = a * b + 31;
   a = a * b + 33;
   a = a * b + 35;
   a = a * b + 37;
   a = a * b + 39;
   a = a * b + 41;
   a = a * b + 43;
   a = a * b + 45;
   a = a * b + 47;
   a = a * b + 49;
   return a;
}

// LS3DF 0x10005ca0
void I3D_area::SaveImage(){
   dbgPrintf("** nepodporovany typ:%s  SaveImage()  %s", pI3DDriver->FrameType2String(type),
      name ? name : "");
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadArea2(int a, int b){
   return a;
}

// LS3DF 0x10005ce0
void I3D_area::LoadImage(){
   dbgPrintf("** nepodporovany typ:%s  LoadImage()  %s", pI3DDriver->FrameType2String(type),
      name ? name : "");
}

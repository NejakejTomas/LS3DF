#include "I3D\I3d_shadow.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_singlemesh.h"
#include "I3D\clipping.h"
#include "IGraph\IGraph.h"
#include "I3D\Load.h"
#include <string.h>
#include <math.h>

extern float FOVDistCorrection;  //LS3D name; render.cpp

#define I3DLIGHTMODE_SHADOW   0x00000008  //light casts shadows (guess)
#define SHADOW_MIN_INTENSITY  (1.0f / 256.0f)  //weaker shadows are not drawn

// LS3DF 0x10050900 `dynamic initializer for 'globalShadowList''
C_list<I3D_shadow*> globalShadowList;  //LS3DF 0x101b4f4c

//----------------------------

// LS3DF 0x10050950
I3D_shadow::I3D_shadow(){
   texture_size_x = texture_size_y = 64;
   type = FRAME_SHADOW;
   orthogonal = true;
   shadow_def = NULL;
   scene = NULL;
   sector = NULL;
   vertices = NULL;
   world_vertices = NULL;
   proj_vertices = NULL;
   num_vertices = 0;
   faces = NULL;
   num_faces = 0;
   follow_list = NULL;
   num_follow = 0;
   shadow_texture = NULL;
   range = 8.0f;
   reverse_factor = .5f;
   light_matrix.Identity();
   intensity = 1.0f;
   max_texture_distance = 1.0f;
   shadow_lock = LOCKLEVEL_NONE;
   unknown_200 = 100.0f;
   color.Zero();
   shadow_flags = 0;
   follow_change_count = -1;
   light_change_count = -1;
   light_dir = S_vector(0.0f, 0.0f, 1.0f);

   ShadowVisual *vis = new ShadowVisual;
   shadow_visual = vis;
   if(!vis){
      dbgPrintf("!! Out of memory  I3D_shadow constructor");
      ReportError(I3DERR_OUTOFMEM, 3);
      return;
   }
   vis->shadow = this;
   globalShadowList.push_back(this);
}

//----------------------------

// LS3DF 0x10050b90
I3D_shadow::~I3D_shadow(){
   Close();
   if(scene)
      scene->DeleteShadow(this);
   if(shadow_visual)
      shadow_visual->Release();
   globalShadowList.fast_pop(this);
}

//----------------------------

// LS3DF 0x10050c60
LS3D_RESULT I3D_shadow::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   Close();
   const I3D_shadow *shd = (const I3D_shadow*)src;
   if(shd->type != FRAME_SHADOW)
      return I3D_OK;
   if(shd->shadow_def){
      shadow_def = shd->shadow_def;
      ++shadow_def->ref;
   }
   max_texture_distance = shd->max_texture_distance;
   range = shd->range;
   texture_size_x = shd->texture_size_x;
   texture_size_y = shd->texture_size_y;
   unknown_200 = shd->GetUnknown200();
   SetReverseFactor(shd->reverse_factor);
   SetColor(shd->color);
   SetShadowLock(shd->shadow_lock);
   SetOrthogonal(shd->orthogonal);
   return I3D_OK;
}

//----------------------------
                              //SetTo's work data; unnamed in LS3D too, so these names are ours
                              //frame with the ShadowDef mesh of the same name
struct S_shadow_frame_mesh{
   I3D_frame *frm;
   int mesh_index;
};

static S_shadow_mesh *shadow_mlist;   //LS3DF 0x101b4f5c, meshes of the ShadowDef (hash-fitted name)
// LS3DF 0x10050d30 `dynamic initializer for 'shadow_frame_meshes''
static C_list<S_shadow_frame_mesh> shadow_frame_meshes(16);  //LS3DF 0x101b4f60
static int sh_num_faces;  //LS3DF 0x101b4f70, faces of the found meshes (hash-fitted name)
static int shadow_num_mesh_list; //LS3DF 0x101b4f74 (hash-fitted name)
static int shadow_count_vertices;  //LS3DF 0x101b4f78, vertices of the found meshes (hash-fitted name)

//----------------------------
                              //defined before SetTo, which inlines one level of it

// LS3DF 0x10051260
inline void I3D_shadow::CollectShadowMeshes(I3D_frame *frm){
   for(I3D_frame *child = frm->first_child; child; child = child->next_sibling){
      if(!(child->frm_flags & FRMF_ON))
         continue;
      const S_shadow_mesh *mesh = shadow_mlist;
      for(int i = 0; i < shadow_num_mesh_list; mesh++, i++){
         if(!strcmp(child->orig_name ? child->orig_name : "", mesh->name)){
            S_shadow_frame_mesh *frame_mesh = shadow_frame_meshes.push_back();
            frame_mesh->mesh_index = i;
            frame_mesh->frm = child;
            sh_num_faces += mesh->num_faces;
            shadow_count_vertices += mesh->num_vertices;
            break;
         }
      }
      CollectShadowMeshes(child);
   }
}

//----------------------------

// LS3DF 0x10050d80
void I3D_shadow::SetTo(I3D_frame *const frm){
   if(!frm && scene)
      scene->DeleteShadow(this);
   if(shadow_visual && shadow_visual->parent)
      shadow_visual->LinkTo(NULL, 0);
                              //stop following the old frames
   S_shadow_follow *follow = follow_list;
   int i;
   for(i = num_follow; i; i--, follow++){
      if(follow->frm)
         follow->frm->frm_flags &= ~FRMF_SHADOW_FOLLOW;
   }
   delete[] follow_list;
   follow_list = NULL;
   num_follow = 0;
   delete[] vertices;
   vertices = NULL;
   world_vertices = NULL;
   num_vertices = 0;
   delete[] faces;
   follow_change_count = -1;
   light_change_count = -1;
   faces = NULL;
   num_faces = 0;
   shadow_flags = 0;
   if(!shadow_def || !frm)
      return;

   shadow_frame_meshes.reset();
   shadow_count_vertices = 0;
   sh_num_faces = 0;
   shadow_mlist = shadow_def->meshes.begin();
   shadow_num_mesh_list = shadow_def->meshes.size();
   CollectShadowMeshes(frm);
   if(!sh_num_faces)
      return;

   faces = new I3D_triface[sh_num_faces];
                              //vertices and world_vertices in one block
   vertices = new S_vector[shadow_count_vertices * 2];
   proj_vertices = new S_vector2[shadow_count_vertices];
   follow_list = new S_shadow_follow[shadow_frame_meshes.size()];
   if(!faces || !vertices || !proj_vertices || !follow_list){
      dbgPrintf("!! Out of memory  I3D_shadow::SetTo()");
      delete[] vertices;
      vertices = NULL;
      delete[] proj_vertices;
                              //LS3D and LS3DF clear vertices here, not proj_vertices
      vertices = NULL;
      delete[] faces;
      faces = NULL;
      delete[] follow_list;
      follow_list = NULL;
      ReportError(I3DERR_OUTOFMEM, 3);
      return;
   }
   world_vertices = vertices + shadow_count_vertices;
   num_vertices = shadow_count_vertices;
   num_faces = sh_num_faces;
   num_follow = shadow_frame_meshes.size();
   S_vector *dst_vertex = vertices;
   unsigned short *dst_index = (unsigned short*)faces;
   follow = follow_list;
                              //copy the meshes; the indices are moved behind the vertices copied before
   int base_index = 0;
   S_shadow_frame_mesh *frame_mesh = shadow_frame_meshes.begin();
   for(int num_frames = shadow_frame_meshes.size(); num_frames; num_frames--, frame_mesh++){
      int first_vertex = 0, first_face = 0;
      const S_shadow_mesh *mesh = shadow_mlist;
      for(i = frame_mesh->mesh_index; i; i--, mesh++){
         first_vertex += mesh->num_vertices;
         first_face += mesh->num_faces;
      }
      const unsigned short *src_index = shadow_def->indices.begin() + first_face * 3;
      for(i = mesh->num_faces * 3; i; i--)
         *dst_index++ = *src_index++ + base_index;
      memcpy(dst_vertex, shadow_def->vertices.begin() + first_vertex, mesh->num_vertices * sizeof(S_vector));
      int mesh_num_vertices = mesh->num_vertices;
      dst_vertex += mesh_num_vertices;
      follow->num_vertices = mesh_num_vertices;
      base_index += mesh_num_vertices;
      follow->frm = frame_mesh->frm;
      frame_mesh->frm->frm_flags |= FRMF_SHADOW_FOLLOW;
      ++follow;
   }
}

//----------------------------

// LS3DF 0x100513d0
LS3D_RESULT I3D_shadow::LinkTo(I3D_frame *frm, unsigned int flags){
   SetTo(frm);
   return I3D_frame::LinkTo(frm, flags);
}

//----------------------------
// LS3DF 0x10051400
void I3D_shadow::SetShadowLock(I3D_LOCK lock){
   shadow_lock = lock;
   shadow_flags = 0;
   light_change_count = -1;
}

//----------------------------

// LS3DF 0x10051430
void I3D_shadow::UpdateV(){
   if(scene)
      return;
                              //add the shadow to the scene of its first sector parent
   I3D_frame *prnt = parent;
   do{
      if(!prnt)
         return;
      if(prnt->type == FRAME_SECTOR){
         ((I3D_sector*)prnt)->scene->AddShadow(this);
         shadow_flags = 0;
         light_change_count = -1;
         return;
      }
      prnt = prnt->parent;
   }while(true);
}

//----------------------------

// LS3DF 0x10051480
void I3D_shadow::DeleteFromAnyShadow(I3D_frame *frm){
   I3D_shadow **shadows = &globalShadowList[0];
   for(int i = globalShadowList.size(); i; i--, shadows++){
      S_shadow_follow *follow = (*shadows)->follow_list;
      for(int j = (*shadows)->num_follow; j; j--, follow++){
         if(follow->frm && follow->frm == frm){
            follow->frm->frm_flags &= ~FRMF_SHADOW_FOLLOW;
            follow->frm = NULL;
         }
      }
   }
}

//----------------------------

// LS3DF 0x100514e0
void I3D_shadow::Close(){
   S_shadow_follow *follow = follow_list;
   for(int i = num_follow; i; i--, follow++){
      if(follow->frm)
         follow->frm->frm_flags &= ~FRMF_SHADOW_FOLLOW;
   }
   delete[] follow_list;
   follow_list = NULL;
   num_follow = 0;
   if(shadow_def)
      shadow_def->Release();
   shadow_def = NULL;
   delete[] vertices;
   vertices = NULL;
   num_vertices = 0;
   delete[] proj_vertices;
   proj_vertices = NULL;
   delete[] faces;
   faces = NULL;
   num_faces = 0;
   if(shadow_texture){
      shadow_texture->Release();
      shadow_texture = NULL;
   }
   shadow_flags = 0;
   follow_change_count = -1;
   light_change_count = -1;
}

//----------------------------

// LS3DF 0x100515e0
LS3D_RESULT I3D_shadow::Open(const char *name, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context){

   Close();
   shadow_def = new ShadowDef;
   if(!shadow_def)
      return I3DERR_OUTOFMEM;
   LS3D_RESULT ret = LoadShadow(name, flags, cb, context, shadow_def);
   if(I3D_FAIL(ret))
      return ret;
   if(parent)
      SetTo(parent);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10051800
void I3D_shadow::SetRange(float r){
   if(r > 0.0f)
      range = r;
   light_dir.x = 0.0f;
   light_dir.y = 0.0f;
   light_dir.z = 0.0f;
   shadow_flags = 0;
}

//----------------------------

// LS3DF 0x10051840
LS3D_RESULT I3D_shadow::SetMaxTextureDistance(float dist){
   if(dist < 0.0f || dist > 32.0f)
      return I3DERR_INVALIDPARAMS;
   max_texture_distance = dist;
   light_dir.x = 0.0f;
   light_dir.y = 0.0f;
   light_dir.z = 0.0f;
   light_change_count = -1;
   shadow_flags = 0;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100518b0
void I3D_shadow::SetColor(const S_vector &c){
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
   shadow_flags = 0;
   light_change_count = -1;
}

//----------------------------

// LS3DF 0x10051980
void I3D_shadow::SetReverseFactor(float f){
   reverse_factor = f;
   if(f < 0.0f)
      reverse_factor = 0.0f;
   else
   if(f > 1.0f)
      reverse_factor = 1.0f;
   shadow_flags = 0;
}

//----------------------------

// LS3DF 0x100519e0
void I3D_shadow::SetOrthogonal(bool on){
   orthogonal = on;
   light_change_count = -1;
   light_dir.x = 0.0f;
   light_dir.y = 0.0f;
   light_dir.z = 0.0f;
   shadow_flags = 0;
}

//----------------------------

#define SHADOW_MAX_TEXTURE_SIZE 128

// LS3DF 0x10051a20
LS3D_RESULT I3D_shadow::SetTextureSize(int size_x, int size_y){
   if(size_x <= SHADOW_MAX_TEXTURE_SIZE && size_y <= SHADOW_MAX_TEXTURE_SIZE){
                              //the next power of two, at least 4
      texture_size_x = 4;
      while(texture_size_x < size_x)
         texture_size_x <<= 1;
                              //LS3DF uses size_x here too
      texture_size_y = 4;
      while(texture_size_y < size_x)
         texture_size_y <<= 1;
      if(shadow_texture){
         shadow_texture->Release();
         shadow_texture = NULL;
      }
      light_change_count = -1;
      shadow_flags = 0;
      return I3D_OK;
   }
   return I3DERR_INVALIDPARAMS;
}

//----------------------------

// LS3DF 0x10051ab0
bool I3D_shadow::UpdateShadowMesh(){
   if(!shadow_def)
      return false;
   if(!vertices)
      return false;
   if(!num_follow)
      return false;
   if(!follow_list)
      return false;
   if(shadow_lock && (shadow_flags & SHDF_MESH_VALID))
      return true;
                              //nothing to do if no followed frame changed
   int change_count = 0;
   S_shadow_follow *fl = follow_list;
   int i;
   for(i = num_follow; i; i--, fl++){
      if(fl->frm)
         change_count += fl->frm->change_count;
   }
   if(follow_change_count == change_count)
      return true;
   const S_vector *src = vertices;
   S_vector *dst = world_vertices;
   follow_change_count = change_count;
   fl = follow_list;
   for(i = num_follow; i; i--, fl++){
      I3D_frame *frm = fl->frm;
      if(!frm)
         continue;
      const S_matrix &m = frm->GetMatrix();
      for(int j = fl->num_vertices; j; j--, src++, dst++)
         *dst = *src * m;
   }
   shadow_flags = (shadow_flags & ~SHDF_NO_SHADOW) | SHDF_MESH_VALID | SHDF_0004;
   return true;
}

//----------------------------

// LS3DF 0x10051c00
bool I3D_shadow::UpdateShadowBox(){
   if(shadow_lock >= LOCKLEVEL_2 && (shadow_flags & SHDF_DIR_VALID))
      return true;
                              //find the sector the shadow is in
   I3D_frame *frm = parent;
   while(true){
      if(!frm)
         break;
      if(frm->type == FRAME_SECTOR){
         if(sector != frm){
            sector = (I3D_sector*)frm;
            light_change_count = -1;
         }
         int new_change_count = sector->sct_change_count + change_count;
         if(new_change_count != light_change_count){
            light_change_count = new_change_count;
            shadow_flags &= ~SHDF_DIR_VALID;
         }
         const S_vector &pos = GetMatrix()(3);
         if(!(shadow_flags & SHDF_DIR_VALID)){
                              //find the strongest light
            I3D_light **lights = &sector->lights[0];
            int num_lights = sector->lights.size();
            float best_power = 0.0f, second_power = 0.0f, total_power = 0.0f;
            I3D_light *best_light = NULL;
            for(; num_lights; num_lights--, lights++){
               if(!((*lights)->mode & I3DLIGHTMODE_SHADOW) || !((*lights)->frm_flags & FRMF_ON))
                  continue;
               float power;
               switch((*lights)->ltype){
               case I3DLIGHT_AMBIENT:
                  total_power += (*lights)->GetPower();
                  continue;
               case I3DLIGHT_SPOT:
                  {
                     const S_vector &lpos = (*lights)->GetMatrix()(3);
                              //the constructor (not pos - lpos) gives LS3DF's order of the sums of dir
                     S_vector dir(pos.x - lpos.x, pos.y - lpos.y, pos.z - lpos.z);
                     float dist_2 = dir.Square();
                     if((*lights)->range_f_scaled_2 <= dist_2)
                        continue;
                     power = (*lights)->GetPower();
                     if(!IsMrgZeroLess(dist_2)){
                        float dist = (float)sqrt(dist_2);
                        if(dist > (*lights)->range_n_scaled)
                           power *= ((*lights)->range_f_scaled - dist) / (*lights)->range_delta;
                        S_vector ldir = (*lights)->GetMatrix()(2);
                        ldir.Normalize();
                        float cos_angle = ldir.Dot(dir) / dist;
                        if(cos_angle <= (*lights)->cos_cone_out)
                           continue;
                        if(cos_angle <= (*lights)->cos_cone_in)
                           power *= (cos_angle - (*lights)->cos_cone_out) * (*lights)->cone_k;
                     }
                  }
                  break;
               case I3DLIGHT_POINT:
                  {
                     float dist_2 = ((*lights)->GetMatrix()(3) - pos).Square();
                     if((*lights)->range_f_scaled_2 <= dist_2)
                        continue;
                     power = (*lights)->GetPower();
                     float dist = (float)sqrt(dist_2);
                     if(dist > (*lights)->range_n_scaled)
                        power *= ((*lights)->range_f_scaled - dist) / (*lights)->range_delta;
                  }
                  break;
               case I3DLIGHT_DIRECTIONAL:
                  power = (*lights)->GetPower();
                  break;
               case I3DLIGHT_8:      //adds to the total only
                  {
                     float dist_2 = ((*lights)->GetMatrix()(3) - pos).Square();
                     if((*lights)->range_f_scaled_2 <= dist_2)
                        continue;
                     float p = (*lights)->GetPower();
                     float dist = (float)sqrt(dist_2);
                     if(dist > (*lights)->range_n_scaled)
                        p *= ((*lights)->range_f_scaled - dist) / (*lights)->range_delta;
                     total_power += p;
                     power = 0.0f;
                  }
                  break;
               default:
                  continue;
               }
               total_power += power;
               if(second_power < power){
                  if(best_power < power){
                     second_power = best_power;
                     best_power = power;
                     best_light = *lights;
                  }else
                     second_power = power;
               }
            }
            if(total_power < SHADOW_MIN_INTENSITY)
               break;
                              //LS3DF has this code (and the next one) as separate copies, not a break
            if(!best_light){
               intensity = 0.0f;
               shadow_flags |= SHDF_NO_SHADOW | SHDF_DIR_VALID | SHDF_0008 | SHDF_0002;
               return false;
            }
                              //weaker when the best light is a small part of all light or when the second
                              // one is almost as strong
            float new_intensity = ((best_power / total_power) * best_power * (1.0f / 3.0f));
            if(second_power > best_power * .95f)
               new_intensity *= 1.0f - (second_power - best_power * .95f) / (best_power * (1.0f - .95f));
            if(new_intensity < SHADOW_MIN_INTENSITY){
               intensity = 0.0f;
               shadow_flags |= SHDF_NO_SHADOW | SHDF_DIR_VALID | SHDF_0008 | SHDF_0002;
               return false;
            }
            shadow_flags &= ~SHDF_NO_SHADOW;
            if(new_intensity > 1.0f)
               new_intensity = 1.0f;
            if(!IsAbsMrgZero(intensity - new_intensity)){
               intensity = new_intensity;
               shadow_flags |= SHDF_0008;
            }
            S_vector dir;
            if(best_light->ltype == I3DLIGHT_DIRECTIONAL){
               S_vector light_world_dir = best_light->GetMatrix()(2);
               light_world_dir.Normalize();
               dir = light_world_dir;
            }else
               dir.SetNormalized(pos - best_light->GetMatrix()(3));
            float dir_change = (float)(fabs(dir.x - light_dir.x) + fabs(dir.y - light_dir.y) +
               fabs(dir.z - light_dir.z));
            if(!IsMrgZeroLess(dir_change)){
               light_dir = dir;
               S_matrix m;
               m.SetDir(light_dir, S_vector(0.0f, 1.0f, 0.0f));
               light_matrix.Inverse(m);
               shadow_flags |= SHDF_DIR_VALID | SHDF_0002;
            }else
               shadow_flags |= SHDF_DIR_VALID;
         }
         if((shadow_flags & SHDF_DIR_VALID) && !(shadow_flags & (SHDF_0002 | SHDF_0004)))
            return (shadow_flags & SHDF_NO_SHADOW) ? false : true;
                              //project the vertices along the light direction
         S_vector v = world_vertices[0].RotateByMatrix(light_matrix);
         proj_vertices[0].x = v.x;
         proj_bbox.min.x = proj_bbox.max.x = v.x;
         proj_vertices[0].y = v.y;
         proj_bbox.min.y = proj_bbox.max.y = v.y;
         proj_bbox.min.z = v.z;
         const S_vector *src = world_vertices;
         S_vector2 *dst = proj_vertices;
         for(int i = num_vertices - 1; i; i--){
            ++src;
            ++dst;
            v = src->RotateByMatrix(light_matrix);
            dst->x = v.x;
            dst->y = v.y;
            if(v.x < proj_bbox.min.x)
               proj_bbox.min.x = v.x;
            else
            if(v.x > proj_bbox.max.x)
               proj_bbox.max.x = v.x;
            if(v.y < proj_bbox.min.y)
               proj_bbox.min.y = v.y;
            else
            if(v.y > proj_bbox.max.y)
               proj_bbox.max.y = v.y;
            if(v.z < proj_bbox.min.z)
               proj_bbox.min.z = v.z;
         }
         if(IsAbsMrgZero(proj_bbox.max.x - proj_bbox.min.x) || IsAbsMrgZero(proj_bbox.max.y - proj_bbox.min.y))
            break;
                              //keep the near side within max_texture_distance from the shadow's position
         float pos_z = light_matrix.m[2][2] * pos.z + light_matrix.m[1][2] * pos.y + light_matrix.m[0][2] * pos.x;
         float delta = proj_bbox.min.z - pos_z;
         if(fabs(delta) > max_texture_distance)
            proj_bbox.min.z = (delta > 0.0f ? max_texture_distance : -max_texture_distance) + pos_z;
                              //set up the camera looking along the light at the box
         shadow_visual->SetDir(light_dir, 0.0f);
         shadow_visual->SetScale(S_vector((proj_bbox.max.x - proj_bbox.min.x) * .5f,
            (proj_bbox.max.y - proj_bbox.min.y) * .5f, range));
         S_vector center((proj_bbox.max.x + proj_bbox.min.x) * .5f, (proj_bbox.min.y + proj_bbox.max.y) * .5f,
            proj_bbox.min.z);
         S_matrix m;
         m.SetDir3(light_dir, S_vector(0.0f, 1.0f, 0.0f));
         center = center.RotateByMatrix(m);
         shadow_visual->SetPos(center);
         shadow_visual->UpdateV();
         return (shadow_flags & SHDF_NO_SHADOW) ? false : true;
      }
      frm = frm->parent;
   }
   SetIntensity(0.0f);
   shadow_flags |= SHDF_NO_SHADOW | SHDF_DIR_VALID | SHDF_0008 | SHDF_0002;
   return false;
}

//----------------------------

                              //ITexture::Create flags of the shadow texture
#define SHADOW_TEXTURE_FLAGS  (ITC_EMPTY | ITC_FILL | ITC_USE_ALPHA)

// LS3DF 0x100529c0
bool I3D_shadow::UpdateShadowTexture(){
   if((shadow_flags & SHDF_TEXTURE_VALID) && (!(shadow_flags & (SHDF_0002 | SHDF_0004)) || shadow_lock > LOCKLEVEL_1))
      return true;
   if(shadow_flags & SHDF_NO_SHADOW)
      return false;
   if(!shadow_texture){
      shadow_texture = pGlobalIGraph->CreateITexture();
      if(I3D_FAIL(shadow_texture->Create(NULL, NULL, SHADOW_TEXTURE_FLAGS, (unsigned short)texture_size_x,
         (unsigned short)texture_size_y, 0))){
         shadow_flags |= SHDF_NO_SHADOW;
         return false;
      }
      pI3DDriver->m_RecomputeUsedVRAM();
   }
   pI3DDriver->m_CreateShadowTexture(proj_vertices, num_vertices, faces, num_faces, shadow_texture, proj_bbox);
   shadow_flags |= SHDF_TEXTURE_VALID | SHDF_0001;
   return true;
}

//----------------------------

// LS3DF 0x10052a90
void I3D_shadow::UpdateVisual(){
   if(!parent){
      if(scene)
         scene->DeleteShadow(this);
      UnlinkVisual();
      shadow_flags = 0;
      return;
   }
   if(!(frm_flags & FRMF_ON) || !(parent->frm_flags & FRMF_ON)){
      UnlinkVisual();
      shadow_flags = 0;
      return;
   }
   if(!shadow_def)
      return;
                              //only near the camera
   float max_dist = FOVDistCorrection * unknown_200;
   const S_vector &cam_pos = *(const S_vector*)pCurrentCamera->GetMatrix().m[3];
   const S_vector &pos = *(const S_vector*)GetMatrix().m[3];
   bool visible = false;
   S_vector dir = pos - cam_pos;
                              //this order of the sum gives LS3DF's operand order (Square() does not)
   if(!((dir.x * dir.x + dir.z * dir.z) + dir.y * dir.y > max_dist * max_dist)){
      if(shadow_lock == LOCKLEVEL_FULL && (shadow_flags & SHDF_2000))
         return;
      if(!scene){
         UpdateV();
         if(!scene)
            return;
      }
      shadow_flags &= ~SHDF_UPDATE_MASK;
      visible = (UpdateShadowMesh() && UpdateShadowBox() && UpdateShadowTexture());
   }
   if(!visible){
      UnlinkVisual();
      shadow_flags &= ~SHDF_2000;
      return;
   }
   if(!shadow_visual->parent)
      shadow_visual->LinkTo(scene->extra_sectors[1], 0);
}

//----------------------------

// LS3DF 0x10052c70
ShadowDef::~ShadowDef() throw(){
   S_shadow_mesh *mesh = meshes.begin();
   for(int i = meshes.size(); i; i--, mesh++)
      delete[] mesh->name;
}

// LS3DF 0x10052ce0
ShadowVisual::ShadowVisual():
   vertices(NULL),
   max_vertices(0),
   num_vertices(0),
   indices(NULL),
   max_faces(0),
   unknown_1f8(0),
   unknown_1fc(0)
{
   visual_type = 0x444853;    //'SHD'
   unknown_258 = zero_vec;
   render_fg[0].vis = this;
   render_fg[0].clip = 1;
   render_fg[1].vis = this;
   render_fg[1].clip = 1;
   render_fg[0].fgroup = NULL;
   render_fg[0].sector = NULL;
   render_fg[0].texture = NULL;
   render_fg[1].fgroup = NULL;
   render_fg[1].sector = NULL;
   render_fg[1].texture = NULL;
   shadow = NULL;
   unknown_264 = 0;
   unknown_268 = 0;
                              //vb and ib cleared as one block
   memset(&vb, 0, sizeof(vb) + sizeof(ib));
   bound_volume.bbox = I3D_bbox(S_vector(-1.0f, -1.0f, 0.0f), S_vector(1.0f, 1.0f, 1.0f));
                              //half size of the box is (1, 1, .5)
   bound_volume.bsphere.radius = (float)sqrt(1.0 * 1.0 + 1.0 * 1.0 + .5 * .5);
   bound_volume.bsphere.pos = S_vector(0.0f, 0.0f, .5f);
}

//----------------------------

// LS3DF 0x10052e90
ShadowVisual::~ShadowVisual(){
   delete[] vertices;
   delete[] indices;
   cVBMan.m_Free(vb);
   cIBMan.m_Free(ib);
}

                              //shadow visuals to process this frame (LS3DF 0x101b4f3c; filled by m_AddFGroups)
// LS3DF 0x10052f30 `dynamic initializer for 'shadow_visual_lst''
static C_list<ShadowVisual*> shadow_visual_lst(32);   //hash-fitted name

//----------------------------

// LS3DF 0x10052f80
void ShadowVisual::m_AddFGroups(){
   I3D_shadow *shd = shadow;
   if(shd->shadow_lock == LOCKLEVEL_FULL && (shd->shadow_flags & SHDF_2000)){
      if(!num_vertices)
         return;
      if(vb.vb){
         AddToRenderList();
         return;
      }
      shd->shadow_flags &= ~SHDF_2000;
   }
   if(shadow->shadow_flags & SHDF_TEXTURE_VALID)
      shadow_visual_lst.push_back(this);
}

//----------------------------

// LS3DF 0x10053060
void ShadowVisual::AddToRenderList(){
   if(!num_vertices)
      return;
   if(unknown_1f8){
      render_fg[0].sector = shadow->sector;
      render_fg[0].texture = shadow->shadow_texture;
      render_fg[0].sort_key = 0xbfffffff;
      AddFGHlpStruct.fgroups.push_back(render_fg[0]);
      ++AddFGHlpStruct.num_alpha;
   }
   if(unknown_1fc){
      render_fg[1].sector = shadow->sector;
                              //LS3D and LS3DF set render_fg[0] here
      render_fg[0].texture = shadow->shadow_texture;
      render_fg[1].sort_key = (FloatToInt(1.0f) & 0x3fffffff) | 0x80000000;
      AddFGHlpStruct.fgroups.push_back(render_fg[1]);
      ++AddFGHlpStruct.num_alpha;
   }
}

//----------------------------

// LS3DF 0x10053250
void __fastcall ProcessShadows(){
   ShadowVisual **vis = shadow_visual_lst.begin();
   for(int i = shadow_visual_lst.size(); i; i--, vis++)
      (*vis)->ProcessShadow();
   shadow_visual_lst.reset();
}

//----------------------------

#define MAX_SHADOW_RECEIVERS  0x200

                              //receivers of the current shadow (LS3D name; I3d_projector.cpp, shared with the
                              // projectors)
extern I3D_object *recList[];

                              //diffuse color from a, r, g, b (0 - 255)
#define SHD_ARGB(a, r, g, b) (((((a) << 8) | (r)) << 8 | (g)) << 8 | (b))

//----------------------------

// LS3DF 0x10053280
void ShadowVisual::ProcessShadow(){

   Update();
                              //find the visuals in the render list that the shadow falls on
   I3D_visual *vis = NULL;
   int num_rec = 0;
   I3D_object **rec = recList;
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   const unsigned int sector_group_bits = shadow->sector->group_bits;
   const RENDER_FG_HELP_STRUCT *fg = AddFGHlpStruct.fgroups.data;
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
      if(!(vis->vis_flags & VISF_SHADOW_1))
         continue;
      if(fg->sector != shadow->sector && !(fg->sector->group_bits & sector_group_bits))
         continue;
      if(!(vis->vis_flags & VISF_40000))
         vis->UpdateWBoundProc();
                              //the world boxes must overlap
      if(vis->bound_volume_w.bbox.min.x > bound_volume_w.bbox.max.x ||
         vis->bound_volume_w.bbox.min.y > bound_volume_w.bbox.max.y ||
         vis->bound_volume_w.bbox.min.z > bound_volume_w.bbox.max.z ||
         vis->bound_volume_w.bbox.max.x < bound_volume_w.bbox.min.x ||
         vis->bound_volume_w.bbox.max.y < bound_volume_w.bbox.min.y ||
         vis->bound_volume_w.bbox.max.z < bound_volume_w.bbox.min.z)
         continue;
                              //not the frame that casts the shadow (up to the first model or sector)
      bool is_caster = false;
      for(I3D_frame *frm = vis; frm; frm = frm->parent){
         if(frm == shadow->parent){
            is_caster = true;
            break;
         }
         if(frm->type == FRAME_MODEL || frm->type == FRAME_SECTOR)
            break;
      }
      if(is_caster)
         continue;
      *rec++ = (I3D_object*)vis;
      if(++num_rec >= MAX_SHADOW_RECEIVERS){
         dbgPrintf("!! Maximum shadow receivers reached:%d", MAX_SHADOW_RECEIVERS);
         break;
      }
   }
   if(!num_rec){
      num_vertices = 0;
      unknown_1f8 = 0;
      unknown_1fc = 0;
      shadow->shadow_flags = (shadow->shadow_flags & ~SHDF_UPDATE_MASK) | SHDF_2000;
      return;
   }
                              //the geometry must be made again if the receivers changed
   int receivers_sum = 0;
   rec = recList;
   for(int j = num_rec; j--; rec++){
      I3D_object *obj = *rec;
      int extra = obj->GetCurrLOD();
      receivers_sum += obj->change_count + extra;
   }
   if(num_rec != unknown_264 || receivers_sum != unknown_268){
      unknown_264 = num_rec;
      unknown_268 = receivers_sum;
      shadow->shadow_flags |= SHDF_0010;
   }
                              //locked and nothing changed: use the geometry made before
   if((shadow->shadow_flags & SHDF_2000) && !(shadow->shadow_flags & (SHDF_UPDATE_MASK & ~SHDF_0001))){
      if(!num_vertices)
         return;
      AddToRenderList();
      return;
   }
                              //clip the receivers whose bounding box reaches into the view volume
   const S_matrix &m_inv = GetInvGeoMatrix();
   BeginClipping();
   int offset = renderState[RS_SHADOW_OFFSET];      //offset of the shadow off the faces (a float)
   SetClipParams(m_inv, GetGeoMatrix(), shadow->orthogonal, I3DIntAsFloat(offset), I3DIntAsFloat(offset),
      shadow->reverse_factor);
   rec = recList;
   for(int num_left = num_rec; num_left; num_left--, rec++){
      I3D_visual *rvis = *rec;
      if(!(rvis->vis_flags & VISF_20000))
         rvis->UpdateBoundProc();
      const S_vector *corner = BBoxVertices(rvis->bound_volume.bbox);
      S_matrix m = (*rec)->GetMatrix() * m_inv;
                              //a bit for each side of each plane of the volume where a corner is
      unsigned int sides = 0;
      for(int k = 8; k; k--, corner++){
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
      I3D_object *obj = *rec;
      if(!obj->mesh)
         continue;
      I3D_mesh_level *level = obj->mesh->GetLOD(obj->GetCurrLOD());
      if(!level)
         continue;
      obj = *rec;
      if(obj->visual_type == I3D_VISUAL_SINGLEMESH || obj->visual_type == I3D_VISUAL_SINGLEMORPH){
                              //skinned vertices
         if(obj->vis_flags & VISF_0040){
            ClipMesh(((I3D_singlemesh*)*rec)->GetVertices((*rec)->GetCurrLOD()), level->num_vertices, level->fgroups,
               level->NumFaces(), obj->vis_flags & VISF_SHADOW_2);
         }else{
            const S_matrix &m_geo = (*rec)->GetGeoMatrix();
            ClipMesh(((I3D_singlemesh*)*rec)->GetVertices((*rec)->GetCurrLOD()), level->num_vertices, level->fgroups,
               level->NumFaces(), (*rec)->vis_flags & VISF_SHADOW_2, m_geo);
         }
      }else{
         if(obj->vis_flags & VISF_0040)
            ClipMesh((LS3DVERTEX*)level->LockVertices(0), level->num_vertices, level->fgroups, level->NumFaces(),
               obj->vis_flags & VISF_SHADOW_2);
         else
            ClipMesh((LS3DVERTEX*)level->LockVertices(0), level->num_vertices, level->fgroups, level->NumFaces(),
               (*rec)->vis_flags & VISF_SHADOW_2, (*rec)->GetGeoMatrix());
      }
   }
   if(!ClippedVertNum){
      num_vertices = 0;
      unknown_1f8 = 0;
      unknown_1fc = 0;
      shadow->shadow_flags = (shadow->shadow_flags & ~SHDF_UPDATE_MASK) | SHDF_2000;
      return;
   }
                              //the vertices: in vb when locked, else in system memory
   LVERTEX *vtx;
   if(shadow->shadow_lock == LOCKLEVEL_FULL){
      if(vertices){
         delete[] vertices;
         vertices = NULL;
         max_vertices = 0;
         delete[] indices;
         indices = NULL;
         max_faces = 0;
      }
      if(max_vertices < ClippedVertNum || !vb.vb){
         cVBMan.m_Free(vb);
         max_vertices = ClippedVertNum + 8;
         if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, D3DUSAGE_SOFTWAREPROCESSING, sizeof(LVERTEX),
            max_vertices, vb, VF_LVERTEX, false)){
            max_vertices = 0;
            vb.vbuf = NULL;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessShadow()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      vtx = (LVERTEX*)vb.vbuf->m_Lock(vb.base_index, 0);
   }else{
      if(vb.vbuf){
         cVBMan.m_Free(vb);
         vb.vbuf = NULL;
         max_vertices = 0;
         cIBMan.m_Free(ib);
         ib.ibuffer = NULL;
         max_faces = 0;
      }
      if(max_vertices < ClippedVertNum){
         delete[] vertices;
         max_vertices = ClippedVertNum + 16;
         if(max_vertices < 100)
            max_vertices = 100;
         vertices = new LVERTEX[max_vertices];
         if(!vertices){
            max_vertices = 0;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessShadow()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      vtx = vertices;
   }
   num_vertices = ClippedVertNum;
                              //texture coordinates from x and y; the shadow fades with the depth
   const S_vector *src = pClippedVerts;
   for(int n = ClippedVertNum; n; n--, vtx++, src++){
      (S_vector&)vtx->x = *src;
      vtx->u = (src->x + 1.0f) * .5f;
      vtx->v = (src->y + 1.0f) * .5f;
      vtx->diffuse = SHD_ARGB(FloatToInt((1.0f - src->z) * shadow->intensity * 255.0f),
         FloatToInt(shadow->color.x * 255.0f), FloatToInt(shadow->color.y * 255.0f),
         FloatToInt(shadow->color.z * 255.0f));
   }
                              //the faces: part 0 (opaque materials), then part 1 (transparent ones)
   unsigned short *face_vi;
   if(shadow->shadow_lock == LOCKLEVEL_FULL){
      if(max_faces < ClippedFaceNum + ClippedFaceNumA){
         max_faces = ClippedFaceNum + ClippedFaceNumA + 4;
         if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, max_faces * 3, ib)){
            max_faces = 0;
            ib.ibuffer = NULL;
            dbgPrintf("!! Out of memory  I3D_projector::ProcessShadow()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      face_vi = ib.ibuffer->m_Lock(ib.base_index, 0);
   }else{
      if(max_faces < ClippedFaceNumA + ClippedFaceNum){
         delete[] indices;
         max_faces = ClippedFaceNumA + ClippedFaceNum + 16;
         if(max_faces < 100)
            max_faces = 100;
         indices = new unsigned short[max_faces * 3];
         if(!indices){
            max_faces = 0;
            dbgPrintf("!! Out of memory  I3D_shadow::ProcessShadow()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      face_vi = indices;
   }
   memcpy(face_vi, pClippedFaces, ClippedFaceNum * sizeof(I3D_triface));
   unknown_1f8 = ClippedFaceNum;
   memcpy(face_vi + ClippedFaceNum * 3, pClippedFacesA, ClippedFaceNumA * sizeof(I3D_triface));
   unknown_1fc = ClippedFaceNumA;
                              //sort position of part 1 (original bug: ClippedVertACnt is never counted, so this
                              // is never done)
   if(ClippedVertACnt > 0){
      const S_matrix &m_geo = GetGeoMatrix();
      S_vector center = ClippedVertAPos * (1.0f / (float)ClippedVertACnt);
      unknown_258 = center * m_geo;
   }
   AddToRenderList();
   shadow->shadow_flags = (shadow->shadow_flags & ~SHDF_UPDATE_MASK) | SHDF_2000;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadShadow6(int a, int b){
   a = LayoutIcfPadShadow6(a, b);
   a = LayoutIcfPadShadow6(a, b);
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
   a = a * b + 51;
   a = a * b + 53;
   a = a * b + 55;
   a = a * b + 57;
   a = a * b + 59;
   a = a * b + 61;
   a = a * b + 63;
   a = a * b + 65;
   a = a * b + 67;
   a = a * b + 69;
   a = a * b + 71;
   a = a * b + 73;
   a = a * b + 75;
   a = a * b + 77;
   a = a * b + 79;
   a = a * b + 81;
   a = a * b + 83;
   a = a * b + 85;
   a = a * b + 87;
   a = a * b + 89;
   a = a * b + 91;
   a = a * b + 93;
   a = a * b + 95;
   a = a * b + 97;
   a = a * b + 99;
   a = a * b + 101;
   a = a * b + 103;
   a = a * b + 105;
   a = a * b + 107;
   a = a * b + 109;
   a = a * b + 111;
   a = a * b + 113;
   a = a * b + 115;
   a = a * b + 117;
   a = a * b + 119;
   a = a * b + 121;
   a = a * b + 123;
   a = a * b + 125;
   a = a * b + 127;
   a = a * b + 129;
   a = a * b + 131;
   a = a * b + 133;
   a = a * b + 135;
   a = a * b + 137;
   a = a * b + 139;
   a = a * b + 141;
   return a;
}

// LS3DF 0x10053ee0
void ShadowVisual::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   setNewColorOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewAlphaState(ALPHASTATE_BLEND);
   setNewBlendState(BLENDSTATE_ALPHA);
   setNewCullState(D3DCULL_CCW);
   setNewClipState(CLIPSTATE_ON);
   m_pD3DDevice8->SetTexture(0, shadow->shadow_texture->d3d_texture);
   pGlobalIGraph->SetWorldMatrix(GetMatrix());
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
   setNewZBias(RsShadowNum);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
                              //part 0 is the entry with a texture (AddToRenderList sets only render_fg[0].texture)
   if(shadow->shadow_lock == LOCKLEVEL_FULL){
      SetVertexFormat(VF_LVERTEX);
      if(fg->texture){
         m_pD3DDevice8->SetStreamSource(0, vb.vb, sizeof(LVERTEX));
         m_pD3DDevice8->SetIndices(ib.ib, vb.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_vertices, ib.base_index, unknown_1f8);
      }else{
                              //unlike the other path, part 1 moves the base vertex, not the first index
         m_pD3DDevice8->SetStreamSource(0, vb.vb, sizeof(LVERTEX));
         m_pD3DDevice8->SetIndices(ib.ib, vb.base_index + unknown_1f8 * 3);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_vertices, ib.base_index, unknown_1fc);
      }
   }else{
      if(fg->texture)
         pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, indices, unknown_1f8, vertices,
            ST_LVERTEX);
      else
         pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, indices + unknown_1f8 * 3,
            unknown_1fc, vertices, ST_LVERTEX);
   }
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

#include <string.h>
#include <math.h>
#include "I3d_mesh.h"

//----------------------------

// LS3DF 0x10030560
I3D_face_group::I3D_face_group(){
   next = NULL;
   material = NULL;
   num_faces = 0;
   faces.Clear();
}

//----------------------------

// LS3DF 0x10030800
LS3D_RESULT I3D_face_group::Duplicate(I3D_face_group *const src){
   I3D_triface *dst_faces = CreateFaces(src->num_faces);
   memcpy(dst_faces, src->GetFaces(), src->num_faces * sizeof(I3D_triface));
   num_faces = src->num_faces;
   SetMaterial(src->material);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10031180
I3D_face_group *I3D_mesh_level::GetFGroup(int index){
   if(index >= num_fgroups){
      dbgPrintf("!! Invalid index:%d > FaceGroupCount:%d )", index, num_fgroups);
      return NULL;
   }
   I3D_face_group *fg = fgroups;
   for(; index > 0; index--)
      fg = fg->next;
   return fg;
}

//----------------------------

// LS3DF 0x100311c0
unsigned int I3D_mesh_level::NumFaces() const{
   unsigned int num = 0;
   for(I3D_face_group *fg = fgroups; fg; fg = fg->next)
      num += fg->num_faces;
   return num;
}

//----------------------------

// LS3DF 0x100311e0
LS3D_RESULT I3D_mesh_level::GetStats(I3D_stats_mesh &stats) const{
   stats.size = STATS_MESH_LEVEL_SIZE;
   stats.num_vertices = num_vertices;
   stats.vertex_bytes = num_vertices * sizeof(I3D_vertex_mesh);
   stats.num_faces = NumFaces();
   stats.face_bytes = stats.num_faces * sizeof(I3D_triface);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10031220
void I3D_mesh_level::AddFGroup(I3D_face_group *const fg, bool at_end){
   if(!fg)
      return;
   if(fg->material){
      if(fg->material->mat_flags&MATF_TEXTURE)
         level_flags |= MLF_TEXTURE;
      if(fg->material->mat_flags&MATF_08000000)
         level_flags |= MLF_MAT_08000000;
      if(fg->material->mat_flags&MATF_ENV_TEXTURE){
         level_flags |= MLF_ENV_TEXTURE;
         level_flags = (level_flags&~MLF_ENV_MODE_MASK) | ((fg->material->mat_flags>>12)&MLF_ENV_MODE_MASK);
                              //(float) gives LS3DF's fidiv; without it VC6 emits fild qword + fdivp
         env_scale = sqrt(2.0) * 2 / (float)(fg->material->mat_flags&MATF_ENV_TILE_MASK);
      }
   }
   if(!fgroups){
      fg->next = NULL;
      num_fgroups = 1;
      fgroups = fg;
      return;
   }
   ++num_fgroups;
   I3D_material *mat = fg->material;
                              //transparent groups go to the end
   if((mat && (mat->mat_flags > MATF_2SIDED || mat->alpha < 1.0)) || at_end){
      I3D_face_group *last = fgroups;
      while(last->next)
         last = last->next;
      last->next = fg;
      fg->next = NULL;
      return;
   }
   fg->next = fgroups;
   fgroups = fg;
}

//----------------------------

                              //inline a + b; S_vector::operator+ is not inline, and this order of x87 stores
                              // matches only with an inline function returning a new vector
static inline S_vector AddVectors(const S_vector &a, const S_vector &b){
   return S_vector(a.x + b.x, a.y + b.y, a.z + b.z);
}

//----------------------------

// LS3DF 0x10031400
void I3D_mesh_object::UpdateBoundVolume(){
   bbox.Invalidate();
   for(int i = num_lods - 1; i >= 0; i--){
      const I3D_mesh_level *level = lods[i];
      if(!level)
         continue;
      const I3D_bbox &lbb = level->bbox;
                              //skip an invalid box
      if(lbb.min.x <= lbb.max.x){
         if(bbox.min.x > lbb.min.x) bbox.min.x = lbb.min.x;
         if(bbox.max.x < lbb.max.x) bbox.max.x = lbb.max.x;
         if(bbox.min.y > lbb.min.y) bbox.min.y = lbb.min.y;
         if(bbox.max.y < lbb.max.y) bbox.max.y = lbb.max.y;
         if(bbox.min.z > lbb.min.z) bbox.min.z = lbb.min.z;
         if(bbox.max.z < lbb.max.z) bbox.max.z = lbb.max.z;
      }
   }
   S_vector half_size = S_vector(bbox.max.x - bbox.min.x, bbox.max.y - bbox.min.y, bbox.max.z - bbox.min.z) * .5f;
   bsphere.pos = AddVectors(bbox.min, half_size);
   bsphere.radius = (float)sqrt(half_size.Square());
}

//----------------------------

// LS3DF 0x10031700
LS3D_RESULT I3D_mesh_object::DetachAllMaterials(){
   for(int i = 0; i < MESH_MAX_LODS; i++){
      I3D_mesh_level *level = lods[i];
      if(!level)
         continue;
      for(I3D_face_group *fg = level->fgroups; fg; fg = fg->next){
         LS3D_RESULT ir = fg->DetachMaterial();
         if(I3D_FAIL(ir))
            return ir;
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10031750
bool I3D_mesh_object::IsCompatible(I3D_mesh_object *const mesh) const{
   if(num_lods != mesh->num_lods)
      return false;
   for(int i = 0; i < MESH_MAX_LODS; i++){
      if(!lods[i]){
         if(mesh->lods[i])
            return false;
         continue;
      }
      if(!mesh->lods[i] || lods[i]->num_vertices != mesh->lods[i]->num_vertices)
         return false;
   }
   return true;
}

//----------------------------

// LS3DF 0x100317a0
LS3D_RESULT I3D_mesh_object::GetStats(I3D_stats_mesh &stats) const{
   stats.size = STATS_MESH_OBJECT_SIZE;
   unsigned int num_verts = 0, num_faces = 0;
   for(unsigned int i = 0; i < num_lods; i++){
      num_verts += lods[i]->num_vertices;
      num_faces += lods[i]->NumFaces();
   }
   stats.num_vertices = num_verts;
   stats.vertex_bytes = num_verts * sizeof(I3D_vertex_mesh);
   stats.num_faces = num_faces;
   stats.face_bytes = num_faces * sizeof(I3D_triface);
   return I3D_OK;
}

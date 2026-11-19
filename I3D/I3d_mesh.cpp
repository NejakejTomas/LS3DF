#include <string.h>
#include <math.h>
#include "I3d_mesh.h"
#include "I3D\I3d_driver.h"

//----------------------------

// LS3DF 0x10030560
I3D_face_group::I3D_face_group(){
   next = NULL;
   material = NULL;
   num_faces = 0;
   faces.Clear();
}

//----------------------------
                              //inlined in the scalar deleting destructor and in the callers (/Ob2); the linker
                              // drops this copy (LS3D has it here)
I3D_face_group::~I3D_face_group(){
   if(material)
      material->Release();
   cIBMan.m_Free(faces);
   delete next;
}

//----------------------------

// LS3DF 0x10030580
void I3D_face_group::SetMaterial(I3D_material *const mat){
   if(mat == material)
      return;
   if(material)
      material->Release();
   material = mat;
   if(mat)
      ++mat->ref;
}

//----------------------------

// LS3DF 0x100305b0
void I3D_face_group::SetFaces(I3D_triface *const new_faces, int num){
   if(!new_faces){
      cIBMan.m_Free(faces);
      faces.Clear();
      num_faces = 0;
      return;
   }
   I3D_triface *dst = CreateFaces(num);
   memcpy(dst, new_faces, num * sizeof(I3D_triface));
   num_faces = num;
}

//----------------------------

// LS3DF 0x10030610
I3D_triface *I3D_face_group::CreateFaces(int num){
   cIBMan.m_Free(faces);
   faces.Clear();
   if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, num * 3, faces)){
      num_faces = 0;
      dbgPrintf("!! Out of memory  I3D_face_group::CreateFaces(%d)", num);
      ReportError(I3DERR_OUTOFMEM, 3);
      return NULL;
   }
   num_faces = num;
   return GetFaces();
}

//----------------------------

// LS3DF 0x10030690
I3D_triface *I3D_face_group::GetFaces() const{
   if(!num_faces)
      return NULL;
   unsigned int base_index = faces.base_index;
   return (I3D_triface*)faces.ibuffer->m_Lock(base_index, 0);
}

//----------------------------

// LS3DF 0x10030780
void I3D_face_group::UnlockFaces() const{
   faces.ibuffer->m_Unlock();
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

// LS3DF 0x10030860
LS3D_RESULT I3D_face_group::DetachMaterial(){
                              //a shared material gets its own copy
   if(!material || material->ref < 2)
      return I3D_OK;
   I3D_material *mat;
   if(material->mat_flags&MATF_ANIM)
      mat = pI3DDriver->CreateAnimMaterial();
   else
      mat = pI3DDriver->CreateMaterial();
   if(!mat){
      dbgPrintf("!! Out of memory  I3D_face_group::DetachMaterial()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   LS3D_RESULT ir = mat->Duplicate(material);
   if(I3D_FAIL(ir)){
      mat->Release();
      dbgPrintf("!! Can't duplicate mesh  I3D_face_group::DetachMaterial()");
      return ir;
   }
   material->Release();
   material = mat;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10030900
I3D_mesh_level::I3D_mesh_level(){
   ref = 1;
   num_vertices = 0;
   vertices.Clear();
   num_fgroups = 0;
   fgroups = NULL;
   bbox.Invalidate();
   lod_range = 0;
   level_flags = 0;
   env_scale = (float)(sqrt(2.0) * 2);
}

//----------------------------
                              //inlined in Release (/Ob2); the linker drops this copy
I3D_mesh_level::~I3D_mesh_level(){
   delete fgroups;
                              //LS3DF frees only the memory of the buffer here (no destructor), as LS3D does
   if(!num_vertices && vertices.vbuf)
      operator delete(vertices.vbuf);
   else
      cVBMan.m_Free(vertices);
}

//----------------------------

// LS3DF 0x100309b0
int I3D_mesh_level::Release(){
   if(--ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

                              //LS3DF leaves the vertices locked
// LS3DF 0x10030a50
void I3D_mesh_level::UpdateBBox(){
   const I3D_vertex_mesh *verts = LockVertices(0);
   if(!verts){
      bbox.Invalidate();
      return;
   }
   int i = num_vertices - 1;
   bbox.max = verts->pos;
   bbox.min = verts->pos;
   I3D_bbox &bb = bbox;
   for(; i; i--){
      ++verts;
      if(bb.min.x > verts->pos.x) bb.min.x = verts->pos.x;
      if(bb.max.x < verts->pos.x) bb.max.x = verts->pos.x;
      if(bb.min.y > verts->pos.y) bb.min.y = verts->pos.y;
      if(bb.max.y < verts->pos.y) bb.max.y = verts->pos.y;
      if(bb.min.z > verts->pos.z) bb.min.z = verts->pos.z;
      if(bb.max.z < verts->pos.z) bb.max.z = verts->pos.z;
   }
}

//----------------------------

// LS3DF 0x10030b40
LS3D_RESULT I3D_mesh_level::SetVertexMesh(I3D_vertex_mesh *const verts, int num){
   cVBMan.m_Free(vertices);
   vertices.Clear();
   if(!verts){
      num_vertices = 0;
      bbox.Invalidate();
      return I3D_OK;
   }
   if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1, D3DUSAGE_SOFTWAREPROCESSING, sizeof(I3D_vertex_mesh),
      num, vertices, VF_TRANS, false)){
      num_vertices = 0;
      bbox.Invalidate();
      dbgPrintf("!! Out of memory    I3D_mesh_level::SetVertexMesh()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return I3DERR_OUTOFMEM;
   }
   memcpy(vertices.vbuf->m_Lock(vertices.base_index, 0), verts, num * sizeof(I3D_vertex_mesh));
   num_vertices = num;
   UpdateBBox();
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10030d00
I3D_vertex_mesh *I3D_mesh_level::CreateVertexMesh(int num){
   cVBMan.m_Free(vertices);
   vertices.Clear();
   if(!num){
      num_vertices = 0;
      bbox.Invalidate();
      return NULL;
   }
   if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_TEX1, D3DUSAGE_SOFTWAREPROCESSING, sizeof(I3D_vertex_mesh),
      num, vertices, VF_TRANS, false)){
      num_vertices = 0;
      bbox.Invalidate();
      dbgPrintf("!! Out of memory  I3D_mesh_level::CreateVertexMesh()");
      ReportError(I3DERR_OUTOFMEM, 3);
      return NULL;
   }
   num_vertices = num;
   return (I3D_vertex_mesh*)vertices.vbuf->m_Lock(vertices.base_index, 0);
}

//----------------------------

// LS3DF 0x10030e80
I3D_vertex_mesh *I3D_mesh_level::LockVertices(unsigned int flags){
   if(!vertices.vb)
      return NULL;
   DWORD lock_flags;
   if(flags&MESH_LOCK_READONLY)
                              //bug of the original: lock_flags is not initialized (VC6 keeps it in the
                              // stack slot of 'this', so Lock gets 'this | D3DLOCK_READONLY')
      lock_flags |= D3DLOCK_READONLY;
   else
      lock_flags = 0;
   return (I3D_vertex_mesh*)vertices.vbuf->m_Lock(vertices.base_index, lock_flags);
}

//----------------------------

// LS3DF 0x10030f90
void I3D_mesh_level::UnlockVertices(){
   if(!vertices.vb)
      return;
   vertices.vbuf->m_Unlock();
}

//----------------------------

// LS3DF 0x10031000
LS3D_RESULT I3D_mesh_level::Duplicate(I3D_mesh_level *const src){
   if(src == this)
      return I3D_OK;
                              //LS3DF doesn't clear fgroups and num_fgroups when src is set
   delete fgroups;
   cVBMan.m_Free(vertices);
   vertices.Clear();
   if(!src){
      fgroups = NULL;
      num_vertices = 0;
      num_fgroups = 0;
      bbox.Invalidate();
      lod_range = 0;
      return I3D_OK;
   }
   level_flags = src->level_flags;
   env_scale = src->env_scale;
   lod_range = src->lod_range;
   LS3D_RESULT ir = SetVertexMesh(src->LockVertices(0), src->num_vertices);
   if(I3D_FAIL(ir))
      return ir;
   for(I3D_face_group *fg = src->fgroups; fg; fg = fg->next){
      I3D_face_group *new_fg = new I3D_face_group;
      ir = new_fg->Duplicate(fg);
      if(I3D_FAIL(ir)){
         delete new_fg;
         return ir;
      }
      AddFGroup(new_fg, true);
   }
   bbox = src->bbox;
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

// LS3DF 0x10031320
I3D_mesh_object::I3D_mesh_object(){
   ref = 1;
   num_lods = 0;
   memset(lods, 0, sizeof(lods));
   bbox.Invalidate();
   bsphere.pos = S_vector(0, 0, 0);
   bsphere.radius = 0;
   u_offset = v_offset = 0;
   env_u_offset = env_v_offset = 0;
}

//----------------------------

// LS3DF 0x100313a0
int I3D_mesh_object::Release(){
   if(--ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// LS3DF 0x100313f0
I3D_mesh_level *I3D_mesh_object::GetLOD(int index) const{
   return lods[index];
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

// LS3DF 0x10031550
LS3D_RESULT I3D_mesh_object::SetLOD(I3D_mesh_level *const level, int index){
   if(index >= MESH_MAX_LODS){
      dbgPrintf("!!  Invalid index %d  I3D_mesh_object::SetLOD()", index);
      return I3DERR_INVALIDPARAMS;
   }
   if(lods[index] != level){
      if(lods[index])
         lods[index]->Release();
      lods[index] = level;
      if(level){
         ++level->ref;
         if(num_lods <= index)
            num_lods = index + 1;
      }else
      if(num_lods > index)
         num_lods = index;
   }else
   if(!level)
      return I3D_OK;
   UpdateBoundVolume();
   return I3D_OK;
}

//----------------------------

                              //LS3DF does not release the new level when Duplicate fails
// LS3DF 0x100315e0
LS3D_RESULT I3D_mesh_object::Duplicate(I3D_mesh_object *const src){
   if(src == this)
      return I3D_OK;
   int i;
   for(i = 0; i < MESH_MAX_LODS; i++){
      if(lods[i])
         lods[i]->Release();
   }
   num_lods = 0;
   memset(lods, 0, sizeof(lods));
   if(!src){
      bbox.Invalidate();
      bsphere.pos = S_vector(0, 0, 0);
      bsphere.radius = 0;
      u_offset = v_offset = 0;
      return I3D_OK;
   }
   for(i = 0; i < MESH_MAX_LODS; i++){
      if(!src->lods[i])
         continue;
      I3D_mesh_level *level = pI3DDriver->CreateMeshLevel();
      if(!level){
         dbgPrintf("!! Out of memory  I3D_mesh_object::Duplicate()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return I3DERR_OUTOFMEM;
      }
      LS3D_RESULT ir = level->Duplicate(src->lods[i]);
      if(I3D_FAIL(ir))
         return ir;
      SetLOD(level, i);
      level->Release();
   }
   return I3D_OK;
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

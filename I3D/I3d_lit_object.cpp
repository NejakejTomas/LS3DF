                              //this order of the headers gives LS3DF's places of the header copies in the object
#include <utility>
#include "LS3D.h"
#include "I3D\IBManager.h"
#include <vector>
#include "I3D\I3d_frame.h"
#include "IGraph\IGraph_i.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_lit_object.h"
#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "IGraph\ITexture.h"
#include "I3D\Load.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\render.h"
#include <assert.h>

                              //from Insanity3D's Rules.h (no shared header yet)
template<class T> const T &Max(const T &t1, const T &t2){ return t1>t2 ? t1 : t2; }
template<class T> const T &Min(const T &t1, const T &t2){ return t1<t2 ? t1 : t2; }

extern int renderState[];     //I3d_driver.cpp
extern D3DFORMAT m_TrueColorTexturePixelFormat; //IGraph; 0 = no true color texture format

                              //UpdateLMFromRectInfos (names are guesses)
#define LM_PIXEL_SIZE         4     //bytes per pixel of a true color lightmap texture

//----------------------------

// LS3DF 0x10021570
I3D_lit_object::I3D_lit_object(){
   visual_type = I3D_VISUAL_LIT_OBJECT;
   active_level = 0;
   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      levels[i].constructed = false;
      levels[i].mode = LIT_DEFAULT_MODE;
      levels[i].resolution = 5.0f;
      levels[i].max_angle = 45.0f;
      memset(levels[i].lods, 0, sizeof(levels[i].lods));
   }
}

//----------------------------

// LS3DF 0x10021600
I3D_lit_object::~I3D_lit_object(){
   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      litLod **lit_lod = levels[i].lods;
      for(int j = 0; j < MESH_MAX_LODS; j++, lit_lod++){
         delete *lit_lod;
         *lit_lod = NULL;
      }
   }
}

//----------------------------

// LS3DF 0x100216a0
void I3D_lit_object::SetActiveLevel(int level){
                              //free the vertex buffers of the old level, they are made again when it is used
   S_lit_level &old_level = levels[active_level];
   for(int i = 0; i < MESH_MAX_LODS; i++){
      if(old_level.lods[i]){
         cVBMan.m_Free(old_level.lods[i]->vertices);
         old_level.lods[i]->vertices.Clear();
         if(old_level.lods[i]->lm_memory > 0){
            cVBMan.m_Free(old_level.lods[i]->lit_vertices);
            old_level.lods[i]->lit_vertices.Clear();
         }
         old_level.lods[i]->vertices_dirty = true;
         old_level.lods[i]->light_change_count = -1;
         old_level.lods[i]->lights_hash = -1;
      }
   }
   active_level = level;
}

//----------------------------

// LS3DF 0x10021740
void I3D_lit_object::UpdateVertices(){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      for(int j = 0; j < MESH_MAX_LODS; j++){
         if(levels[i].lods[j]){
            levels[i].lods[j]->vertices_dirty = true;
            levels[i].lods[j]->light_change_count = -1;
            levels[i].lods[j]->lights_hash = -1;
         }
      }
   }
}

//----------------------------

// LS3DF 0x10021790
void I3D_lit_object::UpdateVertices(int lod){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      if(levels[i].lods[lod]){
         levels[i].lods[lod]->vertices_dirty = true;
         levels[i].lods[lod]->light_change_count = -1;
         levels[i].lods[lod]->lights_hash = -1;
      }
   }
}

//----------------------------

// LS3DF 0x100217d0
int I3D_lit_object::GetNumRectInfos(int lod, int level){

   const S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return 0;
   return lit_level.lods[lod]->num_rect_infos;
}

//----------------------------

// LS3DF 0x10021800
void *I3D_lit_object::GetRectInfos(int lod, int level){

   const S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return NULL;
   return lit_level.lods[lod]->rect_infos;
}

//----------------------------

// LS3DF 0x10021830
void I3D_lit_object::UpdateLMFromRectInfos(int lod, int level){

   if(!renderState[RS_LMTRUECOLOR] ||!m_TrueColorTexturePixelFormat){
      dbgPrintf("I3D_lit_object::UpdateLMFromRectInfos() - WARNING!! 16bit realtime LM update isn't "
         "implemented yet ! Use TRUECOLOR LMaps.");
      return;
   }
   S_lit_level &lit_level = levels[level];
   if(!lit_level.lods[lod])
      return;
   LightMap *light_map = lit_level.lods[lod]->lightmap;
   unsigned int pitch;
   unsigned char *bits = (unsigned char*)light_map->texture->Lock(NULL, pitch, 0);
   if(!bits)
      return;
   RECTANGLE_INFO *rect = lit_level.lods[lod]->rect_infos;
   for(int i = lit_level.lods[lod]->num_rect_infos; i; i--, rect++){
                              //LS3DF's frame has the 12 bytes of this struct, only 'rotated' in memory
      OFFSET_STRUCT os;
      unsigned char *resized;
      if(rect->u < LM_RECT_ROTATED_U){
         os.rotated = false;
         os.x = (int)(light_map->texture->size_x * rect->u);
      }else{
         os.rotated = true;
         os.x = (int)(light_map->texture->size_x * (rect->u - LM_RECT_ROTATED_U));
      }
      os.y = (int)(light_map->texture->size_y * rect->v);
      unsigned char *dst = bits + os.y * pitch + os.x * LM_PIXEL_SIZE;
      if(rect->lm_size_x == LM_COLOR_RECT_SIZE && rect->lm_size_y == LM_COLOR_RECT_SIZE){
                              //3 x 3 rectangle: 'data' is the color
         int row_skip = pitch - rect->lm_size_x * LM_PIXEL_SIZE;
         unsigned int color = (unsigned int)rect->data;
         unsigned char r = (unsigned char)(color >> 16), g = (unsigned char)(color >> 8),
            b = (unsigned char)color;
         for(int row = LM_COLOR_RECT_SIZE; row; row--){
            for(int col = LM_COLOR_RECT_SIZE; col; col--){
               *dst++ = b;
               *dst++ = g;
               *dst++ = r;
               dst++;
            }
            dst += row_skip;
         }
      }else{
         unsigned char *src;
         resized = NULL;
         if(rect->size_x == rect->lm_size_x && rect->size_y == rect->lm_size_y)
            src = rect->data;
         else{
            light_map->m_Resize(rect, rect->lm_size_x, rect->lm_size_y, &resized);
            src = resized;
         }
         if(os.rotated){
                              //the lines go down the columns
            for(int line = 0; line < rect->lm_size_y; line++){
               unsigned char *column = dst;
               light_map->m_FillLineRGB(&src, &column, rect->lm_size_x, pitch);
               dst += LM_PIXEL_SIZE;
            }
         }else{
            int row_skip = pitch - rect->lm_size_x * LM_PIXEL_SIZE;
            for(int line = 0; line < rect->lm_size_y; line++){
               light_map->m_FillLineRGB(&src, &dst, rect->lm_size_x, LM_PIXEL_SIZE);
               dst += row_skip;
            }
         }
         delete[] resized;
      }
   }
   light_map->texture->Unlock();
   light_map->texture->UpdateToVRAM(NULL);
}

//----------------------------

// LS3DF 0x10021ad0
unsigned int I3D_lit_object::GetRectInfoFlags(int lod, int level, int){

   litLod *lit_lod = levels[level].lods[lod];
   if(!lit_lod)
      return (unsigned int)-1;
   lit_lod->index_buffer.ibuffer->m_Lock(0, 0);
   return 0;
}

//----------------------------

                              //Construct: callback stages (3rd parameter of LS3DCB_PROGRESS; names are guesses)
#define LITCB_START           0     //2nd parameter: 0 (float)
#define LITCB_PROGRESS        1     //2nd parameter: percent done (float)
#define LITCB_FILL            3     //filling the empty pixels
#define LITCB_BLUR            4
#define LITCB_GROUP           5     //grouping faces; 2nd parameter: faces in the group << 16 | faces left
#define LITCB_PLANE           6     //fitting the rectangle; 2nd parameter: vertices done << 16 | vertices

#define LIT_MAX_FGROUPS       100   //face groups of a mesh level
#define LM_MIN_SIZE           4     //size of a lightmap rectangle (pixels)
#define LM_MAX_SIZE           256
                              //distance of a sample point moved onto its face from the face's edge
#define LM_EDGE_OFFSET        .0075f

extern bool m_DisableSleeping;   //IGraph.cpp

                              //bits of a float for the callback (name is ours; LS3DF has an out-of-line copy); the
                              // empty statements are invented inline weight for Construct (todo, docs/codegen.md
                              // "tenth session")
// LS3DF 0x100268b0
inline unsigned int FloatBits(const float &f){
   ((void)0);
   ((void)0);
   CONVERT_UNION u;
   u.f = f;
   return u.i;
}

                              //system time in milliseconds (name is ours); defined before Destruct, LS3DF's place
DWORD GetTime();

                              //debug lines of the lightmap builder, switched off. Guess (docs/todo-after-matching.md):
                              // neither LS3D nor LS3DF shows this code; the lines stand at the places where
                              // Insanity3D's Lmap.cpp draws its debug lines, in the form of LS3D's
                              // VertexLightingProcess (DBG_ELEMENT is LS3D's, AddDebugLine is ours). The compiler
                              // drops them, but they give Construct symbol numbers and inline weight closer to
                              // LS3DF's (docs/codegen.md)
#define LM_DEBUG_LINES false

                              //debug line (LS3D; member names are ours)
struct DBG_ELEMENT{
   S_vector from, to, color0, color1, color2, color3;
   char text[64];
   DBG_ELEMENT(){}
   DBG_ELEMENT(S_vector, S_vector, S_vector, S_vector, S_vector, S_vector, char*);
};
void AddDebugLine(const DBG_ELEMENT&);

                              //padding of Construct (invented, never linked; docs/todo-after-matching.md): the
                              // dead strcpy calls give c2 symbol numbers, the empty statements inline weight
                              // (docs/codegen.md, "eighth session")
extern char lm_pad_dst[64], lm_pad_src[64];

                              //face normal from its 3 vertices, scaled up for small faces (name is ours)
static inline void FaceNormal(S_vector &n, const S_vector &v0, const S_vector &v1, const S_vector &v2){
   S_vector a = (v2 - v1) * 10000.0f, b = (v0 - v1) * 10000.0f;
   n.x = a.y * b.z - a.z * b.y;
   n.y = a.z * b.x - a.x * b.z;
   n.z = a.x * b.y - a.y * b.x;
}

                              //invented, never called (todo, docs/codegen.md "tenth session", "eleventh session"): its
                              // locals take c2's free symbol records after FaceNormal, so Normalize's inv_mag gets a
                              // new record (LS3DF's operand order in the face normal's Normalize)
static inline void FaceNormalPad(){
   int pad0 = 0;
   int pad1 = 0;
   int pad2 = 0;
   int pad3 = 0;
}

                              //size of a box (name is ours; the helper is a guess: it gives LS3DF's c2 numbering
                              // after it, docs/codegen.md "twelfth session")
static inline S_vector BoxDiagonal(const I3D_bbox &bb){
   return S_vector(bb.max.x - bb.min.x, bb.max.y - bb.min.y, bb.max.z - bb.min.z);
}

                              //lightmap pixel not lit yet (magenta); the empty statements are invented padding
                              // for Construct (front-end memory; layout padding of 2026-11-29, docs/layout-matching.md)
static inline bool IsEmptyPixel(const unsigned char *p){
   return (p[0] == 0xff && !p[1] && p[2] == 0xff);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
   ((void)0);
}

                              //weights of the blur
static const float blur_kernel[3][3] = {
   1.0f, 2.0f, 1.0f,
   2.0f, 4.0f, 2.0f,
   1.0f, 2.0f, 1.0f,
};

                              //not 100%: UV loop address order (c2 needs more numbers in its late passes), lea
                              // order in verts.reserve; the padding after sample_step, FaceNormalPad, the weight
                              // in FloatBits/GetTime, the dead member stores and the border brackets are invented,
                              // done's split and BoxDiagonal are guesses (docs/codegen.md, "eighth session" to
                              // "twelfth session")
// LS3DF 0x10021bb0
LS3D_RESULT I3D_lit_object::Construct(I3D_scene *scene, S_vector &dir, float resolution, unsigned int flags,
   I3D_LIT_CALLBACK *cb, void *context){
   Destruct(0);
   if(!mesh){
      dbgPrintf("!! no mesh   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
      return I3DERR_INVALIDPARAMS;
   }
   m_DisableSleeping = true;
   if(cb)
      (*cb)(LS3DCB_PROGRESS, FloatBits(0.0f), LITCB_START, context);
   S_lit_level *level = &levels[active_level];
   level->resolution = resolution;
                              //the lights of the object's sector
   I3D_frame *sct = parent;
   while(sct->type != FRAME_SECTOR)
      sct = sct->parent;
   LightingSetSector((I3D_sector*)sct);
   DWORD last_time = GetTime();
   float done_faces = 0.0f;
   float total_faces = 0.0f;
   for(unsigned int i = 0; i < mesh->num_lods; i++)
      total_faces += mesh->lods[i]->NumFaces();
   float progress = 0.0f;
   unsigned int faces_left = (int)total_faces;

   for(int lod_i = 0; lod_i < mesh->num_lods; lod_i++){
      I3D_mesh_level *mlevel = mesh->lods[lod_i];
      litLod *lit_lod = level->lods[lod_i];
      if(!lit_lod){
         lit_lod = new litLod;
         if(!lit_lod){
                              //bug of the original: m_DisableSleeping stays set (docs/original-bugs.md)
            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
      }
      if(level->mode & LITM_LIGHTMAP){
         C_list<RECTANGLE_INFO> rects;
                              //lightmap rectangle of each face, per face group
         C_list<NEW_FACE_STRUCT> fg_faces[LIT_MAX_FGROUPS];
         C_list<FACE_STRUCT> faces;
         C_list<VERTEX_STRUCT> verts;
         C_list<unsigned short> group_verts;    //vertices of the face group, indices into verts
         C_list<NEW_VERTEX_STRUCT> lit_verts;
         FACE_STRUCT face;
                              //the vertices in world space
         S_matrix m = GetGeoMatrix();
         verts.reserve(mlevel->num_vertices);
         const I3D_vertex_mesh *mverts = mlevel->LockVertices(1);
         {
            VERTEX_STRUCT vs;
            for(unsigned int i = 0; i < mlevel->num_vertices; i++){
               vs.lm_pos = S_vector2(0.0f, 0.0f);
               vs.marked = false;
               vs.pos = mverts[i].pos * m;
               vs.index = (unsigned short)i;
               vs.normal = mverts[i].normal.RotateByMatrix(m);
               vs.normal.Normalize();
               verts.push_back(vs);
            }
         }
         mlevel->UnlockVertices();
                              //the faces with their normals
         faces.reserve(mlevel->NumFaces());
         I3D_face_group *fg = mlevel->fgroups;
         for(unsigned int fg_i = 0; fg_i < mlevel->num_fgroups; fg_i++, fg = fg->GetNextFGroup()){
            if(fg->GetMaterial() && (fg->GetMaterial()->GetMatFlags() & MATF_2SIDED)){
               dbgPrintf("I3D_lit_object::Construct() - WARNING!! Obj:%s has TWO_SIDED material. LightMap can not be "
                  "correct !!", GetName());
            }
            for(unsigned int j = 0; j < fg->GetNumFaces(); j++){
               face.is_free = true;
               face.fgroup = fg;
               face.fgroup_index = (unsigned short)fg_i;
               face.face_index = (unsigned short)j;
               face.face = fg->GetFaces()[j];
               S_vector v0 = verts[face.face.vertex[0]].pos;
               S_vector v1 = verts[face.face.vertex[1]].pos;
               S_vector v2 = verts[face.face.vertex[2]].pos;
               FaceNormal(face.normal, v0, v1, v2);
               if(LM_DEBUG_LINES)
                  FaceNormalPad();
               face.normal.Normalize();
               if(face.normal.Square() < 1e-16f){
                  dbgPrintf("I3D_lit_object::Construct() - Obj:%s => ZERO normal detected !", GetName());
                  face.normal = S_vector(0.0f, 0.0f, 1.0f);
               }
               faces.push_back(face);
            }
         }
                              //faces of the current group: neighbors with about the same normal, they share one
                              // lightmap rectangle
         C_list<unsigned short> group;
         group.reserve(faces.size());
         while(true){
            S_vector group_normal;
            if(flags & LITCF_ONE_RECT){
               group.reset();
               if(faces_left <= 0)
                  break;
               group_normal = dir;
               for(int i = 0; i < faces.size(); i++){
                  group.push_back((unsigned short)i);
                  faces[i].is_free = false;
                  if(cb)
                     (*cb)(LS3DCB_PROGRESS, MAKELONG(--faces_left, 1), LITCB_GROUP, context);
               }
            }else{
               group.reset();
               for(int i = 0; i < faces.size(); i++){
                  if(!faces[i].is_free)
                     continue;
                  if(!group.size()){
                     group.push_back((unsigned short)i);
                     group_normal = faces[i].normal;
                     faces[i].is_free = false;
                     if(cb)
                        (*cb)(LS3DCB_PROGRESS, MAKELONG(--faces_left, 1), LITCB_GROUP, context);
                     continue;
                  }
                  for(int k = 0; k < group.size(); k++){
                     FACE_STRUCT group_face = faces[group[k]];
                              //vertices at the same position
                     unsigned char num_shared = 0;
                     for(int a = 0; a < 3; a++){
                        for(int b = 0; b < 3; b++){
                           float d = (verts[group_face.face.vertex[a]].pos - verts[faces[i].face.vertex[b]].pos).Square();
                           if(d <= .000001)
                              num_shared++;
                        }
                     }
                     if(num_shared > 1 && faces[group[0]].normal.AngleTo(faces[i].normal) <=
                        level->max_angle * PI * (1.0 / 180.0)){

                        group.push_back((unsigned short)i);
                        group_normal += faces[i].normal;
                        if(cb){
                           (*cb)(LS3DCB_PROGRESS, MAKELONG(--faces_left, group.size()), LITCB_GROUP,
                              context);
                        }
                        faces[i].is_free = false;
                              //look at the free faces again
                        i = 0;
                        break;
                     }
                  }
               }
            }
            if(!group.size())
               break;
            group_normal.Normalize();
                              //the vertices of the group
            group_verts.reset();
            group_verts.reserve(group.size() * 3);
            const I3D_triface *f;
            for(int k = group.size(); k--; ){
               f = &faces[group[k]].face;
               for(int a = 0; a < 3; a++){
                  if(!group_verts.exist(f->vertex[a]))
                     group_verts.push_back(f->vertex[a]);
               }
            }
                              //rectangle on the group's plane with the smallest area: one side along a line
                              // between two of the projected vertices
            float best_area = 1e16f;
            S_plane lm_plane;
            lm_plane.normal = group_normal;
            lm_plane.d = -verts[group_verts[0]].pos.Dot(lm_plane.normal);
            S_matrix plane_m;
            plane_m.Identity();
            (S_vector&)plane_m.m[2] = -lm_plane.normal;
            S_matrix best_m;
            I3D_bbox best_box;
            for(int j = group_verts.size(); j--; ){
               if(cb){
                  int done = group_verts.size();
                  done -= j;
                  (*cb)(LS3DCB_PROGRESS, MAKELONG(group_verts.size(), done), LITCB_PLANE, context);
               }
               const S_vector &pos_j = verts[group_verts[j]].pos;
               S_vector proj_j = pos_j - lm_plane.normal * pos_j.DistanceToPlane(lm_plane);
               for(int k = j; k--; ){
                              //invented: box, n and area declared here and named in the dead line, so c2
                              // numbers their records before pos_k (LS3DF's operand order in pos_k's
                              // DistanceToPlane; todo, docs/codegen.md "fourteenth session")
                  I3D_bbox box;
                  int n;
                  float area;
                  if(LM_DEBUG_LINES){
                     n = 0;
                     area = 0.0f;
                     box.max = box.min;
                  }
                  const S_vector &pos_k = verts[group_verts[k]].pos;
                  S_vector proj_k = pos_k - lm_plane.normal * pos_k.DistanceToPlane(lm_plane);
                  S_vector edge = proj_k - proj_j;
                  if(IsMrgZeroLess(edge.Square()))
                     continue;
                  plane_m(0) = edge;
                  plane_m(0).Normalize();
                  plane_m(1) = plane_m(0).Cross((S_vector&)plane_m.m[2]);
                  S_matrix inv_m = ~plane_m;
                  n = group_verts.size() - 1;
                  box.min = box.max = verts[group_verts[n]].pos * inv_m;
                  while(n--){
                     const S_vector &pos_n = verts[group_verts[n]].pos;
                     S_vector p = pos_n * inv_m;
                     AbsorbVertex(box, p);
                  }
                  area = (box.max.x - box.min.x) * (box.max.y - box.min.y);
                  if(best_area > area){
                     best_area = area;
                     best_box = box;
                     best_m = plane_m;
                  }
               }
            }
                              //size of the lightmap by the density; smaller for the higher LODs
            S_matrix lm_m = best_m;
            S_vector bbox_diag = BoxDiagonal(best_box);
            float size_x = (bbox_diag.x * level->resolution + 1.0f) / (lod_i + 1);
            float lm_size_x = max(LM_MIN_SIZE, min(LM_MAX_SIZE, (int)size_x));
            float size_y = (bbox_diag.y * level->resolution + 1.0f) / (lod_i + 1);
            float lm_size_y = max(LM_MIN_SIZE, min(LM_MAX_SIZE, (int)size_y));
                              //border of half a pixel; the outer brackets of border and border_x and the
                              // min.y form are invented: VC6's scheduling at memset(&ri) below (docs/codegen.md,
                              // "twelfth session")
            float border = (((lod_i + 1) * .5f) / level->resolution);
            float border_x = ((size_x / lm_size_x + 1.0f) * border);
            float border_y = (size_y / lm_size_y + 1.0f) * border;
            best_box.min.x -= border_x;
            best_box.min.y = (best_box.min.y - border_y);
            best_box.max.x += border_x;
            best_box.max.y += border_y;
                              //lm_m: world space -> 0 .. 1 in the rectangle
            S_vector origin = best_box.min.RotateByMatrix(lm_m);
            bbox_diag = best_box.max - best_box.min;
            S_matrix scale_m;
            scale_m.Identity();
            scale_m.m[0][0] = bbox_diag.x;
            scale_m.m[1][1] = bbox_diag.y;
            lm_m = scale_m.RotateByMatrix(lm_m);
            (S_vector&)lm_m.m[3] = origin;
            lm_m.Inverse(S_matrix(lm_m));
            RECTANGLE_INFO ri;
            memset(&ri, 0, sizeof(ri));
            int rect_size_x = (int)((bbox_diag.x * level->resolution + 1.0f) / (lod_i + 1));
            ri.lm_size_x = max(LM_MIN_SIZE, min(LM_MAX_SIZE, rect_size_x));
            int rect_size_y = (int)((bbox_diag.y * level->resolution + 1.0f) / (lod_i + 1));
            ri.lm_size_y = max(LM_MIN_SIZE, min(LM_MAX_SIZE, rect_size_y));
                              //UVs of the group's vertices in the rectangle
            for(k = 0; k < group.size(); k++){
               for(int a = 3; a--; ){
                  f = &faces[group[k]].face;
                  if(verts[f->vertex[a]].marked)
                     continue;
                  S_vector p = verts[f->vertex[a]].pos * lm_m;
                  verts[f->vertex[a]].lm_uv.x = p.x;
                  verts[f->vertex[a]].lm_uv.y = p.y;
                  verts[f->vertex[a]].marked = true;
               }
            }
                              //positions of all vertices in pixels
            for(int i = 0; i < verts.size(); i++){
               S_vector p = verts[i].pos * lm_m;
               verts[i].lm_pos.x = p.x * (float)(ri.lm_size_x - 1);
               verts[i].lm_pos.y = p.y * (float)(ri.lm_size_y - 1);
            }
            ri.size_x = ri.lm_size_x;
            ri.size_y = ri.lm_size_y;
            int lm_h = ri.lm_size_y;
            int lm_w = ri.lm_size_x;
            int num_pixels = ri.lm_size_x * ri.lm_size_y;
            unsigned char *pixels = new unsigned char[num_pixels * 3];
            ri.data = pixels;
            memset(pixels, 0xff, num_pixels * 3);
                              //sample points of a pixel: num_samples x num_samples
            float num_samples = (float)renderState[RS_LM_AA_RATIO];
            float sample_start = .5 * (1.0 / num_samples) - .5;
            float sample_step = 1.0 / num_samples;
                              //invented: a local flag instead of LM_DEBUG_LINES; c2 removes its code only
                              // after its first optimizer pass, which makes value-number entries there (the
                              // loop temporaries' numbers: LS3DF's lea order in verts.reserve; todo,
                              // docs/codegen.md "thirteenth session", "fourteenth session")
            bool lm_debug = false;
            if(lm_debug){
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
            }
            if(LM_DEBUG_LINES){
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
               strcpy(lm_pad_dst, lm_pad_src);
            }
            ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
            ((void)0); ((void)0); ((void)0); ((void)0);
            if(cb)
               (*cb)(LS3DCB_PROGRESS, FloatBits(progress), LITCB_PROGRESS, context);
            float face_percent = 100.0f / total_faces;
            float group_percent = group.size() * face_percent;

            if(flags & LITCF_TEST_PATTERN){
                              //test pattern: red, green and blue border, checker board inside; the first three
                              // pixels empty
               int is_odd_row = false;
               for(int y = 0; y < lm_h; y++){
                  for(int x = 0; x < lm_w; x++){
                     unsigned char r, g, b;
                     if(!x || x == lm_w - 1 || !y || y == lm_h - 1){
                        r = 0xff;
                        g = 0;
                        b = 0;
                     }else
                     if(x == 1 || x == lm_w - 2 || y == 1 || y == lm_h - 2){
                        r = 0;
                        g = 0xff;
                        b = 0;
                     }else
                     if(x == 2 || x == lm_w - 3 || y == 2 || y == lm_h - 3){
                        r = 0;
                        g = 0;
                        b = 0xff;
                     }else
                        r = g = b = ((x + is_odd_row) % 2) ? 0 : 0xff;
                     unsigned char *pixel = &pixels[(y * lm_w + x) * 3];
                     pixel[0] = r;
                     pixel[1] = g;
                     pixel[2] = b;
                  }
                  is_odd_row = !is_odd_row;
               }
               pixels[0] = 0xff;
               pixels[1] = 0;
               pixels[2] = 0xff;
               pixels[3] = 0xff;
               pixels[4] = 0;
               pixels[5] = 0xff;
               pixels[6] = 0xff;
               pixels[7] = 0;
               pixels[8] = 0xff;
            }else{
               S_vector2 point(0.0f, 0.0f);
               for(int y = 0; y < lm_h; y++){
                  int row_start = y * lm_w;
                  for(int x = 0; x < lm_w; x++){
                     S_vector sum(0.0f, 0.0f, 0.0f);
                     int num_lit = 0;
                     for(int sy = 0; sy < num_samples; sy++){
                        for(int sx = 0; sx < num_samples; sx++){
                           point.x = sample_step * sx + sample_start + x;
                           point.y = sample_step * sy + sample_start + y;
                              //invented: names t here for c2's symbol numbers (LS3DF's operand order of
                              // normal_c.y * t; todo, docs/codegen.md "thirteenth session")
                           float s, t;
                           if(lm_debug)
                              t = 0.0f;
                              //face of the group with the point in it, or the nearest one (nearest edge)
                           int in_face_i = -1, out_face_i = -1, out_edge_i = 0;
                           float out_face_dist = 1e16f;
                           for(int k = group.size(); k--; ){
                              const I3D_triface &f = faces[group[k]].face;
                              const S_vector2 *uv[3] = {
                                 &verts[f.vertex[0]].lm_pos, &verts[f.vertex[1]].lm_pos, &verts[f.vertex[2]].lm_pos
                              };
                              bool in_face = true;
                              int out_edge_i1 = -1;
                              float out_face_dist1 = 1e16f, out_face_dist_sum = 0.0f;
                              int vi0 = 0;
                              for(int e = 3; e--; ){
                                 int vi1 = vi0;
                                 vi0 = e;
                                 const S_vector2 &p = *uv[vi0];
                                 S_vector2 dir = *uv[vi1] - p;
                                 float d = point.DistanceToLine(p, dir);
                                 if(d < .001f){
                                    in_face = false;
                                    if(d > -2.1f){
                                       d = -d;
                                       if(out_face_dist1 > d){
                                          out_face_dist1 = d;
                                          out_edge_i1 = e;
                                          out_face_dist_sum += d;
                                       }
                                    }else{
                              //too far, can't be in this face
                                       out_edge_i1 = -1;
                                       break;
                                    }
                                 }
                              }
                              if(in_face){
                                 in_face_i = k;
                                 break;
                              }else
                              if(out_edge_i1 != -1 && out_face_dist > out_face_dist_sum){
                                 out_face_dist = out_face_dist_sum;
                                 out_edge_i = out_edge_i1;
                                 out_face_i = k;
                              }
                           }
                           int face_i = in_face_i != -1 ? in_face_i : out_face_i;
                           if(face_i == -1)
                              continue;
                              //the point in the face: from vertex 0 through the point to the opposite edge
                              // (s: position of the edge point on the first line, t: on the edge); if that
                              // fails, the same from the other vertices
                           I3D_triface tri = faces[group[face_i]].face;
                           I3D_material *mat = faces[group[face_i]].fgroup->GetMaterial();
                           const S_vector2 *v[3] = {
                              &verts[tri.vertex[0]].lm_pos, &verts[tri.vertex[1]].lm_pos, &verts[tri.vertex[2]].lm_pos
                           };
                           S_vector2 edge_dir = *v[2] - *v[1];
                              //invented: names group_normal.x here for c2's symbol numbers (LS3DF's square
                              // order in group_normal.Normalize(); todo)
                           if(lm_debug)
                              group_normal.x = 0.0f;
                           S_vector2 p_dir = point - *v[0];
                           if(!LineLineIntersect(S_vector(v[0]->x, v[0]->y, 0.0f), S_vector(p_dir.x, p_dir.y, 0.0f), S_vector(v[1]->x, v[1]->y, 0.0f),
                              S_vector(edge_dir.x, edge_dir.y, 0.0f), s, t) || fabs(s) < MRG_ZERO){

                              std::swap(v[0], v[1]); std::swap(v[0], v[2]);
                              { unsigned short tmp = tri.vertex[0]; tri.vertex[0] = tri.vertex[1]; tri.vertex[1] = tmp; }
                              { unsigned short tmp = tri.vertex[0]; tri.vertex[0] = tri.vertex[2]; tri.vertex[2] = tmp; }
                              edge_dir = *v[2] - *v[1];
                              p_dir = point - *v[0];
                              if(!LineLineIntersect(S_vector(v[0]->x, v[0]->y, 0.0f), S_vector(p_dir.x, p_dir.y, 0.0f), S_vector(v[1]->x, v[1]->y, 0.0f),
                                 S_vector(edge_dir.x, edge_dir.y, 0.0f), s, t) || fabs(s) < MRG_ZERO){

                                 std::swap(v[0], v[1]); std::swap(v[0], v[2]);
                                 { unsigned short tmp = tri.vertex[0]; tri.vertex[0] = tri.vertex[1]; tri.vertex[1] = tmp; }
                                 { unsigned short tmp = tri.vertex[0]; tri.vertex[0] = tri.vertex[2]; tri.vertex[2] = tmp; }
                                 edge_dir = *v[2] - *v[1];
                                 p_dir = point - *v[0];
                                 if(!LineLineIntersect(S_vector(v[0]->x, v[0]->y, 0.0f), S_vector(p_dir.x, p_dir.y, 0.0f), S_vector(v[1]->x, v[1]->y, 0.0f),
                                    S_vector(edge_dir.x, edge_dir.y, 0.0f), s, t) || IsAbsMrgZero(s)){
                                    if(lm_debug){
                                       AddDebugLine(DBG_ELEMENT(mverts[tri.vertex[0]].pos * m, mverts[tri.vertex[1]].pos * m,
                                          S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, .5f, 0.0f), S_vector(0.0f, 1.0f, 0.0f),
                                          S_vector(1.0f, 1.0f, 1.0f), NULL));
                                       AddDebugLine(DBG_ELEMENT(mverts[tri.vertex[1]].pos * m, mverts[tri.vertex[2]].pos,
                                          S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, .5f, 0.0f), S_vector(0.0f, 1.0f, 0.0f),
                                          S_vector(1.0f, 1.0f, 1.0f), NULL));
                                    }
                                    continue;
                                 }
                              }
                           }
                              //position and normal at the point
                           S_vector pos_a = mverts[tri.vertex[0]].pos, pos_b = mverts[tri.vertex[1]].pos, pos_c = mverts[tri.vertex[2]].pos;
                           S_vector edge_pos = pos_b + (pos_c - pos_b) * t;
                           S_vector pos = (edge_pos - pos_a) / s + pos_a;
                           pos *= m;
                           S_vector normal_a = mverts[tri.vertex[0]].normal, normal_b = mverts[tri.vertex[1]].normal,
                              normal_c = mverts[tri.vertex[2]].normal;
                              //invented: names normal_c.z for c2's symbol numbers (todo)
                           if(lm_debug)
                              normal_c.z = 0.0f;
                           S_vector edge_normal = normal_b * (1.0f - t) + normal_c * t;
                           s = 1.0f / s;
                           S_vector normal = normal_a * (1.0f - s) + edge_normal * s;
                           normal = normal.RotateByMatrix(m);
                           normal.Normalize();
                           if(lm_debug)
                              AddDebugLine(DBG_ELEMENT(pos, pos + normal,
                                 S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, .5f, 0.0f), S_vector(0.0f, 1.0f, 0.0f),
                                 S_vector(1.0f, 1.0f, 1.0f), NULL));
                           S_vector sample_pos;
                              //invented: names the face normal's z here for c2's symbol numbers (LS3DF's
                              // operand orders in the face normal's Normalize; todo)
                           if(lm_debug)
                              face.normal.z = 0.0f;
                           if(in_face_i == -1){
                              //outside of all faces: move the point onto the nearest edge of the nearest face,
                              // a bit into the face
                              I3D_triface near_tri = faces[group[out_face_i]].face;
                              unsigned short vi0 = near_tri.vertex[out_edge_i];
                              unsigned short vi1 = near_tri.vertex[(out_edge_i + 1) % 3];
                              S_vector edge_pos0 = mverts[vi0].pos, edge_pos1 = mverts[vi1].pos;
                              S_vector2 edge_uv0 = verts[vi0].lm_pos, edge_uv1 = verts[vi1].lm_pos;
                              S_vector2 edge_dir = edge_uv1 - edge_uv0;
                              float f = edge_dir.Dot(edge_dir);
                              if(f > MRG_ZERO){
                                 float u = edge_dir.Dot(point - edge_uv0) / f;
                                 u = Max(LM_EDGE_OFFSET * 2.0f, Min(1.0f - LM_EDGE_OFFSET * 2.0f, u));
                                 sample_pos = edge_pos0 + (edge_pos1 - edge_pos0) * u;
                                 sample_pos *= m;
                                 {
                              //Insanity3D's GetLumelOrigin form
                                    const S_vector *v0 = &mverts[near_tri.vertex[0]].pos;
                                    const S_vector *v1 = &mverts[near_tri.vertex[1]].pos;
                                    const S_vector *v2 = &mverts[near_tri.vertex[2]].pos;
                                    S_vector face_normal;
                                    face_normal.GetNormal(*v0, *v1, *v2);
                                    S_vector edge_normal;
                                    edge_normal.GetNormal(edge_pos0, edge_pos1, edge_pos0 - face_normal);
                                    edge_normal = edge_normal.RotateByMatrix(m);
                                    float len = edge_normal.Magnitude();
                                    if(len > MRG_ZERO)
                                       sample_pos += edge_normal * LM_EDGE_OFFSET / len;
                                 }
                                 if(lm_debug)
                                    AddDebugLine(DBG_ELEMENT(sample_pos, sample_pos + sample_pos,
                                       S_vector(0.0f, 0.0f, 0.0f), S_vector(0.0f, .5f, 0.0f), S_vector(0.0f, 1.0f, 0.0f),
                                       S_vector(1.0f, 1.0f, 1.0f), NULL));
                              }else
                                 sample_pos = pos;
                           }else
                              sample_pos = pos;
                           bool shadowed = false;
                           S_vector color;
                           VertexLightingProcess(color, sample_pos, normal, mat, scene, flags, &shadowed, this,
                              lod_i);
                           if(!shadowed){
                              num_lit++;
                              sum += color;
                           }
                        }
                     }
                     unsigned char r, g, b;
                     if(!num_lit){
                              //empty: filled from the neighbors later
                        r = 0xff;
                        g = 0;
                        b = 0xff;
                     }else{
                        float n = (float)num_lit;
                        r = (unsigned char)FloatToInt(sum.x * 127.5 / n);
                        g = (unsigned char)FloatToInt(sum.y * 127.5 / n);
                        b = (unsigned char)FloatToInt(sum.z * 127.5 / n);
                     }
                     pixels[(row_start + x) * 3] = r;
                     pixels[(row_start + x) * 3 + 1] = g;
                     pixels[(row_start + x) * 3 + 2] = b;
                     if(cb){
                        DWORD time = GetTime();
                        if((int)(time - last_time) >= 250){
                           progress = ((float)row_start / num_pixels * group_percent + face_percent * done_faces) *
                              .01;
                           (*cb)(LS3DCB_PROGRESS, FloatBits(progress), LITCB_PROGRESS, context);
                           last_time = time;
                        }
                     }
                  }
               }
                              //fill the empty pixels from their neighbors (one pixel wider each pass)
               unsigned short border_size_x = ri.lm_size_x + 2;
               unsigned short border_size_y = ri.lm_size_y + 2;
               unsigned char *bordered = new unsigned char[border_size_x * border_size_y * 3];
               if(!bordered){
                              //bug of the original: m_DisableSleeping stays set and pixels is not freed
                              // (docs/original-bugs.md)
                  delete lit_lod;
                  delete[] bordered;
                  dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               if(cb)
                  (*cb)(LS3DCB_PROGRESS, 0, LITCB_FILL, context);
               unsigned int num_empty;
               do{
                  num_empty = 0;
                              //copy with a border of empty pixels
                  {
                     for(int y = 0; y < border_size_y; y++){
                        for(int x = 0; x < border_size_x; x++){
                           unsigned char r, g, b;
                           if(!x || x == lm_w + 1 || !y || y == lm_h + 1){
                              r = 0xff;
                              g = 0;
                              b = 0xff;
                           }else{
                              r = pixels[((y - 1) * lm_w + x - 1) * 3];
                              g = pixels[((y - 1) * lm_w + x - 1) * 3 + 1];
                              b = pixels[((y - 1) * lm_w + x - 1) * 3 + 2];
                           }
                           unsigned char *d = &bordered[(y * border_size_x + x) * 3];
                           d[0] = r;
                           d[1] = g;
                           d[2] = b;
                        }
                  }
                  }
                  for(y = 1; y < border_size_y - 1; y++){
                     for(int x = 1; x < border_size_x - 1; x++){
                        if(!IsEmptyPixel(&bordered[(y * border_size_x + x) * 3]))
                           continue;
                        num_empty++;
                        S_vector col(0.0f, 0.0f, 0.0f);
                        float num = 0.0f;
                        for(int dy = -1; dy < 2; dy++){
                           for(int dx = -1; dx < 2; dx++){
                              if(!dy && !dx)
                                 continue;
                              const unsigned char *p = &bordered[((y + dy) * border_size_x + x + dx) * 3];
                              unsigned char pr = p[0], pg = p[1], pb = p[2];
                              if(pr == 0xff && !pg && pb == 0xff)
                                 continue;
                              col.x += pr;
                              col.y += pg;
                              col.z += pb;
                              num += 1.0f;
                           }
                        }
                        if(num != 0.0f){
                           col /= num;
                           pixels[((y - 1) * lm_w + x - 1) * 3] = (unsigned char)col.x;
                           pixels[((y - 1) * lm_w + x - 1) * 3 + 1] = (unsigned char)col.y;
                           pixels[((y - 1) * lm_w + x - 1) * 3 + 2] = (unsigned char)col.z;
                        }
                     }
                  }
               }while(num_empty > 0 && num_empty != (unsigned int)num_pixels);
                              //all pixels of one color: a 3 x 3 rectangle with the color in 'data'
               bool is_one_color = true;
               unsigned char color_r = pixels[0], color_g = pixels[1], color_b = pixels[2];
               const unsigned char *p = pixels;
               for(y = 0; y < lm_h; y++){
                  for(int x = 0; x < lm_w; x++){
                     if(color_r != p[0] || color_g != p[1] || color_b != p[2]){
                        is_one_color = false;
                        y = lm_h;
                        break;
                     }
                     p += 3;
                  }
               }
               if(is_one_color){
                  ri.size_x = ri.lm_size_x = LM_COLOR_RECT_SIZE;
                  ri.size_y = ri.lm_size_y = LM_COLOR_RECT_SIZE;
                  ri.area = LM_COLOR_RECT_SIZE * LM_COLOR_RECT_SIZE;
                  delete[] pixels;
                  delete[] bordered;
                  ri.data = !(color_r == 0xff && !color_g && color_b == 0xff) ?
                     (unsigned char*)((((0xffffff00 | color_r) << 8) | color_g) << 8 | color_b) :
                     (unsigned char*)0xff000000;
               }else{
                  if(flags & LITCF_BLUR){
                     if(cb)
                        (*cb)(LS3DCB_PROGRESS, 0, LITCB_BLUR, context);
                              //copy with a border of empty pixels; this one uses the function's y (LS3DF: one
                              // stack slot with the pixel loop's y), the first copy has its own
                     for(y = 0; y < border_size_y; y++){
                        for(int x = 0; x < border_size_x; x++){
                           unsigned char r, g, b;
                           if(!x || x == lm_w + 1 || !y || y == lm_h + 1){
                              r = 0xff;
                              g = 0;
                              b = 0xff;
                           }else{
                              r = pixels[((y - 1) * lm_w + x - 1) * 3];
                              g = pixels[((y - 1) * lm_w + x - 1) * 3 + 1];
                              b = pixels[((y - 1) * lm_w + x - 1) * 3 + 2];
                           }
                           unsigned char *d = &bordered[(y * border_size_x + x) * 3];
                           d[0] = r;
                           d[1] = g;
                           d[2] = b;
                        }
                     }
                     for(int y = 0; y < lm_h; y++){
                        for(int x = 0; x < lm_w; x++){
                           S_vector col(0.0f, 0.0f, 0.0f);
                           unsigned short weight = 0;
                           for(int dy = -1; dy < 2; dy++){
                              for(int dx = -1; dx < 2; dx++){
                                 const unsigned char *p = &bordered[((y + 1 + dy) * border_size_x + x + 1 + dx) * 3];
                                 unsigned char pr = *p++, pg = *p++, pb = *p++;
                                 if(pr == 0xff && !pg && pb == 0xff)
                                    continue;
                                 float k = blur_kernel[dy + 1][dx + 1];
                                 col.x += pr * k;
                                 col.y += pg * k;
                                 col.z += pb * k;
                                 weight += k;
                              }
                           }
                           col /= weight;
                           pixels[(y * lm_w + x) * 3] = min(255, (unsigned char)col.x);
                           pixels[(y * lm_w + x) * 3 + 1] = min(255, (unsigned char)col.y);
                           pixels[(y * lm_w + x) * 3 + 2] = min(255, (unsigned char)col.z);
                        }
                     }
                  }
                  delete[] bordered;
               }
            }
            rects.push_back(ri);
                              //remember the rectangle of the group's faces and add their lit vertices
            for(int gf = 0; gf < group.size(); gf++){
               NEW_FACE_STRUCT face_rect;
               face_rect.face = faces[group[gf]].face_index;
               face_rect.rect = (unsigned short)(rects.size() - 1);
               fg_faces[faces[group[gf]].fgroup_index].push_back(face_rect);
               for(int a = 0; a < 3; a++){
                  if(!verts[faces[group[gf]].face.vertex[a]].marked)
                     continue;
                  NEW_VERTEX_STRUCT lit_vert;
                  lit_vert.vertex = verts[faces[group[gf]].face.vertex[a]].index;
                  lit_vert.lm_uv = verts[faces[group[gf]].face.vertex[a]].lm_uv;
                  lit_vert.rect = (unsigned short)(rects.size() - 1);
                  lit_verts.push_back(lit_vert);
                  verts[faces[group[gf]].face.vertex[a]].marked = false;
               }
            }
            done_faces += group.size();
         }
                              //the lit vertices: a mesh vertex's first one at the vertex's index, the others at
                              // free places from the end
         lit_lod->lit_uvs = new S_vector2[lit_verts.size()];
         if(!lit_lod->lit_uvs){
            delete lit_lod;
            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            m_DisableSleeping = false;
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         lit_lod->num_lverts = lit_verts.size();
         lit_lod->lverts = new S_lit_vertex[lit_verts.size()];
         if(!lit_lod->lverts){
            delete lit_lod;
                              //bug of the original: m_DisableSleeping stays set (docs/original-bugs.md)
            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         for(int i = 0; i < lit_lod->num_lverts; i++)
            lit_lod->lit_uvs[i].x = -1.0f;
         int free_i = lit_lod->num_lverts - 1;
         for(i = 0; i < lit_lod->num_lverts; i++){
            unsigned short vertex = lit_verts[i].vertex;
            if(lit_lod->lit_uvs[vertex].x == -1.0){
               lit_lod->lit_uvs[vertex].x = lit_verts[i].lm_uv.x;
               lit_lod->lit_uvs[vertex].y = lit_verts[i].lm_uv.y;
               lit_lod->lverts[vertex].vertex = vertex;
               lit_lod->lverts[vertex].rect = lit_verts[i].rect;
            }else{
               while(lit_lod->lit_uvs[free_i].x != -1.0 && free_i >= 0)
                  free_i--;
               lit_lod->lit_uvs[free_i].x = lit_verts[i].lm_uv.x;
               lit_lod->lit_uvs[free_i].y = lit_verts[i].lm_uv.y;
               lit_lod->lverts[free_i].vertex = vertex;
               lit_lod->lverts[free_i].rect = lit_verts[i].rect;
               free_i--;
            }
         }
                              //the rectangles
         RECTANGLE_INFO *rect_infos = new RECTANGLE_INFO[rects.size()];
         if(!rect_infos){
            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            delete lit_lod;
            m_DisableSleeping = false;
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         memset(rect_infos, 0, rects.size() * sizeof(RECTANGLE_INFO));
         lit_lod->rect_infos = rect_infos;
         lit_lod->num_rect_infos = rects.size();
         RECTANGLE_INFO *ri = rect_infos;
         for(i = 0; i < rects.size(); ri++, i++){
            ri->data = rects[i].data;
            ri->size_x = rects[i].size_x;
            ri->size_y = rects[i].size_y;
            ri->lm_size_x = rects[i].lm_size_x;
            ri->lm_size_y = rects[i].lm_size_y;
            ri->area = ri->lm_size_x * ri->lm_size_y;
         }
                              //rectangle of each face, per face group
         if(!lit_lod->SetNumFGI(mlevel->num_fgroups)){
            dbgPrintf("!! out of memory  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            delete lit_lod;
            m_DisableSleeping = false;
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         fg = mlevel->fgroups;
         for(fg_i = 0; fg_i < mlevel->num_fgroups; fg_i++, fg = fg->GetNextFGroup()){
            unsigned short *face_rects = new unsigned short[fg->GetNumFaces()];
            if(!face_rects){
               dbgPrintf("!! out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
               delete lit_lod;
               m_DisableSleeping = false;
               ReportError(I3DERR_OUTOFMEM, 3);
               return I3DERR_OUTOFMEM;
            }
            for(unsigned int j = 0; j < fg->GetNumFaces(); j++)
               face_rects[fg_faces[fg_i][j].face] = fg_faces[fg_i][j].rect;
            lit_lod->AddFGindex(face_rects, fg_i);
         }
         if(!lit_lod->postProcess(mesh->lods[lod_i], false)){
            delete lit_lod;
            dbgPrintf("!! GENERIC  I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
            m_DisableSleeping = false;
            return I3DERR_GENERIC;
         }
      }else{
                              //vertex colors
         lit_lod->num_lverts = mlevel->num_vertices;
         lit_lod->colors = new unsigned int[lit_lod->num_lverts];
         if(!lit_lod->colors){
            dbgPrintf("!! out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, I3D_frame::GetName());
            delete lit_lod;
            m_DisableSleeping = false;
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         C_list<VERTEX_STRUCT> verts;
         S_matrix m = GetGeoMatrix();
         const I3D_vertex_mesh *mv = mlevel->LockVertices(1);
         for(unsigned int i = 0; i < mlevel->num_vertices; i++){
            VERTEX_STRUCT vs;
            vs.pos = mv[i].pos * m;
            vs.marked = false;
            vs.index = (unsigned short)i;
            vs.normal = mv[i].normal.RotateByMatrix(m);
            vs.normal.Normalize();
            verts.push_back(vs);
         }
         mlevel->UnlockVertices();
         int num_done = 0;
         I3D_face_group *fg = mlevel->fgroups;
         for(unsigned int fg_i = 0; fg_i < mlevel->num_fgroups; fg_i++){
            unsigned int alpha = 0xff000000;
            if(fg->GetMaterial())
               alpha = FloatToInt(fg->GetMaterial()->GetAlpha() * 255.0f) << 24;
            for(unsigned int j = 0; j < fg->GetNumFaces(); j++){
               num_done++;
               for(int k = 3; k--; ){
                  const unsigned short &vi = fg->GetFaces()[j].vertex[k];
                  if(!verts[vi].marked){
                     S_vector color;
                     VertexLightingProcess(color, verts[vi].pos, verts[vi].normal, fg->GetMaterial(), scene, flags,
                        NULL, this, lod_i);
                     lit_lod->colors[vi] = ((FloatToInt(color.x * 127.5) << 8 | FloatToInt(color.y * 127.5)) << 8) |
                        alpha | FloatToInt(color.z * 127.5);
                     verts[vi].marked = true;
                  }
                  if(cb){
                     DWORD time = GetTime();
                     if((int)(time - last_time) >= 250){
                        progress = 100.0f / total_faces * num_done * .01f;
                        (*cb)(LS3DCB_PROGRESS, FloatBits(progress), LITCB_PROGRESS, context);
                        last_time = time;
                     }
                  }
               }
            }
            fg = fg->GetNextFGroup();
         }
      }
      level->lods[lod_i] = lit_lod;
   }
   level->constructed = true;
   m_DisableSleeping = false;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10026920
DWORD GetTime(){
   return timeGetTime();
}

// LS3DF 0x10026930
LS3D_RESULT I3D_lit_object::Destruct(unsigned int){

   levels[active_level].constructed = false;
   S_lit_level &level = levels[active_level];
   for(int i = 0; i < MESH_MAX_LODS; i++){
      delete level.lods[i];
      level.lods[i] = NULL;
   }
   return I3D_OK;
}

//----------------------------

                              //number of set bits in 'bits' (name ours; a helper gives LS3DF's operand order)
static unsigned char CountBits(unsigned char bits){

   unsigned char count = 0;
   int mask = 1;
   for(int i = 0; i < 8; i++){
      if(bits & mask)
         count++;
      mask <<= 1;
   }
   return count;
}

//----------------------------

                              //counts of one LOD in the file (name is a guess)
struct S_lit_lod_header{
   unsigned short num_rects;
   unsigned short num_fgroups;
};

// LS3DF 0x10026980
LS3D_RESULT I3D_lit_object::Load(int handle){

   Destruct(0);
   if(!mesh){
      dbgPrintf("!! no mesh   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
      return I3DERR_INVALIDPARAMS;
   }
                              //one bit for each level in the file
   unsigned char level_bits;
   dtaRead(handle, &level_bits, 1);
   if(level_bits){
                              //now the number of levels (LS3DF keeps it in the same byte)
      level_bits = CountBits(level_bits);
      for(int level_i = 0; level_i < level_bits; level_i++){
         S_lit_level_header header;
         if(dtaRead(handle, &header, sizeof(header)) != sizeof(header)){
            dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this, GetName(),
               handle);
            return I3DERR_FILECORRUPTED;
         }
         if(header.level > LIT_NUM_LEVELS)
            header.level = 1;
         S_lit_level &level = levels[header.level - 1];
         level.mode = header.mode;
         level.resolution = header.resolution;
         level.max_angle = header.max_angle;
         if(header.version != LIT_FILE_VERSION){
            dbgPrintf("!! bad lightmap version:%d   I3D_lit_object::Load()  this:0x%x %s", header.version, this,
               GetName());
            return I3DERR_INVALIDPARAMS;
         }
         if(header.num_lods != mesh->num_lods){
            dbgPrintf("!! bad numLODs  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
            return I3DERR_INVALIDPARAMS;
         }
         for(int lod_i = 0; lod_i < header.num_lods; lod_i++){
            I3D_mesh_level *mesh_level = mesh->lods[lod_i];
            unsigned short unknown;
            if(dtaRead(handle, &unknown, 2) != 2){
               dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                  GetName(), handle);
               return I3DERR_FILECORRUPTED;
            }
            litLod *lit_lod = level.lods[lod_i];
            if(!lit_lod){
               lit_lod = new litLod;
               if(!lit_lod){
                  dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
            }
            if(header.mode & LITM_LIGHTMAP){
               S_lit_lod_header lod_header;
               if(dtaRead(handle, &lod_header, sizeof(lod_header)) != sizeof(lod_header)){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(lod_header.num_fgroups != mesh_level->num_fgroups){
                  dbgPrintf("!! bad num_face_groups:%d  mesh num_face_groups:%d  I3D_lit_object::Load()  this:0x%x %s",
                     lod_header.num_fgroups, mesh_level->num_fgroups, this, GetName());
                  delete lit_lod;
                  return I3DERR_INVALIDPARAMS;
               }
                              //lightmap rectangles; a 3 x 3 one is a color
               RECTANGLE_INFO *rect = new RECTANGLE_INFO[lod_header.num_rects];
               if(!rect){
                  dbgPrintf("!! out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               memset(rect, 0, lod_header.num_rects * sizeof(RECTANGLE_INFO));
               lit_lod->rect_infos = rect;
               lit_lod->num_rect_infos = lod_header.num_rects;
               for(int rect_i = 0; rect_i < lod_header.num_rects; rect++, rect_i++){
                  bool is_color;
                  if(dtaRead(handle, &is_color, 1) != 1){
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  if(is_color){
                     rect->size_x = rect->lm_size_x = LM_COLOR_RECT_SIZE;
                     rect->size_y = rect->lm_size_y = LM_COLOR_RECT_SIZE;
                     rect->area = LM_COLOR_RECT_SIZE * LM_COLOR_RECT_SIZE;
                     if(dtaRead(handle, &rect->data, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                  }
                              //mipmap levels; only the first one is kept
                  unsigned int num_mips;
                  if(dtaRead(handle, &num_mips, 4) != 4){
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  for(unsigned int mip = 0; mip < num_mips; mip++){
                     int size_x, size_y;
                     if(dtaRead(handle, &size_x, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(dtaRead(handle, &size_y, 4) != 4){
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(is_color)
                        continue;
                     unsigned char *data = new unsigned char[size_x * size_y * 3];
                     if(!data){
                        delete lit_lod;
                        return I3DERR_OUTOFMEM;
                     }
                     int num_read = dtaRead(handle, data, size_x * size_y * 3);
                     if(num_read != size_x * size_y * 3){
                        delete data;
                        dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                           GetName(), handle);
                        delete lit_lod;
                        return I3DERR_FILECORRUPTED;
                     }
                     if(!mip){
                        if(size_x == LM_COLOR_RECT_SIZE && size_y == LM_COLOR_RECT_SIZE){
                              //bug of the original: 'data' is not freed (docs/original-bugs.md)
                           dbgPrintf("!! LM size 1x1   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                              GetName(), handle);
                           delete lit_lod;
                           return I3DERR_FILECORRUPTED;
                        }
                        rect->data = data;
                        rect->size_x = rect->lm_size_x = size_x;
                        rect->size_y = rect->lm_size_y = size_y;
                        rect->area = size_x * size_y;
                        continue;
                     }
                     delete data;
                  }
               }
                              //lit vertices: lightmap UVs and mesh vertex + rectangle
               int num_lverts;
               if(!dtaRead(handle, &num_lverts, 4)){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               lit_lod->num_lverts = num_lverts;
               lit_lod->lit_uvs = new S_vector2[num_lverts];
               if(!lit_lod->lit_uvs){
                  delete lit_lod;
                  return I3DERR_OUTOFMEM;
               }
               if(!dtaRead(handle, lit_lod->lit_uvs, lit_lod->num_lverts * sizeof(S_vector2))){
                  dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               lit_lod->lverts = new S_lit_vertex[num_lverts];
               if(!lit_lod->lverts){
                  delete lit_lod;
                  return I3DERR_OUTOFMEM;
               }
               if(!dtaRead(handle, lit_lod->lverts, lit_lod->num_lverts * sizeof(S_lit_vertex))){
                  dbgPrintf("!! error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
                              //faces as indices into the lit vertices
               int num_indices;
               if(!dtaRead(handle, &num_indices, 4)){
                  dbgPrintf("!! Error reading data   I3D_lit_object::load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(mesh_level->NumFaces() * 3 != num_indices){
                  dbgPrintf("!! Error detected [ ( pLevel->FaceCount * 3 ) != FaceNum ]   I3D_lit_object::load()  "
                     "this:0x%x %s  handle:0x%x", this, GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
               if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, num_indices, lit_lod->index_buffer)){
                  dbgPrintf("!! Out of memory  I3D_litobject::Load()");
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               unsigned short *indices = lit_lod->index_buffer.ibuffer->m_Lock(lit_lod->index_buffer.base_index, 0);
               if(!dtaRead(handle, indices, num_indices * 2)){
                  dbgPrintf("!! Error reading data   I3D_lit_object::read()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
                              //lightmap rectangle of each face, per face group
               if(!lit_lod->SetNumFGI(lod_header.num_fgroups)){
                  dbgPrintf("!! Out of memory  I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               I3D_face_group *fg = mesh_level->fgroups;
               for(int fg_i = 0; fg_i < lod_header.num_fgroups; fg_i++, fg = fg->next){
                  int num_faces;
                  if(dtaRead(handle, &num_faces, 4) != 4){
                     dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  if(num_faces != fg->num_faces){
                     dbgPrintf("!! Different  num_faces:%d   mesh num_faces:%d   I3D_lit_object::Load() %s", num_faces,
                        fg->num_faces, GetName());
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
                  unsigned short *face_rects = new unsigned short[num_faces];
                  if(!face_rects){
                     dbgPrintf("!! out of memory   I3D_lit_object::Load()  this:0x%x %s", this, GetName());
                     delete lit_lod;
                     ReportError(I3DERR_OUTOFMEM, 3);
                     return I3DERR_OUTOFMEM;
                  }
                  int num_read = dtaRead(handle, face_rects, num_faces * 2);
                  if(num_read != num_faces * 2){
                              //(reports "out of memory" too)
                     dbgPrintf("!! error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                        GetName(), handle);
                     delete lit_lod;
                     ReportError(I3DERR_OUTOFMEM, 3);
                     return I3DERR_FILECORRUPTED;
                  }
                  lit_lod->AddFGindex(face_rects, fg_i);
               }
               if(!lit_lod->postProcess(mesh->lods[lod_i], true)){
                  dbgPrintf("!! lightmap can't be loaded  %s", GetName());
                  delete lit_lod;
                  return I3DERR_GENERIC;
               }
            }else{
                              //vertex colors
               if(level.mode & LITM_NUM_VERTS){
                  dtaRead(handle, &lit_lod->num_lverts, 4);
                  if(lit_lod->num_lverts != mesh_level->num_vertices){
                     dbgPrintf("!! Different  num_verts:%d   mesh num_verts:%d   I3D_lit_object::Load()  %s",
                        lit_lod->num_lverts, mesh_level->num_vertices, GetName());
                     delete lit_lod;
                     return I3DERR_FILECORRUPTED;
                  }
               }else
                  lit_lod->num_lverts = mesh_level->num_vertices;
               lit_lod->colors = new unsigned int[lit_lod->num_lverts];
               if(!lit_lod->colors){
                  dbgPrintf("!! Out of memory   I3D_lit_object::Construct()  this:0x%x %s", this, GetName());
                  delete lit_lod;
                  ReportError(I3DERR_OUTOFMEM, 3);
                  return I3DERR_OUTOFMEM;
               }
               if(dtaRead(handle, lit_lod->colors, lit_lod->num_lverts * 4) != lit_lod->num_lverts * 4){
                  dbgPrintf("!! Error reading data   I3D_lit_object::Load()  this:0x%x %s  handle:0x%x", this,
                     GetName(), handle);
                  delete lit_lod;
                  return I3DERR_FILECORRUPTED;
               }
            }
            level.lods[lod_i] = lit_lod;
         }
         level.constructed = true;
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10027580
LS3D_RESULT I3D_lit_object::Save(int){

   dbgPrintf("NEMUZETE UKLADAT LM, KDYZ JE #define LS3D_FINAL !!!!!!!");
   return I3DERR_GENERIC;
}

//----------------------------

// LS3DF 0x100275a0
LS3D_RESULT I3D_lit_object::SetMode(unsigned int mode){

   Destruct(0);
   levels[active_level].mode = mode;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100275d0
LS3D_RESULT I3D_lit_object::Duplicate(I3D_frame *const src){

   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   Destruct(0);
   I3D_frame::Duplicate(src);
                              //only the I3D_object part is read, except for another lit object
   I3D_lit_object *lit = (I3D_lit_object*)src;
   if(lit->type != FRAME_VISUAL){
      if(lit->type == FRAME_EMITOR)
         SetMesh(((I3D_emitor*)src)->mesh, true);
      return I3D_OK;
   }
   switch(lit->visual_type){
   case I3D_VISUAL_LIT_OBJECT:
      {
         for(int i = 0; i < LIT_NUM_LEVELS; i++){
            S_lit_level &dst_level = levels[i];
            const S_lit_level &src_level = lit->levels[i];
            dst_level.mode = src_level.mode;
            dst_level.resolution = src_level.resolution;
            dst_level.max_angle = src_level.max_angle;
         }
      }
                              //flow
   case I3D_VISUAL_BILLBOARD:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      break;
   default:
      return I3DERR_GENERIC;
   }
   SetMesh(lit->mesh, true);
   lightness = lit->lightness;
   transparency = lit->transparency;
   vis_flags = lit->vis_flags & VISF_DUPLICATE_MASK;
   bound_volume = lit->bound_volume;
   if(lit->vis_flags & VISF_0040){
      if(!(lit->vis_flags & VISF_40000))
         lit->UpdateWBoundProc();
      bound_volume_w = lit->bound_volume_w;
   }else
      vis_flags &= ~VISF_40000;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10027760
void I3D_lit_object::SetMesh(I3D_mesh_object *const new_mesh, bool keep_lightmaps){

   if(new_mesh == mesh){
      if(!new_mesh)
         return;
   }else{
      if(!keep_lightmaps)
         Destruct(0);
      if(mesh)
         mesh->Release();
      mesh = new_mesh;
      if(!new_mesh){
         bound_volume.bbox.Invalidate();
         bound_volume.bsphere.pos = S_vector(0, 0, 0);
         bound_volume.bsphere.radius = 0;
         return;
      }
      ++new_mesh->ref;
   }
   if(!(vis_flags & VISF_0040))
      bound_volume = (const I3D_bvolume&)new_mesh->bbox;
}

//----------------------------

// LS3DF 0x10027830
unsigned int I3D_lit_object::GetTotalLMMemory(){

   unsigned int size = 0;
   if(mesh){
      unsigned int num_lods = mesh->num_lods;
      for(int i = 0; i < LIT_NUM_LEVELS; i++){
         for(unsigned int j = 0; j < num_lods; j++){
            if(levels[i].lods[j])
               size += levels[i].lods[j]->lm_memory;
         }
      }
   }
   return size;
}

//----------------------------

// LS3DF 0x10027880
void I3D_lit_object::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in the sector of the source and draw
                              // them by this visual
      I3D_visual *src_vis = (I3D_visual*)mirror_src;
      for(I3D_frame *frm = src_vis->GetParent(); true; frm = frm->GetParent()){
         if(!frm){
            AddFGHlpStruct.sector = pCurrentScene->primary_sector;
            break;
         }
         if(frm->GetType() == FRAME_SECTOR){
            AddFGHlpStruct.sector = (I3D_sector*)frm;
            break;
         }
      }
      int first = AddFGHlpStruct.fgroups.count;
      src_vis->m_AddFGroups();
      for(int i = first; i < AddFGHlpStruct.fgroups.count; i++)
         AddFGHlpStruct.fgroups.data[i].vis = this;
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   float dist_2 = (bound_volume_w.bsphere.pos - AddFGHlpStruct.cam_pos).Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   if(!mlevel->fgroups)
      return;
   int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
                              //make the vertices of the level of detail
   S_lit_level &level = levels[active_level];
   litLod *lp = level.lods[lod_index];
   if(!lp){
      lp = new litLod;
      if(!lp){
         dbgPrintf("!! Out of memory    renderLitObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      level.lods[lod_index] = lp;
   }
   if(lp->vertices_dirty || !lp->vertices.vb){
      if(!lp->Create(mlevel, mesh, level.mode)){
         dbgPrintf("!! Out of memory    renderLitObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      lp->light_change_count = -1;
      lp->lights_hash = -1;
   }
   bool changed;
   if(lp->frame_change_count != change_count){
      changed = true;
      lp->frame_change_count = change_count;
   }else
      changed = false;
                              //vertices of lp, locked when needed
   unsigned char *dst = NULL;
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
   unsigned int base_index = lp->vertices.base_index;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;

   RENDER_FG_HELP_STRUCT rfg;
   rfg.vis = this;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.sector = AddFGHlpStruct.sector;
   if(!level.constructed){
                              //no lightmap: the mesh vertices (two UV sets, see litLod::Create), not lit
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
         lp->UpdateUV(LODC_UV2, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
            mesh->u_offset, mesh->v_offset);
      }
                              //software T&L: transform the vertices
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & HWCAPS_HW_TRANSFORM)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_ON);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_OFF);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }
                              //vertex fog when the device has no table fog
         if(!(m_HardwareCaps & HWCAPS_TABLE_FOG)){
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
            FogProcess(dst + offsetof(TLVERTEX2, specular) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, 0);
         }
      }
                              //add the face groups to the render list (as I3D_object::m_AddFGroups)
      for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
         rfg.fgroup = fg;
         I3D_material *mat = fg->GetMaterial();
         if(!mat){
            rfg.texture = NULL;
            rfg.sort_key = 0;
            ++AddFGHlpStruct.num_opaque;
         }else
         if(!(mat->GetMatFlags() & MATF_TEXTURE)){
            rfg.texture = NULL;
            rfg.sort_key = 0;
            ++AddFGHlpStruct.num_opaque;
         }else{
            rfg.texture = mat->GetTexture();
            if(mat->GetMatFlags() & (MATF_TXT_ALPHA | MATF_80000000)){
               rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
               ++AddFGHlpStruct.num_alpha;
            }else{
               if(mat->mat_flags & MATF_CKEY)
                  rfg.sort_key = ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff) | 0x40000000;
               else
                  rfg.sort_key = (rfg.texture ? rfg.texture->uid : 0) & 0x7fff;
               ++AddFGHlpStruct.num_opaque;
            }
         }
         AddFGHlpStruct.fgroups.push_back(rfg);
      }
      return;
   }
                              //from here the number of lit vertices
   num_verts = lp->num_lverts;
                              //uid of the lightmap texture, part of the sort key of opaque groups
   unsigned short lm_uid;
   if(level.mode & LITM_COLORS){
                              //vertex colors: the mesh vertices (one UV set) with the loaded colors
      rfg.env_texture = NULL;
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
         lp->UpdateUV(LODC_UV1, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
            mesh->u_offset, mesh->v_offset);
      }
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & HWCAPS_HW_TRANSFORM)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_ON);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }else{
            m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            mlevel->vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_OFF);
            m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
         }
         if(!(m_HardwareCaps & HWCAPS_TABLE_FOG)){
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
            FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)),
               sizeof(TLVERTEX), num_verts, AddFGHlpStruct.sector->fog_light, 0);
         }
      }
      lm_uid = 0;
   }else{
                              //lightmap: the lit vertices, lit by the vertex lights too
      if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset))
         lp->UpdateUV(LODC_UV2, num_verts, (unsigned char*)lp->uvs, sizeof(S_vector2), mesh->u_offset,
            mesh->v_offset);
                              //the lighting overwrote the fog in the diffuse alpha (vertex fog without
                              // m_HardwareCaps bit 0x80)
      BOOL fog_lost = FALSE;
      if(changed || lp->light_change_count != AddFGHlpStruct.sector->sct_change_count){
         lp->light_change_count = AddFGHlpStruct.sector->sct_change_count;
         LightingSetSector(AddFGHlpStruct.sector);
         if(!(m_HardwareCaps & (HWCAPS_HW_TRANSFORM | HWCAPS_SINGLEPASS)))
            fog_lost = TRUE;
         dst = lp->vertices.vbuf->m_Lock(base_index, 0);
                              //light the mesh vertices, then copy the color of each lit vertex
         static C_list<unsigned int> light_colors(32);
         light_colors.reserve(mlevel->num_vertices);
                              //LightingProcess keeps its light hash in lods[curr_lod]
         lods[curr_lod] = level.lods[curr_lod];
         if(LightingProcess(&light_colors[0], sizeof(unsigned int), mlevel, src, sizeof(I3D_vertex_mesh), this,
            GetInvGeoMatrix(), 0x10, changed, NULL)){
            int i;
            if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
               LVERTEX2 *v = (LVERTEX2*)dst;
               for(i = 0; i < num_verts; i++){
                  v->diffuse = light_colors[lp->lverts[i].vertex];
                  v++;
               }
            }else{
               TLVERTEX2 *v = (TLVERTEX2*)dst;
               for(i = 0; i < num_verts; i++){
                  v->diffuse = light_colors[lp->lverts[i].vertex];
                  v++;
               }
            }
         }
         lods[curr_lod] = NULL;
      }
                              //software T&L: transform the positions of the lit vertices
      if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & HWCAPS_HW_TRANSFORM)){
         if(frm_flags & FRMF_CLIP){
            m_pD3DDevice8->SetStreamSource(0, lp->lit_vertices.vb, lp->lit_vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            lp->lit_vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_ON);
            m_pD3DDevice8->ProcessVertices(lp->lit_vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
            fog_lost = TRUE;
         }else{
            m_pD3DDevice8->SetStreamSource(0, lp->lit_vertices.vb, lp->lit_vertices.vbuf->m_Stride);
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
            lp->lit_vertices.vbuf->m_Unlock();
            SetVertexFormat(VF_TRANS);
            setNewClipState(CLIPSTATE_OFF);
            m_pD3DDevice8->ProcessVertices(lp->lit_vertices.base_index, base_index, num_verts, vb,
               D3DPV_DONOTCOPYDATA);
            fog_lost = TRUE;
         }
      }
      if(fog_lost && !(m_HardwareCaps & HWCAPS_TABLE_FOG)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         if(m_HardwareCaps & HWCAPS_SINGLEPASS){
            FogProcess(dst + offsetof(TLVERTEX2, specular) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, 0);
         }else{
            FogProcess(dst + offsetof(TLVERTEX2, diffuse) + 3, (float*)(dst + offsetof(TLVERTEX2, z)),
               sizeof(TLVERTEX2), num_verts, AddFGHlpStruct.sector->fog_light, 1);
         }
      }
                              //the lightmap is drawn as the env texture
      rfg.env_texture = lp->lightmap->texture;
      lm_uid = rfg.env_texture->uid;
   }
                              //add the face groups to the render list; opaque groups are sorted by lightmap and
                              // texture
   unsigned int first_index = 0;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.fgroup = fg;
      rfg.first_index = first_index;
      I3D_material *mat = fg->GetMaterial();
      if(!mat){
         rfg.texture = NULL;
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else
      if(!(mat->GetMatFlags() & MATF_TEXTURE)){
         rfg.texture = NULL;
         rfg.sort_key = 0;
         ++AddFGHlpStruct.num_opaque;
      }else{
         rfg.texture = mat->GetTexture();
         if(mat->GetMatFlags() & (MATF_TXT_ALPHA | MATF_80000000)){
            rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
            ++AddFGHlpStruct.num_alpha;
         }else{
            if(mat->GetMatFlags() & MATF_CKEY)
               rfg.sort_key = ((lm_uid | 0x8000) << 15) | ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff);
            else
               rfg.sort_key = ((lm_uid & 0x7fff) << 15) | ((rfg.texture ? rfg.texture->uid : 0) & 0x7fff);
            ++AddFGHlpStruct.num_opaque;
         }
      }
      AddFGHlpStruct.fgroups.push_back(rfg);
      first_index += fg->num_faces * 3;
   }
}

//----------------------------

                              //m_RenderFGroup: texture stage states set back at the end (names are guesses)
#define LRFG_RESET_TEXCOORDINDEX 0x01  //stage 0
#define LRFG_RESET_ADDRESSU   0x02  //stage of the texture
#define LRFG_RESET_ADDRESSV   0x04  //stage of the texture
#define LRFG_RESET_COLORARG2  0x08  //stage 0
#define LRFG_RESET_COLORARG1  0x10  //stage 0

                              //color of the groups of a level without lightmaps (D3DRS_TEXTUREFACTOR)
#define LIT_NOT_CONSTRUCTED_COLOR 0xff00ffff

                              //the asserts (ours, 4 to 14 match) give the function LS3DF's inline budget
                              // (docs/codegen.md, "Inlining")
// LS3DF 0x10028d40
void I3D_lit_object::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
                              //lightmap level; a mirrored copy uses the level and LOD of its source
   const litLod *lp;
   const S_lit_level *level;
   unsigned int num_verts;
   if(vis_flags & VISF_MIRROR_COPY){
      const I3D_lit_object *src = (const I3D_lit_object*)mirror_src;
      level = &src->levels[src->active_level];
      lp = level->lods[src->curr_lod];
      num_verts = mesh->lods[src->curr_lod]->num_vertices;
   }else{
      level = &levels[active_level];
      lp = level->lods[curr_lod];
      num_verts = mesh->lods[curr_lod]->num_vertices;
   }
   assert(lp);
   assert(lp->vertices.vbuf);
   assert(lp->vertices.vb);
   I3D_face_group *fgroup = fg->fgroup;
   assert(fgroup);
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
   I3D_material *mat = fgroup->material;
   unsigned int reset = 0;    //LRFG_RESET_...
   setNewAlphaOp(D3DTOP_SELECTARG1);

   if(!level->constructed){
                              //no lightmaps made: the texture modulated by LIT_NOT_CONSTRUCTED_COLOR
      m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, LIT_NOT_CONSTRUCTED_COLOR);
      setNewColorOp1(D3DTOP_DISABLE);
      setNewColorOp(D3DTOP_MODULATE);
      if(!mat){
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
         setNewColorOp(D3DTOP_SELECTARG1);
         setNewAlphaState(ALPHASTATE_OFF);
         m_pD3DDevice8->SetTexture(0, NULL);
         reset = LRFG_RESET_COLORARG1;
      }else{
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset = LRFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= LRFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState(ALPHASTATE_BLEND);
            setNewBlendState(BLENDSTATE_ADD_ALPHA);
         }else
         if(mat->mat_flags & MATF_TXT_ALPHA){
            setNewAlphaState(ALPHASTATE_BLEND);
                              //additive with an emissive color (tested by its bits)
            if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
               setNewBlendState(BLENDSTATE_ALPHA);
            else
               setNewBlendState(BLENDSTATE_ADD_ALPHA);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState(ALPHASTATE_TEST);
            setNewBlendState(BLENDSTATE_ALPHA);
         }else
            setNewAlphaState(ALPHASTATE_OFF);
         setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

         if(fg->texture){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
            reset |= LRFG_RESET_COLORARG2;
         }else{
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
            setNewColorOp(D3DTOP_SELECTARG1);
            setNewAlphaState(ALPHASTATE_OFF);
            m_pD3DDevice8->SetTexture(0, NULL);
            reset |= LRFG_RESET_COLORARG1;
         }
      }
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM)
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      assert(num_verts);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
         fgroup->num_faces);
      if(reset & LRFG_RESET_COLORARG2)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
      if(reset & LRFG_RESET_COLORARG1)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }else
   if(level->mode & LITM_COLORS){
                              //vertex colors (made by litLod::Create): the mesh vertices and faces
      setNewColorOp1(D3DTOP_DISABLE);
      setNewColorOp(m_Modulate2X);
      int num_lverts = lp->num_lverts;
      assert(num_lverts);
      if(!mat){
         setNewAlphaState(ALPHASTATE_OFF);
         m_pD3DDevice8->SetTexture(0, NULL);
      }else{
         if(mat->mat_flags & MATF_CLAMP_U){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            reset = LRFG_RESET_ADDRESSU;
         }
         if(mat->mat_flags & MATF_CLAMP_V){
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            reset |= LRFG_RESET_ADDRESSV;
         }
         if(mat->mat_flags & MATF_80000000){
            setNewAlphaState(ALPHASTATE_BLEND);
            setNewBlendState(BLENDSTATE_ADD_ALPHA);
         }else
         if(mat->mat_flags & MATF_TXT_ALPHA){
            setNewAlphaState(ALPHASTATE_BLEND);
            if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
               setNewBlendState(BLENDSTATE_ALPHA);
            else
               setNewBlendState(BLENDSTATE_ADD_ALPHA);
         }else
         if(mat->mat_flags & MATF_CKEY){
            setNewAlphaState(ALPHASTATE_TEST);
            setNewBlendState(BLENDSTATE_ALPHA);
         }else
            setNewAlphaState(ALPHASTATE_OFF);
         setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

         if(fg->texture){
            m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
         }else
            m_pD3DDevice8->SetTexture(0, NULL);
      }
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM)
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
      SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
      m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
      m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts, fgroup->faces.base_index,
         fgroup->num_faces);
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }else{
                              //lightmap (RENDER_FG_HELP_STRUCT::env_texture, first UV set): the lit vertices
                              // and their faces; the texture uses the second UV set
      int num_lverts = lp->num_lverts;
      assert(num_lverts);
      assert(lp->index_buffer.ib);
      assert(fg->env_texture);
      assert(fg->env_texture->d3d_texture);
      if(m_HardwareCaps & HWCAPS_SINGLEPASS){
                              //single pass: lightmap + vertex light on stage 0, the texture on stage 1
         setNewColorOp(D3DTOP_ADD);
         m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
         if(!mat){
            setNewColorOp1(D3DTOP_DISABLE);
            setNewAlphaState(ALPHASTATE_OFF);
         }else{
            if(mat->mat_flags & MATF_CLAMP_U){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
               reset = LRFG_RESET_ADDRESSU;
            }
            if(mat->mat_flags & MATF_CLAMP_V){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
               reset |= LRFG_RESET_ADDRESSV;
            }
            if(mat->mat_flags & MATF_80000000){
               setNewAlphaState(ALPHASTATE_BLEND);
               setNewBlendState(BLENDSTATE_ADD_ALPHA);
            }else
            if(mat->mat_flags & MATF_TXT_ALPHA){
               setNewAlphaState(ALPHASTATE_BLEND);
               if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
                  setNewBlendState(BLENDSTATE_ALPHA);
               else
                  setNewBlendState(BLENDSTATE_ADD_ALPHA);
            }else
            if(mat->mat_flags & MATF_CKEY){
               setNewAlphaState(ALPHASTATE_TEST);
               setNewBlendState(BLENDSTATE_ALPHA);
            }else
               setNewAlphaState(ALPHASTATE_OFF);
            setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

            if(fg->texture){
               setNewColorOp1(m_Modulate2X);
               m_pD3DDevice8->SetTexture(1, fg->texture->d3d_texture);
            }else
               setNewColorOp1(D3DTOP_DISABLE);
         }
         if(m_HardwareCaps & HWCAPS_HW_TRANSFORM)
            m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&GetGeoMatrix());
         SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
         m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetIndices(lp->index_buffer.ib, lp->vertices.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            lp->index_buffer.base_index + fg->first_index, fgroup->num_faces);
                              //(nothing sets this bit in the single pass)
         if(reset & LRFG_RESET_TEXCOORDINDEX)
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
      }else{
                              //multipass: the texture, the lightmap + vertex light blended over it (2x), then
                              // the fog
         setNewColorOp1(D3DTOP_DISABLE);
         if(m_CurrFogState == FOGSTATE_ON)
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, FALSE);
         if(!mat){
            m_pD3DDevice8->SetTexture(0, NULL);
            setNewAlphaState(ALPHASTATE_OFF);
         }else{
                              //bug of the original: the clamp is set on stage 1, but the texture is drawn on
                              // stage 0 here (docs/original-bugs.md)
            if(mat->mat_flags & MATF_CLAMP_U){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
               reset = LRFG_RESET_ADDRESSU;
            }
            if(mat->mat_flags & MATF_CLAMP_V){
               m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
               reset |= LRFG_RESET_ADDRESSV;
            }
            if(mat->mat_flags & MATF_80000000){
               setNewAlphaState(ALPHASTATE_BLEND);
               setNewBlendState(BLENDSTATE_ADD_ALPHA);
            }else
            if(mat->mat_flags & MATF_TXT_ALPHA){
               setNewAlphaState(ALPHASTATE_BLEND);
               if(!*(int*)&mat->emissive.x && !*(int*)&mat->emissive.y && !*(int*)&mat->emissive.z)
                  setNewBlendState(BLENDSTATE_ALPHA);
               else
                  setNewBlendState(BLENDSTATE_ADD_ALPHA);
            }else
            if(mat->mat_flags & MATF_CKEY){
               setNewAlphaState(ALPHASTATE_TEST);
               setNewBlendState(BLENDSTATE_ALPHA);
            }else
               setNewAlphaState(ALPHASTATE_OFF);
            setNewCullState((mat->mat_flags & MATF_2SIDED) ? D3DCULL_NONE : D3DCULL_CCW);

            if(fg->texture){
               m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 1);
               m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
               setNewColorOp(D3DTOP_SELECTARG1);
               reset |= LRFG_RESET_TEXCOORDINDEX;
            }else{
               setNewColorOp(D3DTOP_SELECTARG1);
               m_pD3DDevice8->SetTexture(0, NULL);
            }
         }
         SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
         m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetIndices(lp->index_buffer.ib, lp->vertices.base_index);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            fg->first_index + lp->index_buffer.base_index, fgroup->num_faces);
         m_pD3DDevice8->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
                              //lightmap pass; IGPROB_NO_ADD: the device has no D3DTOP_ADD
         if(m_ProblemFlags & IGPROB_NO_ADD)
            setNewColorOp(D3DTOP_SELECTARG1);
         else
            setNewColorOp(D3DTOP_ADD);
         if(reset & LRFG_RESET_TEXCOORDINDEX){
                              //over the texture: dest * src * 2
            setNewAlphaState(ALPHASTATE_BLEND);
            setNewBlendState(BLENDSTATE_MODULATE2X);
            setNewAlphaOp(D3DTOP_SELECTARG1);
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
         }else
            setNewAlphaState(ALPHASTATE_OFF);
         m_pD3DDevice8->SetTexture(0, fg->env_texture->d3d_texture);
         m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
            fg->first_index + lp->index_buffer.base_index, fgroup->num_faces);
         m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
                              //fog pass: the fog color blended by the vertex fog (in the diffuse alpha, see
                              // m_AddFGroups)
         if(m_CurrFogState == FOGSTATE_ON){
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_EQUAL);
            setNewAlphaOp(D3DTOP_SELECTARG2);
            setNewColorOp(D3DTOP_SELECTARG2);
            m_pD3DDevice8->SetRenderState(D3DRS_TEXTUREFACTOR, m_CurrFogColor);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            setNewAlphaState(ALPHASTATE_BLEND);
            setNewBlendState(BLENDSTATE_ALPHA);
            m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_lverts,
               fg->first_index + lp->index_buffer.base_index, fgroup->num_faces);
            m_pD3DDevice8->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            m_pD3DDevice8->SetRenderState(D3DRS_FOGENABLE, TRUE);
            m_pD3DDevice8->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
         }
      }
      if(reset & LRFG_RESET_ADDRESSU)
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
      if(reset & LRFG_RESET_ADDRESSV)
         m_pD3DDevice8->SetTextureStageState(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
   }
}

//----------------------------

                              //inline, defined here (LS3D has it as a function at this place): Load and Construct
                              // still inline it, and its vtable puts the deleting destructor right here
inline litLod::litLod(){
   num_lverts = 0;
   uvs = NULL;
   lit_uvs = NULL;
   unknown_3c = NULL;
   frame_change_count = 0;
   lightmap = NULL;
   num_fgroups = 0;
   fg_rects = NULL;
   rect_infos = NULL;
   num_rect_infos = 0;
   index_buffer.Clear();
   lverts = NULL;
   lit_vertices.Clear();
   lm_memory = 0;
   vertices_dirty = true;
}

//----------------------------

// LS3DF 0x10029f80
litLod::~litLod(){

   delete uvs;
   delete lit_uvs;
   delete unknown_3c;
   delete lightmap;
   if(fg_rects){
      for(int i = 0; i < num_fgroups; i++)
         delete fg_rects[i];
      delete fg_rects;
   }
   fg_rects = NULL;
                              //the pixels of 3 x 3 rectangles are their color
   RECTANGLE_INFO *rect = rect_infos;
   while(num_rect_infos--){
      if(rect->lm_size_x > LM_COLOR_RECT_SIZE){
         if(rect->data)
            delete rect->data;
         if(rect->lm_data)
            delete rect->lm_data;
      }
      rect++;
   }
   delete rect_infos;
   cIBMan.m_Free(index_buffer);
   delete lverts;
   if(lm_memory > 0)
      cVBMan.m_Free(lit_vertices);
   else
      delete colors;
   lm_memory = 0;
}

//----------------------------

// LS3DF 0x1002a0e0
bool litLod::Create(I3D_mesh_level *mesh_level, I3D_mesh_object *mesh, unsigned int mode){

   if((mode & LITM_LIGHTMAP) && !vertices_dirty && lit_vertices.vb){
      cVBMan.m_Free(lit_vertices);
      lit_vertices.Clear();
   }
   unsigned char *src = mesh_level->vertices.vbuf->m_Lock(mesh_level->vertices.base_index, 0);
   if(!num_lverts){
                              //nothing loaded: the mesh vertices (no second UV set)
      lod::Create(LODC_UV2 | LODC_COPY_POS | LODC_STATIC, mesh_level->num_vertices, src, sizeof(I3D_vertex_mesh),
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset);
      return true;
   }
   if(mode & LITM_COLORS){
                              //the mesh vertices with the loaded colors
      if(!lod::Create(LODC_UV1 | LODC_COPY_POS | LODC_STATIC, mesh_level->num_vertices, src, sizeof(I3D_vertex_mesh),
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset))
         return false;
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         LVERTEX *dst = (LVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
         unsigned int *color = colors;
         for(int i = num_lverts; i; i--, color++, dst++)
            dst->diffuse = *color;
      }else{
         TLVERTEX *dst = (TLVERTEX*)vertices.vbuf->m_Lock(vertices.base_index, 0);
         unsigned int *color = colors;
         if(m_ProblemFlags & IGPROB_NO_MODULATE2X){
                              //no D3DTOP_MODULATE2X: the colors doubled here
            for(int i = num_lverts; i; i--, color++, dst++){
               unsigned int c = *color;
               unsigned int r = (c >> 15) & 0x1fe;
               unsigned int alpha = c & 0xff000000;
               if(r > 255)
                  r = 255;
               unsigned int g = (c >> 7) & 0x1fe;
               if(g > 255)
                  g = 255;
               unsigned int b = (c & 0xff) * 2;
               if(b > 255)
                  b = 255;
               dst->diffuse = (((r << 8) | g) << 8) | alpha | b;
            }
         }else{
            for(int i = num_lverts; i; i--, color++, dst++)
               dst->diffuse = *color;
         }
      }
      return true;
   }
                              //lightmap: the lit vertices with the mesh UVs and the lightmap UVs
   if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
      if(!lod::Create(LODC_UV2_B | LODC_STATIC, num_lverts, NULL, 0, (unsigned char*)lit_uvs, sizeof(S_vector2),
         (unsigned char*)uvs, sizeof(S_vector2), mesh->u_offset, mesh->v_offset))
         return false;
      LVERTEX2 *dst = (LVERTEX2*)vertices.vbuf->m_Lock(vertices.base_index, 0);
      for(int i = 0; i < num_lverts; dst++, i++)
         *(S_vector*)&dst->x = ((I3D_vertex_mesh*)src)[lverts[i].vertex].pos;
      return true;
   }
                              //software T&L: the positions in a vertex buffer of their own, made into
                              // TLVERTEX2 by lod::Create
   if((!vertices_dirty || !lit_vertices.vbuf) && !cVBMan.m_Alloc(D3DFVF_XYZ, D3DUSAGE_SOFTWAREPROCESSING,
      sizeof(S_vector), num_lverts, lit_vertices, VF_TRANS, false)){
      dbgPrintf("litLod::Create() - Error create VertexBuffer for LM !!");
      return false;
   }
   S_vector *pos = (S_vector*)lit_vertices.vbuf->m_Lock(lit_vertices.base_index, 0);
   for(int i = num_lverts; i--; )
      pos[i] = ((I3D_vertex_mesh*)src)[lverts[i].vertex].pos;
   lod::Create(LODC_UV2 | LODC_COPY_POS | LODC_STATIC, num_lverts, (unsigned char*)pos, sizeof(S_vector),
      (unsigned char*)lit_uvs, sizeof(S_vector2), (unsigned char*)uvs, sizeof(S_vector2), mesh->u_offset,
      mesh->v_offset);
   return true;
}

//----------------------------
                              //inlined in postProcess (/Ob2); the linker drops this copy (LS3D has it here)
unsigned short litLod::m_GetLVertex(unsigned short &vertex, unsigned short &rect){

   S_lit_vertex *lv = lverts;
   for(int i = 0; i < num_lverts; i++, lv++){
      if(lv->vertex == vertex && lv->rect == rect)
         return i;
   }
   dbgPrintf("!! vertex not found GetLVertex() vertex:%d rectangle:%d", vertex, rect);
   return 0;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadLitObject1(int a, int b){
   a = LayoutIcfPadLitObject1(a, b);
   a = LayoutIcfPadLitObject1(a, b);
   a = LayoutIcfPadLitObject1(a, b);
   a = LayoutIcfPadLitObject1(a, b);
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
   return a;
}

// LS3DF 0x1002a790
bool litLod::postProcess(I3D_mesh_level *mesh_level, bool loaded){

   lightmap = new LightMap;
   if(!lightmap){
      dbgPrintf("!! out of memory  litLod::postLoadProcess()  this:0x%x", this);
      ReportError(I3DERR_OUTOFMEM, 3);
      return false;
   }
   unsigned short *indices = new unsigned short[num_rect_infos];
   for(int i = 0; i < num_rect_infos; i++)
      indices[i] = i;
   lm_memory = 0;
   if(!lightmap->m_CreateLM(indices, rect_infos, num_rect_infos, &lm_memory)){
      dbgPrintf("!! can't create LM  litLod::postLoadProcess()  this:0x%x", this);
      delete indices;
      return false;
   }
   delete indices;
   uvs = new S_vector2[num_lverts];
   if(!loaded){
      if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, mesh_level->NumFaces() * 3, index_buffer)){
         dbgPrintf("!! Out of memory  litLod::postLoadProcess");
         ReportError(I3DERR_OUTOFMEM, 3);
         return false;
      }
   }
   if(!uvs || !lit_uvs){
      dbgPrintf("!! neklaply kontroly m_pUV:0x%x  m_pLitUV:0x%x  litLod::postLoadProcess()", uvs, lit_uvs);
      return false;
   }
                              //UVs of the mesh, and the lightmap UVs from 0..1 in the rectangle to the texture
                              // (to the texel centers)
   S_vector2 *uv = uvs;
   float *lit_uv = (float*)lit_uvs;
   S_lit_vertex *lv = lverts;
   float texel_u = 1.0f / lightmap->texture->size_x;
   float texel_v = 1.0f / lightmap->texture->size_y;
   for(int n = num_lverts; n--; lv++, uv++){
      const I3D_vertex_mesh &vert = mesh_level->LockVertices(0)[lv->vertex];
      uv->x = vert.u;
      uv->y = vert.v;
      if(num_rect_infos <= lv->rect){
         dbgPrintf("!! corrupted lightmap  litLod::postProcess()  m_numRectangles:%d < pVI->rect:%d", num_rect_infos,
            lv->rect);
         return false;
      }
      const RECTANGLE_INFO &rect = rect_infos[lv->rect];
      float u = lit_uv[0], v = lit_uv[1];
      if(rect.u < LM_RECT_ROTATED_U){
         *lit_uv++ = (float)((rect.lm_size_x - 1) * u * texel_u + rect.u + texel_u * .5);
         *lit_uv++ = (float)((rect.lm_size_y - 1) * v * texel_v + rect.v + texel_v * .5);
      }else{
         *lit_uv++ = (float)((rect.lm_size_y - 1) * v * texel_u + rect.u - LM_RECT_ROTATED_U + texel_u * .5);
         *lit_uv++ = (float)((rect.lm_size_x - 1) * u * texel_v + rect.v + texel_v * .5);
      }
   }
   if(!loaded){
                              //the faces as indices into the lit vertices
      unsigned short *dst = index_buffer.ibuffer->m_Lock(index_buffer.base_index, 0);
      int fg_i = 0;
      for(I3D_face_group *fg = mesh_level->fgroups; fg; fg_i++, fg = fg->next){
         unsigned short *face_rect = fg_rects[fg_i];
         unsigned int num_faces = fg->num_faces;
         I3D_triface *face = fg->GetFaces();
         for(; num_faces; num_faces--, face++, face_rect++){
            unsigned short rect = *face_rect;
            *dst++ = m_GetLVertex(face->vertex[0], rect);
            *dst++ = m_GetLVertex(face->vertex[1], rect);
            *dst++ = m_GetLVertex(face->vertex[2], rect);
         }
      }
   }
   return true;
}

//----------------------------
                              //VC6 drops the dead code that uses these; current compilers keep it in the
                              // Visual Studio Debug/Release builds, so they need definitions there
#if _MSC_VER > 1200
DBG_ELEMENT::DBG_ELEMENT(S_vector, S_vector, S_vector, S_vector, S_vector, S_vector, char*){}
void AddDebugLine(const DBG_ELEMENT&){}
char lm_pad_dst[64], lm_pad_src[64];
#endif

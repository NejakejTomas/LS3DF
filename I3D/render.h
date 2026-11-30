// Render list help structs and globals of the render code (LS3DF.dll, game 1.2), defined in render.cpp. Member
// names are not known; only the members used so far are named.

#ifndef __RENDER_H
#define __RENDER_H

#include <stddef.h>
#include <xmmintrin.h>
#include "I3D\I3d_math.h"

#include "Sortlist.hpp"

class I3D_sector;
class I3D_camera;
class I3D_scene;
class I3D_visual;

                              //list freed by hand: a C_list member would give the destructors an exception
                              // frame (layout as C_list: data, allocated size, count, grow step)
template<class T>
struct S_help_list{
   T *data;
   int reserved;
   int count;
   int grow;

   void Init(int grow_size){
      data = NULL;
      reserved = 0;
      count = 0;
      grow = grow_size;
   }
   void Free(){
      delete[] data;
      data = NULL;
      count = 0;
      reserved = 0;
   }
   void Clear(){ count = 0; }
                              //same code as C_list::push_back
   void push_back(const T &t){
      if(count >= reserved){
         reserved += grow;
         T *new_data = new T[reserved];
         for(int i = 0; i < count; i++)
            new_data[i] = data[i];
         delete[] data;
         data = new_data;
      }
      data[count++] = t;
   }
};

//----------------------------
                              //render list entry (LS3D name; size 0x20, members are guesses)
struct RENDER_FG_HELP_STRUCT{
   I3D_visual *vis;           //+0x00, visual that draws the entry (m_RenderFGroup)
   unsigned int sort_key;     //+0x04, entries with bit 31 are drawn after the others (alpha)
   int clip;                  //+0x08, not 0 = draw with D3D clipping
   int first_index;           //I3D_lit_object: first index of the group (3 * faces of the groups before it);
                              // I3D_particle_element_render: place of the first element in
                              // AddPrtEHlpStruct.sort_list
   class I3D_face_group *fgroup; //+0x10, drawn face group (I3D_object)
   I3D_sector *sector;        //+0x14, its fog light is used
   class ITexture *texture;   //+0x18
   union{
      class ITexture *env_texture;  //+0x1c
                              //I3D_particle_element_render: number of particle elements of the entry (from
                              // AddPrtEHlpStruct.sort_list[first_index] down; name is ours)
      unsigned int num_elements;
   };
};

//----------------------------
                              //render list of the frame (LS3D name)
struct ADD_FG_HELP_STRUCT{
   S_vector cam_pos;          //+0x00, world position of the camera
   int unknown_0c;
   I3D_camera *camera;        //+0x10
   I3D_sector *sector;        //+0x14, sector of the entries added to fgroups
   I3D_scene *scene;          //+0x18
   S_help_list<RENDER_FG_HELP_STRUCT> fgroups;   //+0x1c
   C_sort_list<unsigned int> sort_list;          //+0x2c, indexes into fgroups, sorted by sort_key
   int num_opaque;            //+0x38, entries without bit 31 in sort_key (names are guesses)
   int num_alpha;             //+0x3c, entries with bit 31

   ADD_FG_HELP_STRUCT();
   ~ADD_FG_HELP_STRUCT();
                              //remove all entries (name is ours)
   void Clear(){
      num_opaque = 0;
      num_alpha = 0;
      fgroups.Clear();
      sort_list.Clear();
   }
};

//----------------------------
                              //element of ADD_PRTE_HELP_STRUCT::elements (LS3D name; member names are guesses)
struct RENDER_PRTE_HELP_STRUCT{
   I3D_visual *vis;
   unsigned int sort_key;
};

//----------------------------
                              //particle elements of the frame, drawn by I3D_particle_element_render (LS3D name)
struct ADD_PRTE_HELP_STRUCT{
   S_help_list<RENDER_PRTE_HELP_STRUCT> elements;   //+0x00
   C_sort_list<unsigned int> sort_list;            //+0x10, indexes into elements, sorted by sort_key
   int unknown_1c;                                  //+0x1c, not used (LS3D and LS3DF: size 0x20)

   ADD_PRTE_HELP_STRUCT();
   ~ADD_PRTE_HELP_STRUCT();
                              //remove all entries (name is ours)
   void Clear(){
      elements.Clear();
      sort_list.Clear();
   }
};

                              //render.cpp; 16-byte aligned (LS3D and LS3DF .bss)
extern _MM_ALIGN16 ADD_PRTE_HELP_STRUCT AddPrtEHlpStruct;

#ifndef GHIDRA_TYPES
#include "C_list.h"

class I3D_area;
class I3D_sound;
struct S_matrix;
                              //render.cpp (LS3D names)
extern C_list<I3D_area*> CurrentActiveAreaList;   //areas the camera is in
extern C_list<I3D_sound*> SoundsForDeactivation;
extern I3D_sector *pPrevLastCameraSector;
extern I3D_sector *pLastCameraSector;
extern I3D_scene *pCurrentScene;   //scene being rendered, NULL outside of I3D_driver::Render
extern unsigned int RenderNumber;  //incremented by each I3D_driver::Render (the scene's last_render)
extern unsigned int RenderNumberMinus1;
extern float FOVDistCorrection;    //(PI / 2) / camera FOV
extern float FOVDistCorrection2;   //FOVDistCorrection squared
                              //render.cpp; render list of the frame; 16-byte aligned (LS3DF: functions with
                              // stack parameters that use it get an ebp frame and no ebx, e.g. PrecacheScene);
                              // declared after FOVDistCorrection: LS3DF's .bss order (docs/codegen.md)
extern _MM_ALIGN16 ADD_FG_HELP_STRUCT AddFGHlpStruct;
                              //a value read as float or as int (LS3D name, from the mangled name of
                              // RSLodQuality; members are ours: the float is read through an inline function,
                              // I3D_singlemesh::m_AddFGroups needs its inline weight)
union CONVERT_UNION{
   float f;
   int i;

   operator float() const{ return f; }
};
extern CONVERT_UNION RSLodQuality; //RS_LOD_SCALE * FOVDistCorrection
extern const S_matrix *pViewProjMatrix;   //view-projection matrix of the current render pass
extern bool renderCameraChanged;   //the camera or its sector changed since the last frame

class I3D_frame;
                              //add a visible visual to the render lists
void __fastcall objEnumProc(I3D_frame *frm);

class I3D_object;
class I3D_mesh_level;
class I3D_light;
class lod;
                              //level of detail of obj for the square of its distance from the camera; with
                              // VISF_0010 it chooses the level whose material is used instead (sets
                              // curr_lod) and returns 0 (LS3D name)
int __fastcall GetObjectLOD(I3D_object *obj, const float &dist_2);

                              //T&l.cpp (LS3D names)
                              //sector whose lights LightingProcess uses
void __fastcall LightingSetSector(I3D_sector *sct);
                              //light the vertices of mlevel (src: I3D_vertex_mesh, transformed by m) into the
                              // diffuse colors at dst
bool __fastcall LightingProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, void *src,
   unsigned int src_stride, I3D_object *obj, const S_matrix &m, unsigned int unknown, bool changed, lod *lp);
                              //write the alpha of the object (transparency * lod fade * material alpha) into
                              // the diffuse colors at dst, if it changed
void __fastcall TransparencyProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, I3D_object *obj,
   lod *lp);
class I3D_material;
                              //color of the lightmap lights of the sector at pos (world space) with the given
                              // normal and material; with VLPF_SHADOWS (flags) a ray to each shadow casting
                              // light is tested in scene (frm: level of detail frame for lod > 0); shadowed:
                              // set to true (and the color to magenta) if all those rays hit something
void __fastcall VertexLightingProcess(S_vector &color, S_vector pos, S_vector normal, I3D_material *mat,
   I3D_scene *scene, unsigned int flags, bool *shadowed, I3D_frame *frm, int lod);
#define VLPF_SHADOWS          0x01  //VertexLightingProcess flags (I3D_lit_object::Construct flags); name is a guess
                              //env map UVs of num vertices (src: I3D_vertex_mesh) for the camera at cam_pos;
                              // mode: MLF_ENV_MODE_MASK bits of the mesh level; frm: frame of mode 5
void __fastcall EnvProcess(void *dst, unsigned int dst_stride, void *src, unsigned int src_stride,
   unsigned int num, S_vector &cam_pos, const S_matrix &m, float scale, float u_offset, float v_offset, int mode,
   I3D_frame *frm);
                              //fog byte of each vertex (see T&l.cpp)
void __fastcall FogProcess(unsigned char *fog, float *depth, unsigned int stride, unsigned int num, I3D_light *lp,
   int mode);
                              //swap the bytes buf0[i * stride] and buf1[i * stride] of each vertex i of num_faces
                              // triangles once (the byte before it in buf1 marks a swapped vertex); mode 0
                              // swaps, mode 1 swaps back
void __fastcall SwapBytes(unsigned char *buf0, unsigned char *buf1, unsigned int stride, unsigned short *indices,
   unsigned int num_faces, int mode);
struct POS_NORM;
struct LS3DVERTEX;
                              //transform num vertices: positions by m, normals by m_rot (rotation only)
void __fastcall TransformProcess(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m,
   const S_matrix &m_rot);
                              //transform num vertices, blended by a weight per vertex between m0 and m1
void __fastcall TransformProcessW(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m0,
   const S_matrix &m0_rot, float *weights, const S_matrix &m1, const S_matrix &m1_rot);

//----------------------------
                              //color as D3D color, alpha 0xff
#define D3D_COLOR(c) (((0xffffff00 | FloatToInt((c).x * 255.0f)) << 8 | FloatToInt((c).y * 255.0f)) << 8 | \
   FloatToInt((c).z * 255.0f))
#endif

#endif

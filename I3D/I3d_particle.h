// Particle emitors and their elements (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_particle.obj.
// I3D_emitor: virtual methods in LS3DF vtable order (0x1009c538, 27 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.
// I3D_part_element_base, I3D_part_element: only the decompiled methods are declared (the vtable slots are not
// right yet).

#ifndef __I3D_PARTICLE_H
#define __I3D_PARTICLE_H

#include "I3D\I3d_frame.h"
#include "I3D\I3d_visual.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_billboard.h"
#include "I3D\VBManager.h"
#include "I3D\IBManager.h"
#include "C_list.h"

                              //names and order from Insanity3D (VisualsTypes.htm); 27 .. 33 only in LS3D
                              // (names ours, 27 and 31 not known)
enum PARTICLE_PARAM{
   I3DPROP_PRTC_I_OUT_TIME,
   I3DPROP_PRTC_I_OUTT_THRESH,
   I3DPROP_PRTC_I_LIFE_LEN,
   I3DPROP_PRTC_I_LIFEL_THRESH,
   I3DPROP_PRTC_F_SCALE_GROW_MIN,
   I3DPROP_PRTC_F_SCALE_GROW_MAX,
   I3DPROP_PRTC_F_INIT_POS_THRESH,
   I3DPROP_PRTC_F_INIT_DIR_THRESH,
   I3DPROP_PRTC_I_AFFECT_TIME,
   I3DPROP_PRTC_I_AFFECTT_THRESH,
   I3DPROP_PRTC_F_AFFECT_DIR_THRESH,
   I3DPROP_PRTC_F_OPACITY_IN,
   I3DPROP_PRTC_F_OPACITY_OUT,
   I3DPROP_PRTC_F_BASE_DIR_X,
   I3DPROP_PRTC_F_BASE_DIR_Y,
   I3DPROP_PRTC_F_BASE_DIR_Z,
   I3DPROP_PRTC_F_DEST_DIR_X,
   I3DPROP_PRTC_F_DEST_DIR_Y,
   I3DPROP_PRTC_F_DEST_DIR_Z,
   I3DPROP_PRTC_E_DRAW_MODE,
   I3DPROP_PRTC_I_SETCOUNT,
   I3DPROP_PRTC_B_BASE_DIR_WORLD,
   I3DPROP_PRTC_B_DEST_DIR_WORLD,
   I3DPROP_PRTC_B_EMIT_BASE,
   I3DPROP_PRTC_F_ROT_SPEED_MIN,
   I3DPROP_PRTC_F_ROT_SPEED_MAX,
   I3DPROP_PRTC_F_ELEMENT_SCALE,
   I3DPROP_PRTC_B_FACE_CAMERA = 28,
   I3DPROP_PRTC_V_COLOR_START,   //GetParam of the colors: a pointer to the S_vector
   I3DPROP_PRTC_V_COLOR_END,
   I3DPROP_PRTC_I_ROT_AXIS = 32,
   I3DPROP_PRTC_I_BBRD_MODE,
};

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_mesh_object;
class I3D_emitor;
class I3D_part_element_base;

                              //I3D_part_element_base::pe_flags bits (names are ours)
#define PEF_0001              0x0001   //meaning not known; with lod_fade * transparency >= 1 the element is opaque
#define PEF_ALPHA_MASK        0x0003   //not 0: alpha blending, 0: additive blending
#define PEF_0004              0x0004   //meaning not known
#define PEF_0100              0x0100   //meaning not known; set by the constructor
#define PEF_MESH              0x0200   //drawn with the element's mesh, not as a quad
#define PEF_0400              0x0400   //meaning not known
#define PEF_SORT_MASK         (PEF_MESH | PEF_0400)   //elements with these bits are sorted by sort_id

                              //size of the render buffers (names are ours)
#define PE_MAX_VERTICES       0x2000
#define PE_MAX_QUADS          (PE_MAX_VERTICES / 4)

                              //renders the particle elements (LS3D name); one instance, pPERender
                              // LS3DF vtables: I3D_frame part 0x1009c4c8, I3D_void_interface part 0x1009c4b8
class I3D_particle_element_render: public I3D_visual{
   friend class I3D_part_element_base;   //m_AddFGroups: GetElementColor
                              //buffers; names are ours
   COMPLETE_VB_STRUCT mesh_vertices;   //elements with PEF_MESH, filled for each render list entry
   COMPLETE_IB_STRUCT mesh_indices;
   COMPLETE_VB_STRUCT quad_vertices;   //quads; UVs and indices are made once
   COMPLETE_IB_STRUCT quad_indices;

                              //vertex color of a particle element: its color and alpha (name is ours)
   static inline unsigned int GetElementColor(I3D_part_element_base *pe);
public:
   I3D_particle_element_render();
// LS3DF 0x1003cc80 I3D_particle_element_render::`scalar deleting destructor'
   virtual ~I3D_particle_element_render();
   virtual void m_AddFGroups();
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT*);
};

extern I3D_particle_element_render *pPERender;

                              //create pPERender (render.cpp: I3D_driver::initRender)
LS3D_RESULT InitParticle();
                              //release pPERender
void CloseParticle();

                              //base of the particle elements; in LS3DF derived from I3D_billboard (its
                              // constructor calls the billboard's), in LS3D from I3D_object. Size 0x284
                              // (operator new in I3D_driver::CreateVisual); member names are not known
class I3D_part_element_base: public I3D_billboard{
   friend class I3D_driver;   //CreateVisual
   friend void __fastcall objEnumProc(I3D_frame*);   //sort key
   friend class I3D_particle_element_render;   //m_AddFGroups: sort keys, mesh, flags
protected:
   short sort_id;             //emitor_id of the emitor (render sort key); -1 after construction
   unsigned int pe_flags;     //PEF_...; set to 0x101 by the constructor
   S_vector elem_color;       //color (I3D_part_element::Tick); UnitVector after construction
   bool face_camera;          //turned to the camera; set to true by the constructor
   I3D_sector *sector;        //+0x280

   I3D_part_element_base();
public:
                              //names ours
   void SetSortID(short id){ sort_id = id; }
   void SetElementFlags(unsigned int f){ pe_flags = f; }
   void SetFaceCamera(bool on){
      face_camera = on;
      vis_flags |= VISF_0004;
   }

                              //no destructor of its own: the compiler's one sets no vtables, it
                              // only jumps to ~I3D_billboard (~I3D_part_element calls that directly)
// LS3DF 0x10040740 I3D_part_element_base::`scalar deleting destructor'
// LS3DF 0x10040760 I3D_part_element_base::~I3D_part_element_base

//----------------------------
// Copy the object part (I3D_object::Duplicate) and, from another particle element, the element settings and
// the sector.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
                              //inline: LS3DF has the copies at the end of the object, after the template copies
// LS3DF 0x100417d0
   virtual void I3DAPI SetSector(I3D_sector *sct){ sector = sct; }
// LS3DF 0x100417f0
   virtual I3D_sector *I3DAPI GetSector(){ return sector; }
public:
//----------------------------
// Add the face groups of the current level of detail to the render list (in the element's sector, if set):
// make its vertices with the element's color and alpha, with software T&L also transform them.
   virtual void m_AddFGroups();

//----------------------------
// Draw a face group added by m_AddFGroups: opaque, alpha blended or additive (by pe_flags and the
// element's alpha), without z writes when not opaque.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

//----------------------------
                              //one particle (element) of an emitor. Size 0x310 (operator new in
                              // I3D_driver::CreateVisual)
class I3D_part_element: public I3D_part_element_base{
   friend class I3D_emitor;
   friend class I3D_driver;   //CreateVisual
   I3D_emitor *emitor;        //+0x284, owner (name is a guess)
                              //names from Insanity3D's I3DPROP_PRTC_ properties (the emitor's params in the
                              // same order) where the meaning is the same, else ours; all times in ms
   unsigned int life_len;     //+0x288
   int max_life_len;          //longest life of the emitor's elements (life_len + life_len_thresh); the move
                              // from prev_dir to curr_dir takes this long without direction changes
   int unknown_290;
   S_vector base_dir;         //+0x294, the emitor's base direction, normalized
   S_vector dest_dir;         //the emitor's destination direction, normalized; base of new directions
   S_vector curr_dir;         //direction at the end of the current move
   unsigned int affect_time;  //+0x2b8, time between direction changes
   unsigned int affect_time_thresh;   //random part of affect_time
   float affect_dir_thresh;   //random change of a new direction
   float rotation_speed;      //around z, per ms
   float speed_start;         //speed at the start of the life
   float speed_end;           //speed at the end of the life
   unsigned int opacity_in_time;  //+0x2d0, fade in time
   unsigned int opacity_out_time; //fade out time
   float scale_dir;           //scale grow per ms (Insanity3D's element name)
   S_vector color_start;      //+0x2dc, (1, 1, 1) after construction
   S_vector color_end;        //(1, 1, 1) after construction
   S_vector prev_dir;         //+0x2f4, direction at the start of the current move
   int age;                   //+0x300
   float speed;               //current speed
   int curr_affect_time;      //time of the current direction change, 0 = no changes
   int affect_cnt;            //time since the last direction change

   I3D_part_element();

//----------------------------
// Remove the element from its emitor.
// LS3DF 0x1003fbe0 I3D_part_element::`scalar deleting destructor'
   virtual ~I3D_part_element();  //LS3D: ??_GI3D_part_element@@EAEPAXI@Z
public:
//----------------------------
// Move, turn, scale and fade the element by the time (in steps of at most 10 ms); at the end of its life
// remove it from the scene and its emitor.
   virtual void I3DAPI Tick(int time);

//----------------------------
// Copy the base part and, from another I3D_part_element, its settings and lightness (not the emitor).
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
};

//----------------------------

class I3D_emitor: public I3D_frame{
   friend class I3D_lit_object;  //Duplicate takes the mesh
   friend class I3D_part_element;   //destructor removes itself from elements
protected:
   unsigned short emitor_id;  //+0x140, from the driver's counter (name is a guess)
   unsigned int elem_flags;   //PEF_... bits given to new elements; set to 0x104 by Reset
   I3D_mesh_object *mesh;     //+0x148 (name is a guess)
   C_list<I3D_part_element*> elements;  //+0x14c (name is a guess)
                              //names of +0x15c - +0x168 are ours (meanings from Tick)
   unsigned int out_time_count;  //+0x15c, time since the last element went out
   unsigned int next_out_time;   //+0x160, time between the last and the next element
   int num_out;               //+0x164, number of elements sent out since SetOn(true)
   I3D_sector *sector;        //+0x168, first sector among the parents; found again after the frame changed
                              // (UpdateV clears it)
                              //particle params (+0x16c - +0x1f4), index = PARTICLE_PARAM value in
                              // GetParam; names are guesses (from defaults set in Reset)
   unsigned int out_time;     //+0x16c, param 0
   unsigned int out_time_thresh;  //+0x170, param 1
   unsigned int life_len;     //+0x174, param 2
   unsigned int life_len_thresh;  //+0x178, param 3
   float element_scale;       //+0x17c, param 26
   float scale_grow_min;      //+0x180, param 4
   float scale_grow_max;      //+0x184, param 5
   float init_pos_disp;       //+0x188, param 6: random displacement of the start position
   float init_dir_disp;       //+0x18c, param 7: random displacement of the start direction
   float opacity_in;          //+0x190, param 11: part of the life to fade in
   float opacity_out;         //+0x194, param 12: part of the life to fade out
   unsigned int affect_time;  //+0x198, param 8: time between direction changes of the elements
   unsigned int affect_time_thresh; //+0x19c, param 9: random part of affect_time
   float affect_dir_disp;     //+0x1a0, param 10
   S_vector init_dir;         //+0x1a4, params 13 - 15
   S_vector dest_dir;         //+0x1b0, params 16 - 18
   int max_out;               //+0x1bc, param 20: number of elements to send out, 0 = no limit
   bool init_dir_world;       //+0x1c0, param 21: init_dir is in world space
   bool dest_dir_world;       //+0x1c1, param 22: dest_dir is in world space
   float rotation_speed_min;  //+0x1c4, param 24
   float rotation_speed_max;  //+0x1c8, param 25
   int emit_base;             //+0x1cc, param 23
   bool elem_face_camera;     //+0x1d0, param 28 (GetParam returns it for 27 too)
   S_vector color_start;      //+0x1d4, param 29: color of the elements at the start of their life
   S_vector color_end;        //+0x1e0, param 30: color at the end of their life
   bool param_31;             //+0x1ec
   int elem_rot_axis;         //+0x1f0, param 32
   int elem_bbrd_mode;        //+0x1f4, param 33

private:
   friend class I3D_driver;   //CreateFrame
   friend class I3D_billboard;   //Duplicate takes the mesh
   friend class I3D_object;   //Duplicate takes the mesh
   friend class I3D_singlemesh;  //Duplicate takes the mesh
   friend class I3D_singlemorph; //Duplicate takes the mesh
   friend class I3D_morph;    //Duplicate takes the mesh
   I3D_emitor();
public:
//----------------------------
// Send out new elements (I3D_part_element) by the time: each gets the emitor's mesh and params, is put near
// the emitor's position (random by init_pos_disp) and linked to the emitor's sector (or extra_sectors[1] of the
// scene with param_31). After max_out elements the emitor switches itself off.
   virtual void I3DAPI Tick(int time);
   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
private:
// LS3DF 0x1003df00 I3D_emitor::`scalar deleting destructor'
   virtual ~I3D_emitor();     //LS3D: ??_GI3D_emitor@@EAEPAXI@Z
public:
   virtual void UpdateV();
private:
   virtual void LoadImage();
public:
   virtual void I3DAPI SetMesh(I3D_mesh_object *const mesh);
   virtual LS3D_RESULT I3DAPI SetParam(PARTICLE_PARAM param, unsigned int value);
   virtual unsigned int I3DAPI GetParam(PARTICLE_PARAM param);
   virtual void I3DAPI Reset();
   virtual void I3DAPI KillElements();
   virtual void I3DAPI TickElements(int time);
   virtual void I3DAPI SetOnElements(bool on);
};

#endif   //!GHIDRA_TYPES

#endif

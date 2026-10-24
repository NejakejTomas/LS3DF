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

#ifndef GHIDRA_TYPES
                              //empty enums are not valid C (Ghidra parser)
enum PARTICLE_PARAM{
};
#endif

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_mesh_object;
class I3D_emitor;
class I3D_part_element_base;

                              //I3D_part_element_base::unknown_26c bits (names are ours)
#define PEF_ALPHA_MASK        0x0003   //not 0: alpha blending, 0: additive blending
#define PEF_MESH              0x0200   //drawn with the element's mesh, not as a quad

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
   I3D_particle_element_render(){
      mesh_vertices.Clear();
      mesh_indices.Clear();
      quad_vertices.Clear();
      quad_indices.Clear();
   }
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
   short unknown_268;         //set to -1 by the constructor
   unsigned int unknown_26c;  //set to 0x101 by the constructor
   S_vector unknown_270;      //color (I3D_part_element::Tick); UnitVector after construction
   bool unknown_27c;          //set to true by the constructor
   I3D_sector *sector;        //+0x280

   I3D_part_element_base();
public:
                              //no destructor of its own: the compiler's one sets no vtables, it
                              // only jumps to ~I3D_billboard (~I3D_part_element calls that directly)
// LS3DF 0x10040740 I3D_part_element_base::`scalar deleting destructor'
// LS3DF 0x10040760 I3D_part_element_base::~I3D_part_element_base

//----------------------------
// Copy the object part (I3D_object::Duplicate) and, from another particle element, the element settings and
// the sector.
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual void I3DAPI SetSector(I3D_sector *sct);
   virtual I3D_sector *I3DAPI GetSector();
public:
//----------------------------
// Add the face groups of the current level of detail to the render list (in the element's sector, if set):
// make its vertices with the element's color and alpha, with software T&L also transform them.
   virtual void m_AddFGroups();

//----------------------------
// Draw a face group added by m_AddFGroups: opaque, alpha blended or additive (by unknown_26c and the
// element's alpha), without z writes when not opaque.
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

//----------------------------
                              //one particle (element) of an emitor. Size 0x310 (operator new in
                              // I3D_driver::CreateVisual); member names are not known
class I3D_part_element: public I3D_part_element_base{
   friend class I3D_emitor;
   friend class I3D_driver;   //CreateVisual
   I3D_emitor *emitor;        //+0x284, owner (name is a guess)
                              //meanings from Tick; all times in ms
   unsigned int unknown_288;  //life length
   int unknown_28c;           //time of the move from unknown_2f4 to unknown_2ac without direction changes
   int unknown_290;
   S_vector unknown_294;
   S_vector unknown_2a0;      //base direction
   S_vector unknown_2ac;      //current direction
   unsigned int unknown_2b8;  //time between direction changes
   unsigned int unknown_2bc;  //random part of the time between direction changes
   float unknown_2c0;         //random change of the direction
   float unknown_2c4;         //rotation speed (around z, per ms)
   float unknown_2c8;         //speed at the start of the life
   float unknown_2cc;         //speed at the end of the life
   unsigned int unknown_2d0;  //fade in time
   unsigned int unknown_2d4;  //fade out time
   float unknown_2d8;         //scale grow (per ms)
   S_vector unknown_2dc;      //color at the start of the life, (1, 1, 1)
   S_vector unknown_2e8;      //color at the end of the life, (1, 1, 1)
   S_vector unknown_2f4;      //previous direction
   int unknown_300;           //age
   float unknown_304;         //current speed
   int unknown_308;           //time of the current direction change, 0 = no changes
   int unknown_30c;           //time since the last direction change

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
   unsigned int unknown_144;  //set to 0x104 by Reset; meaning not known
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
   float param_6;             //+0x188
   float param_7;             //+0x18c
   float param_11;            //+0x190
   float param_12;            //+0x194
   unsigned int param_8;      //+0x198, time between direction changes of the elements
   unsigned int param_9;      //+0x19c, random part of the time between direction changes
   float param_10;            //+0x1a0
   S_vector params_13;        //+0x1a4, params 13 - 15
   S_vector params_16;        //+0x1b0, params 16 - 18
   int max_out;               //+0x1bc, param 20: number of elements to send out, 0 = no limit
   bool param_21;             //+0x1c0
   bool param_22;             //+0x1c1
   float rotation_speed_min;  //+0x1c4, param 24
   float rotation_speed_max;  //+0x1c8, param 25
   int param_23;              //+0x1cc
   bool param_28;             //+0x1d0, param 28 (GetParam returns it for 27 too)
   S_vector color_start;      //+0x1d4, param 29: color of the elements at the start of their life
   S_vector color_end;        //+0x1e0, param 30: color at the end of their life
   bool param_31;             //+0x1ec
   int param_32;              //+0x1f0
   int param_33;              //+0x1f4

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
// the emitor's position (random by param_6) and linked to the emitor's sector (or extra_sectors[1] of the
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

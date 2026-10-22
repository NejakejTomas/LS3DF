#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_mesh.h"
#include "IGraph\IGraph_i.h"         //FloatAsInt
#include "I3D\Load.h"

I3D_particle_element_render *pPERender;   //LS3DF 0x101b43d8

//----------------------------

                              //LS3D logs "Out of memory" and returns I3DERR_OUTOFMEM, LS3DF doesn't check
// LS3DF 0x1003cbb0
LS3D_RESULT InitParticle(){
   pPERender = new I3D_particle_element_render;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1003cc70
void CloseParticle(){
   if(pPERender)
      pPERender->Release();
}

//----------------------------

// LS3DF 0x1003cca0
I3D_particle_element_render::~I3D_particle_element_render(){
   cVBMan.m_Free(vertices_1e0);
   cIBMan.m_Free(faces_1ec);
   cVBMan.m_Free(vertices_1f8);
   cIBMan.m_Free(faces_204);
}

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x1003cd40
void I3D_particle_element_render::m_AddFGroups(){
   OutputDebugString("void I3D_particle_element_render::m_AddFGroups()\n");
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x1003d0e0
void I3D_particle_element_render::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_particle_element_render::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
}

//----------------------------

                              //not 100%: LS3DF zero-extends the counter into ecx, increments it with lea
                              // and stores the driver's counter before emitor_id; we store emitor_id first
                              // and increment the counter with inc word ptr
// LS3DF 0x1003de50
I3D_emitor::I3D_emitor():
   elements(32)
{
   type = FRAME_EMITOR;
   mesh = NULL;
   Reset();
   unknown_15c = 0;
   unknown_160 = 0;
   unknown_164 = 0;
   unknown_168 = 0;
   emitor_id = pI3DDriver->unknown_58++;
}

//----------------------------

// LS3DF 0x1003df20
I3D_emitor::~I3D_emitor(){
                              //the elements live on without their emitor
   I3D_part_element **elems = elements.begin();
   for(int i = elements.size(); i; i--)
      (*elems++)->emitor = NULL;
   if(mesh)
      mesh->Release();
}

//----------------------------

// LS3DF 0x1003dfc0
void I3D_emitor::SetMesh(I3D_mesh_object *const new_mesh){
   if(new_mesh == mesh)
      return;
   if(mesh)
      mesh->Release();
   if(new_mesh)
      ++new_mesh->ref;
   mesh = new_mesh;
}

//----------------------------
                              //float parameters are passed as their bits
inline float IntAsFloat(unsigned int i){ return *(float*)&i; }
inline bool IntAsBool(unsigned int i){ return *(bool*)&i; }
inline unsigned int BoolAsInt(bool b){ unsigned int i; *(bool*)&i = b; return i & 0xff; }

//----------------------------

// LS3DF 0x1003dff0
LS3D_RESULT I3D_emitor::SetParam(PARTICLE_PARAM param, unsigned int value){
   if(param >= 34){
      dbgPrintf("!! Invalid index:%u  I3D_emitor::SetParam()", param);
      return I3DERR_INVALIDPARAMS;
   }
   switch(param){
   case 0:
      out_time = value;
      unknown_160 = 0;
      return I3D_OK;
   case 1:
      out_time_thresh = value;
      unknown_160 = (int)(RandFloat() * out_time_thresh + out_time);
      return I3D_OK;
   case 2: life_len = value; return I3D_OK;
   case 3: life_len_thresh = value; return I3D_OK;
   case 26: element_scale = IntAsFloat(value); return I3D_OK;
   case 4: scale_grow_min = IntAsFloat(value); return I3D_OK;
   case 5: scale_grow_max = IntAsFloat(value); return I3D_OK;
   case 6: param_6 = IntAsFloat(value); return I3D_OK;
   case 7: param_7 = IntAsFloat(value); return I3D_OK;
   case 11: param_11 = IntAsFloat(value); return I3D_OK;
   case 12: param_12 = IntAsFloat(value); return I3D_OK;
   case 8: param_8 = value; return I3D_OK;
   case 9: param_9 = value; return I3D_OK;
   case 10: param_10 = IntAsFloat(value); return I3D_OK;
   case 13: params_13.x = IntAsFloat(value); return I3D_OK;
   case 14: params_13.y = IntAsFloat(value); return I3D_OK;
   case 15: params_13.z = IntAsFloat(value); return I3D_OK;
   case 16: params_16.x = IntAsFloat(value); return I3D_OK;
   case 17: params_16.y = IntAsFloat(value); return I3D_OK;
   case 18: params_16.z = IntAsFloat(value); return I3D_OK;
   case 20:
      param_20 = value;
      SetOn(true);
      return I3D_OK;
   case 21: param_21 = IntAsBool(value); return I3D_OK;
   case 22: param_22 = IntAsBool(value); return I3D_OK;
   case 24: rotation_speed_min = IntAsFloat(value); return I3D_OK;
   case 25: rotation_speed_max = IntAsFloat(value); return I3D_OK;
   case 23:
      param_23 = value;
      if(value){
         Tick(value);
         return I3D_OK;
      }
      break;
   case 28: param_28 = (value != 0); return I3D_OK;
   case 32: param_32 = value; return I3D_OK;
   case 33: param_33 = value; return I3D_OK;
   case 29:
      if(!value)
         return I3DERR_INVALIDPARAMS;
      base_dir = *(const S_vector*)value;
                              //keep the members in the range 0 - 1
      if(base_dir.x < 0.0f) base_dir.x = 0.0f; else if(base_dir.x > 1.0f) base_dir.x = 1.0f;
      if(base_dir.y < 0.0f) base_dir.y = 0.0f; else if(base_dir.y > 1.0f) base_dir.y = 1.0f;
      if(base_dir.z < 0.0f) base_dir.z = 0.0f; else if(base_dir.z > 1.0f) base_dir.z = 1.0f;
      break;
   case 30:
      if(!value)
         return I3DERR_INVALIDPARAMS;
      dest_dir = *(const S_vector*)value;
                              //keep the members in the range 0 - 1
      if(dest_dir.x < 0.0f) dest_dir.x = 0.0f; else if(dest_dir.x > 1.0f) dest_dir.x = 1.0f;
      if(dest_dir.y < 0.0f) dest_dir.y = 0.0f; else if(dest_dir.y > 1.0f) dest_dir.y = 1.0f;
      if(dest_dir.z < 0.0f) dest_dir.z = 0.0f; else if(dest_dir.z > 1.0f) dest_dir.z = 1.0f;
      break;
   case 31: param_31 = (value != 0); return I3D_OK;
   case 19: unknown_144 = value; break;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1003e660
unsigned int I3D_emitor::GetParam(PARTICLE_PARAM param){
   if(param >= 34){
      dbgPrintf("!! Invalid index:%u  I3D_emitor::GetParam()", param);
      return 0;
   }
   switch(param){
   case 0: return out_time;
   case 1: return out_time_thresh;
   case 2: return life_len;
   case 3: return life_len_thresh;
   case 26: return FloatAsInt(element_scale);
   case 4: return FloatAsInt(scale_grow_min);
   case 5: return FloatAsInt(scale_grow_max);
   case 6: return FloatAsInt(param_6);
   case 7: return FloatAsInt(param_7);
   case 11: return FloatAsInt(param_11);
   case 12: return FloatAsInt(param_12);
   case 8: return param_8;
   case 9: return param_9;
   case 10: return FloatAsInt(param_10);
   case 13: return FloatAsInt(params_13.x);
   case 14: return FloatAsInt(params_13.y);
   case 15: return FloatAsInt(params_13.z);
   case 16: return FloatAsInt(params_16.x);
   case 17: return FloatAsInt(params_16.y);
   case 18: return FloatAsInt(params_16.z);
   case 20: return param_20;
   case 21: return BoolAsInt(param_21);
   case 22: return BoolAsInt(param_22);
   case 24: return FloatAsInt(rotation_speed_min);
   case 25: return FloatAsInt(rotation_speed_max);
   case 23: return param_23;
   case 27:
   case 28: return param_28;
   case 32: return param_32;
   case 33: return param_33;
   case 29: return (unsigned int)&base_dir;
   case 30: return (unsigned int)&dest_dir;
   case 31: return param_31;
   case 19: return unknown_144;
   }
   return 0;
}

//----------------------------

                              //not 100%: param_6 must be first here to get the zero register as in
                              // LS3DF, but then its store comes before out_time instead of after
                              // scale_grow_max
// LS3DF 0x1003e930
void I3D_emitor::Reset(){
   param_6 = 0.0f;
   param_11 = .1f;
   param_12 = .1f;
   param_10 = .1f;
   params_13 = S_vector(0.0f, 2.0f, 0.0f);
   params_16 = S_vector(2.0f, 0.0f, 0.0f);
   out_time = 100;
   out_time_thresh = 60;
   life_len = 1800;
   life_len_thresh = 600;
   element_scale = 1.0f;
   scale_grow_min = -.25f;
   scale_grow_max = .6f;
   param_7 = 0.0f;
   param_8 = 0;
   param_9 = 0;
   param_20 = 0;
   param_21 = false;
   param_22 = false;
   rotation_speed_min = -1.2566371f;
   rotation_speed_max = 1.2566371f;
   param_23 = 0;
   param_28 = true;
   param_32 = 0;
   param_33 = 3;
   base_dir = UnitVector;
   dest_dir = UnitVector;
   param_31 = false;
   unknown_144 = 0x104;
}

//----------------------------

// LS3DF 0x1003eac0
void I3D_emitor::SetOn(bool on){
   if(on)
      frm_flags |= FRMF_ON;
   else
      frm_flags &= ~FRMF_ON;
                              //'== true': LS3DF compares with 1 here
   if(on == true){
      unknown_164 = 0;
      unknown_160 = 0;
      unknown_15c = 0;
   }
}

//----------------------------

// LS3DF 0x1003eb10
void I3D_emitor::UpdateV(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      unknown_168 = 0;
}

//----------------------------

                              //mock: does nothing; the real code creates new elements (particles)
// LS3DF mock 0x1003eb30
void I3D_emitor::Tick(int time){
   OutputDebugString("void I3D_emitor::Tick(int time)\n");
}

//----------------------------

// LS3DF 0x1003f6b0
LS3D_RESULT I3D_emitor::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   I3D_frame::Duplicate(src);
   const I3D_emitor *emt = (I3D_emitor*)src;
   if(emt->type == FRAME_EMITOR){
      SetMesh(emt->mesh);
      out_time = emt->out_time;
      out_time_thresh = emt->out_time_thresh;
      life_len = emt->life_len;
      life_len_thresh = emt->life_len_thresh;
      element_scale = emt->element_scale;
      scale_grow_min = emt->scale_grow_min;
      scale_grow_max = emt->scale_grow_max;
      param_6 = emt->param_6;
      param_7 = emt->param_7;
      param_11 = emt->param_11;
      param_12 = emt->param_12;
      param_8 = emt->param_8;
      param_9 = emt->param_9;
      param_10 = emt->param_10;
      params_13 = emt->params_13;
      params_16 = emt->params_16;
      unknown_144 = emt->unknown_144;
      param_20 = emt->param_20;
      param_21 = emt->param_21;
      param_22 = emt->param_22;
      rotation_speed_min = emt->rotation_speed_min;
      rotation_speed_max = emt->rotation_speed_max;
      param_28 = emt->param_28;
      param_32 = emt->param_32;
      param_33 = emt->param_33;
      param_23 = emt->param_23;
      base_dir = emt->base_dir;
      dest_dir = emt->dest_dir;
      param_31 = emt->param_31;
      return I3D_OK;
   }
   if(emt->type != FRAME_VISUAL)
      return I3D_OK;
                              //take the mesh of the visual
   param_28 = false;
   switch(((I3D_visual*)src)->unknown_1d4){
   case I3D_VISUAL_BILLBOARD:
      param_28 = true;
                              //flow
   case I3D_VISUAL_LIT_OBJECT:
   case I3D_VISUAL_MORPH:
   case I3D_VISUAL_SINGLEMESH:
   case I3D_VISUAL_SINGLEMORPH:
   case I3D_VISUAL_LENSF:
   case I3D_VISUAL_OBJECT:
      SetMesh(((I3D_object*)src)->mesh);
      break;
   default:
      return I3DERR_GENERIC;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1003f910
void I3D_emitor::KillElements(){
   I3D_part_element **elems = elements.begin();
   for(int i = elements.size(); i; i--, elems++){
      (*elems)->emitor = NULL;
      (*elems)->LinkTo(NULL, 0);
      (*elems)->Release();
   }
   elements.reset();
}

//----------------------------

// LS3DF 0x1003f960
void I3D_emitor::TickElements(int time){
   I3D_part_element **elems = &elements[0];
   for(int i = elements.size(); i; ){
      I3D_part_element *elem = *elems;
      --i;
      elem->Tick(time);
      if(elem != *elems){
                              //the element removed itself, the last one took its place
         if(i < 2)
            break;
         --i;
      }else
         ++elems;
   }
}

//----------------------------

// LS3DF 0x1003f9b0
void I3D_emitor::SetOnElements(bool on){
   I3D_part_element **elems = &elements[0];
   for(int i = elements.size(); i--; elems++)
      (*elems)->SetOn(on);
}

//----------------------------

// LS3DF 0x1003f9f0
void I3D_emitor::LoadImage(){
   I3D_frame::LoadImage();
   I3D_mesh_object *mo = LoadMeshImage();
   SetMesh(mo);
   if(mo)
      mo->Release();
}

//----------------------------

                              //not 100%: LS3DF inlines I3D_part_element_base::I3D_part_element_base
                              // (matches with /Ob2 for this file), we call it
// LS3DF 0x1003fa20
I3D_part_element::I3D_part_element(){
   unknown_1d4 = I3D_VISUAL_PART_ELEMENT;
   emitor = NULL;
   unknown_288 = 0;
   unknown_28c = 0;
   unknown_290 = 0;
   unknown_294 = S_vector(0.0f, 0.0f, 0.0f);
   unknown_2a0 = S_vector(0.0f, 0.0f, 0.0f);
   unknown_2ac = S_vector(0.0f, 0.0f, 0.0f);
   unknown_2f4 = S_vector(0.0f, 0.0f, 0.0f);
   unknown_2b8 = 0;
   unknown_2c0 = 0;
   unknown_2c8 = 0;
   unknown_2cc = 0;
   unknown_2d8 = 0;
   unknown_2dc = S_vector(1.0f, 1.0f, 1.0f);
   unknown_2e8 = S_vector(1.0f, 1.0f, 1.0f);
   unknown_300 = 0;
   unknown_304 = 0;
   unknown_308 = 0;
   unknown_30c = 0;
}

//----------------------------

// LS3DF 0x1003fc00
I3D_part_element::~I3D_part_element(){
   if(emitor)
      emitor->elements.fast_pop(this);
}

//----------------------------

// LS3DF 0x1003fca0
LS3D_RESULT I3D_part_element::Duplicate(I3D_frame *const src){
   LS3D_RESULT ir = I3D_part_element_base::Duplicate(src);
   if(I3D_FAIL(ir))
      return ir;
   I3D_part_element *pe = (I3D_part_element*)src;
   if(pe->type == FRAME_VISUAL && pe->unknown_1d4 == I3D_VISUAL_PART_ELEMENT){
      unknown_288 = pe->unknown_288;
      unknown_28c = pe->unknown_28c;
      unknown_290 = pe->unknown_290;
      unknown_294 = pe->unknown_294;
      unknown_2a0 = pe->unknown_2a0;
      unknown_2ac = pe->unknown_2ac;
      unknown_2f4 = pe->unknown_2f4;
      unknown_2b8 = pe->unknown_2b8;
      unknown_2c0 = pe->unknown_2c0;
      unknown_2c8 = pe->unknown_2c8;
      unknown_2cc = pe->unknown_2cc;
      unknown_2d8 = pe->unknown_2d8;
      unknown_2dc = pe->unknown_2dc;
      unknown_2e8 = pe->unknown_2e8;
      unknown_300 = pe->unknown_300;
      unknown_304 = pe->unknown_304;
      unknown_308 = pe->unknown_308;
      unknown_30c = pe->unknown_30c;
      lightness = pe->lightness;
      transparency = pe->transparency;
      lod_fade = pe->lod_fade;
   }
   return I3D_OK;
}

//----------------------------

                              //mock: does nothing; the real code moves, turns, scales and fades the element and
                              // removes it from the emitor at the end of its life
// LS3DF mock 0x1003fe40
void I3D_part_element::Tick(int time){
   OutputDebugString("void I3D_part_element::Tick(int time)\n");
}

//----------------------------

// LS3DF 0x100406c0
I3D_part_element_base::I3D_part_element_base(){
   unknown_1d4 = I3D_VISUAL_PART_BASE;
   unknown_270 = UnitVector;
   unknown_27c = true;
   unknown_21c = 0;
   unknown_220 = 3;
   sector = NULL;
   unknown_268 = -1;
   unknown_26c = 0x101;
}

//----------------------------

// LS3DF 0x10040770
LS3D_RESULT I3D_part_element_base::Duplicate(I3D_frame *const src){
                              //LS3DF skips I3D_billboard::Duplicate
   LS3D_RESULT ir = I3D_object::Duplicate(src);
   if(I3D_FAIL(ir))
      return ir;
   sector = NULL;
   I3D_part_element_base *pe = (I3D_part_element_base*)src;
   if(pe->type == FRAME_VISUAL &&
      (pe->unknown_1d4 == I3D_VISUAL_PART_BASE || pe->unknown_1d4 == I3D_VISUAL_PART_ELEMENT)){
      unknown_270 = pe->unknown_270;
      unknown_27c = pe->unknown_27c;
      unknown_21c = pe->unknown_21c;
      unknown_220 = pe->unknown_220;
      sector = pe->sector;
      unknown_268 = pe->unknown_268;
      unknown_26c = pe->unknown_26c;
   }
   return I3D_OK;
}

//----------------------------

                              //mock: adds nothing to the render list
// LS3DF mock 0x10040820
void I3D_part_element_base::m_AddFGroups(){
   OutputDebugString("void I3D_part_element_base::m_AddFGroups()\n");
}

//----------------------------

                              //mock: draws nothing
// LS3DF mock 0x10041320
void I3D_part_element_base::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   OutputDebugString("void I3D_part_element_base::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg)\n");
}

//----------------------------

// LS3DF 0x100417d0
void I3D_part_element_base::SetSector(I3D_sector *sct){
   sector = sct;
}

//----------------------------

// LS3DF 0x100417f0
I3D_sector *I3D_part_element_base::GetSector(){
   return sector;
}

//----------------------------

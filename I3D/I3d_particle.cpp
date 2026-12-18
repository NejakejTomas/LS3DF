#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_mesh.h"
#include "IGraph\IGraph_i.h"         //FloatAsInt
#include "I3D\Load.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_material.h"
#include "I3D\render.h"
#include "I3D\I3d_camera.h"
#include "IGraph\IGraph.h"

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
                              //inlined in InitParticle (/Ob2), the linker drops this copy; its place puts the
                              // scalar deleting destructor (vtable) before the destructor as in LS3DF
I3D_particle_element_render::I3D_particle_element_render(){
   mesh_vertices.Clear();
   mesh_indices.Clear();
   quad_vertices.Clear();
   quad_indices.Clear();
}

//----------------------------

// LS3DF 0x1003cca0
I3D_particle_element_render::~I3D_particle_element_render(){
   cVBMan.m_Free(mesh_vertices);
   cIBMan.m_Free(mesh_indices);
   cVBMan.m_Free(quad_vertices);
   cIBMan.m_Free(quad_indices);
}

//----------------------------

                              //particle element at place i of the sorted list (name is ours)
inline I3D_part_element_base *GetSortedElement(int i){
   return (I3D_part_element_base*)AddPrtEHlpStruct.elements.data[AddPrtEHlpStruct.sort_list[i]].vis;
}

//----------------------------

// LS3DF 0x1003cd40
void I3D_particle_element_render::m_AddFGroups(){
                              //sort the elements by their sort key
   int i = AddPrtEHlpStruct.elements.count;
   if(!i)
      return;
   AddPrtEHlpStruct.sort_list.Reserve(i);
   while(i--)
      AddPrtEHlpStruct.sort_list.Add(i, AddPrtEHlpStruct.elements.data[i].sort_key);
   AddPrtEHlpStruct.sort_list.Sort();

   i = AddPrtEHlpStruct.elements.count - 1;
   if(i < 0)
      return;
                              //one render list entry for each group of elements; from the end of the
                              // sorted list
   RENDER_FG_HELP_STRUCT rfg;
   rfg.clip = 1;
   rfg.vis = this;
   I3D_part_element_base *pe;
   I3D_material *mat;
   while(true){
      pe = GetSortedElement(i);
      rfg.sector = pe->GetSector() ? pe->GetSector() : AddFGHlpStruct.sector;
      rfg.first_index = i;
      rfg.num_elements = 1;
      rfg.fgroup = pe->mesh->lods[0]->fgroups;
      mat = rfg.fgroup->material;
      rfg.texture = (mat && (mat->mat_flags & MATF_TEXTURE)) ? mat->GetTexture() : NULL;
      if(--i < 0)
         break;
                              //the following elements with the same id belong to the group; sort key: their
                              // mean depth
      float depth = pe->view_depth;
      int id = (unsigned short)pe->sort_id;
      while((unsigned short)GetSortedElement(i)->sort_id == id){
         depth += GetSortedElement(i)->view_depth;
         ++rfg.num_elements;
         if(--i < 0)
            break;
      }
      rfg.sort_key = (((unsigned int)FloatToInt(depth) / rfg.num_elements) & 0x3fffffff) | 0x80000000;
      ++AddFGHlpStruct.num_alpha;
      AddFGHlpStruct.fgroups.push_back(rfg);
      if(i < 0)
         return;
   }
                              //the last element alone; only this one can be drawn as opaque
   if((pe->pe_flags & PEF_0001) && pe->lod_fade * pe->transparency >= 1.0f){
      rfg.sort_key = 0;
      if(rfg.texture)
         rfg.sort_key = rfg.texture->uid & 0x7fff;
      ++AddFGHlpStruct.num_opaque;
   }else{
      rfg.sort_key = (FloatToInt(pe->view_depth) & 0x3fffffff) | 0x80000000;
      ++AddFGHlpStruct.num_alpha;
   }
   AddFGHlpStruct.fgroups.push_back(rfg);
}

//----------------------------

                              //LS3DF converts blue first, alpha last
inline unsigned int I3D_particle_element_render::GetElementColor(I3D_part_element_base *pe){
   int blue = FloatToInt(Float128 * pe->elem_color.z);
   int green = FloatToInt(Float128 * pe->elem_color.y);
   int red = FloatToInt(Float128 * pe->elem_color.x);
   int alpha = FloatToInt(pe->lod_fade * pe->transparency * 255.0f);
   return (((alpha << 8 | red) << 8 | green) << 8) | blue;
}

//----------------------------

// LS3DF 0x1003d0e0
void I3D_particle_element_render::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   unsigned short num_vertices = 0;
   LVERTEX *verts = NULL;
   unsigned int num_faces = 0;
                              //the elements of the entry: from place 'first' of the sorted list down
   int first = fg->first_index;
   int num_elements = fg->num_elements;
   int last = first - num_elements + 1;
                              //all elements of the entry have the same flags
   unsigned int pe_flags = GetSortedElement(first)->pe_flags;
   unsigned int is_mesh = pe_flags & PEF_MESH;
   if(is_mesh){
      if(!mesh_vertices.vb && !cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1,
         D3DUSAGE_DYNAMIC | D3DUSAGE_SOFTWAREPROCESSING | D3DUSAGE_WRITEONLY, sizeof(LVERTEX), PE_MAX_VERTICES,
         mesh_vertices, VF_LVERTEX, false))
         return;
      if(!mesh_indices.ib && !cIBMan.m_Alloc(D3DUSAGE_DYNAMIC | D3DUSAGE_SOFTWAREPROCESSING, PE_MAX_QUADS * 6,
         mesh_indices))
         return;
      verts = (LVERTEX*)mesh_vertices.vbuf->m_Lock(mesh_vertices.base_index, 0);
      WORD *indices = mesh_indices.ibuffer->m_Lock(mesh_indices.base_index, 0);
      for(int i = first; i >= last; ){
         I3D_part_element_base *pe = GetSortedElement(i);
         I3D_mesh_level *mlevel = pe->mesh->lods[0];
                              //world matrix; with face_camera turned to the camera (written out twice: in an
                              // inline function GetGeoMatrix is not inlined, inline budget)
         S_matrix m;
         if(pe->face_camera){
            m = pe->GetMatrix() * AddFGHlpStruct.camera->inv_view_matrix;
            (S_vector&)m.m[3] = pe->GetMatrix()(3);
         }else
            m = pe->GetGeoMatrix();
         unsigned int color = GetElementColor(pe);
                              //vertices of the first level of detail, transformed
         const I3D_vertex_mesh *src = mlevel->LockVertices(0);
         for(int n = mlevel->num_vertices; n; n--){
            (S_vector&)verts->x = src->pos * m;
            verts->diffuse = color;
            verts->u = src->u;
            verts->v = src->v;
            ++verts;
            ++src;
         }
                              //faces of its first face group
         I3D_face_group *fgroup = mlevel->fgroups;
         num_faces += fgroup->num_faces;
         const I3D_triface *faces = fgroup->GetFaces();
         for(n = fgroup->num_faces; n; n--){
            indices[0] = faces->vertex[0] + num_vertices;
            indices[1] = faces->vertex[1] + num_vertices;
            indices[2] = faces->vertex[2] + num_vertices;
            indices += 3;
            ++faces;
         }
         fgroup->UnlockFaces();
         num_vertices += mlevel->num_vertices;
         i--;
      }
      mesh_vertices.vbuf->m_Unlock();
      mesh_indices.ibuffer->m_Unlock();
   }else{
      if(!quad_vertices.vb){
         if(!cVBMan.m_Alloc(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1,
            D3DUSAGE_DYNAMIC | D3DUSAGE_SOFTWAREPROCESSING | D3DUSAGE_WRITEONLY, sizeof(LVERTEX), PE_MAX_VERTICES,
            quad_vertices, VF_LVERTEX, true))
            return;
                              //UVs of all quads
         verts = (LVERTEX*)quad_vertices.vbuf->m_Lock(quad_vertices.base_index, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
         LVERTEX *v = verts;
         for(int i = PE_MAX_QUADS; i; i--){
            v[0].u = 0.0f;
            v[0].v = 1.0f;
            v[1].u = 1.0f;
            v[1].v = 1.0f;
            v[2].u = 1.0f;
            v[2].v = 0.0f;
            v[3].u = 0.0f;
            v[3].v = 0.0f;
            v += 4;
         }
      }
      if(!quad_indices.ib){
         if(!cIBMan.m_Alloc(D3DUSAGE_SOFTWAREPROCESSING, PE_MAX_QUADS * 6, quad_indices))
            return;
                              //2 triangles for each quad
         WORD *indices = quad_indices.ibuffer->m_Lock(quad_indices.base_index, 0);
         WORD vi = 0;
         for(int i = 0; i < PE_MAX_QUADS; i++, vi += 4){
            indices[i * 6 + 0] = vi + 2;
            indices[i * 6 + 1] = vi;
            indices[i * 6 + 2] = vi + 3;
            indices[i * 6 + 3] = vi + 1;
            indices[i * 6 + 4] = vi;
            indices[i * 6 + 5] = vi + 2;
         }
         quad_indices.ibuffer->m_Unlock();
      }
      if(!verts)
         verts = (LVERTEX*)quad_vertices.vbuf->m_Lock(quad_vertices.base_index, 0);
      for(int i = first; i >= last; i--){
         I3D_part_element_base *pe = GetSortedElement(i);
                              //world matrix, as above
         S_matrix m;
         if(pe->face_camera){
            m = pe->GetMatrix() * AddFGHlpStruct.camera->inv_view_matrix;
            (S_vector&)m.m[3] = pe->GetMatrix()(3);
         }else
            m = pe->GetGeoMatrix();
         unsigned int color = GetElementColor(pe);
                              //unit quad around the element's position
         {
            S_vector v;
            v.x = -.5f; v.y = -.5f; v.z = 0.0f;
            (S_vector&)verts[0].x = v * m;
            verts[0].diffuse = color;
         }
         {
            S_vector v;
            v.x = .5f; v.y = -.5f; v.z = 0.0f;
            (S_vector&)verts[1].x = v * m;
            verts[1].diffuse = color;
         }
         {
            S_vector v;
            v.x = .5f; v.y = .5f; v.z = 0.0f;
            (S_vector&)verts[2].x = v * m;
            verts[2].diffuse = color;
         }
         {
            S_vector v;
            v.x = -.5f; v.y = .5f; v.z = 0.0f;
            (S_vector&)verts[3].x = v * m;
            verts[3].diffuse = color;
         }
         verts += 4;
      }
      quad_vertices.vbuf->m_Unlock();
   }

   setNewColorOp(m_Modulate2X);
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
                              //an int compared with '> 0' in LS3DF
   int zwrite_off = 0;
   if(!fg->fgroup->material){
      setNewAlphaState(ALPHASTATE_OFF);
      m_pD3DDevice8->SetTexture(0, NULL);
   }else{
      if(pe_flags & PEF_ALPHA_MASK){
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState(ALPHASTATE_BLEND);
         setNewBlendState(BLENDSTATE_ALPHA);
      }else{
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState(ALPHASTATE_BLEND);
         setNewBlendState(BLENDSTATE_ADD_ALPHA);
      }
      if(fg->texture)
         m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
      else
         m_pD3DDevice8->SetTexture(0, NULL);
   }
   pGlobalIGraph->SetWorldMatrix(*(S_matrix*)I3D_identity_matrix);
   SetVertexFormat(VF_LVERTEX);
   if(is_mesh){
      m_pD3DDevice8->SetStreamSource(0, mesh_vertices.vb, sizeof(LVERTEX));
      m_pD3DDevice8->SetIndices(mesh_indices.ib, mesh_vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_vertices, mesh_indices.base_index, num_faces);
   }else{
                              //original bug: 6 vertices for each quad, the quads have 4 (also in LS3D)
      m_pD3DDevice8->SetStreamSource(0, quad_vertices.vb, sizeof(LVERTEX));
      m_pD3DDevice8->SetIndices(quad_indices.ib, quad_vertices.base_index);
      m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_elements * 6, quad_indices.base_index,
         num_elements * 2);
   }
   if(zwrite_off > 0)
      m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

//----------------------------

// LS3DF 0x1003de50
I3D_emitor::I3D_emitor():
   elements(32)
{
   type = FRAME_EMITOR;
   mesh = NULL;
   Reset();
   out_time_count = 0;
   next_out_time = 0;
   num_out = 0;
   sector = NULL;
   emitor_id = pI3DDriver->GetEmitorID();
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
   case I3DPROP_PRTC_I_OUT_TIME:
      out_time = value;
      next_out_time = 0;
      return I3D_OK;
   case I3DPROP_PRTC_I_OUTT_THRESH:
      out_time_thresh = value;
      next_out_time = (int)(RandFloat() * out_time_thresh + out_time);
      return I3D_OK;
   case I3DPROP_PRTC_I_LIFE_LEN: life_len = value; return I3D_OK;
   case I3DPROP_PRTC_I_LIFEL_THRESH: life_len_thresh = value; return I3D_OK;
   case I3DPROP_PRTC_F_ELEMENT_SCALE: element_scale = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_SCALE_GROW_MIN: scale_grow_min = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_SCALE_GROW_MAX: scale_grow_max = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_INIT_POS_THRESH: init_pos_disp = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_INIT_DIR_THRESH: init_dir_disp = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_OPACITY_IN: opacity_in = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_OPACITY_OUT: opacity_out = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_I_AFFECT_TIME: affect_time = value; return I3D_OK;
   case I3DPROP_PRTC_I_AFFECTT_THRESH: affect_time_thresh = value; return I3D_OK;
   case I3DPROP_PRTC_F_AFFECT_DIR_THRESH: affect_dir_disp = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_BASE_DIR_X: init_dir.x = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_BASE_DIR_Y: init_dir.y = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_BASE_DIR_Z: init_dir.z = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_DEST_DIR_X: dest_dir.x = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_DEST_DIR_Y: dest_dir.y = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_DEST_DIR_Z: dest_dir.z = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_I_SETCOUNT:
      max_out = value;
      SetOn(true);
      return I3D_OK;
   case I3DPROP_PRTC_B_BASE_DIR_WORLD: init_dir_world = IntAsBool(value); return I3D_OK;
   case I3DPROP_PRTC_B_DEST_DIR_WORLD: dest_dir_world = IntAsBool(value); return I3D_OK;
   case I3DPROP_PRTC_F_ROT_SPEED_MIN: rotation_speed_min = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_F_ROT_SPEED_MAX: rotation_speed_max = IntAsFloat(value); return I3D_OK;
   case I3DPROP_PRTC_B_EMIT_BASE:
      emit_base = value;
      if(value){
         Tick(value);
         return I3D_OK;
      }
      break;
   case 28: elem_face_camera = (value != 0); return I3D_OK;
   case 32: elem_rot_axis = value; return I3D_OK;
   case 33: elem_bbrd_mode = value; return I3D_OK;
   case 29:
      if(!value)
         return I3DERR_INVALIDPARAMS;
      color_start = *(const S_vector*)value;
                              //keep the members in the range 0 - 1
      if(color_start.x < 0.0f) color_start.x = 0.0f; else if(color_start.x > 1.0f) color_start.x = 1.0f;
      if(color_start.y < 0.0f) color_start.y = 0.0f; else if(color_start.y > 1.0f) color_start.y = 1.0f;
      if(color_start.z < 0.0f) color_start.z = 0.0f; else if(color_start.z > 1.0f) color_start.z = 1.0f;
      break;
   case 30:
      if(!value)
         return I3DERR_INVALIDPARAMS;
      color_end = *(const S_vector*)value;
                              //keep the members in the range 0 - 1
      if(color_end.x < 0.0f) color_end.x = 0.0f; else if(color_end.x > 1.0f) color_end.x = 1.0f;
      if(color_end.y < 0.0f) color_end.y = 0.0f; else if(color_end.y > 1.0f) color_end.y = 1.0f;
      if(color_end.z < 0.0f) color_end.z = 0.0f; else if(color_end.z > 1.0f) color_end.z = 1.0f;
      break;
   case 31: param_31 = (value != 0); return I3D_OK;
   case I3DPROP_PRTC_E_DRAW_MODE: elem_flags = value; break;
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
   case I3DPROP_PRTC_I_OUT_TIME: return out_time;
   case I3DPROP_PRTC_I_OUTT_THRESH: return out_time_thresh;
   case I3DPROP_PRTC_I_LIFE_LEN: return life_len;
   case I3DPROP_PRTC_I_LIFEL_THRESH: return life_len_thresh;
   case I3DPROP_PRTC_F_ELEMENT_SCALE: return FloatAsInt(element_scale);
   case I3DPROP_PRTC_F_SCALE_GROW_MIN: return FloatAsInt(scale_grow_min);
   case I3DPROP_PRTC_F_SCALE_GROW_MAX: return FloatAsInt(scale_grow_max);
   case I3DPROP_PRTC_F_INIT_POS_THRESH: return FloatAsInt(init_pos_disp);
   case I3DPROP_PRTC_F_INIT_DIR_THRESH: return FloatAsInt(init_dir_disp);
   case I3DPROP_PRTC_F_OPACITY_IN: return FloatAsInt(opacity_in);
   case I3DPROP_PRTC_F_OPACITY_OUT: return FloatAsInt(opacity_out);
   case I3DPROP_PRTC_I_AFFECT_TIME: return affect_time;
   case I3DPROP_PRTC_I_AFFECTT_THRESH: return affect_time_thresh;
   case I3DPROP_PRTC_F_AFFECT_DIR_THRESH: return FloatAsInt(affect_dir_disp);
   case I3DPROP_PRTC_F_BASE_DIR_X: return FloatAsInt(init_dir.x);
   case I3DPROP_PRTC_F_BASE_DIR_Y: return FloatAsInt(init_dir.y);
   case I3DPROP_PRTC_F_BASE_DIR_Z: return FloatAsInt(init_dir.z);
   case I3DPROP_PRTC_F_DEST_DIR_X: return FloatAsInt(dest_dir.x);
   case I3DPROP_PRTC_F_DEST_DIR_Y: return FloatAsInt(dest_dir.y);
   case I3DPROP_PRTC_F_DEST_DIR_Z: return FloatAsInt(dest_dir.z);
   case I3DPROP_PRTC_I_SETCOUNT: return max_out;
   case I3DPROP_PRTC_B_BASE_DIR_WORLD: return BoolAsInt(init_dir_world);
   case I3DPROP_PRTC_B_DEST_DIR_WORLD: return BoolAsInt(dest_dir_world);
   case I3DPROP_PRTC_F_ROT_SPEED_MIN: return FloatAsInt(rotation_speed_min);
   case I3DPROP_PRTC_F_ROT_SPEED_MAX: return FloatAsInt(rotation_speed_max);
   case I3DPROP_PRTC_B_EMIT_BASE: return emit_base;
   case 27:
   case 28: return elem_face_camera;
   case 32: return elem_rot_axis;
   case 33: return elem_bbrd_mode;
   case 29: return (unsigned int)&color_start;
   case 30: return (unsigned int)&color_end;
   case 31: return param_31;
   case I3DPROP_PRTC_E_DRAW_MODE: return elem_flags;
   }
   return 0;
}

//----------------------------

                              //in the order of SetParam's cases
                              //invented, never compiled: front-end (IL) size before this place, so that the
                              // header initializer (zero_vec) comes after Reset as in LS3DF (docs/layout-matching.md, "padding")
static void LayoutPad(int *pa){
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
   pa[1] = pa[2];
}

//----------------------------
// LS3DF 0x1003e930
void I3D_emitor::Reset(){
   out_time = 100;
   out_time_thresh = 60;
   life_len = 1800;
   life_len_thresh = 600;
   element_scale = 1.0f;
   scale_grow_min = -.25f;
   scale_grow_max = .6f;
   init_pos_disp = 0.0f;
   init_dir_disp = 0.0f;
   opacity_in = .1f;
   opacity_out = .1f;
   affect_time = 0;
   affect_time_thresh = 0;
   affect_dir_disp = .1f;
   init_dir = S_vector(0.0f, 2.0f, 0.0f);
   dest_dir = S_vector(2.0f, 0.0f, 0.0f);
   max_out = 0;
   init_dir_world = false;
   dest_dir_world = false;
   rotation_speed_min = -1.2566371f;
   rotation_speed_max = 1.2566371f;
   emit_base = 0;
   elem_face_camera = true;
   elem_rot_axis = 0;
   elem_bbrd_mode = 3;
   color_start = UnitVector;
   color_end = UnitVector;
   param_31 = false;
   elem_flags = 0x104;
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
      num_out = 0;
      next_out_time = 0;
      out_time_count = 0;
   }
}

//----------------------------

// LS3DF 0x1003eb10
void I3D_emitor::UpdateV(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      sector = NULL;
}

//----------------------------

// LS3DF 0x1003eb30
void I3D_emitor::Tick(int time){
   if(!(frm_flags & FRMF_ON))
      return;
   out_time_count += time;
   while(out_time_count >= next_out_time){
      out_time_count -= next_out_time;
      ++num_out;
      if(max_out && num_out > max_out){
         SetOn(false);
         return;
      }
      if(!sector){
         I3D_frame *frm = parent;
         while(frm && frm->GetType() != FRAME_SECTOR)
            frm = frm->GetParent();
                              //second type test: VC6 drops it, but keeps FRAME_SECTOR in a register
         if(frm && frm->GetType() == FRAME_SECTOR)
            sector = (I3D_sector*)frm;
         if(!sector)
            return;
      }
      I3D_part_element *elem = new I3D_part_element;
      if(!elem)
         return;
      elem->SetMesh(mesh, false);
      elem->emitor = this;
      elements.push_back(elem);
      elem->face_camera = elem_face_camera;
      elem->vis_flags |= VISF_0004;
      elem->rot_axis = elem_rot_axis;
      elem->bbrd_mode = elem_bbrd_mode;
      elem->SetSector(sector);
      if(elem_flags & PEF_SORT_MASK){
         elem->pe_flags &= ~PEF_SORT_MASK;
         elem->pe_flags |= elem_flags & PEF_SORT_MASK;
         elem->sort_id = emitor_id;
      }
      elem->pe_flags &= ~(PEF_ALPHA_MASK | PEF_0004);
      elem->pe_flags |= elem_flags & (PEF_ALPHA_MASK | PEF_0004);
                              //the local copies give LS3DF's code (factor stays on the FPU stack)
      float factor = element_scale;
      S_vector elem_scale = scale;
      elem->SetScale(S_vector(elem_scale.x * factor, elem_scale.y * factor, elem_scale.z * factor));
                              //random position around the emitor
      S_vector pos = GetMatrix()(3);
      pos.x += RandFloat() * init_pos_disp + (-init_pos_disp) * .5;
      pos.y += RandFloat() * init_pos_disp + (-init_pos_disp) * .5;
      pos.z += RandFloat() * init_pos_disp + (-init_pos_disp) * .5;
      elem->SetPos(pos);

      I3D_scene *scene = sector->scene;
      if(!scene)
         return;
      if(param_31)
         elem->LinkTo(scene->extra_sectors[1], 0);
      else
         elem->LinkTo(sector, I3DLINK_UPDMATRIX);
      scene->AddTickFrame(elem);
      scene->AddFrame(elem);
      elem->Release();
                              //directions, in world space unless init_dir_world / dest_dir_world is set
      S_matrix m = GetMatrix();
      if(init_dir_world)
         elem->base_dir = init_dir;
      else
         elem->base_dir = init_dir.RotateByMatrix(m);
      if(dest_dir_world)
         elem->dest_dir = dest_dir;
      else
         elem->dest_dir = dest_dir.RotateByMatrix(m);
                              //speeds by the length of the directions
      elem->speed = elem->speed_start = init_dir.Magnitude();
      elem->speed_end = dest_dir.Magnitude();
      elem->base_dir.Normalize();
      elem->dest_dir.Normalize();
      elem->prev_dir = elem->base_dir;
      elem->curr_dir = elem->dest_dir;
      elem->curr_dir.x += init_dir_disp * .5 - RandFloat() * init_dir_disp;
      elem->curr_dir.y += init_dir_disp * .5 - init_dir_disp * RandFloat();
      elem->curr_dir.z = elem->curr_dir.z + (init_dir_disp * .5 - RandFloat() * init_dir_disp);
      elem->curr_dir.Normalize();
      elem->Update();

      elem->life_len = (int)(RandFloat() * life_len_thresh + life_len);
      elem->max_life_len = life_len + life_len_thresh;
      elem->affect_time = affect_time;
      elem->affect_time_thresh = affect_time_thresh;
      elem->curr_affect_time = (int)(RandFloat() * affect_time_thresh + affect_time);
      elem->affect_dir_thresh = affect_dir_disp;
      elem->opacity_in_time = (int)(elem->life_len * opacity_in);
      elem->opacity_out_time = (int)(elem->life_len - elem->life_len * opacity_out);
      elem->elem_color = color_start;
      elem->vis_flags |= VISF_0004;
      elem->color_start = color_start;
      elem->color_end = color_end;
      elem->rotation_speed = (RandFloat() * (rotation_speed_max - rotation_speed_min) + rotation_speed_min) * .001;
      float grow_min = min(scale_grow_min, scale_grow_max);
      float grow_max = max(scale_grow_min, scale_grow_max);
      elem->scale_dir = (RandFloat() * (grow_max - grow_min) + grow_min) * .001;

      next_out_time = (int)(RandFloat() * out_time_thresh + out_time);
      if(out_time_count > next_out_time){
                              //more elements are due in this tick: move this one on by the time over
                              // out_time
         int late = out_time_count - out_time;
         if(late > 0)
            elem->Tick(late);
      }
   }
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
      init_pos_disp = emt->init_pos_disp;
      init_dir_disp = emt->init_dir_disp;
      opacity_in = emt->opacity_in;
      opacity_out = emt->opacity_out;
      affect_time = emt->affect_time;
      affect_time_thresh = emt->affect_time_thresh;
      affect_dir_disp = emt->affect_dir_disp;
      init_dir = emt->init_dir;
      dest_dir = emt->dest_dir;
      elem_flags = emt->elem_flags;
      max_out = emt->max_out;
      init_dir_world = emt->init_dir_world;
      dest_dir_world = emt->dest_dir_world;
      rotation_speed_min = emt->rotation_speed_min;
      rotation_speed_max = emt->rotation_speed_max;
      elem_face_camera = emt->elem_face_camera;
      elem_rot_axis = emt->elem_rot_axis;
      elem_bbrd_mode = emt->elem_bbrd_mode;
      emit_base = emt->emit_base;
      color_start = emt->color_start;
      color_end = emt->color_end;
      param_31 = emt->param_31;
      return I3D_OK;
   }
   if(emt->type != FRAME_VISUAL)
      return I3D_OK;
                              //take the mesh of the visual
   elem_face_camera = false;
   switch(((I3D_visual*)src)->visual_type){
   case I3D_VISUAL_BILLBOARD:
      elem_face_camera = true;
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

// LS3DF 0x1003fa20
I3D_part_element::I3D_part_element(){
   visual_type = I3D_VISUAL_PART_ELEMENT;
   emitor = NULL;
   life_len = 0;
   max_life_len = 0;
   unknown_290 = 0;
   base_dir = S_vector(0.0f, 0.0f, 0.0f);
   dest_dir = S_vector(0.0f, 0.0f, 0.0f);
   curr_dir = S_vector(0.0f, 0.0f, 0.0f);
   prev_dir = S_vector(0.0f, 0.0f, 0.0f);
   affect_time = 0;
   affect_dir_thresh = 0;
   speed_start = 0;
   speed_end = 0;
   scale_dir = 0;
   color_start = S_vector(1.0f, 1.0f, 1.0f);
   color_end = S_vector(1.0f, 1.0f, 1.0f);
   age = 0;
   speed = 0;
   curr_affect_time = 0;
   affect_cnt = 0;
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
   if(pe->type == FRAME_VISUAL && pe->visual_type == I3D_VISUAL_PART_ELEMENT){
      life_len = pe->life_len;
      max_life_len = pe->max_life_len;
      unknown_290 = pe->unknown_290;
      base_dir = pe->base_dir;
      dest_dir = pe->dest_dir;
      curr_dir = pe->curr_dir;
      prev_dir = pe->prev_dir;
      affect_time = pe->affect_time;
      affect_dir_thresh = pe->affect_dir_thresh;
      speed_start = pe->speed_start;
      speed_end = pe->speed_end;
      scale_dir = pe->scale_dir;
      color_start = pe->color_start;
      color_end = pe->color_end;
      age = pe->age;
      speed = pe->speed;
      curr_affect_time = pe->curr_affect_time;
      affect_cnt = pe->affect_cnt;
      lightness = pe->lightness;
      transparency = pe->transparency;
      lod_fade = pe->lod_fade;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1003fe40
void I3D_part_element::Tick(int time){
   if(!(frm_flags & FRMF_ON))
      return;
   age += time;
   if(age >= life_len){
                              //end of life
      pI3DDriver->DeleteFromSceneTickList(this);
      LinkTo(NULL, 0);
      if(emitor){
         emitor->elements.fast_pop(this);
         emitor = NULL;
      }
      DeleteFromOwner();
      return;
   }
   while(time > 0){
      int step = time >= 10 ? 10 : time;
      time -= 10;
      if(curr_affect_time > 0){
         affect_cnt += step;
         if(affect_cnt >= curr_affect_time){
                              //new direction: dest_dir, randomly changed
            affect_cnt = 0;
            curr_affect_time = (int)(RandFloat() * affect_time_thresh + affect_time);
            prev_dir = curr_dir;
            curr_dir = dest_dir;
            curr_dir.x += affect_dir_thresh * .5 - RandFloat() * affect_dir_thresh;
            curr_dir.y += affect_dir_thresh * .5 - RandFloat() * affect_dir_thresh;
            curr_dir.z += affect_dir_thresh * .5 - RandFloat() * affect_dir_thresh;
            curr_dir.Normalize();
         }
      }
                              //turn around z
      S_quat rot_step;
      rot_step.Make(S_vector(0.0f, 0.0f, 1.0f), step * rotation_speed);
                              //written out, not an inline GetRot: with one more inline call SetPos below
                              // is not inlined (inline budget)
      if(!(frm_flags & FRMF_0008)){
         frm_flags |= FRMF_0008;
         rot.Make(f_matrix);
      }
      SetRot(rot * rot_step);
                              //grow
      double scale_grow = (step * scale_dir) + 1.0;
      SetScale(scale * scale_grow);
                              //fade in and out
      float alpha;
      if(age < opacity_in_time)
         alpha = (float)age / opacity_in_time;
      else
      if(age > life_len - opacity_out_time)
         alpha = (float)(life_len - age) / opacity_out_time;
      else
         alpha = 1.0f;
      if(!IsAbsMrgZero(alpha - transparency)){
         transparency = alpha;
         vis_flags |= VISF_0004;
      }
                              //speed and color by the age
      speed = (speed_end - speed_start) / life_len * age + speed_start;
      S_vector color = (color_end - color_start) / (float)life_len * (float)age + color_start;
      if(!IsAbsMrgZero(color.x - elem_color.x) || !IsAbsMrgZero(color.y - elem_color.y) ||
         !IsAbsMrgZero(color.z - elem_color.z)){
         elem_color = color;
         vis_flags |= VISF_0004;
      }
                              //move from the previous to the current direction
      float dir_ratio;
      if(curr_affect_time > 0){
         int dir_time = curr_affect_time < max_life_len - age ? curr_affect_time : max_life_len - age;
         dir_ratio = (float)affect_cnt / dir_time;
      }else
         dir_ratio = (float)age / max_life_len;
      S_vector dir = curr_dir * dir_ratio + prev_dir * (1.0f - dir_ratio);
      SetPos(dir * (speed * .001 * step) + *(S_vector*)f_matrix.m[3]);
   }
   Update();
}

//----------------------------

// LS3DF 0x100406c0
I3D_part_element_base::I3D_part_element_base(){
   visual_type = I3D_VISUAL_PART_BASE;
   elem_color = UnitVector;
   face_camera = true;
   rot_axis = 0;
   bbrd_mode = 3;
   sector = NULL;
   sort_id = -1;
   pe_flags = PEF_0001 | PEF_0100;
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
      (pe->visual_type == I3D_VISUAL_PART_BASE || pe->visual_type == I3D_VISUAL_PART_ELEMENT)){
      elem_color = pe->elem_color;
      face_camera = pe->face_camera;
      rot_axis = pe->rot_axis;
      bbrd_mode = pe->bbrd_mode;
      sector = pe->sector;
      sort_id = pe->sort_id;
      pe_flags = pe->pe_flags;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10040820
void I3D_part_element_base::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in its sector and draw them by this
                              // visual
      I3D_part_element_base *src = (I3D_part_element_base*)mirror_src;
      pe_flags = src->pe_flags;
      if(src->GetSector())
         AddFGHlpStruct.sector = src->GetSector();
      else{
         for(I3D_frame *frm = src->parent; true; frm = frm->GetParent()){
            if(!frm){
               AddFGHlpStruct.sector = pCurrentScene->primary_sector;
               break;
            }
            if(frm->GetType() == FRAME_SECTOR){
               AddFGHlpStruct.sector = (I3D_sector*)frm;
               break;
            }
         }
      }
      int first = AddFGHlpStruct.fgroups.count;
      src->m_AddFGroups();
      for(int i = first; i < AddFGHlpStruct.fgroups.count; i++)
         AddFGHlpStruct.fgroups.data[i].vis = this;
      if(src->face_camera)
         ProductBillMatrix(AddFGHlpStruct.cam_pos, &bill_matrix);
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   S_vector dir = bound_volume_w.bsphere.pos - AddFGHlpStruct.cam_pos;
   float dist_2 = dir.Square();
   int lod_index = GetObjectLOD(this, dist_2);
   I3D_mesh_level *mlevel = mesh->lods[lod_index];
   if(!mlevel)
      return;
   if(!mlevel->fgroups)
      return;
   unsigned int num_verts = mlevel->num_vertices;
   if(!num_verts)
      return;
   unsigned char *src = mlevel->vertices.vbuf->m_Lock(mlevel->vertices.base_index, 0);
                              //make the vertices of the level of detail
   lod *lp = lods[lod_index];
   if(!lp || lp->vertices_dirty || !lp->vertices.vb){
      if(!lp){
         lp = new lod;
         if(!lp){
            dbgPrintf("!! Out of memory    renderObject()");
            ReportError(I3DERR_OUTOFMEM, 3);
            return;
         }
      }
      if(!lp->Create(LODC_UV1 | LODC_COPY_POS | LODC_SOFTWARE, mlevel->num_vertices, src, sizeof(I3D_vertex_mesh),
         src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh), NULL, 0, mesh->u_offset, mesh->v_offset)){
         dbgPrintf("!! Out of memory    renderObject()");
         ReportError(I3DERR_OUTOFMEM, 3);
         return;
      }
      lods[lod_index] = lp;
      lp->light_change_count = -1;
      lp->lights_hash = -1;
   }
                              //the last level of detail fades out; unlike I3D_object the range of the level
                              // before it is added whole
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range;
      float scale = RSLodQuality * world_scale;
      float fade = 1.0f - (dist_2 / (scale * scale) - fade_start) / (mlevel->lod_range - fade_start);
      if(fade > 1.0f)
         fade = 1.0f;
      m_SetLastLodDistTransparency(fade);
   }else
      m_SetLastLodDistTransparency(1.0f);

   bool changed;
   if(lp->frame_change_count != change_count){
      changed = true;
      lp->frame_change_count = change_count;
   }else
      changed = false;
   unsigned int base_index = lp->vertices.base_index;
                              //locked when needed
   unsigned char *dst = NULL;
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //UV animation of the mesh
   if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
      lp->UpdateUV(LODC_UV1, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
         mesh->u_offset, mesh->v_offset);
   }
                              //world matrix; with face_camera turned to the camera
   const S_matrix *m;
   if(face_camera){
      ProductBillMatrix(AddFGHlpStruct.cam_pos, &bill_matrix);
      m = &bill_matrix;
   }else
      m = &GetGeoMatrix();
                              //color and alpha of the element into all vertices
   if((vis_flags & VISF_0004) || changed || lp->alpha_dirty){
      lp->alpha_dirty = false;
      vis_flags &= ~VISF_0004;
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      unsigned int color = I3D_particle_element_render::GetElementColor(this);
      unsigned int i;
      if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
         LVERTEX *v = (LVERTEX*)dst;
         for(i = num_verts; i; i--, v++)
            v->diffuse = color;
      }else{
         TLVERTEX *v = (TLVERTEX*)dst;
         for(i = num_verts; i; i--, v++)
            v->diffuse = color;
      }
   }
                              //software T&L: transform the vertices
   if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & HWCAPS_HW_TRANSFORM)){
      HRESULT hr;
      if(frm_flags & FRMF_CLIP){
         hr = m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         CHECK_D3D_RESULT("SetStreamSource", hr);
         hr = m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)m);
         CHECK_D3D_RESULT("SetTransform", hr);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState(CLIPSTATE_ON);
         hr = m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
         CHECK_D3D_RESULT("ProcessVertices", hr);
      }else{
         hr = m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         CHECK_D3D_RESULT("SetStreamSource", hr);
         hr = m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)m);
         CHECK_D3D_RESULT("SetTransform", hr);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState(CLIPSTATE_OFF);
         hr = m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
         CHECK_D3D_RESULT("ProcessVertices", hr);
      }
                              //vertex fog when the device has no table fog
      if(!(m_HardwareCaps & HWCAPS_TABLE_FOG)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)), sizeof(TLVERTEX),
            num_verts, AddFGHlpStruct.sector->fog_light, 0);
      }
   }
                              //add the face groups to the render list, in the element's sector
   RENDER_FG_HELP_STRUCT rfg;
   rfg.vis = this;
   rfg.clip = GetFrameFlags() & FRMF_CLIP;
   rfg.sector = sector ? sector : AddFGHlpStruct.sector;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->GetNextFGroup()){
      rfg.fgroup = fg;
      I3D_material *mat = fg->GetMaterial();
      rfg.texture = (mat && (mat->GetMatFlags() & MATF_TEXTURE)) ? mat->GetTexture() : NULL;
                              //opaque elements are sorted by texture, the others by depth
      if(!((pe_flags & PEF_0001) && lod_fade * transparency >= 1.0f)){
         rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
         ++AddFGHlpStruct.num_alpha;
      }else{
         rfg.sort_key = 0;
         if(rfg.texture)
            rfg.sort_key = rfg.texture->uid & 0x7fff;
         ++AddFGHlpStruct.num_opaque;
      }
      AddFGHlpStruct.fgroups.push_back(rfg);
   }
}

//----------------------------

// LS3DF 0x10041320
void I3D_part_element_base::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
   I3D_face_group *fgroup = fg->fgroup;
   I3D_material *mat = fgroup->material;
                              //vertices made by m_AddFGroups; a mirrored copy uses the ones of its source
   lod *lp;
   unsigned int num_verts;
   if(vis_flags & VISF_MIRROR_COPY){
      I3D_part_element_base *src = (I3D_part_element_base*)mirror_src;
      lp = src->lods[src->curr_lod];
      setNewCullState(D3DCULL_NONE);
      num_verts = mesh->lods[src->curr_lod]->num_vertices;
   }else{
      lp = lods[curr_lod];
      setNewCullState((mat && (mat->mat_flags & MATF_2SIDED)) ? D3DCULL_NONE : D3DCULL_CCW);
      num_verts = mesh->lods[curr_lod]->num_vertices;
   }
   setNewColorOp(m_Modulate2X);
   setNewAlphaOp(D3DTOP_MODULATE);
   setNewColorOp1(D3DTOP_DISABLE);
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //an int compared with '> 0' in LS3DF
   int zwrite_off = 0;
   if(!mat){
      if(lod_fade * transparency < 1.0f){
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState(ALPHASTATE_BLEND);
         setNewBlendState(BLENDSTATE_ALPHA);
      }else
         setNewAlphaState(ALPHASTATE_OFF);
      m_pD3DDevice8->SetTexture(0, NULL);
   }else{
                              //opaque as in m_AddFGroups
      if((pe_flags & PEF_0001) && lod_fade * transparency >= 1.0f)
         setNewAlphaState(ALPHASTATE_OFF);
      else
      if(pe_flags & PEF_ALPHA_MASK){
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState(ALPHASTATE_BLEND);
         setNewBlendState(BLENDSTATE_ALPHA);
      }else{
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState(ALPHASTATE_BLEND);
         setNewBlendState(BLENDSTATE_ADD_ALPHA);
      }
      if(fg->texture)
         m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
      else
         m_pD3DDevice8->SetTexture(0, NULL);
   }
   if(m_HardwareCaps & HWCAPS_HW_TRANSFORM){
                              //with face_camera the matrix turned to the camera (made by m_AddFGroups)
      const S_matrix *m = face_camera ? &bill_matrix : &GetGeoMatrix();
      m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)m);
   }
   SetVertexFormat(lp->vertices.vbuf->m_VertexFormat);
   m_pD3DDevice8->SetStreamSource(0, vb, lp->vertices.vbuf->m_Stride);
   m_pD3DDevice8->SetIndices(fgroup->faces.ib, lp->vertices.base_index);
   m_pD3DDevice8->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, num_verts, fgroup->faces.base_index,
      fgroup->num_faces);
   if(zwrite_off > 0)
      m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
}

//----------------------------

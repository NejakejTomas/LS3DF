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

                              //not 100%: other register use; LS3DF keeps 'this' on the stack and needs no
                              // ebp (i in ebx, the count in edx), we keep 'this' in ebx and i in ebp; the code
                              // does the same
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
   rfg.vis = this;
   rfg.clip = 1;
   I3D_part_element_base *pe;
   I3D_material *mat;
   while(true){
      pe = GetSortedElement(i);
      rfg.sector = pe->GetSector() ? pe->GetSector() : AddFGHlpStruct.sector;
      rfg.fgroup = pe->mesh->lods[0]->fgroups;
      mat = rfg.fgroup->material;
      rfg.unknown_0c = i;
      rfg.num_elements = 1;
      rfg.texture = (mat && (mat->mat_flags & MATF_TEXTURE)) ? mat->GetTexture() : NULL;
      if(--i < 0)
         break;
                              //the following elements with the same id belong to the group; sort key: their
                              // mean depth
      float depth = pe->view_depth;
      int id = (unsigned short)pe->unknown_268;
      while((unsigned short)GetSortedElement(i)->unknown_268 == id){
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
   if((pe->unknown_26c & 1) && pe->lod_fade * pe->transparency >= 1.0f){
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
   int blue = FloatToInt(Float128 * pe->unknown_270.z);
   int green = FloatToInt(Float128 * pe->unknown_270.y);
   int red = FloatToInt(Float128 * pe->unknown_270.x);
   int alpha = FloatToInt(pe->lod_fade * pe->transparency * 255.0f);
   return (((alpha << 8 | red) << 8 | green) << 8) | blue;
}

//----------------------------

                              //not 100%: LS3DF has an ebp frame and uses no ebx (as ProductBillMatrix,
                              // docs/codegen.md), so register use, stack slots and block order differ; the code
                              // does the same
// LS3DF 0x1003d0e0
void I3D_particle_element_render::m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg){
                              //the elements of the entry: from place 'first' of the sorted list down
   int first = fg->unknown_0c;
   int num_elements = fg->num_elements;
   int last = first - num_elements + 1;
                              //all elements of the entry have the same flags
   unsigned int pe_flags = GetSortedElement(first)->unknown_26c;
   unsigned int is_mesh = pe_flags & PEF_MESH;
   unsigned short num_vertices = 0;
   LVERTEX *verts = NULL;
   unsigned int num_faces = 0;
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
      for(int i = first; i >= last; i--){
         I3D_part_element_base *pe = GetSortedElement(i);
         I3D_mesh_level *mlevel = pe->mesh->lods[0];
                              //world matrix; with unknown_27c turned to the camera (written out twice: in an
                              // inline function GetGeoMatrix is not inlined, inline budget)
         S_matrix m;
         if(pe->unknown_27c){
            m = pe->GetMatrix() * AddFGHlpStruct.camera->unknown_224;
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
         for(int i = PE_MAX_QUADS; i; i--){
            indices[0] = vi + 2;
            indices[1] = vi;
            indices[2] = vi + 3;
            indices[3] = vi + 1;
            indices[4] = vi;
            indices[5] = vi + 2;
            indices += 6;
            vi += 4;
         }
         quad_indices.ibuffer->m_Unlock();
      }
      if(!verts)
         verts = (LVERTEX*)quad_vertices.vbuf->m_Lock(quad_vertices.base_index, 0);
      for(int i = first; i >= last; i--){
         I3D_part_element_base *pe = GetSortedElement(i);
                              //world matrix, as above
         S_matrix m;
         if(pe->unknown_27c){
            m = pe->GetMatrix() * AddFGHlpStruct.camera->unknown_224;
            (S_vector&)m.m[3] = pe->GetMatrix()(3);
         }else
            m = pe->GetGeoMatrix();
         unsigned int color = GetElementColor(pe);
                              //unit quad around the element's position
         (S_vector&)verts[0].x = S_vector(-.5f, -.5f, 0.0f) * m;
         verts[0].diffuse = color;
         (S_vector&)verts[1].x = S_vector(.5f, -.5f, 0.0f) * m;
         verts[1].diffuse = color;
         (S_vector&)verts[2].x = S_vector(.5f, .5f, 0.0f) * m;
         verts[2].diffuse = color;
         (S_vector&)verts[3].x = S_vector(-.5f, .5f, 0.0f) * m;
         verts[3].diffuse = color;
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
      setNewAlphaState((ALPHA_STATE)0);
      m_pD3DDevice8->SetTexture(0, NULL);
   }else{
      if(pe_flags & PEF_ALPHA_MASK){
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)0);
      }else{
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)1);
      }
      if(fg->texture)
         m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
      else
         m_pD3DDevice8->SetTexture(0, NULL);
   }
   pGlobalIGraph->SetWorldMatrix(identity_matrix);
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
   out_time_count = 0;
   next_out_time = 0;
   num_out = 0;
   sector = NULL;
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
      next_out_time = 0;
      return I3D_OK;
   case 1:
      out_time_thresh = value;
      next_out_time = (int)(RandFloat() * out_time_thresh + out_time);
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
      max_out = value;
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
   case 20: return max_out;
   case 21: return BoolAsInt(param_21);
   case 22: return BoolAsInt(param_22);
   case 24: return FloatAsInt(rotation_speed_min);
   case 25: return FloatAsInt(rotation_speed_max);
   case 23: return param_23;
   case 27:
   case 28: return param_28;
   case 32: return param_32;
   case 33: return param_33;
   case 29: return (unsigned int)&color_start;
   case 30: return (unsigned int)&color_end;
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
   max_out = 0;
   param_21 = false;
   param_22 = false;
   rotation_speed_min = -1.2566371f;
   rotation_speed_max = 1.2566371f;
   param_23 = 0;
   param_28 = true;
   param_32 = 0;
   param_33 = 3;
   color_start = UnitVector;
   color_end = UnitVector;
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

                              //not 100%: other register use at the loop start (LS3DF keeps FRAME_SECTOR
                              // in edx), stack frame 8 bytes larger; LS3DF writes r * p - p * .5 as
                              // r * p + -p * .5 (fchs, same result); the grow range is copied with integer
                              // moves instead of the FPU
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
         for(I3D_frame *frm = parent; frm; frm = frm->GetParent()){
            if(frm->GetType() == FRAME_SECTOR){
               sector = (I3D_sector*)frm;
               break;
            }
         }
         if(!sector)
            return;
      }
      I3D_part_element *elem = new I3D_part_element;
      if(!elem)
         return;
      elem->SetMesh(mesh, false);
      elem->emitor = this;
      elements.push_back(elem);
      elem->unknown_27c = param_28;
      elem->vis_flags |= VISF_0004;
      elem->rot_axis = param_32;
      elem->bbrd_mode = param_33;
      elem->SetSector(sector);
      if(unknown_144 & 0x600){
         elem->unknown_26c &= ~0x600;
         elem->unknown_26c |= unknown_144 & 0x600;
         elem->unknown_268 = emitor_id;
      }
      elem->unknown_26c &= ~7;
      elem->unknown_26c |= unknown_144 & 7;
                              //the local copies give LS3DF's code (factor stays on the FPU stack)
      float factor = element_scale;
      S_vector elem_scale = scale;
      elem->SetScale(elem_scale * factor);
                              //random position around the emitor
      S_vector pos = GetMatrix()(3);
      pos.x += RandFloat() * param_6 - param_6 * .5;
      pos.y += RandFloat() * param_6 - param_6 * .5;
      pos.z += RandFloat() * param_6 - param_6 * .5;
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
                              //directions, in world space unless param_21 / param_22 is set
      S_matrix m = GetMatrix();
      if(param_21)
         elem->unknown_294 = params_13;
      else
         elem->unknown_294 = params_13.RotateByMatrix(m);
      if(param_22)
         elem->unknown_2a0 = params_16;
      else
         elem->unknown_2a0 = params_16.RotateByMatrix(m);
                              //speeds by the length of the directions
      elem->unknown_304 = elem->unknown_2c8 = params_13.Magnitude();
      elem->unknown_2cc = params_16.Magnitude();
      elem->unknown_294.Normalize();
      elem->unknown_2a0.Normalize();
      elem->unknown_2f4 = elem->unknown_294;
      elem->unknown_2ac = elem->unknown_2a0;
      elem->unknown_2ac.x += param_7 * .5 - RandFloat() * param_7;
      elem->unknown_2ac.y += param_7 * .5 - RandFloat() * param_7;
      elem->unknown_2ac.z += param_7 * .5 - RandFloat() * param_7;
      elem->unknown_2ac.Normalize();
      elem->Update();

      elem->unknown_288 = (int)(RandFloat() * life_len_thresh + life_len);
      elem->unknown_28c = life_len + life_len_thresh;
      elem->unknown_2b8 = param_8;
      elem->unknown_2bc = param_9;
      elem->unknown_308 = (int)(RandFloat() * param_9 + param_8);
      elem->unknown_2c0 = param_10;
      elem->unknown_2d0 = (int)(elem->unknown_288 * param_11);
      elem->unknown_2d4 = (int)(elem->unknown_288 - elem->unknown_288 * param_12);
      elem->unknown_270 = color_start;
      elem->vis_flags |= VISF_0004;
      elem->unknown_2dc = color_start;
      elem->unknown_2e8 = color_end;
      elem->unknown_2c4 = (RandFloat() * (rotation_speed_max - rotation_speed_min) + rotation_speed_min) * .001;
      float grow_min = scale_grow_max > scale_grow_min ? scale_grow_min : scale_grow_max;
      float grow_max = scale_grow_max < scale_grow_min ? scale_grow_min : scale_grow_max;
      elem->unknown_2d8 = (RandFloat() * (grow_max - grow_min) + grow_min) * .001;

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
      max_out = emt->max_out;
      param_21 = emt->param_21;
      param_22 = emt->param_22;
      rotation_speed_min = emt->rotation_speed_min;
      rotation_speed_max = emt->rotation_speed_max;
      param_28 = emt->param_28;
      param_32 = emt->param_32;
      param_33 = emt->param_33;
      param_23 = emt->param_23;
      color_start = emt->color_start;
      color_end = emt->color_end;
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

                              //not 100%: LS3DF converts step to float again for the speed (fimul), our
                              // build reuses the conversion from the rotation (stack frame 4 bytes smaller);
                              // two stores of the scale are in another order
// LS3DF 0x1003fe40
void I3D_part_element::Tick(int time){
   if(!(frm_flags & FRMF_ON))
      return;
   unknown_300 += time;
   if(unknown_300 >= unknown_288){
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
      if(unknown_308 > 0){
         unknown_30c += step;
         if(unknown_30c >= unknown_308){
                              //new direction: the base direction, randomly changed
            unknown_30c = 0;
            unknown_308 = (int)(RandFloat() * unknown_2bc + unknown_2b8);
            unknown_2f4 = unknown_2ac;
            unknown_2ac = unknown_2a0;
            unknown_2ac.x += unknown_2c0 * .5 - RandFloat() * unknown_2c0;
            unknown_2ac.y += unknown_2c0 * .5 - RandFloat() * unknown_2c0;
            unknown_2ac.z += unknown_2c0 * .5 - RandFloat() * unknown_2c0;
            unknown_2ac.Normalize();
         }
      }
                              //turn around z
      S_quat rot_step;
      rot_step.Make(S_vector(0.0f, 0.0f, 1.0f), step * unknown_2c4);
                              //written out, not an inline GetRot: with one more inline call SetPos below
                              // is not inlined (inline budget)
      if(!(frm_flags & FRMF_0008)){
         frm_flags |= FRMF_0008;
         rot.Make(f_matrix);
      }
      SetRot(rot * rot_step);
                              //grow
      float scale_grow = step * unknown_2d8 + 1.0;
      SetScale(scale * scale_grow);
                              //fade in and out
      float alpha;
      if(unknown_300 < unknown_2d0)
         alpha = (float)unknown_300 / unknown_2d0;
      else
      if(unknown_300 > unknown_288 - unknown_2d4)
         alpha = (float)(unknown_288 - unknown_300) / unknown_2d4;
      else
         alpha = 1.0f;
      if(!IsAbsMrgZero(alpha - transparency)){
         transparency = alpha;
         vis_flags |= VISF_0004;
      }
                              //speed and color by the age
      unknown_304 = (unknown_2cc - unknown_2c8) / unknown_288 * unknown_300 + unknown_2c8;
      S_vector color = (unknown_2e8 - unknown_2dc) / (float)unknown_288 * (float)unknown_300 + unknown_2dc;
      if(!IsAbsMrgZero(color.x - unknown_270.x) || !IsAbsMrgZero(color.y - unknown_270.y) ||
         !IsAbsMrgZero(color.z - unknown_270.z)){
         unknown_270 = color;
         vis_flags |= VISF_0004;
      }
                              //move from the previous to the current direction
      float dir_ratio;
      if(unknown_308 > 0){
         int dir_time = unknown_308 < unknown_28c - unknown_300 ? unknown_308 : unknown_28c - unknown_300;
         dir_ratio = (float)unknown_30c / dir_time;
      }else
         dir_ratio = (float)unknown_300 / unknown_28c;
      S_vector dir = unknown_2ac * dir_ratio + unknown_2f4 * (1.0f - dir_ratio);
      SetPos(dir * (unknown_304 * step * .001) + *(S_vector*)f_matrix.m[3]);
   }
   Update();
}

//----------------------------

// LS3DF 0x100406c0
I3D_part_element_base::I3D_part_element_base(){
   unknown_1d4 = I3D_VISUAL_PART_BASE;
   unknown_270 = UnitVector;
   unknown_27c = true;
   rot_axis = 0;
   bbrd_mode = 3;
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
      rot_axis = pe->rot_axis;
      bbrd_mode = pe->bbrd_mode;
      sector = pe->sector;
      unknown_268 = pe->unknown_268;
      unknown_26c = pe->unknown_26c;
   }
   return I3D_OK;
}

//----------------------------

                              //not 100%: as I3D_object::m_AddFGroups: LS3DF calls C_list::push_back out of line
                              // in the first C_VBuffer::m_Lock (we inline it) and keeps lp on the stack (we need
                              // ebp); its sector search loop is not rotated; the calls and their order are the
                              // same
// LS3DF 0x10040820
void I3D_part_element_base::m_AddFGroups(){
   if(!mesh)
      return;
   if(vis_flags & VISF_MIRROR_COPY){
                              //mirrored copy: add the groups of the source in its sector and draw them by this
                              // visual
      I3D_part_element_base *src = (I3D_part_element_base*)unknown_08;
      unknown_26c = src->unknown_26c;
      if(src->GetSector())
         AddFGHlpStruct.sector = src->GetSector();
      else{
         for(I3D_frame *frm = src->parent; ; frm = frm->GetParent()){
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
      if(src->unknown_27c)
         ProductBillMatrix(AddFGHlpStruct.cam_pos, &unknown_224);
      return;
   }
   if(!(vis_flags & VISF_40000))
      UpdateWBoundProc();
   float dist_2 = (unknown_184.bsphere.pos - AddFGHlpStruct.cam_pos).Square();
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
      lp->unknown_0c = -1;
   }
                              //the last level of detail fades out; unlike I3D_object the range of the level
                              // before it is added whole
   if(lod_index == (int)mesh->num_lods - 1 && mlevel->lod_range > 0.0f){
      float fade_start = mlevel->lod_range * .5f;
      if(mesh->num_lods > 1)
         fade_start += mesh->lods[lod_index - 1]->lod_range;
      float scale = RSLodQuality * unknown_114;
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
   IDirect3DVertexBuffer8 *vb = lp->vertices.vb;
                              //locked when needed
   unsigned char *dst = NULL;
                              //UV animation of the mesh
   if(!IsAbsMrgZero(mesh->u_offset - lp->u_offset) || !IsAbsMrgZero(mesh->v_offset - lp->v_offset)){
      lp->UpdateUV(LODC_UV1, mlevel->num_vertices, src + offsetof(I3D_vertex_mesh, u), sizeof(I3D_vertex_mesh),
         mesh->u_offset, mesh->v_offset);
   }
                              //world matrix; with unknown_27c turned to the camera
   const S_matrix *m;
   if(unknown_27c){
      ProductBillMatrix(AddFGHlpStruct.cam_pos, &unknown_224);
      m = &unknown_224;
   }else
      m = &GetGeoMatrix();
                              //color and alpha of the element into all vertices
   if((vis_flags & VISF_0004) || changed || lp->alpha_dirty){
      lp->alpha_dirty = false;
      vis_flags &= ~VISF_0004;
      dst = lp->vertices.vbuf->m_Lock(base_index, 0);
      unsigned int color = I3D_particle_element_render::GetElementColor(this);
      unsigned int i;
      if(m_HardwareCaps & 1){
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
   if((renderCameraChanged || last_render != RenderNumberMinus1 || changed) && !(m_HardwareCaps & 1)){
      if(frm_flags & FRMF_CLIP){
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)m);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)1);
      }else{
         m_pD3DDevice8->SetStreamSource(0, mlevel->vertices.vb, mlevel->vertices.vbuf->m_Stride);
         m_pD3DDevice8->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)m);
         mlevel->vertices.vbuf->m_Unlock();
         SetVertexFormat(VF_TRANS);
         setNewClipState((CLIP_STATE)0);
      }
      m_pD3DDevice8->ProcessVertices(mlevel->vertices.base_index, base_index, num_verts, vb, D3DPV_DONOTCOPYDATA);
                              //vertex fog when the device has no table fog
      if(!(m_HardwareCaps & 4)){
         if(!dst)
            dst = lp->vertices.vbuf->m_Lock(base_index, 0);
         FogProcess(dst + offsetof(TLVERTEX, specular) + 3, (float*)(dst + offsetof(TLVERTEX, z)), sizeof(TLVERTEX),
            num_verts, AddFGHlpStruct.sector->fog_light, 0);
      }
   }
                              //add the face groups to the render list, in the element's sector
   RENDER_FG_HELP_STRUCT rfg;
   rfg.vis = this;
   rfg.clip = frm_flags & FRMF_CLIP;
   rfg.sector = sector ? sector : AddFGHlpStruct.sector;
   for(I3D_face_group *fg = mlevel->fgroups; fg; fg = fg->next){
      rfg.fgroup = fg;
      I3D_material *mat = fg->material;
      rfg.texture = (mat && (mat->mat_flags & MATF_TEXTURE)) ? mat->GetTexture() : NULL;
                              //opaque elements are sorted by texture, the others by depth
      if((unknown_26c & 1) && lod_fade * transparency >= 1.0f){
         rfg.sort_key = 0;
         if(rfg.texture)
            rfg.sort_key = rfg.texture->uid & 0x7fff;
         ++AddFGHlpStruct.num_opaque;
      }else{
         rfg.sort_key = (FloatToInt(view_depth) & 0x3fffffff) | 0x80000000;
         ++AddFGHlpStruct.num_alpha;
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
      I3D_part_element_base *src = (I3D_part_element_base*)unknown_08;
      lp = src->lods[src->unknown_20c];
      setNewCullState(D3DCULL_NONE);
      num_verts = mesh->lods[src->unknown_20c]->num_vertices;
   }else{
      lp = lods[unknown_20c];
      setNewCullState((mat && (mat->mat_flags & MATF_2SIDED)) ? D3DCULL_NONE : D3DCULL_CCW);
      num_verts = mesh->lods[unknown_20c]->num_vertices;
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
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)0);
      }else
         setNewAlphaState((ALPHA_STATE)0);
      m_pD3DDevice8->SetTexture(0, NULL);
   }else{
                              //opaque as in m_AddFGroups
      if((unknown_26c & 1) && lod_fade * transparency >= 1.0f)
         setNewAlphaState((ALPHA_STATE)0);
      else
      if(unknown_26c & PEF_ALPHA_MASK){
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)0);
      }else{
         m_pD3DDevice8->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
         zwrite_off = 1;
         setNewAlphaState((ALPHA_STATE)1);
         setNewBlendState((BLEND_STATE)1);
      }
      if(fg->texture)
         m_pD3DDevice8->SetTexture(0, fg->texture->d3d_texture);
      else
         m_pD3DDevice8->SetTexture(0, NULL);
   }
   if(m_HardwareCaps & 1){
                              //with unknown_27c the matrix turned to the camera (made by m_AddFGroups)
      const S_matrix *m = unknown_27c ? &unknown_224 : &GetGeoMatrix();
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

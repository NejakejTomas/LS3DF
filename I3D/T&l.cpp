// Vertex transform and lighting helpers (LS3DF.dll, game 1.2). The file name follows LS3D's T&l.obj.

#include <assert.h>
#include "I3D\I3d_math.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_light.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_dummy.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_driver.h"
#include "I3D\render.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_material.h"
#include "IGraph\ITexture.h"

                              //constants for the __asm code of this file (in .data, not compiler constants; LS3D
                              // names)
                              //Float128: 255 when the device has no D3DTOP_MODULATE2X (IGraph::Init)
float Float128 = 128.0f;      //LS3DF 0x100a9470
float Float2 = 2.0f;          //LS3DF 0x100a9474
float Float05 = .5f;          //LS3DF 0x100a9478
float Float1 = 1.0f;          //LS3DF 0x100a947c

S_vector *pCurrentVert;       //LS3DF 0x101c4d40, mesh vertex being lit (position, normal; LS3D name)
unsigned int AlphaDWord;      //LS3DF 0x101c4d70, alpha of the lit object in the top byte (LS3D name)
                              //explicitly initialized: LS3DF has them after the other globals, in this order
unsigned int GlobalLightCount = 0;  //LS3DF 0x101c5000, used entries of the vertex lights (LS3D name)
I3D_sector *pCurrentSector = NULL;  //LS3DF 0x101c5004, set by LightingSetSector (LS3D name)

                              //LightingProcess state (LS3D has them static; names are guesses)
static int light_index;       //LS3DF 0x101c4d20, entry of the vertex lights for current_light
static float light_power;     //LS3DF 0x101c4d5c, how much current_light lights the object
static I3D_light *current_light; //LS3DF 0x101c4d60

#define MAX_VERTEX_LIGHTS     8     //the strongest lights light the vertices of an object

                              //light prepared for the vertices of one object, in the object's space (name is
                              // a guess)
struct S_vertex_light{
   S_vector pos;              //+0x00, point and spot lights
   float unused_0c;
   S_vector dir;              //+0x10, spot and directional lights: direction to the light
   float unused_1c;
   S_vector color;            //+0x20, light color * object_diffuse
   float unused_2c;
   float range_n;             //+0x30
   float range_f;             //+0x34
   float range_f_2;           //+0x38, range_f squared
   float r_range_delta;       //+0x3c, 1 / (range_f - range_n), or the difference if not positive
   I3D_light *light;          //+0x40
   float power;               //+0x44, how much the light lights the object
   unsigned char unknown_48[8];
                              //LS3DF's dynamic initializer of vertex_lights clears these three floats (maybe they
                              // were the w of S_vector4 members with a constructor that does it)
   S_vertex_light(): unused_0c(0.0f), unused_1c(0.0f), unused_2c(0.0f){}
};

// LS3DF 0x10065a10 `dynamic initializer for 'vertex_lights''
static S_vertex_light vertex_lights[MAX_VERTEX_LIGHTS];  //LS3DF 0x101c4d80
                              //ambient light + emissive color of the lit object (LS3D name); defined after
                              // vertex_lights: LS3DF's dynamic initializers are in this order
// LS3DF 0x10065a30 `dynamic initializer for 'GlobalAmbientEmissive''
S_vector4 GlobalAmbientEmissive(0.0f, 0.0f, 0.0f, 0.0f);   //LS3DF 0x101c4d30

//----------------------------

// LS3DF 0x10065a60
void LightingSetSector(I3D_sector *sct){
   pCurrentSector = sct;
}

//----------------------------
                              //entry of vertex_lights for a light of the given power: a free one, the first
                              // weaker one, or -1
static inline int GetLightIndex(float power){
   if(GlobalLightCount < MAX_VERTEX_LIGHTS)
      return ++GlobalLightCount - 1;
   for(unsigned int i = 0; i < GlobalLightCount; i++){
      if(vertex_lights[i].power < power)
         return i;
   }
   return -1;
}

//----------------------------

                              //__asm: LS3DF's vertex loop is hand-written (FPU stack, sign tests on the
                              // float's bytes, float compares as integers, aligned labels); inlined twice
                              // with the color in eax
#pragma warning(disable:4035)
                              //color of the vertex at pCurrentVert lit by vertex_lights and the ambient light
static inline unsigned int LightVertex(){
   float tmp;
   __asm{
      mov ecx, GlobalLightCount
      lea esi, vertex_lights
      mov edi, pCurrentVert
      fld dword ptr GlobalAmbientEmissive
      fld dword ptr GlobalAmbientEmissive+4
      fld dword ptr GlobalAmbientEmissive+8
      cmp ecx, 0
      jnz l_loop
      jmp l_done
      ALIGN 16
   l_loop:
      mov edx, [esi+40h]
      mov eax, [edx+154h]
      cmp al, 3
      je l_dir
      cmp al, 1
      je l_point
      cmp al, 2
      je l_spot
      jmp l_next
      ALIGN 16
   l_dir:
                              //directional: normal . dir
      fld dword ptr [esi+10h]
      fmul dword ptr [edi+0Ch]
      fld dword ptr [esi+14h]
      fmul dword ptr [edi+10h]
      faddp st(1), st
      fld dword ptr [esi+18h]
      fmul dword ptr [edi+14h]
      faddp st(1), st
      fst tmp
      test byte ptr tmp+3, 80h
      jz l_add
      fstp tmp
      jmp l_next
      ALIGN 16
   l_point:
                              //point: normal . to the light / distance, fading out from range_n to range_f
      sub esp, 0Ch
      fld dword ptr [esi]
      fsub dword ptr [edi]
      fstp dword ptr [esp]
      fld dword ptr [esi+4]
      fsub dword ptr [edi+4]
      fstp dword ptr [esp+4]
      fld dword ptr [esi+8]
      fsub dword ptr [edi+8]
      fstp dword ptr [esp+8]
      fld dword ptr [esp]
      fmul dword ptr [edi+0Ch]
      fld dword ptr [esp+4]
      fmul dword ptr [edi+10h]
      faddp st(1), st
      fld dword ptr [esp+8]
      fmul dword ptr [edi+14h]
      faddp st(1), st
      fst tmp
      test byte ptr tmp+3, 80h
      jnz l_point_out
      fld dword ptr [esp]
      fmul st(0), st
      fld dword ptr [esp+4]
      fmul st(0), st
      faddp st(1), st
      fld dword ptr [esp+8]
      fmul st(0), st
      faddp st(1), st
      fst tmp
      mov eax, [esi+38h]
      cmp eax, tmp
      jl l_point_far
      fsqrt
      fst tmp
      mov eax, [esi+30h]
      cmp eax, tmp
      jge l_point_near
      fld dword ptr [esi+34h]
      fsub st, st(1)
      fmul dword ptr [esi+3Ch]
      fmulp st(2), st
   l_point_near:
      fdivp st(1), st
      add esp, 0Ch
      jmp l_add
   l_point_far:
      fstp st(0)
   l_point_out:
      fstp tmp
      add esp, 0Ch
      jmp l_next
      ALIGN 16
   l_spot:
                              //spot: as point, times the cone factor
      sub esp, 10h
      fld dword ptr [esi]
      fsub dword ptr [edi]
      fstp dword ptr [esp]
      fld dword ptr [esi+4]
      fsub dword ptr [edi+4]
      fstp dword ptr [esp+4]
      fld dword ptr [esi+8]
      fsub dword ptr [edi+8]
      fstp dword ptr [esp+8]
      fld dword ptr [esp]
      fmul dword ptr [edi+0Ch]
      fld dword ptr [esp+4]
      fmul dword ptr [edi+10h]
      faddp st(1), st
      fld dword ptr [esp+8]
      fmul dword ptr [edi+14h]
      faddp st(1), st
      fst tmp
      test byte ptr tmp+3, 80h
      jnz l_spot_out3
      fld dword ptr [esp]
      fmul st(0), st
      fld dword ptr [esp+4]
      fmul st(0), st
      faddp st(1), st
      fld dword ptr [esp+8]
      fmul st(0), st
      faddp st(1), st
      fst tmp
      mov eax, [esi+38h]
      cmp eax, tmp
      jl l_spot_out2
      fsqrt
      fst tmp
      mov eax, [esi+30h]
      cmp eax, tmp
      jge l_spot_near
      fld dword ptr [esi+34h]
      fsub st, st(1)
      fmul dword ptr [esi+3Ch]
      fmulp st(2), st
   l_spot_near:
                              //cos of the angle between the light's direction and the vertex
      fld Float1
      fdiv st, st(1)
      fstp dword ptr [esp+0Ch]
      fld dword ptr [esi+10h]
      fmul dword ptr [esp]
      fld dword ptr [esi+14h]
      fmul dword ptr [esp+4]
      faddp st(1), st
      fld dword ptr [esi+18h]
      fmul dword ptr [esp+8]
      faddp st(1), st
      fmul dword ptr [esp+0Ch]
      fst tmp
      test byte ptr tmp+3, 80h
      jnz l_spot_out1
      mov eax, [edx+1A0h]
      cmp eax, tmp
      jae l_spot_out1
      mov eax, [edx+1B0h]
      cmp eax, tmp
      jle l_spot_in
      fld st(0)
      fsub dword ptr [edx+1A0h]
      fmul dword ptr [edx+1C0h]
      fmulp st(3), st
   l_spot_in:
      fstp st(0)
      fstp tmp
      fmul dword ptr [esp+0Ch]
      add esp, 10h
      jmp l_add
   l_spot_out1:
      fstp st(0)
   l_spot_out2:
      fstp st(0)
   l_spot_out3:
      fstp tmp
      add esp, 10h
      jmp l_next
      ALIGN 16
   l_add:
                              //add color * intensity if the intensity is not about 0
      fst tmp
      cmp tmp, MRG_ZERO_BITMASK
      jl l_add_skip
      fld dword ptr [esi+20h]
      fmul st, st(1)
      faddp st(4), st
      fld dword ptr [esi+24h]
      fmul st, st(1)
      faddp st(3), st
      fld dword ptr [esi+28h]
      fmul st, st(1)
      faddp st(2), st
   l_add_skip:
      fstp tmp
   l_next:
      dec ecx
      cmp ecx, 0
      jz l_done
      add esi, SIZE S_vertex_light
      jmp l_loop
   l_done:
                              //the color: alpha, then b, g, r clamped to 255
      mov eax, AlphaDWord
      fmul Float128
      xor edx, edx
      fistp tmp
      mov ecx, tmp
      test ecx, 0FFFFFF00h
      jz l_b
      mov ecx, 0FFh
   l_b:
      or eax, ecx
      fmul Float128
      xor edx, edx
      fistp tmp
      mov ecx, tmp
      test ecx, 0FFFFFF00h
      jz l_g
      mov ecx, 0FFh
   l_g:
      shl ecx, 8
      or eax, ecx
      fmul Float128
      xor edx, edx
      fistp tmp
      mov ecx, tmp
      test ecx, 0FFFFFF00h
      jz l_r
      mov ecx, 0FFh
   l_r:
      shl ecx, 10h
      or eax, ecx
   }
}
#pragma warning(default:4035)

//----------------------------

// LS3DF 0x10065a70
bool LightingProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, void *src, unsigned int src_stride,
   I3D_object *obj, const S_matrix &m, unsigned int light_mode, bool changed, lod *lp){

                              //unused (a guess): naming the 16-byte aligned AddFGHlpStruct takes ebx away from
                              // this function, as in LS3DF (docs/todo-after-matching.md)
   ADD_FG_HELP_STRUCT &hlp = AddFGHlpStruct;
   if(!mlevel || !mlevel->fgroups)
      return false;
   GlobalAmbientEmissive.x = 0.0f;
   GlobalAmbientEmissive.y = 0.0f;
   GlobalAmbientEmissive.z = 0.0f;
                              //function-local static: VC6 adds a guard bit and an empty destructor registered
                              // with atexit (as LS3DF)
   static S_vector object_diffuse;  //LS3DF 0x101c4d50, lightness * diffuse color of the material
   object_diffuse.z = object_diffuse.y = object_diffuse.x = obj->lightness;
   I3D_material *mat = mlevel->fgroups->material;
   if(mat){
      AlphaDWord = FloatToInt(obj->lod_fade * obj->transparency * mat->alpha * 255.0f) << 24;
      if(!(mlevel->level_flags & MLF_TEXTURE) || (mlevel->level_flags & MLF_MAT_08000000)){
         object_diffuse.x *= mat->diffuse.x;
         object_diffuse.y *= mat->diffuse.y;
         object_diffuse.z *= mat->diffuse.z;
      }
   }else
      AlphaDWord = FloatToInt(obj->lod_fade * obj->transparency * 255.0f) << 24;

   if(!(obj->vis_flags & VISF_40000))
      obj->UpdateWBoundProc();
   S_vector obj_pos = obj->bound_volume_w.bsphere.pos;
   float obj_radius = obj->bound_volume_w.bsphere.radius;
   float scale = m.GetUScale();
                              //choose the strongest lights; sum the ambient lights
   int num_lights = pCurrentSector->lights.size();
   unsigned int change_sum = 0;
   GlobalLightCount = 0;
   I3D_light *const *lights = pCurrentSector->lights.begin();
   for(; num_lights; num_lights--, lights++){
      current_light = *lights;
      if(!(current_light->mode & light_mode) || !(current_light->frm_flags & FRMF_ON))
         continue;
      if(IsAbsMrgZero(current_light->power))
         continue;
      switch(current_light->ltype){
      case I3DLIGHT_NULL:
      case I3DLIGHT_FOG_EXP2:
         continue;

      case I3DLIGHT_AMBIENT:
         GlobalAmbientEmissive += current_light->scaled_color * obj->lightness;
         change_sum += current_light->change_count;
         break;

      case I3DLIGHT_SPOT:
         {
            S_vector dir = obj_pos - current_light->spot_pos;
            float dist_2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
            float range = obj_radius + current_light->spot_radius_scaled;
            if(range * range <= dist_2)
               break;
            light_power = current_light->GetPower() / (float)sqrt(dist_2);
            light_index = GetLightIndex(light_power);
            if(light_index < 0)
               break;
            vertex_lights[light_index].light = current_light;
            vertex_lights[light_index].power = light_power;
            vertex_lights[light_index].dir = -current_light->world_dir.RotateByMatrix(m);
            vertex_lights[light_index].dir.Normalize();
            vertex_lights[light_index].pos = current_light->world_pos * m;
            vertex_lights[light_index].range_n = scale * current_light->range_n_scaled;
            vertex_lights[light_index].range_f = scale * current_light->range_f_scaled;
            vertex_lights[light_index].r_range_delta = vertex_lights[light_index].range_f -
               vertex_lights[light_index].range_n;
            if(vertex_lights[light_index].r_range_delta > 0.0f)
               vertex_lights[light_index].r_range_delta = 1.0f / vertex_lights[light_index].r_range_delta;
            vertex_lights[light_index].color = object_diffuse * current_light->scaled_color;
            vertex_lights[light_index].range_f_2 = vertex_lights[light_index].range_f *
               vertex_lights[light_index].range_f;
         }
         break;

      case I3DLIGHT_POINT:
         {
            const S_matrix &lm = current_light->GetMatrix();
            S_vector dir = obj_pos - lm(3);
            float dist_2 = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
            float range = obj_radius + current_light->range_f_scaled;
            if(range * range <= dist_2)
               break;
            light_power = current_light->GetPower() / (float)sqrt(dist_2);
            light_index = GetLightIndex(light_power);
            if(light_index < 0)
               break;
            vertex_lights[light_index].light = current_light;
            vertex_lights[light_index].power = light_power;
            vertex_lights[light_index].pos = current_light->world_pos * m;
            vertex_lights[light_index].range_n = scale * current_light->range_n_scaled;
            vertex_lights[light_index].range_f = scale * current_light->range_f_scaled;
            vertex_lights[light_index].r_range_delta = vertex_lights[light_index].range_f -
               vertex_lights[light_index].range_n;
            if(vertex_lights[light_index].r_range_delta > 0.0f)
               vertex_lights[light_index].r_range_delta = 1.0f / vertex_lights[light_index].r_range_delta;
            vertex_lights[light_index].color = object_diffuse * current_light->scaled_color;
            vertex_lights[light_index].range_f_2 = vertex_lights[light_index].range_f *
               vertex_lights[light_index].range_f;
         }
         break;

      case I3DLIGHT_DIRECTIONAL:
         light_power = current_light->GetPower();
         light_index = GetLightIndex(light_power);
         if(light_index < 0)
            break;
         vertex_lights[light_index].light = current_light;
         vertex_lights[light_index].power = light_power;
         vertex_lights[light_index].dir = -current_light->world_dir.RotateByMatrix(m);
         vertex_lights[light_index].dir.Normalize();
         vertex_lights[light_index].color = object_diffuse * current_light->scaled_color;
         break;
      }
   }
                              //light the vertices again only if the lights changed
   if(GlobalLightCount > 0){
      for(unsigned int i = GlobalLightCount; i--; )
         change_sum += vertex_lights[i].light->change_count;
      change_sum *= GlobalLightCount;
   }
   int &lights_hash = (obj->vis_flags & VISF_0010) ? obj->lods[0]->lights_hash : obj->lods[obj->curr_lod]->lights_hash;
   if(!((changed && (GlobalLightCount || change_sum <= 0)) || change_sum != (unsigned int)lights_hash))
      return false;
   lights_hash = change_sum;
   if(mat){
      if(!(mlevel->level_flags & MLF_TEXTURE) || (mlevel->level_flags & MLF_MAT_08000000)){
         GlobalAmbientEmissive.x *= mat->ambient.x;
         GlobalAmbientEmissive.y *= mat->ambient.y;
         GlobalAmbientEmissive.z *= mat->ambient.z;
      }
      GlobalAmbientEmissive.x += mat->emissive.x;
      GlobalAmbientEmissive.y += mat->emissive.y;
      GlobalAmbientEmissive.z += mat->emissive.z;
   }
   unsigned char *dst_ptr = (unsigned char*)dst;
   pCurrentVert = (S_vector*)src;
   if(obj->vis_flags & VISF_LIGHT_AVERAGE){
                              //one color for all vertices: the average
      unsigned int sum_r = 0, sum_g = 0, sum_b = 0;
      for(unsigned int i = mlevel->num_vertices; i; i--){
         unsigned int color = LightVertex();
         sum_r += (color >> 16) & 0xff;
         sum_g += (color >> 8) & 0xff;
         sum_b += color & 0xff;
         pCurrentVert = (S_vector*)((unsigned char*)pCurrentVert + src_stride);
      }
      unsigned int num_verts = mlevel->num_vertices;
      unsigned int r = min(255, sum_r / num_verts);
      unsigned int g = min(255, sum_g / num_verts);
      unsigned int b = min(255, sum_b / num_verts);
      unsigned int color = (((r << 8) | g) << 8) | b | AlphaDWord;
      for(; num_verts; num_verts--){
         *(unsigned int*)dst_ptr = color;
         dst_ptr += dst_stride;
      }
   }else{
      for(unsigned int i = mlevel->num_vertices; i; i--){
         *(unsigned int*)dst_ptr = LightVertex();
         dst_ptr += dst_stride;
         pCurrentVert = (S_vector*)((unsigned char*)pCurrentVert + src_stride);
      }
   }
   if(lp){
      lp->alpha = ((unsigned char*)&AlphaDWord)[3];
      lp->alpha_dirty = false;
   }
   return true;
}

//----------------------------

// LS3DF 0x10066b50
void TransparencyProcess(void *dst, unsigned int dst_stride, I3D_mesh_level *mlevel, I3D_object *obj, lod *lp){
   if(!mlevel || !mlevel->fgroups)
      return;
   I3D_material *mat = mlevel->fgroups->material;
   unsigned char alpha;
   if(mat)
      alpha = (unsigned char)FloatToInt(obj->lod_fade * obj->transparency * mat->alpha * 255.0f);
   else
      alpha = (unsigned char)FloatToInt(obj->lod_fade * obj->transparency * 255.0f);
   lp->alpha_dirty = false;
   if(alpha == lp->alpha)
      return;
   lp->alpha = alpha;
                              //alpha byte of the diffuse colors
   unsigned char *p = (unsigned char*)dst + 3;
   for(unsigned int i = mlevel->num_vertices; i; i--, p += dst_stride)
      *p = alpha;
}

//----------------------------
                              //texel callback of the shadow rays of VertexLightingProcess (TCF_COLORKEY): a
                              // transparent face filters the light; user is the light filter (starts as 1, 1, 1),
                              // multiplied by 1 - alpha and tinted by the texel color (the diffuse color without
                              // texture pixels); alpha under .1 lets the light through, over .95 stops it
                              //ours (todo): inline weight (264 units; 126 to 144 of these work) that makes VC6
                              // call the S_vector constructor of the last product as LS3DF and LS3D do; what
                              // the original had there is not known
static inline void TexelCallbackPad(){
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
   ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0); ((void)0);
}

// LS3DF 0x10066be0
int I3DAPI TexelCallback(const S_vector&, float, I3D_frame*, void *user, void *data){
   TexelCallbackPad();
                              //user: the light filter (S_vector)
   S_vector &filter = *(S_vector*)user;
   const S_col_texel *texel = (const S_col_texel*)data;
   const I3D_material *mat = texel->material;
   const ITexture *tex = mat->texture;
   if(tex && tex->pixels){
      float u = texel->u, v = texel->v;
      unsigned int x = min((unsigned int)(int)(u * tex->size_x), tex->size_x - 1u);
      unsigned int y = min((unsigned int)(int)(v * tex->size_y), tex->size_y - 1u);
                              //pixels read through mat->texture (a guess, as TestColTexel)
      const unsigned char *pixel = (const unsigned char*)&mat->texture->pixels[tex->size_x * y + x];
      S_vector color;
      color = S_vector(pixel[1] * (1.0f / 255.0f), pixel[2] * (1.0f / 255.0f), pixel[3] * (1.0f / 255.0f));
      float alpha;
      if(mat->GetMatFlags() & MATF_80000000)
         alpha = color.GetBrightness();
      else
         alpha = pixel[0] * (1.0f / 255.0f);
      alpha *= mat->alpha;
      if(alpha < .1)
         return COL_TEXEL_TRANSPARENT;
      if(alpha > .95)
         return COL_TEXEL_SOLID_END;
      float inv_alpha = 1.0 - alpha;
      filter *= inv_alpha;
      filter += filter * color * alpha;
      return COL_TEXEL_SOLID;
   }
   S_vector diffuse = mat->diffuse;
   float alpha = mat->alpha;
   if(alpha < .1)
      return COL_TEXEL_TRANSPARENT;
   if(alpha > .95)
      return COL_TEXEL_SOLID_END;
   float inv_alpha = 1.0 - alpha;
   filter *= inv_alpha;
   filter += filter * diffuse * alpha;
   return COL_TEXEL_SOLID;
}

//----------------------------

                              //distance of the shadow ray's start from the surface, along the normal
#define SHADOW_RAY_OFFSET     .0075f

                              //guesses (docs/todo-after-matching.md): lp = *lights in the spot case (LS3DF
                              // reads the light again after the __asm), the hit test written by members
                              // (operand orders of the three dir sums) and the 12 asserts (invented: their
                              // count gives LS3DF's inline decisions, 8 to 17 work)
// LS3DF 0x10066e90
void VertexLightingProcess(S_vector &color, S_vector pos, S_vector normal, I3D_material *mat, I3D_scene *scene,
   unsigned int flags, bool *shadowed, I3D_frame *frm, int lod){

   assert(pCurrentSector);
   S_vector mat_ambient, mat_diffuse, mat_emissive;
   if(mat){
      mat_emissive = mat->GetEmissive();
      if(!(mat->GetMatFlags() & MATF_TEXTURE) || (mat->GetMatFlags() & MATF_08000000)){
         mat_ambient = mat->GetAmbient();
         mat_diffuse = mat->GetDiffuse();
      }else{
         mat_ambient.x = mat_ambient.y = mat_ambient.z = 1.0f;
         mat_diffuse = mat_ambient;
      }
   }else{
      mat_ambient.x = mat_ambient.y = mat_ambient.z = 1.0f;
      mat_emissive.Zero();
      mat_diffuse = mat_ambient;
   }
   S_vector light_sum(0.0f, 0.0f, 0.0f);
   S_vector ambient_sum(0.0f, 0.0f, 0.0f);
                              //shadow rays tested and the ones that hit something
   unsigned int num_hits = 0;
   unsigned int num_tests = 0;
                              //light of the current light, start and direction of its shadow ray
   S_vector light_color, from, dir;
   I3D_light *const *lights = pCurrentSector->GetLights().begin();
   int num_lights = pCurrentSector->GetLights().size();
   for(; num_lights; num_lights--, lights++){
      assert(*lights);
      if(!((*lights)->mode & I3DLIGHTMODE_LIGHTMAP) || !(*lights)->IsOn())
         continue;
      if(IsAbsMrgZero((*lights)->power))
         continue;
      unsigned int col_flags = TCF_EXTRA_SECTOR_2 | TCF_FORCE2SIDE | TCF_COLORKEY | TCF_IGNORE_NEARER;
      if(lod > 0)
         col_flags = TCF_EXTRA_SECTOR_2 | TCF_LOD_FRAME | TCF_FORCE2SIDE | TCF_COLORKEY | TCF_IGNORE_NEARER;
      I3D_light *lp = *lights;
                              //bug of the original: a light type above 7 (I3DLIGHT_8) skips the switch and uses
                              // the values of the previous light (docs/original-bugs.md)
      switch(lp->GetLightType()){
      case I3DLIGHT_NULL:
      case I3DLIGHT_FOG:
      case I3DLIGHT_FOG_EXP:
      case I3DLIGHT_FOG_EXP2:
         continue;

      case I3DLIGHT_AMBIENT:
         ambient_sum += lp->scaled_color;
         continue;

      case I3DLIGHT_POINT:
         {
            S_vector light_pos = lp->world_pos;
            S_vector to_light = light_pos - pos;
            float dist_2 = to_light.Square();
            if(dist_2 > lp->range_f_scaled_2)
               continue;
            float cos_a = normal.Dot(to_light);
            if(cos_a <= 0.0f)
               continue;
            assert(dist_2 > 0.0f);
            float dist = (float)sqrt(dist_2);
            assert(dist > 0.0f);
            cos_a /= dist;
            if(dist <= lp->range_n_scaled)
               light_color = lp->scaled_color * cos_a;
            else
               light_color = lp->scaled_color * cos_a * (lp->range_f_scaled - dist) / lp->range_delta;
            from = pos + normal * SHADOW_RAY_OFFSET;
            dir = light_pos - from;
         }
         break;

      case I3DLIGHT_SPOT:
         {
            S_vector light_dir = -lp->world_dir;
            S_vector light_pos = lp->world_pos;
            dir = light_pos - pos;
            float dist_2 = dir.Square();
            if(dist_2 > lp->range_f_scaled_2)
               continue;
            float cos_a = normal.Dot(dir);
            if(cos_a <= 0.0f)
               continue;
            float dist = (float)sqrt(dist_2);
            if(IsMrgZeroLess(dist))
               continue;
            assert(dist > 0.0f);
            lp = *lights;
            float power = (dist > lp->range_n_scaled) ? (lp->range_f_scaled - dist) / lp->range_delta : 1.0f;
            float r_dist = 1.0 / dist;
                              //cos of the angle between the light's direction and the point
            float cos_cone = light_dir.Dot(dir) * r_dist;
            if(cos_cone <= lp->cos_cone_out)
               continue;
            assert(power >= 0.0f);
            if(cos_cone <= lp->cos_cone_in)
               power = (cos_cone - lp->cos_cone_out) * lp->cone_k * power;
            light_color = lp->scaled_color * power * cos_a * r_dist;
            from = pos + normal * SHADOW_RAY_OFFSET;
            dir = light_pos - from;
         }
         break;

      case I3DLIGHT_DIRECTIONAL:
         {
            S_vector light_dir = lp->world_dir;
            float cos_a = normal.Dot(light_dir);
            if(cos_a >= 0.0f)
               continue;
            cos_a = -cos_a;
            assert(cos_a > 0.0f);
            light_color = lp->scaled_color * cos_a;
            from = pos + normal * SHADOW_RAY_OFFSET;
            dir = -light_dir;
            col_flags |= TCF_RAY;
         }
         break;
      }
      if(scene && (flags & VLPF_SHADOWS) && (lp->mode & I3DLIGHTMODE_LM_SHADOW)){
         if(IsAbsMrgZero(light_color.x + light_color.y + light_color.z))
            continue;
         num_tests++;
         assert(num_hits < num_tests);
                              //filtered by transparent faces (TexelCallback)
         S_vector filter(1.0f, 1.0f, 1.0f);
         float hit_dist;
         S_vector hit_normal;
         I3D_frame *hit = scene->TestColGeo(from, dir, col_flags, &hit_dist, &hit_normal, NULL, &filter,
            TexelCallback, (lod > 0) ? frm : NULL, lod);
                              //billboards cast no shadow
         if(hit && !(hit->GetType() == FRAME_VISUAL && ((I3D_visual*)hit)->GetVisualType() == I3D_VISUAL_BILLBOARD)){
            assert(hit_dist >= 0.0f);
            dir.Normalize();
            float d = hit_normal.x * dir.x + hit_normal.y * dir.y + hit_normal.z * dir.z;
            if(d >= 0.0f)
               num_hits++;
         }
         light_color.x = filter.x * light_color.x;
         light_color.y = filter.y * light_color.y;
         light_color.z = filter.z * light_color.z;
      }
      light_sum += light_color;
   }
   assert(num_hits <= num_tests);
   if(shadowed && num_hits > 0 && num_hits == num_tests){
                              //in full shadow: magenta, filled in by the neighbor pixels
      color = S_vector(1.0f, 0.0f, 1.0f);
      *shadowed = true;
      return;
   }
   color = mat_ambient * ambient_sum + mat_diffuse * light_sum + mat_emissive;
   float max_c = max(color.x, max(color.y, color.z));
   if(max_c > 2.0){
                              //keep the hue
      color /= max_c;
      color *= 2.0f;
   }
   if(color.x < 0.0f)
      color.x = 0.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   assert(color.x >= 0.0f);
   assert(color.y >= 0.0f && color.z >= 0.0f);
   if(shadowed)
      *shadowed = false;
}

//----------------------------
                              //__asm: modes 0 and 1 are hand-written loops in LS3DF (FPU stack code, float bit
                              // tests, aligned labels); a function with __asm is not optimized by VC6, which
                              // gives the code of the other modes; the names of the locals decide their stack
                              // slots (docs/codegen.md)
// LS3DF 0x10067d20
void EnvProcess(void *dst, unsigned int dst_stride, void *src, unsigned int src_stride, unsigned int num,
   S_vector &cam_pos, const S_matrix &m, float scale, float u_offset, float v_offset, int mode, I3D_frame *frm){
   switch(mode){
   case 0:
                              //sphere mapping by the camera direction reflected on the normal (u from x, v from
                              // y; z gives the size of the sphere's circle)
      {
         S_vector n;
         float dump;          //for popping the FPU stack
         __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      ALIGN 16
   e0_loop:
                              //dir = cam_pos - world position
      mov edx, cam_pos
      fld dword ptr [edx+8]
      fld dword ptr [edx+4]
      fld dword ptr [edx]
      mov edx, m
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fsubp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fsubp st(2), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fsubp st(3), st
                              //n = normal rotated by m; k = 2 * (n . dir)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fst dword ptr n
      fmul st, st(1)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fst dword ptr n+4
      fmul st, st(3)
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fst dword ptr n+8
      fmul st, st(4)
      faddp st(1), st
      fmul Float2
                              //r = n * k - dir
      fld dword ptr n
      fmul st, st(1)
      fsub st, st(2)
      fxch st(2)
      fstp dump
      fld dword ptr n+4
      fmul st, st(1)
      fsub st, st(3)
      fxch st(3)
      fstp dump
      fld dword ptr n+8
      fmul st, st(1)
      fsub st, st(4)
      fxch st(4)
      fcompp
                              //normalize r
      fld st(0)
      fmul st(0), st
      fld st(2)
      fmul st(0), st
      faddp st(1), st
      fld st(3)
      fmul st(0), st
      faddp st(1), st
      fsqrt
      fld Float1
      fdivr st(1), st
      fxch st(1)
      fmul st(2), st
      fmul st(3), st
      fmulp st(4), st
                              //r.z + 1 = 0: the middle of the map
      fadd st(3), st
      fxch st(3)
      fst dump
      cmp dump, 322BCC77h
      jl e0_center
                              //u, v = r.xy / (sqrt(r.z + 1) * scale) + .5 + offset
      fsqrt
      fmul scale
      fdivr st, st(3)
      fmul st(1), st
      fchs
      fmulp st(2), st
      fadd Float05
      fadd u_offset
      fstp dword ptr [edi]
      fadd Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      fstp dump
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e0_loop
      jmp e0_end
      ALIGN 16
   e0_center:
      fcompp
      fld Float05
      fadd u_offset
      fstp dword ptr [edi]
      fstp dump
      fld Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      fstp dump
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e0_loop
      ALIGN 16
   e0_end:
         }
      }
      break;
   case 1:
                              //as mode 0, but v from z and the size from y
      {
         S_vector n;
         float dump;          //for popping the FPU stack
         __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      ALIGN 16
   e1_loop:
      mov edx, cam_pos
      fld dword ptr [edx+8]
      fld dword ptr [edx+4]
      fld dword ptr [edx]
      mov edx, m
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fsubp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fsubp st(2), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fsubp st(3), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fst dword ptr n
      fmul st, st(1)
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fst dword ptr n+4
      fmul st, st(3)
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fst dword ptr n+8
      fmul st, st(4)
      faddp st(1), st
      fmul Float2
      fld dword ptr n
      fmul st, st(1)
      fsub st, st(2)
      fxch st(2)
      fstp dump
      fld dword ptr n+4
      fmul st, st(1)
      fsub st, st(3)
      fxch st(3)
      fstp dump
      fld dword ptr n+8
      fmul st, st(1)
      fsub st, st(4)
      fxch st(4)
      fcompp
      fld st(0)
      fmul st(0), st
      fld st(2)
      fmul st(0), st
      faddp st(1), st
      fld st(3)
      fmul st(0), st
      faddp st(1), st
      fsqrt
      fld Float1
      fdivr st(1), st
      fxch st(1)
      fmul st(2), st
      fmul st(3), st
      fmulp st(4), st
                              //r.y + 1 = 0: the middle of the map
      fadd st(2), st
      fxch st(2)
      fst dump
      cmp dump, 322BCC77h
      jl e1_center
                              //u, v = r.xz / (sqrt(r.y + 1) * scale) + .5 + offset
      fsqrt
      fmul scale
      fdivr st, st(2)
      fmul st(1), st
      fmulp st(3), st
      fadd Float05
      fadd u_offset
      fstp dword ptr [edi]
      fstp dump
      fadd Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      add edi, dst_stride
      add esi, src_stride
      dec ecx
      jnz e1_loop
      jmp e1_end
      ALIGN 16
   e1_center:
      fcompp
      fld Float05
      fadd u_offset
      fstp dword ptr [edi]
      fcompp
      fld Float05
      fadd v_offset
      fstp dword ptr [edi+4]
      add edi, dst_stride
      add esi, src_stride
      dec ecx
                              //bug of the original: continues in the loop of mode 0
      jnz e0_loop
   e1_end:
         }
      }
      break;
   case 2:
                              //planar mappings: 2 coordinates of the world position; renderState[RS_FREE_VRAM_VB] is a float
                              // scale here (1.0 after I3D_driver::Init)
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.x * factor;
            ((float*)dst)[1] = world_pos.z * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 3:
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.y * factor;
            ((float*)dst)[1] = world_pos.z * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 4:
      {
         float size = *(float*)&renderState[RS_FREE_VRAM_VB];
         float factor = size * scale * .3535534f;
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector world_pos = pos_src * m;
            ((float*)dst)[0] = world_pos.x * factor;
            ((float*)dst)[1] = world_pos.y * factor;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   case 5:
                              //position in the space of frm, clamped to [0, 1]
      if(!frm)
         break;
      {
         I3D_dummy *dmy = (I3D_dummy*)frm;
         S_matrix m_tex = m * dmy->GetWorldMatrixInv();
         while(num--){
            const S_vector &pos_src = *(const S_vector*)src;
            S_vector tex_pos = pos_src * m_tex;
            if(tex_pos.z < 0.0f)
               ((float*)dst)[0] = 0.0f;
            else
            if(tex_pos.z > 1.0f)
               ((float*)dst)[0] = 1.0f;
            else
               ((float*)dst)[0] = tex_pos.z;
            if(tex_pos.y < 0.0f)
               ((float*)dst)[1] = 1.0f;
            else
            if(tex_pos.y > 1.0f)
               ((float*)dst)[1] = 0.0f;
            else
               ((float*)dst)[1] = 1.0f - tex_pos.y;
            dst = (unsigned char*)dst + dst_stride;
            src = (unsigned char*)src + src_stride;
         }
      }
      break;
   }
}

//----------------------------
                              //transform num vertices of src: positions by m, normals by m_rot (rotation only)
                              //__asm: LS3DF's loop is hand-written (no C++ prologue code, aligned loop start, no
                              // test for num = 0)
// LS3DF 0x10068360
void TransformProcess(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m, const S_matrix &m_rot){
   __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      mov edx, m
      mov eax, m_rot
      ALIGN 16
   tp_loop:
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fstp dword ptr [edi]
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fstp dword ptr [edi+4]
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      fstp dword ptr [edi+8]
                              //normal
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+20h]
      faddp st(1), st
      fstp dword ptr [edi+0Ch]
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+24h]
      faddp st(1), st
      fstp dword ptr [edi+10h]
      fld dword ptr [esi+0Ch]
      fmul dword ptr [eax+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [eax+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [eax+28h]
      faddp st(1), st
      fstp dword ptr [edi+14h]
      add edi, 18h
      add esi, 20h
      dec ecx
      jnz tp_loop
   }
}

//----------------------------
                              //like TransformProcess, but blends 2 transforms (skinning) by a weight per vertex:
                              // dst = (m0 * weight + m1 * (1 - weight)) applied to src; normals by m0_rot, m1_rot
                              //__asm: hand-written loop like TransformProcess
// LS3DF 0x10068430
void TransformProcessW(POS_NORM *dst, LS3DVERTEX *src, int num, const S_matrix &m0, const S_matrix &m0_rot,
   float *weights, const S_matrix &m1, const S_matrix &m1_rot){
   __asm{
      mov ecx, num
      mov esi, src
      mov edi, dst
      push ebx
      mov ebx, m0
      mov eax, weights
      ALIGN 16
   tpw_loop:
                              //position
      fld dword ptr [esi]
      fmul dword ptr [ebx]
      fadd dword ptr [ebx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+20h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [ebx+4]
      fadd dword ptr [ebx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+24h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [ebx+8]
      fadd dword ptr [ebx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [ebx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [ebx+28h]
      faddp st(1), st
      mov edx, m1
      fld dword ptr [esi]
      fmul dword ptr [edx]
      fadd dword ptr [edx+30h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+4]
      fadd dword ptr [edx+34h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi]
      fmul dword ptr [edx+8]
      fadd dword ptr [edx+38h]
      fld dword ptr [esi+4]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+8]
      fmul dword ptr [edx+28h]
      faddp st(1), st
                              //a * w + b * (1 - w)
      fld dword ptr [eax]
      fmul st(4), st
      fmul st(5), st
      fmul st(6), st
      fld Float1
      fsubrp st(1), st
      fmul st(3), st
      fmul st(2), st
      fmulp st(1), st
      faddp st(3), st
      faddp st(3), st
      faddp st(3), st
      fstp dword ptr [edi+8]
      fstp dword ptr [edi+4]
      fstp dword ptr [edi]
                              //normal
      mov edx, m0_rot
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
      mov edx, m1_rot
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+10h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+20h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+4]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+14h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+24h]
      faddp st(1), st
      fld dword ptr [esi+0Ch]
      fmul dword ptr [edx+8]
      fld dword ptr [esi+10h]
      fmul dword ptr [edx+18h]
      faddp st(1), st
      fld dword ptr [esi+14h]
      fmul dword ptr [edx+28h]
      faddp st(1), st
                              //a * w + b * (1 - w)
      fld dword ptr [eax]
      fmul st(4), st
      fmul st(5), st
      fmul st(6), st
      fld Float1
      fsubrp st(1), st
      fmul st(3), st
      fmul st(2), st
      fmulp st(1), st
      faddp st(3), st
      faddp st(3), st
      faddp st(3), st
      fstp dword ptr [edi+14h]
      fstp dword ptr [edi+10h]
      fstp dword ptr [edi+0Ch]
      add eax, 4
      add edi, 18h
      add esi, 20h
      dec ecx
      jnz tpw_loop
      pop ebx
   }
}

//----------------------------
                              //fog byte of each vertex from its depth (z, or z / w for z in [0, 1)) and the
                              // light's range scaled by the camera: mode 1 = 255 far away, mode 0 = 255 near
                              //__asm: LS3DF's loops are hand-written (fld1 kept on the FPU stack, sign tests on
                              // the float bytes, fcompp, fistp, aligned loop starts); no C++ gives this code
// LS3DF 0x100685d0
void FogProcess(unsigned char *fog, float *depth, unsigned int stride, unsigned int num, I3D_light *lp, int mode){
   if(!lp)
      return;
   switch(mode){
   case 0:
      {
         float range_f = pCurrentCamera->range_f * lp->range_f_scaled;
         float range_n = range_f * lp->range_n_scaled;
         float k = 255.0f / (range_f - range_n);
         float tmp;
         __asm{
      mov ecx, num
      mov esi, depth
      mov edx, esi
      add edx, 4
      mov edi, fog
      mov ebx, stride
      fld1
      ALIGN 16
   f0_loop:
                              //d = z, or z / w for z in [0, 1)
      fld dword ptr [esi]
      test byte ptr [esi+3], 80h
      jnz f0_d
      fsub st, st(1)
      fstp tmp
      test byte ptr tmp+3, 80h
      fld dword ptr [esi]
      jz f0_d
      fdiv dword ptr [edx]
   f0_d:
                              //d >= range_f: full fog
      fld st(0)
      fsub range_f
      fstp tmp
      test byte ptr tmp+3, 80h
      fld st(0)
      jnz f0_near
      mov byte ptr [edi], 0
      fcompp
      jmp f0_next
   f0_near:
                              //d < range_n: no fog
      fsub range_n
      fstp tmp
      test byte ptr tmp+3, 80h
      jz f0_mid
      mov byte ptr [edi], 0FFh
      fstp tmp
      jmp f0_next
   f0_mid:
      fsubr range_f
      fmul k
      fistp tmp
      mov eax, tmp
      mov byte ptr [edi], al
   f0_next:
      add esi, ebx
      add edi, ebx
      add edx, ebx
      dec ecx
      jnz f0_loop
      fstp tmp         }
      }
      break;
   case 1:
      {
         float range_f = pCurrentCamera->range_f * lp->range_f_scaled;
         float range_n = range_f * lp->range_n_scaled;
         float k = 255.0f / (range_f - range_n);
         float tmp;
         __asm{
      mov ecx, num
      mov esi, depth
      mov edx, esi
      add edx, 4
      mov edi, fog
      mov ebx, stride
      fld1
      ALIGN 16
   f1_loop:
                              //d = z, or z / w for z in [0, 1)
      fld dword ptr [esi]
      test byte ptr [esi+3], 80h
      jnz f1_d
      fsub st, st(1)
      fstp tmp
      test byte ptr tmp+3, 80h
      fld dword ptr [esi]
      jz f1_d
      fdiv dword ptr [edx]
   f1_d:
                              //d >= range_f: full fog
      fld st(0)
      fsub range_f
      fstp tmp
      test byte ptr tmp+3, 80h
      fld st(0)
      jnz f1_near
      mov byte ptr [edi], 0FFh
      fcompp
      jmp f1_next
   f1_near:
                              //d < range_n: no fog
      fsub range_n
      fstp tmp
      test byte ptr tmp+3, 80h
      jz f1_mid
      mov byte ptr [edi], 0
      fstp tmp
      jmp f1_next
   f1_mid:
      fsubr range_f
      fmul k
      fistp tmp
      mov eax, tmp
      mov byte ptr [edi], 0FFh
      sub byte ptr [edi], al
   f1_next:
      add esi, ebx
      add edi, ebx
      add edx, ebx
      dec ecx
      jnz f1_loop
      fstp tmp         }
      }
      break;
   }
}

//----------------------------                              //swap the byte at offset of buf0 and buf1 if the marker byte before it in buf1
                              // equals test_val; then set the marker to new_val
static inline void SwapByte(unsigned char *buf0, unsigned char *buf1, unsigned int offset, unsigned char test_val,
   unsigned char new_val){
   if(buf1[offset - 1] == test_val){
      unsigned char b = buf0[offset];
      buf0[offset] = buf1[offset];
      buf1[offset] = b;
      buf1[offset - 1] = new_val;
   }
}

// LS3DF 0x10068760
void SwapBytes(unsigned char *buf0, unsigned char *buf1, unsigned int stride, unsigned short *indices,
   unsigned int num_faces, int mode){
   unsigned char test_val, new_val;
   if(!mode){
      test_val = 0;
      new_val = 1;
   }else{
      test_val = 1;
      new_val = 0;
   }
   for(; num_faces; num_faces--, indices += 3){
      SwapByte(buf0, buf1, indices[0] * stride, test_val, new_val);
      SwapByte(buf0, buf1, indices[1] * stride, test_val, new_val);
      SwapByte(buf0, buf1, indices[2] * stride, test_val, new_val);
   }
}
#include "IGraph\IGraph_i.h"
#include "I3D\I3d_mirror.h"
#include "I3D\I3d_camera.h"
#include "I3D\I3d_pose.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_object.h"
#include <string.h>

extern unsigned int RenderNumber;   //render.cpp
extern float FOVDistCorrection;  //LS3D name; set by the render code
extern int renderState[];        //I3d_driver.cpp (public in LS3D: ?renderState@@3PAHA)
                              //from rw_data.dll and the loader (not decompiled yet)
extern "C" int __stdcall dtaRead(int handle, void *buf, int len);
extern int LoadImageHandle;
                              //render state index (name from Insanity3D, value from LS3DF)
#define RS_DRAWMIRRORS        59
                              //default distance up to which a mirror is drawn
#define MIRROR_DRAW_DIST      100.0f

//----------------------------

// LS3DF 0x10031820
I3D_mirror::I3D_mirror():
   copies(32)
{
   unknown_1d4 = I3D_VISUAL_MIRROR;
   scene = NULL;
   view_bsphere.radius = 0.0f;
   draw_dist = MIRROR_DRAW_DIST;
   view_matrix.Identity();
   num_vertices = 0;
   num_faces = 0;
   vertices = NULL;
   faces = NULL;
   mirror_flags = 0;
   color.x = 0.0f;
   color.y = 0.0f;
   color.z = 0.0f;
}

//----------------------------

// LS3DF 0x10031910
I3D_mirror::~I3D_mirror(){
   if(scene)
      scene->DeleteMirror(this);
   delete[] vertices;
   delete[] faces;
   ReleaseCopies();
}

//----------------------------

// LS3DF 0x100319f0
void I3D_mirror::SetColor(const S_vector &c){
   color = c;
   if(color.x < 0.0f)
      color.x = 0.0f;
   else if(color.x > 1.0f)
      color.x = 1.0f;
   if(color.y < 0.0f)
      color.y = 0.0f;
   else if(color.y > 1.0f)
      color.y = 1.0f;
   if(color.z < 0.0f)
      color.z = 0.0f;
   else if(color.z > 1.0f)
      color.z = 1.0f;
}

//----------------------------

// LS3DF 0x10031ab0
LS3D_RESULT I3D_mirror::Duplicate(I3D_frame *const src){
   if(!src || src == this)
      return I3DERR_INVALIDPARAMS;
   ReleaseCopies();
   delete[] vertices;
   vertices = NULL;
   num_vertices = 0;
   delete[] faces;
   faces = NULL;
   num_faces = 0;
   I3D_frame::Duplicate(src);
   const I3D_mirror *src_mirror = (I3D_mirror*)src;
   if(src_mirror->type != FRAME_VISUAL)
      return I3D_OK;
   if(src_mirror->unknown_1d4 != I3D_VISUAL_MIRROR)
      return I3D_OK;
   view_matrix = src_mirror->view_matrix;
   mirror_flags &= ~MIRF_0004;
   mirror_flags |= MIRF_0001;
   vertices = new S_vector[src_mirror->num_vertices];
   num_vertices = src_mirror->num_vertices;
   memcpy(vertices, src_mirror->vertices, num_vertices * sizeof(S_vector));
   faces = new I3D_triface[src_mirror->num_faces];
   num_faces = src_mirror->num_faces;
   memcpy(faces, src_mirror->faces, num_faces * sizeof(I3D_triface));
   bound_volume = src_mirror->bound_volume;
   vis_flags &= ~VISF_40000;
   vis_flags |= VISF_20000;
   draw_dist = src_mirror->draw_dist;
   color = src_mirror->color;
   return I3D_OK;
}

//----------------------------

                              //alpha from the transparency in the low byte of the flags (0 = opaque)
#define FLAGS_ALPHA(flags)    ((float)(0xff - ((flags) & 0xff)) * (1.0f / 255.0f))

extern C_list<LVERTEX> LVertList;   //I3d_driver.cpp

// LS3DF 0x10031c70
                              //LS3D takes the color by value, LS3DF by reference
void I3D_mirror::DrawFaces(const S_vector &color, unsigned int flags){
   if(!vertices || !faces)
      return;
   float alpha = FLAGS_ALPHA(flags);
   unsigned int diffuse = (((FloatToInt(alpha * 255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   LVertList.reserve(num_vertices);
   LVertList.set_count(num_vertices);
   for(int i = 0; i < num_vertices; i++){
      LVertList[i].x = vertices[i].x;
      LVertList[i].y = vertices[i].y;
      LVertList[i].z = vertices[i].z;
      LVertList[i].diffuse = diffuse;
   }
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaOp(D3DTOP_MODULATE);
   if(IsAbsMrgZero(alpha - 1.0))
      setNewAlphaState((ALPHA_STATE)0);
   else{
      setNewAlphaState((ALPHA_STATE)1);
      setNewBlendState((BLEND_STATE)0);
   }
   if(flags & I3DDRAW_NOCULL)
      setNewCullState(D3DCULL_NONE);
   else
   if(flags & I3DDRAW_CULL_CW)
      setNewCullState(D3DCULL_CW);
   else
      setNewCullState(D3DCULL_CCW);
   setNewClipState((CLIP_STATE)1);
   pGlobalIGraph->SetWorldMatrix(GetMatrix());
   m_pD3DDevice8->SetTexture(0, NULL);
   pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, faces, num_faces, LVertList.begin(),
      ST_LVERTEX);
}

//----------------------------

                              //not 100%: the parent loop has another shape, as in UpdateV
// LS3DF 0x10032000
LS3D_RESULT I3D_mirror::LinkTo(I3D_frame *frm, unsigned int flags){
   if(scene)
      scene->DeleteMirror(this);
   for(I3D_frame *prnt = frm; prnt; prnt = prnt->parent){
      if(prnt->type == FRAME_SECTOR){
         ((I3D_sector*)prnt)->scene->AddMirror(this);
         break;
      }
   }
   LS3D_RESULT ret = I3D_frame::LinkTo(frm, flags);
   UpdateV();
   return ret;
}

//----------------------------

                              //not 100%: the parent loop has another shape, as in I3D_shadow::UpdateV
// LS3DF 0x10032060
void I3D_mirror::UpdateV(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2)){
      vis_flags &= ~VISF_1C0000;
      mirror_flags &= ~MIRF_0004;
      I3D_visual **copy = copies.begin();
      for(int i = copies.size(); i; i--)
         (*copy++)->change_count = -1;
   }
   if(scene)
      return;
                              //add the mirror to the scene of its first sector parent
   for(I3D_frame *prnt = parent; prnt; prnt = prnt->parent){
      if(prnt->type == FRAME_SECTOR){
         ((I3D_sector*)prnt)->scene->AddMirror(this);
         return;
      }
   }
}

//----------------------------

// LS3DF 0x100320f0
void I3D_mirror::Tick(int time){
                              //release the copies whose source is not used or not linked anymore
   I3D_visual **copy = copies.begin();
   for(int i = copies.size(); i--; ){
      I3D_frame *src = (I3D_frame*)(*copy)->unknown_08;
      if(src->ref < 2 || !src->parent){
         src->Release();
         (*copy)->Release();
         copies.fast_pop(*copy);
      }else
         copy++;
   }
}

//----------------------------

// LS3DF 0x100321b0
void I3D_mirror::TestVisibility(){
                              //not visible in this frame
   if(last_render != RenderNumber){
      mirror_flags &= ~MIRF_VISIBLE;
      return;
   }
   S_vector dir = (const S_vector&)GetMatrix().m[2];
   dir.Normalize();
                              //a copy: LS3DF rotates a second temporary
   S_vector cam_dir = S_vector(dir).RotateByMatrix(pCurrentCamera->view_matrix);
   if(cam_dir.z > 0.0f){
                              //facing away from the camera
      if(cam_dir.z / cam_dir.Magnitude() > cos(pCurrentCamera->fov * .5f)){
         mirror_flags &= ~(MIRF_VISIBLE | MIRF_DRAW);
         return;
      }
   }
   mirror_flags |= MIRF_VISIBLE;
   float dist = FOVDistCorrection * draw_dist;
   I3D_camera *cam = pCurrentCamera;
   S_vector cam_to_mirror = (const S_vector&)GetMatrix().m[3] - (const S_vector&)cam->GetMatrix().m[3];
                              //"!(a > b)": "a <= b" gives another compare
   if(!(cam_to_mirror.Square() > dist * dist) && (m_HardwareCaps & 1) && renderState[RS_DRAWMIRRORS])
      mirror_flags |= MIRF_DRAW;
   else
      mirror_flags &= ~MIRF_DRAW;
}

//----------------------------

                              //mirror and result list of FindVisualsR (names are guesses)
static I3D_mirror *find_mirror;
// LS3DF 0x100324b0 `dynamic initializer for 'found_visuals''
static C_list<I3D_visual*> found_visuals;

                              //FindVisualsR: a box corner is on the inner side of a view box side
#define CLIP_IN_MAX_X         0x01
#define CLIP_IN_MIN_X         0x02
#define CLIP_IN_MAX_Y         0x04
#define CLIP_IN_MIN_Y         0x08
#define CLIP_IN_MAX_Z         0x10
#define CLIP_IN_MIN_Z         0x20
#define CLIP_IN_ALL           0x3f

// LS3DF 0x10032500
void FindVisualsR(I3D_frame *frm){
   if(!(frm->frm_flags & (FRMF_ON | FRMF_TICK_LIST)))
      return;
   if(!(frm->frm_flags & FRMF_HR_BOUND_VALID_W))
      frm->UpdateHRBoundVolW();
                              //test the bounding spheres first
   const I3D_bsphere &bsphere = frm->hr_bound_w.bsphere;
   S_vector dir = bsphere.pos - find_mirror->view_bsphere.pos;
   float radius = find_mirror->view_bsphere.radius + bsphere.radius;
   if(dir.Square() > radius * radius)
      return;
   if(frm->type == FRAME_VISUAL){
      I3D_visual *vis = (I3D_visual*)frm;
      if(!(vis->vis_flags & (VISF_MIRROR_COPY | VISF_0020)) && (vis->vis_flags & VISF_0800)){
         if(!(vis->vis_flags & VISF_20000))
            vis->UpdateBoundProc();
                              //clip the box corners by the view box (-1 .. 1 on each axis);
                              // the visual is used when no side has all corners outside
         const S_vector *corners = BBoxVertices(vis->bound_volume.bbox);
         S_matrix to_view = vis->GetMatrix() * find_mirror->inv_view_matrix;
         unsigned int inside = 0;
         for(int i = 8; i--; corners++){
            S_vector corner = *corners * to_view;
            if(corner.x < 1.0f) inside |= CLIP_IN_MAX_X;
            if(corner.x > -1.0f) inside |= CLIP_IN_MIN_X;
            if(corner.y < 1.0f) inside |= CLIP_IN_MAX_Y;
            if(corner.y > -1.0f) inside |= CLIP_IN_MIN_Y;
            if(corner.z < 1.0f) inside |= CLIP_IN_MAX_Z;
            if(corner.z > -1.0f) inside |= CLIP_IN_MIN_Z;
         }
         if(inside == CLIP_IN_ALL)
            found_visuals.push_back(vis);
      }
   }
   for(I3D_frame *child = frm->first_child; child; child = child->next_sibling)
      FindVisualsR(child);
}

//----------------------------

                              //not 100%: the Normalize in GetWorldDir is called out of line
                              // (inline budget, LS3DF inlines it); the rest differs by register use
                              // and stack slots
// LS3DF 0x10032730
int I3D_mirror::ProcessMirror(){
   if(!(mirror_flags & MIRF_0004)){
      if(!(mirror_flags & MIRF_0001))
         return 0;
      mirror_flags |= MIRF_0004;
                              //view box in world space: its bounding sphere and its inverse
      S_matrix m = view_matrix * GetMatrix();
      view_bsphere.pos = m(3);
      S_vector corner = S_vector(1.0f, 1.0f, 1.0f).RotateByMatrix(m);
      unknown_204 = corner.Square();
      view_bsphere.radius = (float)sqrt(unknown_204);
      inv_view_matrix.Inverse(m);
                              //reflection by the mirror plane (the frame's xy plane): into the plane's space,
                              // flip z, back
      m.SetDir(GetWorldDir());
      *(S_vector*)m.m[3] = GetMatrix()(3);
      mirror_matrix.Inverse(m);
      S_matrix flip = m;
      flip.m[2][0] *= -1.0f;
      flip.m[2][1] *= -1.0f;
      flip.m[2][2] *= -1.0f;
      mirror_matrix = mirror_matrix * flip;
   }
                              //visuals seen through the mirror
   found_visuals.reset();
   find_mirror = this;
   FindVisualsR(scene->primary_sector);
   FindVisualsR(scene->extra_sectors[1]);
   if(!found_visuals.size()){
      mirror_flags &= ~MIRF_DRAW;
      return 0;
   }
                              //clear the z-buffer, and the stencil buffer if there is one (m_HardwareCaps 0x10)
   m_pD3DDevice8->Clear(0, NULL, ((m_HardwareCaps & 0x10) | 8) >> 2, 0, 0.0f, 0);
                              //draw the mirror in its color just before the far clipping plane, over everything
   LVertList.reserve(num_vertices);
   LVertList.set_count(num_vertices);
   const S_vector &cam_pos = pCurrentCamera->GetMatrix()(3);
   float dist = pCurrentCamera->range_f * .99f;
   const S_matrix &m = GetMatrix();
   unsigned int diffuse = (((FloatToInt(255.0f) << 8 | FloatToInt(color.x * 255.0f)) << 8 |
      FloatToInt(color.y * 255.0f)) << 8) | FloatToInt(color.z * 255.0f);
   const S_vector *vert = vertices;
   LVERTEX *lvert = LVertList.begin();
   for(int i = num_vertices; i; i--, vert++, lvert++){
      S_vector dir = *vert * m - cam_pos;
      dir.Normalize();
      S_vector pos = dir * dist + cam_pos;
      lvert->x = pos.x;
      lvert->y = pos.y;
      lvert->z = pos.z;
      lvert->diffuse = diffuse;
   }
   setNewZCompare(0);
   setNewFogState((FOG_STATE)0, (FOG_TYPE)0, 0.0f, 0.0f, 0);
   setNewColorOp(D3DTOP_MODULATE);
   setNewAlphaState((ALPHA_STATE)0);
                              //set the cull mode again even if it was not changed
   m_CullMode = D3DCULL_CCW;
   setNewCullState(D3DCULL_NONE);
   setNewCullState(D3DCULL_CCW);
   setNewClipState((CLIP_STATE)1);
   pGlobalIGraph->SetWorldMatrix(identity_matrix);
   m_pD3DDevice8->SetTexture(0, NULL);
   pGlobalIGraph->DrawIndexedPrimitiveList(PT_TRIANGLELIST, num_vertices, faces, num_faces, LVertList.begin(),
      ST_LVERTEX);
   setNewZCompare(1);
                              //a mirrored copy of each visual (made when there is none yet), added to the
                              // render list
   I3D_visual **vis = found_visuals.begin();
   for(i = found_visuals.size(); i; i--, vis++){
      I3D_visual *src = *vis;
      I3D_visual *copy = NULL;
      I3D_visual **cp = copies.begin();
      for(int j = copies.size(); j; j--, cp++){
         if((I3D_visual*)(*cp)->unknown_08 == src){
            copy = *cp;
            break;
         }
      }
      if(!copy){
         copy = pI3DDriver->CreateVisual((I3D_VISUAL_TYPE)src->unknown_1d4);
         copies.push_back(copy);
         copy->vis_flags = VISF_MIRROR_COPY;
         copy->Duplicate(src);
         copy->unknown_08 = (int)src;
         ++src->ref;
         copy->vis_flags = (copy->vis_flags & ~VISF_0040) | VISF_MIRROR_COPY;
         copy->frm_flags |= FRMF_CLIP;
         copy->SetCallback(NULL, FRMF_CALLBACK_MASK);
      }
      if(copy->change_count != src->change_count){
                              //the source changed: mirror its matrix, copy its bound volume
         copy->f_matrix = src->GetGeoMatrix() * mirror_matrix;
         copy->scale = copy->f_matrix.GetScale();
         copy->frm_flags = (copy->frm_flags & ~(FRMF_0008 | FRMF_WMAT_VALID)) | FRMF_CHANGED_2 | FRMF_0010 |
            FRMF_0004;
         copy->Update();
         if(!(src->vis_flags & VISF_20000))
            src->UpdateBoundProc();
         copy->SetBoundVolume(src->bound_volume);
         copy->change_count = src->change_count;
      }
      if(copy->vis_flags & VISF_0800)
         ((I3D_object*)copy)->transparency = ((I3D_object*)src)->transparency;
      copy->m_AddFGroups();
      copy->last_render = RenderNumber;
   }
   if(!copies.size())
      mirror_flags &= ~MIRF_DRAW;
   return copies.size();
}

//----------------------------
                              //not 100%: in the first coordinate of the box center LS3DF loads max.x first,
                              // we load min.x first (4 bytes)
// LS3DF 0x100331b0
void I3D_mirror::SetViewBox(const I3D_bbox &bbox, const S_matrix &matrix){
   view_matrix = matrix;
                              //scale the axes by half the box size
   (*(S_vector*)view_matrix.m[0]) *= (bbox.max.x - bbox.min.x) * .5f;
   (*(S_vector*)view_matrix.m[1]) *= (bbox.max.y - bbox.min.y) * .5f;
   (*(S_vector*)view_matrix.m[2]) *= (bbox.max.z - bbox.min.z) * .5f;
                              //position: the box center in world space
   S_vector center = (bbox.max + bbox.min) * .5f;
                              //a reference: a direct store loads mirror_flags one move earlier
   S_vector &pos = *(S_vector*)view_matrix.m[3];
   pos = center * view_matrix;
   mirror_flags &= ~MIRF_0004;
   mirror_flags |= MIRF_0001;
}

//----------------------------

// LS3DF 0x100332e0
void I3D_mirror::LoadImage(){
   I3D_frame::LoadImage();
   dtaRead(LoadImageHandle, &bound_volume, sizeof(bound_volume));
   vis_flags &= ~VISF_40000;
   vis_flags |= VISF_20000;
                              //view_matrix, color, draw_dist, num_vertices, num_faces
   dtaRead(LoadImageHandle, &view_matrix, (char*)&vertices - (char*)&view_matrix);
   mirror_flags &= ~MIRF_0004;
   mirror_flags |= MIRF_0001;
   vertices = new S_vector[num_vertices];
   dtaRead(LoadImageHandle, vertices, num_vertices * sizeof(S_vector));
   faces = new I3D_triface[num_faces];
   dtaRead(LoadImageHandle, faces, num_faces * sizeof(I3D_triface));
}
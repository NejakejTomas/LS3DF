// Camera frame (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_camera.obj.
// Minimal stand-in: only what the decompiled methods use. Most member names are not known; the vtable
// order is not done yet.

#ifndef __I3D_CAMERA_H
#define __I3D_CAMERA_H

#include "I3D\I3d_frame.h"

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_light;
class I3D_scene;

                              //normal of a frustum plane (plain floats: an S_vector array member would need a
                              // constructor call that LS3DF's I3D_camera constructor doesn't have)
struct S_frustum_normal{
   float x, y, z;
};

                              //view frustum planes, normals and distances kept apart; plane 0 is the view plane
                              // (names are guesses)
struct S_frustum_planes{
   S_frustum_normal normals[5];
   float d[5];
};

                              //index of I3D_camera::frustum (names are guesses)
enum{
   I3D_FRUSTUM_NORMAL,
   I3D_FRUSTUM_BACKDROP,
   I3D_FRUSTUM_NEAR,
};

class I3D_camera: public I3D_frame{
   friend class I3D_sector;   //I3D_sector::DeleteSound reads curr_sector
   friend class I3D_sound;    //SetOn reads curr_sector
   friend class I3D_mirror;   //TestVisibility reads the FOV and the view matrix
   friend class I3D_scene;    //TransformPoints reads view_proj
   friend class I3D_projector;   //AddToRenderList reads the view plane
   friend class I3D_billboard;   //ProductBillMatrix reads inv_view_matrix
   friend class I3D_lensflare;   //Draw reads fov
   friend class I3D_particle_element_render;   //m_RenderFGroup reads inv_view_matrix
                              //portal culling
   friend void __fastcall ProcessPortals(I3D_scene*);
   friend void __fastcall ParsePortalsInSector(I3D_sector*, class I3D_portal*);
   friend void __fastcall CullThruPortal(I3D_frame*, class I3D_portal*, unsigned int);
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);
   friend void __fastcall CTP_EnumProc(I3D_frame*);
   friend bool AddIfInFrustum(I3D_frame*, const S_vector&, float);
   friend void __fastcall FogProcess(unsigned char*, float*, unsigned int, unsigned int, I3D_light*, int);
                              //projection params (names close to LS3D's Set... methods; Insanity3D: fov_a,
                              // ncp, fcp, ortho_scale)
   float fov;                 //+0x140, field of view angle (SetFOV)
   float range_n, range_f;    //+0x144, near and far clipping planes (SetRange)
   float near_fov;            //+0x14c, FOV of the near projection (SetNearFOV)
   float near_range_n, near_range_f;   //+0x150, clipping planes of the near projection (SetNearRange)
   float aspect_ratio;        //+0x158 (SetAspectRatio)
   bool orthogonal;           //+0x15c (SetOrthogonal)
   float ortho_scale;         //+0x160 (SetOrthoScale)
   S_matrix view_matrix;      //+0x164, view matrix (D3DTS_VIEW); set to identity by Duplicate
   S_matrix m_proj;           //+0x1a4, projection matrix (name from Insanity3D)
   S_matrix view_proj;        //+0x1e4, view-projection matrix (pViewProjMatrix); m_proj after construction
                              //+0x224, inverse of view_matrix; set to identity by Duplicate
   S_matrix inv_view_matrix;
   S_matrix view_matrix_backdrop;   //+0x264, view matrix of the backdrop; set to identity by Duplicate
                              //+0x2a4, inv_view_matrix without the position; set to identity by Duplicate
   S_matrix inv_view_matrix_backdrop;
   S_matrix m_proj_backdrop;  //+0x2e4, m_proj with the scene's backdrop range (name is a guess)
   S_matrix view_proj_backdrop;  //+0x324, view-projection matrix of the backdrop
   S_matrix m_proj_near;      //+0x364, projection with near_fov and near range (name is a guess)
   S_matrix view_proj_near;   //+0x3a4, view-projection matrix of the near sector
                              //half size of the near clipping plane of m_proj and m_proj_near
                              // (names are guesses)
   float near_half_x, near_half_y;           //+0x3e4
   float near_proj_half_x, near_proj_half_y; //+0x3ec
   I3D_scene *scene;          //+0x3f4, scene of the camera; cleared by Duplicate (name is a guess)
   I3D_sector *curr_sector;   //+0x3f8, sector the camera is in (name from Insanity3D); cleared by Duplicate
                              //change_count of the camera and of its sector at the last I3D_driver::Render
                              // (names are guesses); cleared by Duplicate
   int last_change_count;     //+0x3fc
   int last_sector_change_count; //+0x400
                              //+0x404, view frustum planes in world space for the normal, the backdrop
                              // (I3D_FRUSTUM_BACKDROP) and the near (I3D_FRUSTUM_NEAR) projection (names are
                              // guesses; I3D_scene::TestVisibility, CullThruPortal)
   S_frustum_planes frustum[3];

   friend class I3D_driver;
   I3D_camera();

// LS3DF 0x1000b250 I3D_camera::`scalar deleting destructor'
   ~I3D_camera();

   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
public:
//----------------------------
// Set field of view (radians); out of range values are clamped to <0.01, PI>.
   virtual void I3DAPI SetFOV(float fov);

//----------------------------
// Set field of view of the near projection.
   virtual void I3DAPI SetNearFOV(float fov);

//----------------------------
// Set near and far clipping planes.
   virtual void I3DAPI SetRange(float range_n, float range_f);

//----------------------------
// Set clipping planes of the near projection.
   virtual void I3DAPI SetNearRange(float range_n, float range_f);

//----------------------------
// Set scale of the orthogonal projection.
   virtual void I3DAPI SetOrthoScale(float scale);

//----------------------------
// Switch between orthogonal and perspective projection.
   virtual void I3DAPI SetOrthogonal(bool b);

//----------------------------
// Set aspect ratio (height / width scale of the projection).
   virtual void I3DAPI SetAspectRatio(float aspect);

//----------------------------
// Get aspect ratio (name ours; non-virtual, as Insanity3D's GetFOV1).
   float GetAspectRatio() const{ return aspect_ratio; }
                              //Insanity3D name; a reference: Renderer.exe's copy 0x47ad90
   const float &GetFOV() const{ return fov; }
                              //Insanity3D name; the single values: names ours
   void GetRange(float &n, float &f) const{ n = range_n; f = range_f; }
   float GetRangeN() const{ return range_n; }
   float GetRangeF() const{ return range_f; }
private:

//----------------------------
// Find the sector the camera is in.
   void UpdateSector();

//----------------------------
// Find the sector, update the view matrices and the view frustum planes in world space.
   virtual void UpdateV();

//----------------------------
// Rebuild the projection matrices from the projection params. Not in LS3D (inlined there into the
// constructor and SetFOV); name from Insanity3D's UpdateCameraMatrices.
   void UpdateCameraMatrices();
};

                              //camera of the scene being rendered (LS3D name)
extern I3D_camera *pCurrentCamera;   //LS3DF 0x101c4cf8

#endif   //!GHIDRA_TYPES

#endif
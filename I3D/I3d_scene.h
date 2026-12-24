// Scene (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_scene.obj.
// Virtual methods in LS3DF vtable order (I3D_scene 0x1009c8f8): LS3D's order without AddRef and DebugDraw, with
// one new last slot (unknown_108).
// Only the new methods up to the decompiled ones are declared; the overrides of I3D_frame's methods are
// not declared yet. Signatures from the LS3D mangled names.

#ifndef __I3D_SCENE_H
#define __I3D_SCENE_H

#include "I3D\I3d_frame.h"
#include "C_list.h"
#include "I3D\I3d_interpolator.h"   //I3D_ANIMOPTIONS

                              //frm_flags of a frame in the scene's tick list (name is a guess)
#define FRMF_TICK             0x00400000
                              //I3D_sector::sct_flags (names are guesses)
#define SCTF_NO_SUGGEST       0x00000200  //GetSector does not try a suggested sector with this flag
#define SCTF_KEEP_FRAMES      0x00001000  //SetFrameSectorPos does not move frames out of the sector
#define SCTF_KEEP_FRAMES_2    0x00002000
#define SCTF_NEAR             0x00004000  //set on the scene's "Near sector"
                              //frm_flags of a dummy in the weather system list (name is a guess)
#define FRMF_WEATHER_DUMMY    0x80000000
                              //I3D_scene::EnumFrames flags: also enumerate extra_sectors[0..2] (names are
                              // guesses; Insanity3D has one backdrop sector and ENUMF_NO_BACKDROP instead)
#define ENUMF_EXTRA_SECTOR_1  0x00040000
#define ENUMF_EXTRA_SECTOR_2  0x00080000
#define ENUMF_EXTRA_SECTOR_3  0x00100000
                              //I3D_scene::ws_flags (names not known; GetWeatherSystemParam returns them)
#define WSF_ON                0x00000001   //names of the WSF_ flags are ours
#define WSF_SECTORS           0x00000002   //no elements in the sectors near the camera
#define WSF_DUMMIES           0x00000004   //no elements in the boxes of ws_dummies
#define WSF_SNOW              0x00000040   //snow (else rain)
#define WSF_0200              0x00000200
#define WSF_0400              0x00000400

#ifndef GHIDRA_TYPES

class I3D_sector;
class I3D_camera;
class I3D_animation_set;
class I3D_interpolator;
class I3D_IPolSet;
class I3D_dummy;
class I3D_area;
class I3D_portal;
class I3D_occluder;
class I3D_shadow;
class I3D_mirror;
class ISND_3Dlistener;
struct S_vector4;

                              //GetWeatherSystemParam index (LS3D type name; value names not known)
enum WS_PARAM{
   WS_PARAM_ON,
   WS_PARAM_SECTORS,
   WS_PARAM_DUMMIES,
   WS_PARAM_COLOR_1,
   WS_PARAM_COLOR_2,
   WS_PARAM_SPEED,
   WS_PARAM_ELEM_LENGTH,
   WS_PARAM_ELEM_WIDTH,
   WS_PARAM_AREA_SIZE,
   WS_PARAM_AREA_HEIGHT,
   WS_PARAM_NUM_ELEMENTS,
   WS_PARAM_DIR_X,
   WS_PARAM_DIR_Y,
   WS_PARAM_DIR_Z,
   WS_PARAM_SNOW,
   WS_PARAM_15,
};

                              //weather system element: a rain drop or a snow flake (LS3D type name; member names
                              // are guesses)
struct WE_STRUCT{
   S_vector corners[4];       //+0x00, shape around pos, rotated by angle; drawn in ws_matrix space
   S_vector pos;              //+0x30, world position
   float min_y;               //+0x3c, the element starts again below this height (WE_RESTART_Y: at once)
   float angle;               //+0x40, rotation of the shape around z
   unsigned int time_offset;  //+0x44, phase of the snow sway
};
                              //WE_STRUCT::min_y of an element that has to start again (inside a sector or a dummy)
#define WE_RESTART_Y          1e6f

                              //dummy in the weather system list (LS3D type name; size 0x54 from
                              // WeatherSystemDelDummy)
struct DUMMY_STRUCT{
   I3D_dummy *dummy;
   int change_count;          //+0x04, change_count of the dummy when the struct was made (names are guesses)
   S_plane planes[3];         //+0x08, three side planes of the dummy's box, world space
   S_vector center;           //+0x38, center of the box
   float radius_2;            //+0x44, half the box diagonal, squared
   float size[3];             //+0x48, edge lengths of the box
};

#ifndef GHIDRA_TYPES
                              //fill ds from the dummy's box and world matrix
void __fastcall m_PrepareDummyStruct(DUMMY_STRUCT *ds, I3D_dummy *dmy);
#endif

                              //names are ours; sent when scn_callback_user has bit 1, 2 and 4
enum SCN_CALLBACK_MESSAGE{
   SCNCB_BEFORE_RENDER,       //before rendering (the callback may render other scenes)
   SCNCB_BEFORE_NEAR_SECTOR,  //after the scene, before the near sector
   SCNCB_END,                 //at the end
};
                              //return value of the collision callbacks (values from the collision code; names
                              // are guesses)
enum COLL_ENUMRET{
   COLL_OK,                   //keep the hit, go on
   COLL_DONE,                 //keep the hit, stop the test
   COLL_IGNORE,               //ignore the hit, go on
   COLL_IGNORE_CHILDREN,      //ignore the hit and the frame's children
};

                              //I3D_scene::TestCol... flags (from the collision code; names are guesses, except
                              // TCF_COLORKEY, TCF_RAY, TCF_INVISIBLE, TCF_FORCE2SIDE from Insanity3D's I3DCOL_...)
#define TCF_BOX_ONLY          0x00000001  //test only the bounding boxes of the visuals
#define TCF_IGNORE_NEARER     0x00010000  //box hits are tested even behind a nearer hit; with a texel callback,
                                          // the first solid texel ends the texel tests and clears the user data
#define TCF_COLORKEY          0x00020000  //ask a texel callback for faces with transparent materials
#define TCF_RAY               0x00040000  //no length limit (the length of dir)
#define TCF_FORCE2SIDE        0x00100000  //all faces are 2-sided, regardless of the material
#define TCF_FIRST_HIT         0x01000000  //stop at the first hit
#define TCF_LOD_FRAME         0x02000000  //the frame parameter uses the level of detail parameter, the others 0
#define TCF_SKIP_VISF_1000    0x04000000  //skip visuals with vis_flags 0x1000
#define TCF_INVISIBLE         0x08000000  //test also frames that are off
#define TCF_EXCLUDE_FRAME     0x10000000  //skip the frame parameter and its children
#define TCF_EXTRA_SECTOR_2    0x20000000  //TestColGeo: test also extra_sectors[1]
#define TCF_EXTRA_SECTOR_3    0x40000000  //TestColGeo: test also extra_sectors[2]
#define TCF_ANY_FACE          0x80000000  //take the first face hit of a visual, not the nearest

class I3D_face_group;
class I3D_material;

                              //result of I3D_scene::TestColHierarchy (LS3D type name; member names are guesses)
struct I3D_COLLISION{
   float distance;            //+0x00
   S_vector normal;           //+0x04, world space, normalized
   unsigned short face[3];    //+0x10, vertex indices of the face hit; 0 for a box hit
   I3D_face_group *fgroup;    //+0x18, face group of the face hit; NULL for a mirror or box hit
};

                              //texture coordinates of a hit, passed to the texel callback (name is ours)
struct S_col_texel{
   float u, v;                //wrapped into 0 .. 1
   I3D_material *material;
};

                              //callbacks of the collision tests (LS3D types are without names)
typedef COLL_ENUMRET I3DAPI COLL_ENUMPROC(const S_vector&, float, I3D_frame*, void*);
                              //the last parameter is an S_col_texel; returns 0 (solid: as TCF_FIRST_HIT and
                              // TCF_IGNORE_NEARER say), 1 (solid) or 2 (transparent: ignore the face)
typedef int I3DAPI COLL_TEXELPROC(const S_vector&, float, I3D_frame*, void*, void*);
                              //texel callback results (names are ours)
#define COL_TEXEL_SOLID_END   0           //solid; the texel tests may end (TCF_IGNORE_NEARER)
#define COL_TEXEL_SOLID       1
#define COL_TEXEL_TRANSPARENT 2           //ignore the face

typedef unsigned int I3DAPI I3D_SCENE_CALLBACK_PROC(SCN_CALLBACK_MESSAGE, unsigned int, unsigned int);

class I3D_lensflare;
class I3D_visual;

class I3D_scene: public I3D_frame{
   friend class I3D_area;
   friend class I3D_camera;   //UpdateCameraMatrices reads the backdrop range
   friend class I3D_sector;
   friend class I3D_portal;
   friend class I3D_occluder;
   friend class I3D_shadow;   //UpdateVisual links the shadow visual to extra_sectors[1]
   friend class I3D_emitor;   //Tick links elements to extra_sectors[1]
   friend void __fastcall OCCL_UpdateOcclLists(I3D_scene*);
   friend void __fastcall ProcessOccluders(I3D_scene*);
                              //the portal code in I3d_portal.cpp
   friend void __fastcall ProcessPortals(I3D_scene*);
   friend void __fastcall ParsePortalsInSector(I3D_sector*, class I3D_portal*);
   friend void __fastcall CullThruPortal(I3D_frame*, class I3D_portal*, unsigned int);
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);
   friend void __fastcall UpdatePortalInterconnection(I3D_scene*);
   friend void __fastcall objEnumProc(I3D_frame*);   //adds lens flares
   friend class I3D_IPolSet;  //SetAnimation: frames
   friend class I3D_object;   //m_AddFGroups: primary_sector
   friend class I3D_lit_object;  //m_AddFGroups: primary_sector
   friend class I3D_singlemesh;  //m_AddFGroups: primary_sector
   friend class I3D_billboard;   //m_AddFGroups: primary_sector
   friend class I3D_part_element_base;   //m_AddFGroups: primary_sector
   friend class I3D_morph;    //m_AddFGroups: primary_sector
   friend class I3D_projector;   //MakeProjection: primary_sector, extra_sectors
   friend class I3D_mirror;   //ProcessMirror: primary_sector, extra_sectors
   I3D_SCENE_CALLBACK_PROC *scn_callback;  //+0x140 (member names are guesses)
   unsigned int scn_callback_user;         //+0x144
   C_list<I3D_frame*> tick_frames;         //+0x148, frames ticked by the scene (AddTickFrame)
   C_list<I3D_shadow*> shadows;            //+0x158 (names are guesses)
   C_list<I3D_mirror*> mirrors;            //+0x168
   I3D_IPolSet *ipol_set;                  //+0x178, animation stages and interpolators; NULL = none
   I3D_camera *current_camera;             //+0x17c, name from Insanity3D
   float viewport_center[2];               //+0x180, names from Insanity3D
   S_matrix m_view_proj;                   //+0x188, view-projection matrix, x and y scaled to the viewport
   unsigned char unknown_1c8[0x208 - 0x1c8];
   float viewport_size_half[2];            //+0x208, y is negative
public:
   I3D_sector *primary_sector;             //+0x210
   I3D_sector *extra_sectors[3];           //+0x214, enumerated with ENUMF_EXTRA_SECTOR_... (names are guesses)
private:
   S_vector bg_color;                      //+0x220, clear color; (0, .5, .4) after construction (name is a guess)
   C_list<I3D_frame*> frames;              //+0x22c, frames owned by the scene (AddFrame)
   unsigned int viewport_l, viewport_t, viewport_r, viewport_b;   //+0x23c
   float backdrop_range_n, backdrop_range_f;                     //+0x24c
   int num_portals;                        //+0x254
   I3D_portal *portal_ring;                //+0x258
   int portal_version;                     //+0x25c, portalVersion when the portals were connected
   int num_sectors;                        //+0x260
   I3D_sector *first_sector;               //+0x264, linked by I3D_sector::next_sector
   int sector_version;                     //+0x268, sectorVersion when the sectors were made ready
   int num_occluders;                      //+0x26c
   I3D_occluder *occluder_ring;            //+0x270
   bool unknown_274;
   bool occl_lists_dirty;                  //+0x275
   int num_areas;                          //+0x278 (names are guesses)
   I3D_area *area_ring;                    //+0x27c
   bool areas_changed;                     //+0x280
   ISND_3Dlistener *listener;              //+0x284, made by I3D_driver::CreateFrame (name is a guess)
   C_list<I3D_lensflare*> lensflares;      //+0x288, lens flares seen while rendering (objEnumProc); released by
                                           // Close
                              //weather system (member names are guesses; set by WeatherSystemReset)
   unsigned int ws_flags;                  //+0x298, WSF_...
   C_list<WE_STRUCT> ws_elements;          //+0x29c
   float ws_speed;                         //+0x2ac, WS_PARAM_SPEED / 1000 (names of the ws_ params are ours)
   float ws_elem_length;                   //+0x2b0, length of an element
   float ws_elem_half_width;               //+0x2b4, WS_PARAM_ELEM_WIDTH / 2
   float ws_area_size;                     //+0x2b8, half size of the element box around the camera in x and z
   float ws_area_height;                   //+0x2bc, half height of the element box
   int ws_num_elements;                    //+0x2c0
   int ws_unknown_2c4;                     //+0x2c4
   S_vector ws_dir;                        //+0x2c8, WS_PARAM_DIR_X .. Z
   S_vector ws_dir_2;                      //+0x2d4
   S_matrix ws_matrix;                     //+0x2e0, direction matrix of ws_dir_2
   unsigned int ws_color_1;                //+0x320
   unsigned int ws_color_2;                //+0x324
   float ws_area_radius;                   //+0x328, length of (ws_area_size, ws_area_height)
   C_list<DUMMY_STRUCT> ws_dummies;        //+0x32c

   friend class I3D_driver;   //CreateFrame, Render
   I3D_scene();

//----------------------------
// Close the scene, release the camera and the special sectors, delete the listener; the last scene also
// frees the snow texture and the weather vertices.
// LS3DF 0x10048eb0 I3D_scene::`scalar deleting destructor'
   virtual ~I3D_scene();      //LS3D: ??_GI3D_scene@@EAEPAXI@Z

//----------------------------
// Move the weather system elements (around the camera, by ws_dir and the camera movement) and fill the weather
// vertex buffer with the visible ones.
   void m_UpdateWeatherSystem();

//----------------------------
// Draw the elements filled by m_UpdateWeatherSystem.
   void m_RenderWeatherSystem();

                              //names are ours
   float GetAreaSize() const{ return ws_area_size; }
   float GetAreaHeight() const{ return ws_area_height; }

                              //I3D_frame methods that do nothing for a scene
// LS3DF 0x1004e980
   virtual void I3DAPI SetDir(const S_vector &dir, float roll){}
// LS3DF 0x1004e970
   virtual void I3DAPI Update(){}
// LS3DF 0x1004e980
   virtual void I3DAPI SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask){}
// LS3DF 0x10005240
   virtual void I3DAPI SetOn(bool on){}
// LS3DF 0x1004e990
   virtual LS3D_RESULT I3DAPI SetName(const char *name){ return I3D_OK; }
// LS3DF 0x1004e990
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src){ return I3D_OK; }
// LS3DF 0x1004e9a0
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags){ return I3DERR_UNSUPPORTED; }
public:
//----------------------------
// Tick the frames in the tick list (AddTickFrame), then the scene's animations.
   virtual void I3DAPI Tick(int time);

   void SetViewProjMatrix(const S_matrix &m);

//----------------------------
// Add the shadow to the scene's shadow list and set its scene (nothing if it is already in it).
   void AddShadow(I3D_shadow *const shd);

//----------------------------
// Remove the shadow from the scene's shadow list and clear its scene.
   LS3D_RESULT DeleteShadow(I3D_shadow *const shd);

//----------------------------
// Add the mirror to the scene's mirror list and set its scene (nothing if it is already in it).
   void AddMirror(I3D_mirror *const mir);

//----------------------------
// Remove the mirror from the scene's mirror list and clear its scene.
   LS3D_RESULT DeleteMirror(I3D_mirror *const mir);

//----------------------------
// Send the sound environment to the listener (EAX 3): the blend of prev_sct's (default for NULL) and sct's
// sound properties; blend 1 = only sct. Clears SCTF_SOUND_CHANGED of both sectors.
   void m_UpdateSoundProperties(I3D_sector *sct, I3D_sector *prev_sct, float blend);

//----------------------------
// Make all sectors ready and update all portals.
   void MakeReadySectors();

   virtual LS3D_RESULT I3DAPI EnumFrames(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
      const char *mask) const;
   virtual I3D_SCENE_CALLBACK_PROC *I3DAPI SetCallback(I3D_SCENE_CALLBACK_PROC *const cb, unsigned int user);
   virtual LS3D_RESULT I3DAPI Render();
   virtual I3D_frame *I3DAPI FindFrame(const char *name, unsigned int flags) const;
   virtual void I3DAPI AddFrame(I3D_frame *const frm);
   virtual LS3D_RESULT I3DAPI DeleteFrame(I3D_frame *const frm);
   virtual void I3DAPI SetGlobalColor(const S_vector &color);
   virtual float I3DAPI GetLightness(const S_vector &pos, I3D_sector *sct, unsigned int, I3D_frame *const);
   virtual void I3DAPI SetActiveCamera(I3D_camera *cam);
   virtual LS3D_RESULT I3DAPI UnmapScreenPoint(int x, int y, S_vector &pos, S_vector &dir) const;
   virtual LS3D_RESULT I3DAPI TransformPoints(const S_vector *in, S_vector4 *out, unsigned int num) const;
   virtual bool I3DAPI TestVisibility(I3D_frame *frm, I3D_camera *cam);
   virtual LS3D_RESULT I3DAPI SetAnimation(I3D_animation_set *as, unsigned int stage, float blend,
      I3D_ANIMOPTIONS options);
   virtual I3D_animation_set *I3DAPI GetAnimationSet(unsigned int stage) const;
   virtual void I3DAPI StopAnimation(unsigned int stage);
   virtual LS3D_RESULT I3DAPI SetAnimBlend(unsigned int stage, float blend);
   virtual float I3DAPI GetAnimBlend(unsigned int stage) const;
   virtual LS3D_RESULT I3DAPI SetAnimTime(unsigned int stage, int time);
   virtual int I3DAPI GetAnimTime(unsigned int stage) const;
   virtual bool I3DAPI AnimIsOn(unsigned int stage) const;
   virtual int I3DAPI NumInterpolators() const;
   virtual I3D_interpolator *const *I3DAPI GetInterpolators() const;
   virtual void I3DAPI AddTickFrame(I3D_frame *const frm);
   virtual LS3D_RESULT I3DAPI DeleteTickFrame(I3D_frame *const frm);
   virtual I3D_sector *I3DAPI CreateSector();
                              //overloads go into the vtable in reverse order
   virtual I3D_sector *I3DAPI GetSector(const S_vector &pos, I3D_sector *suggest_sector) const;
   virtual I3D_sector *I3DAPI GetSector(const S_vector &pos, I3D_sector **sectors, int num_sectors) const;
   virtual void I3DAPI SetBackdropRange(float range_n, float range_f);
   virtual LS3D_RESULT I3DAPI SetFrameSectorPos(I3D_frame *frm, const S_vector &pos);
//----------------------------
// Close the scene, then load the hierarchy from the file (LoadHierarchy) into the primary sector and make
// the sectors ready. NULL name = only close.
   virtual LS3D_RESULT I3DAPI Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context);

//----------------------------
// Release all frames owned by the scene, the animations and the sounds of the primary sector; reset the
// sectors and the camera.
   virtual void I3DAPI Close();
//----------------------------
// Test the ray (from, dir) against the primary sector (and the extra sectors by TCF_EXTRA_SECTOR_...); fills
// the hit position and the normal (both can be NULL) and returns the frame hit; NULL = no hit. cb is called for
// each visual hit, texel_cb (TCF_COLORKEY; NULL = TestColTexel) for faces with transparent materials, user is
// passed to both. Parameter names are guesses.
   virtual I3D_frame *I3DAPI TestColGeo1(const S_vector &from, const S_vector &dir, unsigned int flags,
      S_vector *hit_pos, S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, int lod) const;

//----------------------------
// Ray test as TestColGeo1, with the distance instead of the hit position; special_frm is skipped (by flags
// TCF_EXCLUDE_FRAME, TCF_LOD_FRAME) or uses lod. Parameter names are guesses.
   virtual I3D_frame *I3DAPI TestColGeo(const S_vector &from, const S_vector &dir, unsigned int flags,
      float *dist, S_vector *normal, COLL_ENUMPROC *cb, void *user, COLL_TEXELPROC *texel_cb, I3D_frame *special_frm,
      int lod) const;
//----------------------------
// Test the ray (from, dir) against the hierarchy of frm (flags TCF_...; special_frm and lod as in TestColGeo). Fills
// col and returns the frame hit; NULL = no hit.
   virtual I3D_frame *I3DAPI TestColHierarchy(const S_vector &from, const S_vector &dir, I3D_frame *frm,
      I3D_COLLISION &col, unsigned int flags, I3D_frame *special_frm, int lod, COLL_ENUMPROC *cb) const;
//----------------------------
// Sphere tests (radius, moved from from by dir): against the primary sector (and the extra sectors by
// TCF_EXTRA_SECTOR_...), against the hierarchy of frm, against one visual. Fill the contact point of the nearest
// hit (hit_pos can be NULL) and return the frame hit; NULL = no hit. special_frm as in TestColGeo (without
// TCF_LOD_FRAME); cb gets a zero normal. Parameter names are guesses.
   virtual I3D_frame *I3DAPI TestColSphere(const S_vector &from, const S_vector &dir, float radius, unsigned int flags,
      S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const;
   virtual I3D_frame *I3DAPI TestColSphereHierarchy(const S_vector &from, const S_vector &dir, float radius,
      I3D_frame *frm, unsigned int flags, S_vector *hit_pos, I3D_frame *special_frm, COLL_ENUMPROC *cb) const;
   virtual I3D_frame *I3DAPI TestColSphereVisual(const S_vector &from, const S_vector &dir, float radius,
      I3D_visual *vis, unsigned int flags, S_vector *hit_pos) const;
//----------------------------
// Time (0..1) when two moving spheres touch: radius1 moves from from1 to to1, radius2 from from2 to to2.
// 0 = the relative movement is shorter than the radius sum, -1 = no touch.
   virtual float I3DAPI SphereToSphereD(float radius1, const S_vector &from1, const S_vector &to1, float radius2,
      const S_vector &from2, const S_vector &to2) const;
   virtual void I3DAPI SetSpace(bool);
   virtual void I3DAPI SetWeatherSystemParam(WS_PARAM param, unsigned int value);
   virtual unsigned int I3DAPI GetWeatherSystemParam(WS_PARAM param);
   virtual void I3DAPI WeatherSystemReset();
   virtual void I3DAPI WeatherSystemAddDummy(I3D_dummy *dummy);
   virtual void I3DAPI WeatherSystemDelDummy(I3D_dummy *dummy);
   virtual unsigned int I3DAPI WeatherSystemGetDummyCnt();
   virtual DUMMY_STRUCT *I3DAPI WeatherSystemGetDumies();
   virtual LS3D_RESULT I3DAPI SetViewport(unsigned int l, unsigned int t, unsigned int r, unsigned int b);

//----------------------------
// Not in LS3D; name and parameters not known (empty in LS3DF).
// LS3DF 0x1004e980
   virtual void I3DAPI unknown_108(unsigned int, unsigned int){}
                              //Insanity3D names; references: Renderer.exe's copies 0x47add0, 0x47ade0
   I3D_camera *const &GetActiveCamera() const{ return current_camera; }
   I3D_sector *const &GetPrimarySector() const{ return primary_sector; }
                              //Insanity3D names; GetExtraSector: name ours
   I3D_sector *GetExtraSector(int i) const{ return extra_sectors[i]; }
   void SetBgndColor(const S_vector &color){ bg_color = color; }
   void SetFrameSector(I3D_frame *frm){ SetFrameSectorPos(frm, frm->GetWorldPos()); }
};

#endif   //!GHIDRA_TYPES

#endif

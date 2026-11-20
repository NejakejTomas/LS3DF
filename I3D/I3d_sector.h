// Sectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_sector.obj.
// Virtual methods in LS3DF vtable order (I3D_sector 0x1009ca88, 28 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.

#ifndef __I3D_SECTOR_H
#define __I3D_SECTOR_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

                              //sct_flags (name is a guess)
#define SCTF_VISIBLE          0x00000001  //reached by the portal parsing in this frame (ProcessPortals)
#define SCTF_PARSING          0x00000002  //on the stack of ParsePortalsInSector
#define SCTF_READY            0x00000004  //set by MakeReady
#define SCTF_FIRST_PASS       0x00000010  //CTP_EnumProcFirst was done in this frame
#define SCTF_OCCLUDER         0x00000040  //MakeReady creates an occluder from the bounding mesh
#define SCTF_0080             0x00000080  //a portal leads back into a sector being parsed: the occluders of
                                          // such sectors are not used (ParsePortalsInSector)
#define SCTF_0100             0x00000100  //meaning not known; through a far portal the children of such
                                          // sectors are not culled (CTP_EnumProc)
#define SCTF_SOUND_FADE_OUT   0x00000400  //the camera left the sector: its sound properties fade out (guess)
#define SCTF_SOUND_CHANGED    0x00000800  //set by SetSoundData

#ifndef GHIDRA_TYPES
class I3D_light;
class I3D_sound;
class I3D_occluder;
class I3D_portal;

                              //empty enums are not valid C (Ghidra parser); index of the member in
                              // S_sector_sound_properties (the names SSD_... are in I3d_sector.cpp: this many enumerators
                              // in a header change the code of I3D_lit_object::Construct)
enum I3D_SECTOR_SOUND_DATA_INDEX{
};
#endif

                              //sound environment of a sector (size 0x68, SetupDefaults); the first members are
                              // Insanity3D's S_sound_env_properties, the others are EAX 3 listener properties
                              // (I3D_scene::m_UpdateSoundProperties) and switch_fade_time (a commented-out member of
                              // Insanity3D's struct)
struct S_sector_sound_properties{
                              //EAX properties:
   float room_level_lf;       //room effect level - low frequencies, ratio (0.0 ... 1.0)
   float room_level_hf;       //room effect level - high frequencies, ratio (0.0 ... 1.0)
   int decay_time;            //reverberation decay time, in msec
   float decay_hf_ratio;      //HF to LF decay time, ratio (0.0 ... 1.0)
   float reflections;         //early reflections level - relative to room effect, ratio (0.0 ... 1.0)
   int reflections_delay;     //initial reflection delay time, in msec
   float reverb;              //late reverberation level - relative to room effect, (0.0 ... 1.0)
   int reverb_delay;          //late reverberation delay time relative to initial reflection, in msec
   float env_diffusion;       //environment diffusion, ratio (0.0 ... 1.0)
                              //EAX 3 properties (ratios 0.0 ... 1.0, scaled in m_UpdateSoundProperties):
   int switch_fade_time;      //time of the volume fade between sectors, in msec
   float decay_lf_ratio;      //LF to MF decay time
   float room_level;          //room effect level
   int echo_time;             //in msec
   float echo_depth;
   int modulation_time;       //in msec
   float modulation_depth;
   float room_rolloff_factor;
   float air_absorption_hf;
   float hf_reference;
   float lf_reference;
   S_vector reflections_pan;  //GetSoundData index 20 returns its address
   S_vector reverb_pan;       //GetSoundData index 21 returns its address
#ifndef GHIDRA_TYPES
   void SetupDefaults();

//----------------------------
// Compute blend between 2 input data. Parameter 'blend' is in range 0.0f (full ssp1) to 1.0f (full ssp2). If
// use_eax is false, only switch_fade_time is blended.
   void MakeBlend(const S_sector_sound_properties &ssp1, const S_sector_sound_properties &ssp2, float blend,
      bool use_eax);
#endif
};

#ifndef GHIDRA_TYPES

class I3D_sector: public I3D_frame{
   friend class I3D_frame;    //LinkTo reads scene
   friend class I3D_light;
   friend class I3D_scene;
   friend class I3D_driver;
   friend bool __fastcall LightingProcess(void*, unsigned int, class I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);   //reads the lights
   friend void __fastcall UOL_EnumProc(I3D_frame*);
   friend void __fastcall OCCL_UpdateOcclLists(I3D_scene*);
                              //the occlusion code in I3d_occluder.cpp
   friend void __fastcall ProcessOccluders(I3D_scene*);
   friend void __fastcall ProcessOccludersInSector(I3D_sector*);
   friend void __fastcall HideOccluders(I3D_sector*);
   friend void __fastcall HideFrames(I3D_frame*);
   friend void __fastcall OCCL_PrepareSector2(I3D_sector*);
                              //the portal code in I3d_portal.cpp
   friend void __fastcall ProcessPortals(I3D_scene*);
   friend void __fastcall ParsePortalsInSector(I3D_sector*, class I3D_portal*);
   friend void __fastcall CullThruPortal(I3D_frame*, class I3D_portal*, unsigned int);
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);
   friend void __fastcall CTP_EnumProc(I3D_frame*);
   friend void __fastcall CullThruPortal_First(I3D_frame*, class I3D_portal*, unsigned int);
   friend bool AddIfInFrustum(I3D_frame*, const S_vector&, float);
   friend class I3D_portal;   //UpdatePortal reads scene
   friend class I3D_area;     //LinkTo reads scene
   friend class I3D_occluder; //UpdateShadow, LinkTo read scene
   friend class I3D_shadow;   //UpdateShadowBox reads the lights
   friend class I3D_mirror;   //UpdateV reads scene
   friend class I3D_emitor;   //Tick reads scene
   friend class I3D_projector;   //ProcessProjector reads group_bits
   friend class ShadowVisual;    //ProcessShadow: the same as I3D_projector
   friend void __fastcall FindReceiversR(I3D_frame*);   //reads group_bits
   friend class I3D_object;   //m_AddFGroups: sct_change_count, fog_light
   friend class I3D_lit_object;  //m_AddFGroups: sct_change_count, fog_light
   friend class I3D_singlemesh;  //m_AddFGroups: sct_change_count, fog_light
   friend class I3D_billboard;   //m_AddFGroups: sct_change_count, fog_light
   friend class I3D_part_element_base;   //m_AddFGroups: fog_light
   friend class I3D_morph;    //m_AddFGroups: sct_change_count, fog_light
   friend class I3D_sound;    //m_UpdateSound reads sct_flags, sound_blend
   friend void __fastcall UpdatePortalInterconnection(class I3D_scene*);
                              //adds the loaded frames to the scene
   friend LS3D_RESULT LoadHierarchy(const char*, unsigned int, LS3D_CALLBACK_PROC*, void*, I3D_frame*);
protected:
   int sct_change_count;      //+0x140, incremented when a light in the sector or the group bits change
                              // (name is a guess)
   C_list<I3D_light*> lights; //+0x144, I3D_scene::SetGlobalColor sets their color
   int num_fog_lights;        //+0x154, lights of types 5 - 7 in lights (names from Insanity3D)
   C_list<I3D_sound*> sound_list;   //+0x158
   S_sector_sound_properties sound_props; //+0x168
   unsigned int sct_flags;    //+0x1d0 (name is a guess; I3D_scene tests 0x200, 0x1000, 0x2000)
   unsigned int group_bits;   //+0x1d4
                              //bounding mesh of the sector in local space (names are guesses; Duplicate,
                              // UpdateCHPlanesW)
   int num_bound_verts;       //+0x1d8
   int num_bound_faces;       //+0x1dc
   S_vector *bound_verts;     //+0x1e0
   unsigned short *bound_faces;  //+0x1e4, 3 vertex indices per face
                              //blend of the sound properties when the camera changes the sector (Render; names
                              // are guesses)
   float sound_blend;         //+0x1e8, 0 .. 1
   unsigned int sound_blend_time;   //+0x1ec, timeGetTime() of the last change
   I3D_light *fog_light;      //+0x1f0, current fog light, NULL = none
   C_list<I3D_portal*> portals;  //+0x1f4, portals of the sector (name is a guess)
   C_list<I3D_portal*> connected_portals; //+0x204, portals of other sectors leading into this one
                              // (name from Insanity3D; UpdatePortalInterconnection)
   class I3D_scene *scene;    //+0x214, scene of a primary sector (I3D_driver::FindFrameFast)
                              //planes of the bounding mesh in world space (convex hull; names are guesses,
                              // from UpdateCHPlanesW)
   int num_ch_planes;         //+0x218
   S_plane *ch_planes;        //+0x21c
   I3D_sector *next_sector;   //+0x220, list of the scene's sectors (I3D_scene::GetSector)
   I3D_sector *prev_sector;   //+0x224, ring of the scene's sectors with next_sector
   I3D_occluder *first_occluder; //+0x228
                              //+0x22c, occluder made of the bounding mesh by MakeReady
                              // (SCTF_OCCLUDER), linked to the scene's primary sector by
                              // AddToRemoveFromSceneRing (name is a guess)
   I3D_occluder *bound_occluder;
   I3D_frame *last_visible;   //+0x230, end of the list of visible frames that starts at the sector (linked by
                              // I3D_frame::next_visible; ProcessPortals; name is a guess)

private:
   I3D_sector();

//----------------------------
// Make ch_planes from the bounding mesh and the world matrix (equal planes only once).
   void UpdateCHPlanesW();

public:
//----------------------------
// Move the sector from its scene's ring to the ring of scn (NULL = only remove it).
   void AddToRemoveFromSceneRing(I3D_scene *scn);
   void MakeReady();
   I3D_light *GetFogLight() const{ return fog_light; }   //Insanity3D name
   const C_list<I3D_light*> &GetLights() const{ return lights; }   //name from Insanity3D's GetLights1


   virtual LS3D_RESULT I3DAPI SetName(const char *name);
private:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
//----------------------------
// Leave the scene; disconnect the lights, sounds and portals; delete the own portals.
// LS3DF 0x1004ee60 I3D_sector::`scalar deleting destructor'
   virtual ~I3D_sector();     //LS3D: ??_EI3D_sector@@EAEPAXI@Z
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual void I3DAPI AddLight(I3D_light *lp);
   virtual LS3D_RESULT I3DAPI DeleteLight(I3D_light *lp);
   virtual void I3DAPI AddSound(I3D_sound *sp);
   virtual LS3D_RESULT I3DAPI DeleteSound(I3D_sound *sp);
   virtual LS3D_RESULT I3DAPI SetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index, unsigned int data);
   virtual unsigned int I3DAPI GetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index) const;
   virtual bool I3DAPI CheckPoint(const S_vector &pos);
   virtual void I3DAPI SetGroupBits(unsigned int bits);
};

                              //incremented when a sector changes its scene (LS3D name)
extern int sectorVersion;

#endif   //!GHIDRA_TYPES

#endif

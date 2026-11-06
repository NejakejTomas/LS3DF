// I3D driver (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_driver 0x1009b830, 41 entries). Signatures from the LS3D mangled
// names. LS3DF has one new method at slot 16 and one at slot 39 (not known yet); LS3D's EnumScenes,
// EnumAnimations, SmoothVisuals and SaveHierarchy are not checked.

#ifndef __I3D_DRIVER_H
#define __I3D_DRIVER_H

#include <windows.h>          //DrawText -> DrawTextA, as in LS3D's mangled name
#include "LS3D.h"
#include "C_list.h"
#include "I3D\I3d_frame.h"

                              //visual types (four-character codes); names from VisualType2String
enum I3D_VISUAL_TYPE{
   I3D_VISUAL_SHADOW = 0x00444853,        //"SHD"
   I3D_VISUAL_PART_BASE = 0x42545250,     //"PRTB"
   I3D_VISUAL_BILLBOARD = 0x44524242,     //"BBRD"
   I3D_VISUAL_PART_ELEMENT = 0x45545250,  //"PRTE"
   I3D_VISUAL_MORPH = 0x4850524d,         //"MRPH"
   I3D_VISUAL_PROJECTOR = 0x4a4f5250,     //"PROJ"
   I3D_VISUAL_SINGLEMESH = 0x4d474e53,    //"SNGM"
   I3D_VISUAL_LIT_OBJECT = 0x50414d4c,    //"LMAP"
   I3D_VISUAL_SINGLEMORPH = 0x524d4d53,   //"SMMR"
   I3D_VISUAL_MIRROR = 0x5252494d,        //"MIRR"
   I3D_VISUAL_LENSF = 0x534e454c,         //"LENS"
   I3D_VISUAL_OBJECT = 0x5f4a424f,        //"OBJ_"
};

                              //lit vertex, VF_LVERTEX (LS3D type name; size 0x18 from C_list<LVERTEX>; member
                              // names are guesses, the color is set by DrawLines)
struct LVERTEX{
   float x, y, z;
   unsigned int diffuse;      //+0x0c
   float u, v;                //+0x10
};

                              //lit vertex with 2 UV sets, VF_LVERTEX2 (name is a guess)
struct LVERTEX2{
   float x, y, z;
   unsigned int diffuse;      //+0x0c
   float u, v;                //+0x10
   float u2, v2;              //+0x18
};

                              //texture coordinates (name from LS3D)
struct I3D_text_coor{
   float u, v;
};

                              //transformed position (Insanity3D name)
struct S_vectorw{
   float x, y, z, w;
};

#ifndef GHIDRA_TYPES

                              //DrawTriangles flags (the low byte is the transparency; names are guesses)
#define I3DDRAW_TRANSFORMED   0x100 //verts are S_vectorw (x, y, z, rhw)
#define I3DDRAW_NOCULL        0x200
#define I3DDRAW_CULL_CW       0x400

                              //only the values used so far; names from Insanity3D where the meaning is the
                              // same, others are guesses
enum I3D_RENDERSTATE{
   RS_LINEARFILTER = 0,
   RS_MIPMAP = 2,             //mip filter: 0 = none, 1 = point, 2 = linear
   RS_USEZB = 3,
   RS_USEWB = 4,              //w-buffer instead of z-buffer
   RS_CLEAR = 5,              //clear the screen before rendering
   RS_CLEAR_ZB = 6,           //clear the z-buffer (and stencil) before rendering (name is a guess)
   RS_DITHER = 7,
   RS_MIPMAP_LODBIAS = 8,
   RS_WIREFRAME = 9,
   RS_DRAWVISUALS = 18,       //setting it makes the renderer recompute all geometry
   RS_FOG = 19,               //can't be set with m_ProblemFlags 0x80
   RS_LOD_SCALE = 20,         //float
   RS_LOD_LOWER = 21,         //material-only LOD: use one level lower (name is a guess)
   RS_LMTRUECOLOR = 34,       //true color lightmaps
   RS_LMDITHER = 35,          //dither 16-bit lightmaps
   RS_UNKNOWN_38 = 38,        //copied by Render (meaning not known)
   RS_USESHADOWS = 43,
   RS_FF_TREE = 49,           //put named frames into the fast-find tree (name is a guess)
   RS_ICON_SIZE = 50,         //in 1/100
   RS_UNKNOWN_51 = 51,        //projectors are rendered only when set
   RS_NONORTHO_TESSELLATION = 53,   //1 / value = RsNonOrthoTessellation
   RS_PROJECTOR_54 = 54,      //see projector_rs54
   RS_SHADOW_55 = 55,         //see shadow_rs55
   RS_FREE_VRAM_VB = 62,      //value 666: free all vertex buffers in video memory
};
enum I3DSTATSINDEX{          //names from Insanity3D
   I3DSTATS_VOLUME,
   I3DSTATS_RENDER,
   I3DSTATS_SCENE,
   I3DSTATS_VIDEO,
   I3DSTATS_MEMORY,
   I3DSTATS_SOUND,
   I3DSTATS_BSP,
};

                              //collision test counters (I3DSTATS_VOLUME; names from Insanity3D)
struct I3D_stats_volume{
   unsigned int sphere_sphere, sphere_rectangle;
   unsigned int sphere_box, sphere_face;
   unsigned int line_sphere, line_rectangle;
   unsigned int line_box, line_face;
};

#define NUM_RENDERSTATES      0x3f  //number of I3D_RENDERSTATE values (name is a guess)

class I3D_scene;
class I3D_visual;
class I3D_landscape;
class I3D_sector;
class I3D_sound;
class I3D_material;
class I3D_anim_material;
class I3D_face_group;
class I3D_mesh_level;
class I3D_mesh_object;
class I3D_animation_set;
class I3D_pose;
class I3D_pose_set;
struct I3D_triface;
struct I3D_bbox;
struct I3D_bsphere;
struct S_vector2;
class ITexture;

typedef void I3DAPI I3D_ENUMVISUALPROC(unsigned int visual_type, const char *friendly_name);

                              //returns the name of a frame type ("FRAME_VISUAL", ...)
const char *FrameType2StringFunc(I3D_FRAME_TYPE type);

//----------------------------

class I3D_driver{
   friend class I3D_landscape;   //constructor adds itself to landscapes
   friend class BreBre;       //creates and deletes it (Globals.cpp)
   friend class I3D_scene;    //Close clears sound_fade_sectors
   friend class ISND_driver;  //SetVolume reads sounds
   friend class I3D_sound;    //destructor removes itself from sounds
   friend class I3D_dummy;    //destructor reads scenes
   friend class LightMap;     //destructor removes its texture from lm_textures
   int unknown_04;
   C_list<ITexture*> lm_textures;   //+0x08, lightmap textures (name is a guess)
   C_list<I3D_landscape*> landscapes;   //+0x18, all landscapes; drawn by Render (names are guesses)
   C_list<I3D_sector*> sound_fade_sectors;   //+0x28, sectors whose sound properties fade in or out (Render)
   C_list<I3D_sound*> sounds; //+0x38, I3D_sound frames made by CreateFrame
   C_list<I3D_scene*> scenes; //+0x48
   unsigned short next_emitor_id;  //+0x58

   I3D_driver();
   ~I3D_driver();

                              //build a balanced fast-find tree of OFFD_pFrameList[first .. first+count) into
                              // *branch; frames with the same name are chained by ff_right
   void OFFD_RebuildBranchOfFFTree_(I3D_frame **branch, int first, int count);

                              //software rasterizer: fill the faces (vertices are x, y pairs; y < 256,
                              // x < 256) with 0xf000 into a 16-bit buffer
   void m_DrawFilledTrianglesSW(int *verts, I3D_triface *faces, unsigned int num_faces, unsigned short *dest,
      unsigned int pitch);

                              //the same with 0xff into pABuffer (256 x 256 bytes)
   void m_DrawFilledTrianglesSW_BYTE(int *verts, I3D_triface *faces, unsigned int num_faces);

                              //render.cpp; create and release the render helpers (particle renderer)
   LS3D_RESULT initRender();
   void closeRender();
                              //render.cpp; parts of Render (inline)
   static void m_AddSectorFrames(I3D_sector *sct);
   static void m_SortRenderList();
   static void m_DrawRenderList();
                              //render.cpp; PrecacheScene for frm, its siblings and their children (name is ours)
   static void m_PrecacheFrames(I3D_frame *frm);

                              //create a material with the texture from bitmap resource 'id' of LS3DF.dll
   I3D_material *m_GetSysIconFromRes(int id);
public:
                              //find a frame by name in the fast-find tree, starting at the first frame
                              // with the name and following the chain of the same names up to 'frm';
                              // pFFLastUp_ is set to the parent of the result in the tree
   I3D_frame *FindFrameFast_(const char *name, I3D_frame *frm);

                              //draw the faces (vertices in the xy plane of bbox) as a shadow mask into tex
                              // (16 bit, 0xf000 where covered); with RS_SHADOW_SMOOTH 2 x 2 samples per texel
   LS3D_RESULT m_CreateShadowTexture(S_vector2 *verts, unsigned int num_verts, I3D_triface *faces,
      unsigned int num_faces, ITexture *const tex, const I3D_bbox &bbox);

                              //new id for an emitor (name is ours, as Insanity3D's GetTextureSortID)
   inline unsigned short GetEmitorID(){
      return next_emitor_id++;
   }

   virtual LS3D_RESULT I3DAPI Init(unsigned int);
   virtual LS3D_RESULT I3DAPI Close();
   virtual void I3DAPI Tick(int time);
   virtual int I3DAPI GetTickTime() const;
   virtual LS3D_RESULT I3DAPI GetStats(I3DSTATSINDEX index, void *data);
   virtual LS3D_RESULT I3DAPI SetState(I3D_RENDERSTATE state, int value);
   virtual int I3DAPI GetState(I3D_RENDERSTATE state) const;
   virtual LS3D_RESULT I3DAPI Render(I3D_scene *const scene);
   virtual void I3DAPI DrawPoint(const S_vector &pos, const S_vector &color, unsigned int);
   virtual void I3DAPI DrawPoint2D(int x, int y, const S_vector &color, unsigned int);
   virtual void I3DAPI DrawLine(const S_vector &from, const S_vector &to, const S_vector &color, unsigned int);
   virtual void I3DAPI DrawLines(const S_vector *verts, unsigned int num_verts, const unsigned short *indices,
      unsigned int num_indices, const S_vector &color, unsigned int, unsigned int);
   virtual LS3D_RESULT I3DAPI DrawTriangles(const void *verts, unsigned int num_verts,
      const unsigned short *indices, unsigned int num_indices, const S_vector &color, unsigned int,
      unsigned int, I3D_text_coor *);
                              //not in LS3D (name is ours): draw a circle outline in screen coordinates
                              // (num_segments lines); low byte of flags = transparency
   virtual void I3DAPI DrawCircle2D(const S_vector2 &center, float radius, const S_vector &color,
      int num_segments, unsigned int flags);
   virtual void I3DAPI DrawText(const S_vector &pos, const char *text, unsigned char, float);
   virtual void I3DAPI DrawText2D(int x, int y, const char *text, unsigned char, float);
   virtual void I3DAPI DrawSprite(const S_vector &pos, I3D_material *const mat, unsigned char, float);
   virtual void I3DAPI DrawBox(const I3D_bbox &bbox, const S_vector *, const S_vector *, unsigned short);
   virtual void I3DAPI DrawSphere(const S_matrix &matrix, const I3D_bsphere &bsphere, const S_vector &color,
      unsigned short);
   virtual I3D_visual *I3DAPI CreateVisual(I3D_VISUAL_TYPE type);
   virtual I3D_frame *I3DAPI CreateFrame(I3D_FRAME_TYPE type);
   virtual I3D_material *I3DAPI CreateMaterial();
   virtual I3D_anim_material *I3DAPI CreateAnimMaterial();
   virtual I3D_triface *I3DAPI CreateTrifaceArray(int num_faces);
   virtual I3D_face_group *I3DAPI CreateFaceGroup();
   virtual I3D_mesh_level *I3DAPI CreateMeshLevel();
   virtual I3D_mesh_object *I3DAPI CreateMesh();
   virtual I3D_animation_set *I3DAPI CreateAnimationSet();
   virtual I3D_pose *I3DAPI CreatePose();
   virtual I3D_pose_set *I3DAPI CreatePoseSet();
   virtual const char *I3DAPI FrameType2String(I3D_FRAME_TYPE type) const;
   virtual const char *I3DAPI VisualType2String(I3D_VISUAL_TYPE type) const;
                              //'all' also lists the particle and shadow visuals
   virtual LS3D_RESULT I3DAPI EnumVisualTypes(I3D_ENUMVISUALPROC *const proc, bool all) const;
                              //find the frame with the name that is in the scene
   virtual I3D_frame *I3DAPI FindFrameFast(I3D_scene *const scene, const char *name) const;
   virtual void I3DAPI OptimalizeFastFindData();
   virtual LS3D_RESULT I3DAPI EnumFFTree(I3D_ENUMPROC *proc, unsigned int user) const;
   virtual void I3DAPI DeleteFromSceneTickList(I3D_frame *frm);
   virtual void I3DAPI DeleteFromAllShadows(I3D_frame *frm);
   virtual void I3DAPI DeleteFromAllTargets(I3D_frame *frm);
                              //render.cpp; not in LS3D (name is ours): build the render data of all objects of
                              // the scene's sectors in all levels of detail (m_AddFGroups), nothing is drawn
   virtual void I3DAPI PrecacheScene(I3D_scene *scene);
                              //called after video memory is allocated or freed (textures, vertex and
                              // index buffers); LS3D sums the used video memory here, LS3DF's is empty
   virtual void I3DAPI m_RecomputeUsedVRAM();
};

                              //fast-find tree of all frames, sorted by name (names from LS3D publics)
extern I3D_frame *pFFRoot;
extern I3D_frame *pFFLastUp_; //parent of FindFrameFast_'s result in the tree
extern I3D_frame **OFFD_pFrameList;
extern int OFFD_ListUsed;

extern I3D_stats_volume volumeStats;  //I3d_driver.cpp; cleared by IGraph::Init
extern int renderState[NUM_RENDERSTATES];  //I3d_driver.cpp; value of each I3D_RENDERSTATE
extern bool I3DIsInit;        //I3d_driver.cpp
extern unsigned int ZBufferEnable; //I3d_driver.cpp; D3DZB_... used when the z-buffer is on
                              //I3d_driver.cpp; renderState[54] and [55] as used by the projectors and the
                              // shadows: divided by 4 (rounded up) with m_ProblemFlags 0x100 (names are guesses)
extern int projector_rs54;
extern int shadow_rs55;
extern bool RecomputeAllGeometry;   //render.cpp; set by SetState(RS_DRAWVISUALS), cleared by Render

#endif   //!GHIDRA_TYPES

#endif

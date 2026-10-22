// Lightmapped objects (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_lit_object.obj.
// Virtual methods in LS3DF vtable order (frame part 0x1009bd70) up to GetRectInfoFlags. Member names are guesses.

#ifndef __I3D_LIT_OBJECT_H
#define __I3D_LIT_OBJECT_H

#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\lightmap.h"

#define LIT_NUM_LEVELS        6     //lightmap levels (SetActiveLevel)
#define LIT_DEFAULT_MODE      2     //S_lit_level::mode after construction (meaning not known)

                              //lightmap of one mesh LOD (name is a guess; LS3D message: "litLod")
struct S_lit_lod{
#ifdef GHIDRA_TYPES
   void *vtbl;
#else
   virtual ~S_lit_lod();
#endif
   int unknown_04;
   int unknown_08;
   int unknown_0c;
   unsigned char unknown_10[0x2c - 0x10];
   bool need_update;          //+0x2c
   unsigned char unknown_2d[0x50 - 0x2d];
   RECTANGLE_INFO *rect_infos;   //+0x50, lightmap rectangles
   int num_rect_infos;        //+0x54
   LightMap *lightmap;        //+0x58
   int unknown_5c;
   int unknown_60;
   C_IBuffer *index_buffer;   //+0x64 (name is a guess)
   unsigned char unknown_68[0x70 - 0x68];
   unsigned int lm_memory;    //+0x70, size of the lightmap data
};

                              //one lightmap level
struct S_lit_level{
   bool constructed;          //+0x00, cleared by Destruct (name is a guess)
   unsigned char unknown_01[3];
   unsigned int mode;         //+0x04, set by SetMode
   float unknown_08;          //5.0 after construction
   float unknown_0c;          //45.0 after construction
   S_lit_lod *lods[MESH_MAX_LODS];  //+0x10, per mesh LOD
};

                              //vertex used by Construct (LS3D type name; size 0x2c from C_list<VERTEX_STRUCT>,
                              // no constructor in LS3DF; members not known yet)
struct VERTEX_STRUCT{
   unsigned char unknown_00[0x2c];
};

#ifndef GHIDRA_TYPES

class I3D_scene;
struct S_vector;
typedef void I3DAPI I3D_LIT_CALLBACK(LS3D_CALLBACK_MESSAGE, unsigned int, unsigned int, void*);

class I3D_lit_object: public I3D_object{
   friend class I3D_driver;   //CreateVisual
protected:
   int active_level;          //+0x21c, index into levels
   S_lit_level levels[LIT_NUM_LEVELS]; //+0x220

private:
   I3D_lit_object();

//----------------------------
// Delete the lightmaps of all levels.
// LS3DF 0x100215e0 I3D_lit_object::`scalar deleting destructor'
   ~I3D_lit_object();         //LS3D: ??1I3D_lit_object@@EAE@XZ

public:
                              //I3D_object overrides
   virtual void I3DAPI SetMesh(I3D_mesh_object *const mesh, bool);
                              //mark the lightmaps of all LODs for update
   virtual void I3DAPI UpdateVertices();
                              //mark the lightmaps of one LOD for update
   virtual void I3DAPI UpdateVertices(int lod);

                              //I3D_lit_object part
   virtual LS3D_RESULT I3DAPI Construct(I3D_scene*, S_vector&, float, unsigned int, I3D_LIT_CALLBACK*,
      void*);
   virtual LS3D_RESULT I3DAPI Destruct(unsigned int);
   virtual LS3D_RESULT I3DAPI Load(int);
   virtual LS3D_RESULT I3DAPI Save(int);
                              //destruct the lightmaps and set the mode of the active level
   virtual LS3D_RESULT I3DAPI SetMode(unsigned int mode);
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const);
   virtual void I3DAPI SetActiveLevel(int level);
                              //memory used by the lightmaps of all levels and LODs
   virtual unsigned int I3DAPI GetTotalLMMemory();
                              //number of lightmap rectangles of one LOD and level
   virtual int I3DAPI GetNumRectInfos(int lod, int level);
                              //lightmap rectangles of one LOD and level
   virtual void *I3DAPI GetRectInfos(int lod, int level);
                              //copy the rectangles into the lightmap texture (true color only)
   virtual void I3DAPI UpdateLMFromRectInfos(int lod, int level);
                              //lock the index block of one LOD and level; returns 0, or -1 without the LOD
   virtual unsigned int I3DAPI GetRectInfoFlags(int lod, int level, int);
public:
                              //render list (mocks, see the .cpp)
   virtual void m_AddFGroups();
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

#endif   //!GHIDRA_TYPES

#endif

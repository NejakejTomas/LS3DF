// Lightmapped objects (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_lit_object.obj.
// Virtual methods in LS3DF vtable order (frame part 0x1009bd70) up to GetRectInfoFlags. Member names are guesses.

#ifndef __I3D_LIT_OBJECT_H
#define __I3D_LIT_OBJECT_H

#include "I3D\I3d_object.h"
#include "I3D\I3d_mesh.h"
#include "I3D\lightmap.h"

#define LIT_NUM_LEVELS        6     //lightmap levels (SetActiveLevel)
#define LIT_DEFAULT_MODE      2     //S_lit_level::mode after construction
                              //S_lit_level::mode flags (names are guesses)
#define LITM_COLORS           1     //litLod::Create: the loaded vertex colors
#define LITM_LIGHTMAP         2     //lightmaps (else vertex colors)
#define LITM_NUM_VERTS        4     //Load: the number of vertex colors is in the file

                              //header of one lightmap level in the file (name is a guess)
#pragma pack(push, 1)
struct S_lit_level_header{
   unsigned char version;     //LIT_FILE_VERSION
   unsigned char mode;        //S_lit_level::mode
   int num_lods;              //must be the mesh's
   float resolution;          //S_lit_level::resolution
   float max_angle;           //S_lit_level::max_angle
   unsigned char level;       //1 .. LIT_NUM_LEVELS
};
#pragma pack(pop)
#define LIT_FILE_VERSION      '!'

#ifdef GHIDRA_TYPES
struct litLod;
#else
                              //vertex of a lit LOD: a mesh vertex in one lightmap rectangle (type name is a
                              // guess; LS3D message: "pVI->rect")
struct S_lit_vertex{
   unsigned short vertex;     //index into the vertices of the mesh level
   unsigned short rect;       //index into litLod::rect_infos
};

                              //lightmap of one mesh LOD (LS3D name; member names are guesses)
class litLod: public lod{
   friend class I3D_lit_object;
public:
   int num_lverts;            //+0x30, number of lit vertices
   S_vector2 *uvs;            //+0x34, UV of each lit vertex, from the mesh (LS3D: m_pUV)
   S_vector2 *lit_uvs;        //+0x38, lightmap UV of each lit vertex (LS3D: m_pLitUV)
   void *unknown_3c;          //only deleted
   S_lit_vertex *lverts;      //+0x40
   union{
      unsigned int *colors;   //+0x44, without lightmap (lm_memory = 0): color of each mesh vertex
      COMPLETE_VB_STRUCT lit_vertices; //with lightmap
   };
   RECTANGLE_INFO *rect_infos;   //+0x50, lightmap rectangles
   int num_rect_infos;        //+0x54 (LS3D: m_numRectangles)
   LightMap *lightmap;        //+0x58
   int num_fgroups;           //+0x5c
   unsigned short **fg_rects; //+0x60, per face group: lightmap rectangle of each face
   COMPLETE_IB_STRUCT index_buffer; //+0x64, faces as indices into the lit vertices
   unsigned int lm_memory;    //+0x70, memory used by the lightmap texture data

                              //inline (I3D_lit_object::Load inlines it)
   litLod(){
      num_lverts = 0;
      uvs = NULL;
      lit_uvs = NULL;
      unknown_3c = NULL;
      frame_change_count = 0;
      lightmap = NULL;
      num_fgroups = 0;
      fg_rects = NULL;
      rect_infos = NULL;
      num_rect_infos = 0;
      index_buffer.Clear();
      lverts = NULL;
      lit_vertices.Clear();
      lm_memory = 0;
      vertices_dirty = true;
   }
// LS3DF 0x10029f60 litLod::`scalar deleting destructor'
   virtual ~litLod();

//----------------------------
// Make the vertices of the level of detail: the mesh vertices with the loaded colors (LITM_COLORS), the lit
// vertices with the mesh UVs and the lightmap UVs, or only the mesh vertices if nothing was loaded; false = out
// of memory. mode: S_lit_level::mode.
   bool Create(I3D_mesh_level *mesh_level, I3D_mesh_object *mesh, unsigned int mode);

//----------------------------
// After the lit vertices, rectangles and face rectangles are set: make the lightmap texture and the lightmap UVs;
// without 'loaded' also allocate the index buffer and fill it from the face groups of mesh_level.
   bool postProcess(I3D_mesh_level *mesh_level, bool loaded);

//----------------------------
// Index of the lit vertex of mesh vertex 'vertex' in rectangle 'rect'; 0 if there is none.
   inline unsigned short m_GetLVertex(unsigned short &vertex, unsigned short &rect);

                              //inline (I3D_lit_object::Load inlines it); allocate the face rectangle lists of
                              // 'num' face groups; false = out of memory
   bool SetNumFGI(int num){
      fg_rects = new unsigned short*[num];
      if(!fg_rects)
         return false;
      num_fgroups = num;
      memset(fg_rects, 0, num * sizeof(unsigned short*));
      return true;
   }
                              //inline (I3D_lit_object::Load inlines it); set the face rectangles of face group i
   void AddFGindex(unsigned short *face_rects, int i){
      if(i >= num_fgroups)
         dbgPrintf("!! Illegal order:%d  m_numPIndex:%d   litLod::AddFGindex()", i, num_fgroups);
      else
         fg_rects[i] = face_rects;
   }
};
#endif   //!GHIDRA_TYPES
                              //one lightmap level
struct S_lit_level{
   bool constructed;          //+0x00, cleared by Destruct (name is a guess)
   unsigned char unknown_01[3];
   unsigned int mode;         //+0x04, set by SetMode
   float resolution;          //+0x08, lightmap pixels per unit (Construct; 5.0 after construction)
                              //+0x0c, faces with normals up to this angle (degrees) share a lightmap
                              // rectangle (45.0 after construction)
   float max_angle;
   litLod *lods[MESH_MAX_LODS];  //+0x10, per mesh LOD
};

                              //Construct flags (names are guesses; LITCF_SHADOWS is VertexLightingProcess's
                              // VLPF_SHADOWS)
#define LITCF_SHADOWS         0x01  //shadows of the lights (rays tested in the scene)
#define LITCF_BLUR            0x04  //blur the lightmaps
#define LITCF_ALLOW_CANCEL    0x08  //ESC cancels (Insanity3D's I3D_LIGHT_ALLOW_CANCEL; LS3DF never cancels)
#define LITCF_ONE_RECT        0x10  //all faces into one lightmap rectangle, projected along 'dir'
#define LITCF_TEST_PATTERN    0x20  //no lighting: a test pattern (borders, checker board)

                              //types used by Construct (LS3D type names, from its C_list members; member
                              // names are guesses)
                              //mesh vertex in world space
struct VERTEX_STRUCT{
   S_vector pos;
   S_vector2 lm_pos;          //+0x0c, position in the lightmap rectangle, in pixels
   S_vector2 lm_uv;           //+0x14, position in the lightmap rectangle, 0 .. 1
                              //+0x1c, lightmaps: lm_uv is set and the vertex is not in the lit vertices yet;
                              // vertex colors: the vertex is lit
   bool marked;
   unsigned short index;      //+0x1e, index of the mesh vertex
   S_vector normal;           //+0x20
};

                              //face of the mesh level
struct FACE_STRUCT{
   class I3D_face_group *fgroup;
   unsigned short fgroup_index;  //+0x04
   unsigned short face_index; //+0x06, in the face group
   I3D_triface face;          //+0x08, indices into the vertices
   bool is_free;              //+0x0e, not in a lightmap rectangle yet
   S_vector normal;           //+0x10
};

                              //lightmap rectangle of a face
struct NEW_FACE_STRUCT{
   unsigned short face;       //index in the face group
   unsigned short rect;
};

                              //lit vertex: a mesh vertex in one lightmap rectangle
struct NEW_VERTEX_STRUCT{
   unsigned short vertex;
   unsigned short rect;
   S_vector2 lm_uv;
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
                              //compute the lightmaps (LITM_LIGHTMAP) or the vertex colors of the active level
                              // from the lights of the object's sector; resolution: lightmap pixels per unit;
                              // dir: projection direction of LITCF_ONE_RECT; flags: LITCF_...; cb gets the
                              // progress
   virtual LS3D_RESULT I3DAPI Construct(I3D_scene *scene, S_vector &dir, float resolution, unsigned int flags,
      I3D_LIT_CALLBACK *cb, void *context);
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
                              //render list
   virtual void m_AddFGroups();
                              //draw one face group: without lightmaps in a debug color, with vertex colors, or
                              // with the lightmap (one pass with m_HardwareCaps bit 0x80, else up to three)
   virtual void m_RenderFGroup(RENDER_FG_HELP_STRUCT *fg);
};

#endif   //!GHIDRA_TYPES

#endif

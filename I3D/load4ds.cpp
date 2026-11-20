// Reader of .4ds image files (LS3DF.dll, game 1.2). The file name follows LS3D's load4ds.obj. LS3DF has no
// SaveImage (LS3D builds .4ds files from .3ds ones; LS3DF only reads them).

#include "I3D\Load.h"
#include <string.h>
#include "I3D\I3d_driver.h"
#include "I3D\I3d_material.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_object.h"
#include "I3D\I3d_target.h"
#include "I3D\I3d_shadow.h"

                              //rw_data.dll (LS3D: _dtaOpen@8, _dtaClose@4)
extern "C" int __stdcall dtaOpen(const char *name, int mode);
extern "C" void __stdcall dtaClose(int handle);

#define IMAGE_VERSION         0x1d  //version of the .4ds files LS3DF reads (name is a guess)
#define SHADOW_VERSION        2     //version of the .6ds files LS3DF reads (name is a guess)
#define NUM_FRAME_TYPES       (FRAME_EMITOR + 1)
                              //vertex count of a mesh level that has only texture coordinates; the
                              // positions are those of the first level (name is a guess)
#define MESH_UV_ONLY          0xffff
                              //vis_flags not taken from the file (meaning not known)
#define VISF_NOT_LOADED       0x00180000

                              //visual types by their index in the file
static const I3D_VISUAL_TYPE visual_types[] = {
   I3D_VISUAL_OBJECT,
   I3D_VISUAL_LIT_OBJECT,
   I3D_VISUAL_SINGLEMESH,
   I3D_VISUAL_SINGLEMORPH,
   I3D_VISUAL_BILLBOARD,
   I3D_VISUAL_MORPH,
   I3D_VISUAL_LENSF,
   I3D_VISUAL_PROJECTOR,
   I3D_VISUAL_MIRROR,
};

                              //loader state (LS3D names)
I3D_frame *LoadFramy[LOAD_MAX_FRAMES];
int LoadFramu;
I3D_material *LoadMaterialy[LOAD_MAX_MATERIALS];
int LoadMaterialu;
int LoadAnimCount;
                              //defined here, not in Load.cpp: LS3D and LS3DF have it among this object's globals
void *LoadCbContext;
                              //explicitly initialized: LS3DF has them after the other globals, in this order
LS3D_RESULT ImageErrFlg = I3D_OK;   //LS3DF 0x101c3be4
                              //counts in a .6ds file, after the header (names are guesses); static, not
                              // local: LoadShadowImage counts num_meshes down in it (as in LS3D)
struct S_shadow_counts{
   unsigned short num_vertices;
   unsigned short num_indices;
   unsigned short num_meshes;
};
static S_shadow_counts shadow_counts = {0};  //LS3DF 0x101c3be8
int LoadImageHandle = 0;      //LS3DF 0x101c3bfc
FILE *SaveImageFile = NULL;   //LS3DF 0x101c3c00, not used (LS3D name)
const char *ImageFileName = NULL;   //LS3DF 0x101c3c04
// LS3DF 0x10060c60 `dynamic initializer for 'LoadTargetList''
C_list<I3D_target*> LoadTargetList;

//----------------------------

// LS3DF 0x10060cb0
LS3D_RESULT LoadImage(const char *fname, const _FILETIME*){
   LoadFramu = 0;
   LoadMaterialu = 0;
   LoadAnimCount = 0;
   LoadTargetList.reset();
   if(!fname || !*fname)
      return I3DERR_INVALIDPARAMS;
   LoadImageHandle = dtaOpen(fname, 0);
   if(LoadImageHandle < 0)
      return I3DERR_NOFILE;
                              //header: "4DS", version, file time (not used)
   char file_id[4];
   file_id[0] = 0;
   dtaRead(LoadImageHandle, file_id, sizeof(file_id));
   if(strcmp(file_id, "4DS")){
      dtaClose(LoadImageHandle);
      return I3DERR_FILECORRUPTED;
   }
   int version = 0;
   dtaRead(LoadImageHandle, &version, 2);
   if(version != IMAGE_VERSION){
      dtaClose(LoadImageHandle);
      return I3DERR_BADVERSION;
   }
   _FILETIME file_time;
   dtaRead(LoadImageHandle, &file_time, sizeof(file_time));
   ImageFileName = fname;
   ImageErrFlg = I3D_OK;
                              //materials
   dtaRead(LoadImageHandle, &LoadMaterialu, 2);
   for(int i = 0; i < LoadMaterialu; i++){
      LoadProgress((float)(i / 2) / LoadMaterialu);
      unsigned int mat_flags;
      dtaRead(LoadImageHandle, &mat_flags, sizeof(mat_flags));
      I3D_material *mat;
      if(mat_flags & MATF_ANIM){
         mat = pI3DDriver->CreateAnimMaterial();
         if(!mat){
            dbgPrintf("!! Anim. Material not created  LoadImage() %s", fname);
            ImageErrFlg = I3DERR_OUTOFMEM;
            break;
         }
         mat->mat_flags = mat_flags;
         ((I3D_anim_material*)mat)->LoadImage();
      }else{
         mat = pI3DDriver->CreateMaterial();
         if(!mat){
            dbgPrintf("!! Material not created  LoadImage() %s", fname);
            ImageErrFlg = I3DERR_OUTOFMEM;
            break;
         }
         mat->mat_flags = mat_flags;
         mat->LoadImage();
      }
      LoadMaterialy[i] = mat;
      if(ImageErrFlg){
         dbgPrintf("!! Error: %s while loading material ID:%d  %s", I3DGetResultMessage(ImageErrFlg), i + 1,
            fname);
         break;
      }
   }
   LoadMaterialu = i;
                              //frames
   if(!ImageErrFlg){
      dtaRead(LoadImageHandle, &LoadFramu, 2);
      for(i = 0; i < LoadFramu; i++){
         LoadProgress((float)(i / 2) / LoadFramu + .5f);
         int frame_type = 0;
         dtaRead(LoadImageHandle, &frame_type, 1);
         I3D_frame *frm;
         if(frame_type == FRAME_VISUAL){
            unsigned int visual_type = 0;
            dtaRead(LoadImageHandle, &visual_type, 1);
            if(visual_type >= sizeof(visual_types) / sizeof(visual_types[0])){
               dbgPrintf("!! Invalid visual type:%d  LoadImage() %s", visual_type, fname);
               ImageErrFlg = I3DERR_FILECORRUPTED;
               break;
            }
            I3D_visual *vis = pI3DDriver->CreateVisual(visual_types[visual_type]);
            if(!vis){
               ImageErrFlg = I3DERR_GENERIC;
               break;
            }
            dtaRead(LoadImageHandle, &vis->vis_flags, 2);
            vis->vis_flags &= ~VISF_NOT_LOADED;
            frm = vis;
         }else{
            if(frame_type >= NUM_FRAME_TYPES){
               ImageErrFlg = I3DERR_FILECORRUPTED;
               break;
            }
            frm = pI3DDriver->CreateFrame((I3D_FRAME_TYPE)frame_type);
            if(!frm){
               ImageErrFlg = I3DERR_GENERIC;
               break;
            }
         }
         int parent_id = 0;
         dtaRead(LoadImageHandle, &parent_id, 2);
         if(parent_id){
            if(parent_id > i){
               dbgPrintf("!! Invalid parent ID:%d  LoadImage() %s", parent_id, fname);
               ImageErrFlg = I3DERR_FILECORRUPTED;
               break;
            }
            frm->LinkTo(LoadFramy[parent_id - 1], 0);
         }
         LoadFramy[i] = frm;
         frm->LoadImage();
         if(ImageErrFlg)
            break;
      }
      LoadFramu = i;
      dtaRead(LoadImageHandle, &LoadAnimCount, 1);
   }
                              //the targets read frame IDs into their lists: make them frames
   if(LoadTargetList.size()){
      I3D_target **tgt = LoadTargetList.begin();
      for(int num = LoadTargetList.size(); num; num--, tgt++){
         int num_ids = (*tgt)->frames.size();
         I3D_frame **ids = (*tgt)->frames.begin();
         for(; num_ids; num_ids--){
            int id = (int)*ids;
            if(id > LoadFramu){
               ImageErrFlg = I3DERR_FILECORRUPTED;
               *ids = NULL;
               (*tgt)->DeleteFromTarget(NULL);
            }else
            if(!id){
               (*tgt)->DeleteFromTarget(NULL);
            }else{
               *ids = LoadFramy[id - 1];
               LoadFramy[id - 1]->SetFrameFlags(LoadFramy[id - 1]->GetFrameFlags() | FRMF_TARGET);
               ids++;
            }
         }
      }
   }
   dtaClose(LoadImageHandle);
   LoadImageHandle = -1;
                              //the frames keep their materials
   for(i = 0; i < LoadMaterialu; i++)
      LoadMaterialy[i]->Release();
   return ImageErrFlg;
}

//----------------------------

// LS3DF 0x10061120
I3D_mesh_object *LoadMeshImage(){
                              //a mesh shared with an earlier frame
   int frame_id = 0;
   dtaRead(LoadImageHandle, &frame_id, 2);
   if(frame_id){
      I3D_mesh_object *mesh = ((I3D_object*)LoadFramy[frame_id - 1])->mesh;
      ++mesh->ref;
      return mesh;
   }
   int num_lods = 0;
   dtaRead(LoadImageHandle, &num_lods, 1);
   if(!num_lods)
      return NULL;
   I3D_mesh_object *mesh = pI3DDriver->CreateMesh();
   if(!mesh){
      dbgPrintf("!! Mesh not created  LoadMeshImage()  %s", ImageFileName);
      ImageErrFlg = I3DERR_OUTOFMEM;
      return NULL;
   }
   for(int i = 0; i < num_lods; i++){
      I3D_mesh_level *level = pI3DDriver->CreateMeshLevel();
      if(!level){
         dbgPrintf("!! Mesh_level not created  LoadMeshImage()  %s", ImageFileName);
         ImageErrFlg = I3DERR_OUTOFMEM;
         return NULL;
      }
      dtaRead(LoadImageHandle, &level->lod_range, sizeof(level->lod_range));
      int num_verts = 0;
      dtaRead(LoadImageHandle, &num_verts, 2);
      if(num_verts == MESH_UV_ONLY){
                              //the level keeps its texture coordinates where the vertex buffer would be;
                              // ~I3D_mesh_level frees them (num_vertices is 0)
         num_verts = mesh->lods[0]->num_vertices;
         I3D_text_coor *uv = new I3D_text_coor[num_verts];
         level->vertices.vbuf = (C_VBuffer*)uv;
         if(!uv){
            dbgPrintf("!! m_pUV not created  LoadMeshImage()  %s", ImageFileName);
            ImageErrFlg = I3DERR_OUTOFMEM;
            return NULL;
         }
         dtaRead(LoadImageHandle, uv, num_verts * sizeof(I3D_text_coor));
      }else
      if(num_verts){
         I3D_vertex_mesh *verts = level->CreateVertexMesh(num_verts);
         dtaRead(LoadImageHandle, verts, num_verts * sizeof(I3D_vertex_mesh));
         level->UpdateBBox();
      }
      int num_fgroups = 0;
      dtaRead(LoadImageHandle, &num_fgroups, 1);
      while(num_fgroups--){
         I3D_face_group *fg = pI3DDriver->CreateFaceGroup();
         if(!fg){
            dbgPrintf("!! Face_group not created  LoadMeshImage()  %s", ImageFileName);
            ImageErrFlg = I3DERR_OUTOFMEM;
            return NULL;
         }
         int num_faces = 0;
         dtaRead(LoadImageHandle, &num_faces, 2);
         if(num_faces){
            I3D_triface *faces = fg->CreateFaces(num_faces);
            if(!faces){
               dbgPrintf("!! Faces not created  LoadMeshImage()  %s", ImageFileName);
               ImageErrFlg = I3DERR_OUTOFMEM;
               return NULL;
            }
            dtaRead(LoadImageHandle, faces, num_faces * sizeof(I3D_triface));
         }
         int mat_id = 0;
         dtaRead(LoadImageHandle, &mat_id, 2);
         if(mat_id){
            if(mat_id > LoadMaterialu){
               dbgPrintf("!! Invalid material ID:%d  materialu:%d  LoadImage() %s", mat_id, LoadMaterialu,
                  ImageFileName);
               ImageErrFlg = I3DERR_FILECORRUPTED;
               break;
            }
            fg->SetMaterial(LoadMaterialy[mat_id - 1]);
         }
         level->AddFGroup(fg, true);
      }
      mesh->SetLOD(level, i);
      level->Release();
   }
   return mesh;
}

//----------------------------

// LS3DF 0x10061450
LS3D_RESULT LoadShadowImage(ShadowDef *def, const char *fname, const _FILETIME *ftime){

   if(!fname || !*fname)
      return I3DERR_INVALIDPARAMS;
   LoadImageHandle = dtaOpen(fname, 0);
   if(LoadImageHandle < 0)
      return I3DERR_NOFILE;
                              //header: "6DS", version, file time
   char file_id[4];
   file_id[0] = 0;
   dtaRead(LoadImageHandle, file_id, sizeof(file_id));
   if(strcmp(file_id, "6DS")){
      dtaClose(LoadImageHandle);
      return I3DERR_FILECORRUPTED;
   }
   int version = 0;
   dtaRead(LoadImageHandle, &version, 2);
   if(version != SHADOW_VERSION){
      dtaClose(LoadImageHandle);
      return I3DERR_BADVERSION;
   }
   _FILETIME file_time;
   dtaRead(LoadImageHandle, &file_time, sizeof(file_time));
   if(ftime && CompareFileTime(ftime, &file_time)){
      dtaClose(LoadImageHandle);
      return I3DERR_BADTIMESTAMP;
   }

   dtaRead(LoadImageHandle, &shadow_counts, sizeof(shadow_counts));
   if(shadow_counts.num_vertices){
      def->vertices.reserve(shadow_counts.num_vertices);
      dtaRead(LoadImageHandle, def->vertices.begin(), shadow_counts.num_vertices * sizeof(S_vector));
      def->vertices.set_count(shadow_counts.num_vertices);
   }
   if(shadow_counts.num_indices){
      def->indices.reserve(shadow_counts.num_indices);
      dtaRead(LoadImageHandle, def->indices.begin(), shadow_counts.num_indices * sizeof(unsigned short));
      def->indices.set_count(shadow_counts.num_indices);
   }
   if(shadow_counts.num_meshes){
      def->meshes.reserve(shadow_counts.num_meshes);
      def->meshes.set_count(shadow_counts.num_meshes);
      S_shadow_mesh *mesh = def->meshes.begin();
      while(shadow_counts.num_meshes--){
         dtaRead(LoadImageHandle, &mesh->num_vertices, sizeof(mesh->num_vertices) + sizeof(mesh->num_faces));
         int name_len = 0;
         dtaRead(LoadImageHandle, &name_len, 1);
         mesh->name = new char[name_len + 1];
         if(!mesh->name){
            dbgPrintf("!! Out of memory  LoadShadowImage()  %s", fname);
            ReportError(I3DERR_OUTOFMEM, 3);
            return I3DERR_OUTOFMEM;
         }
         if(name_len)
            dtaRead(LoadImageHandle, mesh->name, name_len);
         mesh->name[name_len] = 0;
         ++mesh;
      }
   }
   dtaClose(LoadImageHandle);
   LoadImageHandle = -1;
   return I3D_OK;
}

// Mesh clipping (LS3DF.dll, game 1.2). The file name follows LS3D's clipping.obj.
// Global names are not known; they are named after what the code does with them.

#include "I3D\I3d_math.h"
#include "LS3D.h"
#include <string.h>

int clip_counter_0;           //LS3DF 0x100af3bc
int ClippedFaceNum;           //LS3DF 0x100aef34, faces in pClippedFaces
int ClippedFaceNumA;          //LS3DF 0x100af3b4, faces in pClippedFacesA
int clip_counter_3;           //LS3DF 0x100aef58
int clip_counter_4;           //LS3DF 0x100aef5c
int clip_counter_5;           //LS3DF 0x100aef60
int clip_counter_6;           //LS3DF 0x100af3c4
                              //set by SetClipParams (meaning of the values not known yet)
const S_matrix *clip_matrix_0;   //LS3DF 0x100af3a4
const S_matrix *clip_matrix_1;   //LS3DF 0x100aef80
bool clip_flag;               //LS3DF 0x100aef3c
float clip_param_0;           //LS3DF 0x100af394
float clip_param_1;           //LS3DF 0x100aef50
float clip_param_2;           //LS3DF 0x100aef7c
float clip_scale_zx;          //LS3DF 0x100af3a0, scale.z / scale.x of clip_matrix_1
float clip_scale_zy;          //LS3DF 0x100af39c, scale.z / scale.y of clip_matrix_1
float clip_inv_param_2;       //LS3DF 0x100aef78, 1 / clip_param_2 (1e8 for about 0)
bool clip_param_2_is_one;     //LS3DF 0x100aef30, clip_param_2 > .999

                              //clipped face (3 vertex indices); LS3D's name, layout from the 6 byte stride
struct I3D_triface{
   unsigned short vi[3];
};
                              //clipped vertex; 20 bytes, the layout is not known yet
struct S_clip_vertex{
   float data[5];
};

enum{
   CLIP_MAX_VERTS = 65000,
   CLIP_MIN_VERTS = 512,
   CLIP_MAX_FACES = 32000,
   CLIP_MIN_FACES = 128,
   CLIP_VERTS_RESERVE = 15,   //vertices kept free at the end of clip_verts_buf
};

extern float RsNonOrthoTessellation;   //defined in another file (LS3DF 0x100af928)

static S_clip_vertex *clip_verts_buf;  //LS3DF 0x100af3a8
static int clip_verts_size;   //LS3DF 0x100af398, allocated vertices in clip_verts_buf
static int clip_verts_limit;  //LS3DF 0x100aef38, usable vertices (size minus a reserve)
static int clip_faces_size;   //LS3DF 0x100aef48, faces in each half of pClippedFaces
I3D_triface *pClippedFaces;   //LS3DF 0x100af388, 2 * clip_faces_size faces
I3D_triface *pClippedFacesA;  //LS3DF 0x100af3ac, second half of pClippedFaces
static void *clip_buffer;     //LS3DF 0x100aef64, freed by AtExitClipper (use not known yet)
static int clip_buffer_count; //LS3DF 0x100af38c, cleared by AtExitClipper (use not known yet)

//----------------------------

// LS3DF 0x10001010
void SetClipParams(const S_matrix &m0, const S_matrix &m1, bool flag, float param_0, float param_1, float param_2){
   clip_matrix_0 = &m0;
   clip_matrix_1 = &m1;
   clip_flag = flag;
   S_vector scale = m1.GetScale();
   clip_param_0 = param_0;
   clip_param_1 = param_1;
   clip_param_2 = param_2;
   clip_scale_zx = scale.z / scale.x;
   clip_scale_zy = scale.z / scale.y;
   clip_inv_param_2 = (param_2 < MRG_ZERO) ? 1e8f : 1.0f / param_2;
   clip_param_2_is_one = (param_2 > .999f);
}

//----------------------------

// LS3DF 0x100010c0
void BeginClipping(){
   clip_counter_0 = 0;
   ClippedFaceNum = 0;
   ClippedFaceNumA = 0;
   clip_counter_3 = 0;
   clip_counter_4 = 0;
   clip_counter_5 = 0;
   clip_counter_6 = 0;
}

//----------------------------
                              //grow the vertex and face arrays for clipping vert_num vertices and face_num faces
                              // (more with non-orthogonal tessellation); kept faces are copied
// LS3DF 0x100010f0
bool ReserveClipArrays(int vert_num, int face_num){

   if(clip_verts_size < CLIP_MAX_VERTS){
      int size = vert_num + face_num * 12;
      if(!clip_flag && RsNonOrthoTessellation < 1.0f)
         size = int((1.0f / RsNonOrthoTessellation + 1.0f) * size);
      if(size > CLIP_MAX_VERTS)
         size = CLIP_MAX_VERTS;
      if(clip_verts_size < size){
         if(size < CLIP_MIN_VERTS)
            size = CLIP_MIN_VERTS;
         clip_verts_size = size;
         delete[] clip_verts_buf;
         clip_verts_buf = new S_clip_vertex[size];
         if(!clip_verts_buf){
            clip_verts_size = 0;
            dbgPrintf("!! Out of memory  ReserveClipArrays()  vertNum:%d  faceNum:%d  ", vert_num, face_num);
            return false;
         }
         if(!clip_flag && RsNonOrthoTessellation < 1.0f)
            clip_verts_limit = int(clip_verts_size - (1.0f / RsNonOrthoTessellation + 1.0f) * CLIP_VERTS_RESERVE);
         else
            clip_verts_limit = clip_verts_size - CLIP_VERTS_RESERVE;
      }
   }
   if(clip_faces_size < CLIP_MAX_FACES){
      int size = face_num * 8;
      if(!clip_flag && RsNonOrthoTessellation < 1.0f)
         size = int((1.0f / RsNonOrthoTessellation + 1.0f) * size);
      size += ClippedFaceNum;
      if(size > CLIP_MAX_FACES)
         size = CLIP_MAX_FACES;
      if(clip_faces_size < size){
         if(size < CLIP_MIN_FACES)
            size = CLIP_MIN_FACES;
         I3D_triface *faces = new I3D_triface[size * 2];
         if(!faces){
            dbgPrintf("!! Out of memory  ReserveClipArrays()  vertNum:%d  faceNum:%d  ", vert_num, face_num);
            return false;
         }
         if(ClippedFaceNum)
            memcpy(faces, pClippedFaces, ClippedFaceNum * sizeof(I3D_triface));
         if(ClippedFaceNumA)
            memcpy(faces + size, pClippedFacesA, ClippedFaceNumA * sizeof(I3D_triface));
         delete[] pClippedFaces;
         clip_faces_size = size;
         pClippedFaces = faces;
         pClippedFacesA = faces + size;
      }
   }
   return true;
}

//----------------------------
                              //A static array of objects with an empty inline constructor, defined here
                              // (after ReserveClipArrays), makes VC6 emit the `vector constructor iterator'
                              // at LS3DF 0x10001340. Its empty dynamic initializer is folded with an equal one
                              // by the linker. Type, name and size are guesses.
// LS3DF 0x10001340
static S_vector clip_verts[16];

//----------------------------
                              //free the clipping buffers
                              //(pClippedFaces is only cleared, not freed, as in LS3DF)
// LS3DF 0x10001370
void AtExitClipper(){
   delete[] clip_verts_buf;
   clip_verts_buf = NULL;
   clip_verts_size = 0;
   pClippedFaces = NULL;
   ClippedFaceNum = 0;
   delete[] clip_buffer;
   clip_buffer = NULL;
   clip_counter_0 = 0;
   clip_buffer_count = 0;
   clip_faces_size = 0;
}

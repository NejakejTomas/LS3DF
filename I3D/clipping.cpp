// Mesh clipping (LS3DF.dll, game 1.2). The file name follows LS3D's clipping.obj.
// Names of the globals are from LS3D where it has them (public ones); the others are not known and chosen so that
// their .bss hash puts them at LS3DF's place (tools/bss_hash.py).

#include "I3D\clipping.h"
#include "I3D\I3d_mesh.h"
#include "LS3D.h"
#include <string.h>

int ClippedVertNum;           //LS3DF 0x100af3bc
int ClippedFaceNum;           //LS3DF 0x100aef34
int ClippedFaceNumA;          //LS3DF 0x100af3b4
// LS3DF 0x10001000 `dynamic initializer for 'ClippedVertAPos''
S_vector ClippedVertAPos;     //LS3DF 0x100aef58
int ClippedVertACnt;          //LS3DF 0x100af3c4
                              //set by SetClipParams
static const S_matrix *pClipTm; //LS3DF 0x100af3a4, world -> projection space
static const S_matrix *ClipProjTm; //LS3DF 0x100aef80, matrix of the projector
static bool ClipProjOrtho;    //LS3DF 0x100aef3c
static float ClippedNormalOffset; //LS3DF 0x100af394
static float ClipCentreShift; //LS3DF 0x100aef50
static float ClipReverseFactor; //LS3DF 0x100aef7c
static float ClippedScaleZX;  //LS3DF 0x100af3a0, scale.z / scale.x of ClipProjTm
static float ClippedScaleZy;  //LS3DF 0x100af39c, scale.z / scale.y of ClipProjTm
static float ClipInverseReverseCoef; //LS3DF 0x100aef78, 1 / ClipReverseFactor (1e8 for about 0)
static bool ClipperAnyFace;   //LS3DF 0x100aef30, ClipReverseFactor > .999: back faces too

                              //S_clip_vertex::flags: outside of this plane of the view volume (names are ours);
                              // the perspective volume has x and y in -z .. z
#define CLIPF_LEFT            0x01  //x < -1
#define CLIPF_RIGHT           0x02  //x > 1
#define CLIPF_BOTTOM          0x04  //y < -1
#define CLIPF_TOP             0x08  //y > 1
#define CLIPF_NEAR            0x10  //z < 0
#define CLIPF_FAR             0x20  //z > 1

                              //vertex in projection space
struct S_clip_vertex{
   S_vector pos;
   int index;                 //index in pClippedVerts, -1 = not used yet
   unsigned int flags;        //CLIPF_...
};

enum{
   CLIP_MAX_VERTS = 65000,
   CLIP_MIN_VERTS = 512,
   CLIP_MAX_FACES = 32000,
   CLIP_MIN_FACES = 128,
   CLIP_VERTS_RESERVE = 15,   //vertices kept free at the end of pClipVertBuf
   CLIP_MAX_POLY_VERTS = 512, //vertices of a clipped face
};

extern float RsNonOrthoTessellation;   //defined in another file (LS3DF 0x100af928)

static S_clip_vertex *pClipVertBuf;  //LS3DF 0x100af3a8
static int ClipVertsAllocated;   //LS3DF 0x100af398, allocated vertices in pClipVertBuf
static int ClipVtxsLimit;     //LS3DF 0x100aef38, usable vertices (size minus a reserve)
static int ClipFacesSpace;    //LS3DF 0x100aef48, faces in each half of pClippedFaces
I3D_triface *pClippedFaces;   //LS3DF 0x100af388, 2 * ClipFacesSpace faces
I3D_triface *pClippedFacesA;  //LS3DF 0x100af3ac, second half of pClippedFaces
S_vector *pClippedVerts;      //LS3DF 0x100aef64
static int ClippedVtxSize;    //LS3DF 0x100af38c, allocated vertices in pClippedVerts

//----------------------------

// LS3DF 0x10001010
void SetClipParams(const S_matrix &inv_m, const S_matrix &m, bool orthogonal, float normal_offset,
   float center_offset, float reverse_factor){

   pClipTm = &inv_m;
   ClipProjTm = &m;
   ClipProjOrtho = orthogonal;
   S_vector scale = m.GetScale();
   ClippedNormalOffset = normal_offset;
   ClipCentreShift = center_offset;
   ClipReverseFactor = reverse_factor;
   ClippedScaleZX = scale.z / scale.x;
   ClippedScaleZy = scale.z / scale.y;
   ClipInverseReverseCoef = (reverse_factor < MRG_ZERO) ? 1e8f : 1.0f / reverse_factor;
   ClipperAnyFace = (reverse_factor > .999f);
}

//----------------------------

// LS3DF 0x100010c0
void BeginClipping(){
   ClippedVertNum = 0;
   ClippedFaceNum = 0;
   ClippedFaceNumA = 0;
   ClippedVertAPos.Zero();
   ClippedVertACnt = 0;
}

//----------------------------
                              //grow the vertex and face arrays for clipping vert_num vertices and face_num faces
                              // (more with non-orthogonal tessellation); kept faces are copied
// LS3DF 0x100010f0
bool ReserveClipArrays(int vert_num, int face_num){

   if(ClipVertsAllocated < CLIP_MAX_VERTS){
      int size = vert_num + face_num * 12;
      if(!ClipProjOrtho && RsNonOrthoTessellation < 1.0f)
         size = int((1.0f / RsNonOrthoTessellation + 1.0f) * size);
      if(size > CLIP_MAX_VERTS)
         size = CLIP_MAX_VERTS;
      if(ClipVertsAllocated < size){
         if(size < CLIP_MIN_VERTS)
            size = CLIP_MIN_VERTS;
         ClipVertsAllocated = size;
         delete[] pClipVertBuf;
         pClipVertBuf = new S_clip_vertex[size];
         if(!pClipVertBuf){
            ClipVertsAllocated = 0;
            dbgPrintf("!! Out of memory  ReserveClipArrays()  vertNum:%d  faceNum:%d  clipper.cpp", vert_num, face_num);
            return false;
         }
         if(!ClipProjOrtho && RsNonOrthoTessellation < 1.0f)
            ClipVtxsLimit = int(ClipVertsAllocated - (1.0f / RsNonOrthoTessellation + 1.0f) * CLIP_VERTS_RESERVE);
         else
            ClipVtxsLimit = ClipVertsAllocated - CLIP_VERTS_RESERVE;
      }
   }
   if(ClipFacesSpace < CLIP_MAX_FACES){
      int size = face_num * 8;
      if(!ClipProjOrtho && RsNonOrthoTessellation < 1.0f)
         size = int((1.0f / RsNonOrthoTessellation + 1.0f) * size);
      size += ClippedFaceNum;
      if(size > CLIP_MAX_FACES)
         size = CLIP_MAX_FACES;
      if(ClipFacesSpace < size){
         if(size < CLIP_MIN_FACES)
            size = CLIP_MIN_FACES;
         I3D_triface *faces = new I3D_triface[size * 2];
         if(!faces){
            dbgPrintf("!! Out of memory  ReserveClipArrays()  vertNum:%d  faceNum:%d  clipper.cpp", vert_num, face_num);
            return false;
         }
         if(ClippedFaceNum)
            memcpy(faces, pClippedFaces, ClippedFaceNum * sizeof(I3D_triface));
         if(ClippedFaceNumA)
            memcpy(faces + size, pClippedFacesA, ClippedFaceNumA * sizeof(I3D_triface));
         delete[] pClippedFaces;
         ClipFacesSpace = size;
         pClippedFaces = faces;
         pClippedFacesA = faces + size;
      }
   }
   return true;
}
                              //new S_clip_vertex[] (a class with a constructor) makes VC6 emit the vector
                              // constructor iterator after ReserveClipArrays, although the loop is inline; the
                              // linker keeps this copy (first in link order); C_list<WE_STRUCT> and
                              // C_list<DUMMY_STRUCT> call it
// LS3DF 0x10001340 `vector constructor iterator'

//----------------------------
                              //free the clipping buffers
                              //(pClippedFaces is only cleared, not freed, as in LS3DF)
// LS3DF 0x10001370
void AtExitClipper(){
   delete[] pClipVertBuf;
   pClipVertBuf = NULL;
   ClipVertsAllocated = 0;
   pClippedFaces = NULL;
   ClippedFaceNum = 0;
   delete[] pClippedVerts;
   pClippedVerts = NULL;
   ClippedVertNum = 0;
   ClippedVtxSize = 0;
   ClipFacesSpace = 0;
}

                              //state of the clipping of one face group (names are ours)
static int ClipVerticesCount; //LS3DF 0x100af7c8, used vertices in pClipVertBuf
static S_clip_vertex *pClipVertexNext;  //LS3DF 0x100aef44, = pClipVertBuf + ClipVerticesCount
static I3D_triface *pClipFaceFreePtr;    //LS3DF 0x100aef54, next free face in pClippedFaces
static I3D_triface *pClipFacePosA;  //LS3DF 0x100af3b0, next free face in pClippedFacesA
static int ClippedFacesCount; //LS3DF 0x100af3b8, faces added to pClippedFaces
static int ClipFacesNumA;     //LS3DF 0x100aef40, faces added to pClippedFacesA
static int ClipperTwoSided;   //LS3DF 0x100af3c0, not 0: no back face test
static int ClipUseSecond;     //LS3DF 0x100aef4c, not 0: the faces go to pClippedFacesA
static int ClipAlphaParam;  //LS3DF 0x100aef68, ClipMesh's transparent
                              //the polygon of one face during clipping: vertex indices, the passes copy it from
                              // one buffer to the other
static unsigned short ClipPolygonSecond[CLIP_MAX_POLY_VERTS];  //LS3DF 0x100af3c8
static unsigned short ClipIndicesB[CLIP_MAX_POLY_VERTS];  //LS3DF 0x100aef88
static int ClipperPolyCnt;    //LS3DF 0x100af390, vertices of the polygon

                              //add a new vertex at pClipVertexNext to the polygon
#define BEGIN_CLIP_VERTEX() *out++ = (unsigned short)ClipVerticesCount
#define END_CLIP_VERTEX() \
   pClipVertexNext->index = -1; \
   ++pClipVertexNext; \
   ++ClipVerticesCount

                              //flags of a new vertex: x and y out of lo .. hi
#define SET_FLAGS_XY(lo, hi) \
   if(pClipVertexNext->pos.x < lo) \
      pClipVertexNext->flags = CLIPF_LEFT; \
   else \
   if(pClipVertexNext->pos.x > hi) \
      pClipVertexNext->flags = CLIPF_RIGHT; \
   else \
      pClipVertexNext->flags = 0; \
   if(pClipVertexNext->pos.y < lo) \
      pClipVertexNext->flags |= CLIPF_BOTTOM; \
   else \
   if(pClipVertexNext->pos.y > hi) \
      pClipVertexNext->flags |= CLIPF_TOP

                              //flags of a new vertex: y out of lo .. hi
#define SET_FLAGS_Y(lo, hi) \
   if(pClipVertexNext->pos.y < lo) \
      pClipVertexNext->flags = CLIPF_BOTTOM; \
   else \
   if(pClipVertexNext->pos.y > hi) \
      pClipVertexNext->flags = CLIPF_TOP; \
   else \
      pClipVertexNext->flags = 0

                              //new vertex where the edge p0 - p1 crosses the plane z = z_plane; x and y flags out
                              // of lo .. hi
#define CLIP_Z(z_plane, lo, hi){ \
   BEGIN_CLIP_VERTEX(); \
   pClipVertexNext->pos.z = z_plane; \
   float t = (z_plane - p0->pos.z) / (p1->pos.z - p0->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   SET_FLAGS_XY(lo, hi); \
   END_CLIP_VERTEX(); \
}
                              //the same with y set twice (orthogonal clipping has the line twice in all but one
                              // place; the result is the same)
#define CLIP_Z_2(z_plane, lo, hi){ \
   BEGIN_CLIP_VERTEX(); \
   pClipVertexNext->pos.z = z_plane; \
   float t = (z_plane - p0->pos.z) / (p1->pos.z - p0->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   SET_FLAGS_XY(lo, hi); \
   END_CLIP_VERTEX(); \
}
                              //orthogonal: new vertex on the plane x = x_plane
#define CLIP_X_ORTHO(x_plane){ \
   BEGIN_CLIP_VERTEX(); \
   pClipVertexNext->pos.x = x_plane; \
   float t = (x_plane - p0->pos.x) / (p1->pos.x - p0->pos.x); \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.z = (p1->pos.z - p0->pos.z) * t + p0->pos.z; \
   SET_FLAGS_Y(-1.0f, 1.0f); \
   END_CLIP_VERTEX(); \
}
                              //orthogonal: new vertex on the plane y = y_plane (no flags: the last pass)
#define CLIP_Y_ORTHO(y_plane){ \
   BEGIN_CLIP_VERTEX(); \
   pClipVertexNext->pos.y = y_plane; \
   float t = (y_plane - p0->pos.y) / (p1->pos.y - p0->pos.y); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.z = (p1->pos.z - p0->pos.z) * t + p0->pos.z; \
   END_CLIP_VERTEX(); \
}
                              //perspective: new vertex on the plane x = -z
#define CLIP_LEFT_PERSP(){ \
   BEGIN_CLIP_VERTEX(); \
   float t = (p0->pos.z + p0->pos.x) / (p0->pos.z + p0->pos.x - p1->pos.x - p1->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.z = -pClipVertexNext->pos.x; \
   SET_FLAGS_Y_PERSP(); \
   END_CLIP_VERTEX(); \
}
                              //perspective: new vertex on the plane x = z
#define CLIP_RIGHT_PERSP(){ \
   BEGIN_CLIP_VERTEX(); \
   float t = (p0->pos.z - p0->pos.x) / (p1->pos.x - p0->pos.x - p1->pos.z + p0->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.z = pClipVertexNext->pos.x; \
   SET_FLAGS_Y_PERSP(); \
   END_CLIP_VERTEX(); \
}
                              //perspective: flags of a new vertex: y out of -z .. z
#define SET_FLAGS_Y_PERSP() \
   if(fabs(pClipVertexNext->pos.y) > pClipVertexNext->pos.z) \
      if(pClipVertexNext->pos.y < 0.0f) \
         pClipVertexNext->flags = CLIPF_BOTTOM; \
      else \
         pClipVertexNext->flags = CLIPF_TOP; \
   else \
      pClipVertexNext->flags = 0
                              //perspective: new vertex on the plane y = -z (no flags: the last pass)
#define CLIP_BOTTOM_PERSP(){ \
   BEGIN_CLIP_VERTEX(); \
   float t = (p0->pos.z + p0->pos.y) / (p0->pos.z + p0->pos.y - p1->pos.y - p1->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.z = -pClipVertexNext->pos.y; \
   END_CLIP_VERTEX(); \
}
                              //perspective: new vertex on the plane y = z
#define CLIP_TOP_PERSP(){ \
   BEGIN_CLIP_VERTEX(); \
   float t = (p0->pos.z - p0->pos.y) / (p1->pos.y - p0->pos.y - p1->pos.z + p0->pos.z); \
   pClipVertexNext->pos.x = (p1->pos.x - p0->pos.x) * t + p0->pos.x; \
   pClipVertexNext->pos.y = (p1->pos.y - p0->pos.y) * t + p0->pos.y; \
   pClipVertexNext->pos.z = pClipVertexNext->pos.y; \
   END_CLIP_VERTEX(); \
}

                              //end of a clip pass: close the polygon written to out, continue with it
#define END_CLIP_PASS() \
   if(swapped){ \
      swapped = false; \
      ClipperPolyCnt = out - ClipPolygonSecond; \
      *out = ClipPolygonSecond[0]; \
      src = ClipPolygonSecond; \
      out = ClipIndicesB; \
   }else{ \
      swapped = true; \
      ClipperPolyCnt = out - ClipIndicesB; \
      *out = ClipIndicesB[0]; \
      src = ClipIndicesB; \
      out = ClipPolygonSecond; \
   }

                              //or of the flags of the polygon's vertices
#define GET_POLY_FLAGS() \
   if(ClipperPolyCnt > 0){ \
      or_flags = (unsigned short)pClipVertBuf[src[0]].flags; \
      const unsigned short *s = src + 1; \
      for(int k = ClipperPolyCnt - 1; k; k--) \
         or_flags |= pClipVertBuf[*s++].flags; \
   }else \
      or_flags = 0

//----------------------------
                              //clip faces to the orthogonal view volume (-1 .. 1, -1 .. 1, 0 .. 1) (name is ours;
                              // static as in LS3D)
                              //each pass has its 4 vertex blocks once; 'add' leads the other cases into them
                              // (VC6 turns its tests into jumps, see docs/codegen.md)
// LS3DF 0x100013e0
static void ClipFacesOrtho(const I3D_triface *faces, int num_faces){

   const int first_new_vert = ClipVerticesCount;
   I3D_triface *dst = ClipUseSecond ? pClipFacePosA : pClipFaceFreePtr;
   for(int i = num_faces; i--; faces++){
      const S_clip_vertex *v0 = &pClipVertBuf[faces->vertex[0]];
      const S_clip_vertex *v1 = &pClipVertBuf[faces->vertex[1]];
      const S_clip_vertex *v2 = &pClipVertBuf[faces->vertex[2]];
                              //all vertices outside of one plane
      if(v0->flags & v1->flags & v2->flags)
         continue;
      if(!ClipperTwoSided){
         S_vector normal;
         normal.GetNormal(v0->pos, v1->pos, v2->pos);
         if(normal.z > 0.0f){
            if(IsMrgZeroLess(ClipReverseFactor))
               continue;
            float nx = ClippedScaleZX * normal.x;
            float ny = ClippedScaleZy * normal.y;
            if(ClipInverseReverseCoef * normal.z * normal.z > nx * nx + ny * ny + normal.z * normal.z)
               continue;
         }
      }
      unsigned short or_flags = (unsigned short)(v0->flags | v1->flags | v2->flags);
      if(!or_flags){
                              //all inside
         *dst++ = *faces;
      }else{
         ClipPolygonSecond[0] = faces->vertex[0];
         ClipPolygonSecond[3] = faces->vertex[0];
         ClipPolygonSecond[1] = faces->vertex[1];
         ClipPolygonSecond[2] = faces->vertex[2];
         const unsigned short *src = ClipPolygonSecond;
         unsigned short *out = ClipIndicesB;
         bool swapped = false;
         ClipperPolyCnt = 3;
         if(or_flags & (CLIPF_NEAR | CLIPF_FAR)){
            for(; ClipperPolyCnt--; ++src){
               const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
               const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
               int add = 0;
               if(p0->flags & CLIPF_NEAR){
                  if(p1->flags & CLIPF_NEAR)
                     continue;
                  if(p1->flags & CLIPF_FAR){
                     CLIP_Z(0.0f, -1.0f, 1.0f);
                     add = CLIPF_FAR;
                  }else
                     add = CLIPF_NEAR;
               }else
               if(p0->flags & CLIPF_FAR){
                  if(p1->flags & CLIPF_NEAR){
                     CLIP_Z_2(1.0f, -1.0f, 1.0f);
                     add = CLIPF_NEAR;
                  }else{
                     if(p1->flags & CLIPF_FAR)
                        continue;
                     add = CLIPF_FAR;
                  }
               }else
                  *out++ = src[0];
               if(add != CLIPF_FAR && (add == CLIPF_NEAR || (p1->flags & CLIPF_NEAR))){
                  CLIP_Z_2(0.0f, -1.0f, 1.0f);
               }else
               if(add == CLIPF_FAR || (p1->flags & CLIPF_FAR)){
                  CLIP_Z_2(1.0f, -1.0f, 1.0f);
               }
            }
            END_CLIP_PASS();
            GET_POLY_FLAGS();
         }
         if(or_flags & (CLIPF_LEFT | CLIPF_RIGHT)){
            for(; ClipperPolyCnt--; ++src){
               const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
               const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
               int add = 0;
               if(p0->flags & CLIPF_LEFT){
                  if(p1->flags & CLIPF_LEFT)
                     continue;
                  if(p1->flags & CLIPF_RIGHT){
                     CLIP_X_ORTHO(-1.0f);
                     add = CLIPF_RIGHT;
                  }else
                     add = CLIPF_LEFT;
               }else
               if(p0->flags & CLIPF_RIGHT){
                  if(p1->flags & CLIPF_LEFT){
                     CLIP_X_ORTHO(1.0f);
                     add = CLIPF_LEFT;
                  }else{
                     if(p1->flags & CLIPF_RIGHT)
                        continue;
                     add = CLIPF_RIGHT;
                  }
               }else
                  *out++ = src[0];
               if(add != CLIPF_RIGHT && (add == CLIPF_LEFT || (p1->flags & CLIPF_LEFT))){
                  CLIP_X_ORTHO(-1.0f);
               }else
               if(add == CLIPF_RIGHT || (p1->flags & CLIPF_RIGHT)){
                  CLIP_X_ORTHO(1.0f);
               }
            }
            END_CLIP_PASS();
            GET_POLY_FLAGS();
         }
         if(or_flags & (CLIPF_BOTTOM | CLIPF_TOP)){
            for(; ClipperPolyCnt--; ++src){
               const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
               const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
               int add = 0;
               if(p0->flags & CLIPF_BOTTOM){
                  if(p1->flags & CLIPF_BOTTOM)
                     continue;
                  if(p1->flags & CLIPF_TOP){
                     CLIP_Y_ORTHO(-1.0f);
                     add = CLIPF_TOP;
                  }else
                     add = CLIPF_BOTTOM;
               }else
               if(p0->flags & CLIPF_TOP){
                  if(p1->flags & CLIPF_BOTTOM){
                     CLIP_Y_ORTHO(1.0f);
                     add = CLIPF_BOTTOM;
                  }else{
                     if(p1->flags & CLIPF_TOP)
                        continue;
                     add = CLIPF_TOP;
                  }
               }else
                  *out++ = src[0];
               if(add != CLIPF_TOP && (add == CLIPF_BOTTOM || (p1->flags & CLIPF_BOTTOM))){
                  CLIP_Y_ORTHO(-1.0f);
               }else
               if(add == CLIPF_TOP || (p1->flags & CLIPF_TOP)){
                  CLIP_Y_ORTHO(1.0f);
               }
            }
            END_CLIP_PASS();
         }
         if(ClipperPolyCnt > 2){
                              //triangle fan
            for(int i = 2; i < ClipperPolyCnt; dst++, i++){
               dst->vertex[0] = src[0];
               dst->vertex[1] = src[i - 1];
               dst->vertex[2] = src[i];
            }
                              //move the new vertices (from first_new_vert) by ClippedNormalOffset along the face
                              // normal and by ClipCentreShift away from the polygon's center
            {
               S_vector n;
               n.GetNormal(v0->pos, v1->pos, v2->pos);
               S_vector normal;
               float sq = n.x * n.x + n.y * n.y + n.z * n.z;
               if(sq < MRG_ZERO){
                  if(n.x != 0.0f)
                     n.x = (n.x < 0.0f) ? -1.0f : 1.0f;
                  else
                  if(n.z != 0.0f)
                     n.z = (n.z < 0.0f) ? -1.0f : 1.0f;
                  else
                     n.y = (n.y < 0.0f) ? -1.0f : 1.0f;
                  normal = n * ClippedNormalOffset;
               }else
                  normal = n * (ClippedNormalOffset / (float)sqrt(sq));
               S_vector center = pClipVertBuf[src[0]].pos;
               int i;
               for(i = 1; i < ClipperPolyCnt; i++)
                  center += pClipVertBuf[src[i]].pos;
               center *= 1.0f / ClipperPolyCnt;
               for(i = 0; i < ClipperPolyCnt; i++){
                  int vi = src[i];
                  if(vi >= first_new_vert){
                     pClipVertBuf[vi].pos += normal;
                     if(ClipCentreShift > 0.0f){
                        S_vector dir = pClipVertBuf[vi].pos - center;
                        float dir_sq = dir.y * dir.y + dir.z * dir.z + dir.x * dir.x;
                        if(dir_sq < MRG_ZERO){
                           if(dir.x != 0.0f)
                              dir.x = (dir.x < 0.0f) ? -1.0f : 1.0f;
                           else
                              //original bug: z is not set to 1 or -1 (the normal offset above does it)
                           if(dir.z == 0.0f)
                              dir.y = (dir.y < 0.0f) ? -1.0f : 1.0f;
                           dir *= ClipCentreShift;
                        }else
                           dir *= ClipCentreShift / (float)sqrt(dir_sq);
                        pClipVertBuf[vi].pos += dir;
                     }
                  }
               }
            }
         }
         if(ClipVerticesCount >= ClipVtxsLimit)
            break;
      }
   }
   if(ClipUseSecond){
      ClipFacesNumA += dst - pClipFacePosA;
      pClipFacePosA = dst;
   }else{
      ClippedFacesCount += dst - pClipFaceFreePtr;
      pClipFaceFreePtr = dst;
   }
}

//----------------------------
                              //clip faces to the perspective view volume (x and y in -z .. z, z in 0 .. 1); the
                              // polygons are tessellated by RsNonOrthoTessellation in z (name is ours)
                              //vertex blocks with 'add', as ClipFacesOrtho
// LS3DF 0x10002530
static bool ClipFacesPersp(const I3D_triface *faces, int num_faces){

   const int first_new_vert = ClipVerticesCount;
   I3D_triface *dst = ClipUseSecond ? pClipFacePosA : pClipFaceFreePtr;
   for(int i = num_faces; i--; faces++){
      const S_clip_vertex *v0 = &pClipVertBuf[faces->vertex[0]];
      const S_clip_vertex *v1 = &pClipVertBuf[faces->vertex[1]];
      const S_clip_vertex *v2 = &pClipVertBuf[faces->vertex[2]];
                              //all vertices outside of one plane
      if(v0->flags & v1->flags & v2->flags)
         continue;
      if(!ClipperTwoSided){
         S_vector normal;
         normal.GetNormal(v0->pos, v1->pos, v2->pos);
         if(normal.z > 0.0f){
            if(IsMrgZeroLess(ClipReverseFactor))
               continue;
            float nx = ClippedScaleZX * normal.x;
            float ny = ClippedScaleZy * normal.y;
            if(ClipInverseReverseCoef * normal.z * normal.z > nx * nx + ny * ny + normal.z * normal.z)
               continue;
         }
      }
      unsigned short or_flags = (unsigned short)(v0->flags | v1->flags | v2->flags);
      ClipPolygonSecond[0] = faces->vertex[0];
      ClipPolygonSecond[3] = faces->vertex[0];
      ClipPolygonSecond[1] = faces->vertex[1];
      ClipPolygonSecond[2] = faces->vertex[2];
      const unsigned short *src = ClipPolygonSecond;
      unsigned short *out = ClipIndicesB;
      bool swapped = false;
      ClipperPolyCnt = 3;
      if(or_flags & (CLIPF_NEAR | CLIPF_FAR)){
         for(; ClipperPolyCnt--; ++src){
            const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
            const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
            int add = 0;
            if(p0->flags & CLIPF_NEAR){
               if(p1->flags & CLIPF_NEAR)
                  continue;
               if(p1->flags & CLIPF_FAR){
                  CLIP_Z(0.0f, 0.0f, 0.0f);
                  add = CLIPF_FAR;
               }else
                  add = CLIPF_NEAR;
            }else
            if(p0->flags & CLIPF_FAR){
               if(p1->flags & CLIPF_NEAR){
                  CLIP_Z(1.0f, -1.0f, 1.0f);
                  add = CLIPF_NEAR;
               }else{
                  if(p1->flags & CLIPF_FAR)
                     continue;
                  add = CLIPF_FAR;
               }
            }else
               *out++ = src[0];
            if(add != CLIPF_FAR && (add == CLIPF_NEAR || (p1->flags & CLIPF_NEAR))){
               CLIP_Z(0.0f, 0.0f, 0.0f);
            }else
            if(add == CLIPF_FAR || (p1->flags & CLIPF_FAR)){
               CLIP_Z(1.0f, -1.0f, 1.0f);
            }
         }
         END_CLIP_PASS();
         GET_POLY_FLAGS();
      }
      if(or_flags & (CLIPF_LEFT | CLIPF_RIGHT)){
         for(; ClipperPolyCnt--; ++src){
            const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
            const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
            int add = 0;
            if(p0->flags & CLIPF_LEFT){
               if(p1->flags & CLIPF_LEFT)
                  continue;
               if(p1->flags & CLIPF_RIGHT){
                  CLIP_LEFT_PERSP();
                  add = CLIPF_RIGHT;
               }else
                  add = CLIPF_LEFT;
            }else
            if(p0->flags & CLIPF_RIGHT){
               if(p1->flags & CLIPF_LEFT){
                  CLIP_RIGHT_PERSP();
                  add = CLIPF_LEFT;
               }else{
                  if(p1->flags & CLIPF_RIGHT)
                     continue;
                  add = CLIPF_RIGHT;
               }
            }else
               *out++ = src[0];
            if(add != CLIPF_RIGHT && (add == CLIPF_LEFT || (p1->flags & CLIPF_LEFT))){
               CLIP_LEFT_PERSP();
            }else
            if(add == CLIPF_RIGHT || (p1->flags & CLIPF_RIGHT)){
               CLIP_RIGHT_PERSP();
            }
         }
         END_CLIP_PASS();
         GET_POLY_FLAGS();
      }
      if(or_flags & (CLIPF_BOTTOM | CLIPF_TOP)){
         for(; ClipperPolyCnt--; ++src){
            const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
            const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
                              //plane of the second vertex to add; 0: by p1's flags
            int add = 0;
            if(p0->flags & CLIPF_BOTTOM){
               if(p1->flags & CLIPF_BOTTOM)
                  continue;
               if(p1->flags & CLIPF_TOP){
                  CLIP_BOTTOM_PERSP();
                  add = CLIPF_TOP;
               }else
                  add = CLIPF_BOTTOM;
            }else
            if(p0->flags & CLIPF_TOP){
               if(p1->flags & CLIPF_BOTTOM){
                  CLIP_TOP_PERSP();
                  add = CLIPF_BOTTOM;
               }else{
                  if(p1->flags & CLIPF_TOP)
                     continue;
                  add = CLIPF_TOP;
               }
            }else
               *out++ = src[0];
            if(add != CLIPF_TOP && (add == CLIPF_BOTTOM || (p1->flags & CLIPF_BOTTOM))){
               CLIP_BOTTOM_PERSP();
            }else
            if(add == CLIPF_TOP || (p1->flags & CLIPF_TOP)){
               CLIP_TOP_PERSP();
            }
         }
         END_CLIP_PASS();
      }
      if(ClipperPolyCnt > 2){
                              //tessellate the edges in z, find the nearest vertex
         float min_z = 10.0f;
         int min_index;
         int num = 0;
         while(ClipperPolyCnt--){
            const S_clip_vertex *p0 = &pClipVertBuf[src[0]];
            if(min_z > p0->pos.z){
               min_z = p0->pos.z;
               min_index = num;
            }
            *out++ = src[0];
            ++num;
            const S_clip_vertex *p1 = &pClipVertBuf[src[1]];
            {
               float dz = (float)fabs(p0->pos.z - p1->pos.z);
               if(dz > RsNonOrthoTessellation){
                  int num_steps = int(dz / RsNonOrthoTessellation);
                  num += num_steps;
                  S_vector step = (p1->pos - p0->pos) / dz * RsNonOrthoTessellation;
                  S_vector pos;
                  if(p0->pos.z < p1->pos.z)
                     pos = p0->pos;
                  else
                     pos = p1->pos - step * (float)num_steps;
                  for(; num_steps; num_steps--){
                     BEGIN_CLIP_VERTEX();
                     pos += step;
                     pClipVertexNext->pos = pos;
                     END_CLIP_VERTEX();
                  }
               }
            }
            ++src;
         }
         ClipperPolyCnt = num;
         if(swapped){
            src = ClipPolygonSecond;
            out = ClipIndicesB;
         }else{
            src = ClipIndicesB;
            out = ClipPolygonSecond;
         }
         if(num == 3){
            dst->vertex[0] = src[0];
            dst->vertex[1] = src[1];
            dst->vertex[2] = src[2];
            dst++;
         }
         else{
            int first = min_index + 1;
            if(first < num){
               memcpy(out, src + first, (num - first) * sizeof(unsigned short));
               if(min_index)
                  memcpy(out + num - first, src, min_index * sizeof(unsigned short));
            }else
               memcpy(out, src, min_index * sizeof(unsigned short));
            int hi_prev = ClipperPolyCnt - 2, hi = ClipperPolyCnt - 3;
            int lo_prev = 0, lo = 1;
            dst->vertex[0] = out[hi_prev];
            dst->vertex[1] = src[min_index];
            dst->vertex[2] = out[0];
            dst++;
            while(hi > lo){
               if(pClipVertBuf[out[hi]].pos.z < pClipVertBuf[out[lo]].pos.z){
                  dst->vertex[0] = out[hi_prev];
                  dst->vertex[1] = out[lo_prev];
                  dst->vertex[2] = out[hi];
                  dst++;
                  hi_prev = hi;
                  hi--;
               }else{
                  dst->vertex[0] = out[hi_prev];
                  dst->vertex[1] = out[lo_prev];
                  dst->vertex[2] = out[lo];
                  dst++;
                  lo_prev = lo;
                  lo++;
               }
            }
            dst->vertex[0] = out[hi_prev];
            dst->vertex[1] = out[lo_prev];
            dst->vertex[2] = out[hi];
            dst++;
         }
                              //move the new vertices (from first_new_vert) by ClippedNormalOffset along the face
                              // normal and by ClipCentreShift away from the polygon's center
         {
            S_vector n;
            n.GetNormal(v0->pos, v1->pos, v2->pos);
            S_vector normal;
            float sq = n.x * n.x + n.y * n.y + n.z * n.z;
            if(sq < MRG_ZERO){
               if(n.x != 0.0f)
                  n.x = (n.x < 0.0f) ? -1.0f : 1.0f;
               else
               if(n.z != 0.0f)
                  n.z = (n.z < 0.0f) ? -1.0f : 1.0f;
               else
                  n.y = (n.y < 0.0f) ? -1.0f : 1.0f;
               normal = n * ClippedNormalOffset;
            }else
               normal = n * (ClippedNormalOffset / (float)sqrt(sq));
            S_vector center = pClipVertBuf[src[0]].pos;
            int i;
            for(i = 1; i < ClipperPolyCnt; i++)
               center += pClipVertBuf[src[i]].pos;
            center *= 1.0f / ClipperPolyCnt;
            for(i = 0; i < ClipperPolyCnt; i++){
               int vi = src[i];
               if(vi >= first_new_vert){
                  pClipVertBuf[vi].pos += normal;
                  if(ClipCentreShift > 0.0f){
                     S_vector dir = pClipVertBuf[vi].pos - center;
                     float dir_sq = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
                     if(dir_sq < MRG_ZERO){
                        if(dir.x != 0.0f)
                           dir.x = (dir.x < 0.0f) ? -1.0f : 1.0f;
                        else
                              //original bug: z is not set to 1 or -1 (the normal offset above does it)
                        if(dir.z == 0.0f)
                           dir.y = (dir.y < 0.0f) ? -1.0f : 1.0f;
                        dir *= ClipCentreShift;
                     }else
                        dir *= ClipCentreShift / (float)sqrt(dir_sq);
                     pClipVertBuf[vi].pos += dir;
                  }
               }
            }
         }
      }
      if(ClipVerticesCount >= ClipVtxsLimit)
         break;
   }
   if(ClipUseSecond){
      ClipFacesNumA += dst - pClipFacePosA;
      pClipFacePosA = dst;
   }else{
      ClippedFacesCount += dst - pClipFaceFreePtr;
      pClipFaceFreePtr = dst;
   }
   return true;
}

//----------------------------
                              //clip the faces of a mesh whose vertices are in projection space (verts, stride bytes
                              // apart), add the results to the result lists (LS3D's code); to_a: the faces go to
                              // pClippedFacesA
                              //LS3DF has no caller, so the linker drops it; it is kept because VC6 emits the
                              // static ClipFacesOrtho and ClipFacesPersp after their first caller and the header's
                              // initializer (zero_vec) at their definitions (docs/codegen.md, "A precompiled
                              // header ...")
bool ClipThisMesh(const char *verts, int num_verts, int stride, I3D_triface *faces, int num_faces, bool to_a){

   if(!ReserveClipArrays(num_verts, num_faces))
      return false;
   ClipperTwoSided = ClipperAnyFace;
   ClipUseSecond = to_a;
   pClipVertexNext = pClipVertBuf;
                              //LS3D tests the mode outside the loops, the ortho loop comes first in its code
                              // (LS3DF's float order: 0, -1)
   if(ClipProjOrtho){
      for(int i = num_verts; i; i--, verts += stride){
         pClipVertexNext->pos = *(const S_vector*)verts;
         if(pClipVertexNext->pos.x < -1.0f)
            pClipVertexNext->flags = CLIPF_LEFT;
         else
         if(pClipVertexNext->pos.x > 1.0f)
            pClipVertexNext->flags = CLIPF_RIGHT;
         else
            pClipVertexNext->flags = 0;
         if(pClipVertexNext->pos.y < -1.0f)
            pClipVertexNext->flags |= CLIPF_BOTTOM;
         else
         if(pClipVertexNext->pos.y > 1.0f)
            pClipVertexNext->flags |= CLIPF_TOP;
         if(pClipVertexNext->pos.z < 0.0f)
            pClipVertexNext->flags |= CLIPF_NEAR;
         else
         if(pClipVertexNext->pos.z > 1.0f)
            pClipVertexNext->flags |= CLIPF_FAR;
         pClipVertexNext->index = -1;
         ++pClipVertexNext;
      }
   }else{
      for(int i = num_verts; i; i--, verts += stride){
         pClipVertexNext->pos = *(const S_vector*)verts;
         float z;
         if(pClipVertexNext->pos.z < 0.0f){
            z = -pClipVertexNext->pos.z;
            pClipVertexNext->flags = CLIPF_NEAR;
         }else{
            z = pClipVertexNext->pos.z;
            if(z > 1.0f)
               pClipVertexNext->flags = CLIPF_FAR;
            else
               pClipVertexNext->flags = 0;
         }
         if(fabs(pClipVertexNext->pos.x) > z){
            if(pClipVertexNext->pos.x < 0.0f)
               pClipVertexNext->flags |= CLIPF_LEFT;
            else
               pClipVertexNext->flags |= CLIPF_RIGHT;
         }
         if(fabs(pClipVertexNext->pos.y) > z){
            if(pClipVertexNext->pos.y < 0.0f)
               pClipVertexNext->flags |= CLIPF_BOTTOM;
            else
               pClipVertexNext->flags |= CLIPF_TOP;
         }
         pClipVertexNext->index = -1;
         ++pClipVertexNext;
      }
   }
   pClipVertexNext = pClipVertBuf + num_verts;
   pClipFaceFreePtr = pClippedFaces + ClippedFaceNum;
   pClipFacePosA = pClippedFacesA + ClippedFaceNumA;
   ClippedFacesCount = 0;
   ClipFacesNumA = 0;
   ClipVerticesCount = num_verts;
   if(!ClipProjOrtho){
      if(!ClipFacesPersp(faces, num_faces))
         return false;
   }else
      ClipFacesOrtho(faces, num_faces);
   if(!ClippedFacesCount && !ClipFacesNumA)
      return false;
                              //LS3D tests both counts against one limit
   if(ClippedFaceNum > ClipVtxsLimit){
      dbgPrintf("!! Too many faces of projector/shadow (clipping.cpp)");
      return false;
   }
   if(ClipVerticesCount > ClipVtxsLimit){
      dbgPrintf("!! Too many vertices of projector/shadow (clipping.cpp)");
      return false;
   }
   short vert_index = (short)ClippedVertNum;
   if(ClippedFacesCount){
      unsigned short *vi = pClippedFaces[ClippedFaceNum].vertex;
      ClippedFaceNum += ClippedFacesCount;
      if(ClippedFaceNum > ClipFacesSpace){
         dbgPrintf("!! Too many faces of projector/shadow (clipping.cpp)");
         return false;
      }
      for(int i = ClippedFacesCount * 3; i; i--, vi++){
         S_clip_vertex &cv = pClipVertBuf[*vi];
         if(cv.index < 0){
            cv.index = vert_index;
            *vi = vert_index++;
         }else
            *vi = (unsigned short)cv.index;
      }
   }
   if(ClipFacesNumA){
      unsigned short *vi = pClippedFacesA[ClippedFaceNumA].vertex;
                              //LS3D tests ClippedFaceNum here
      if(ClippedFaceNum > ClipFacesSpace){
         ClippedFaceNumA += ClipFacesNumA;
         dbgPrintf("!! Too many faces of projector/shadow (clipping.cpp)");
         return false;
      }
      ClippedFaceNumA += ClipFacesNumA;
      for(int i = ClipFacesNumA * 3; i; i--, vi++){
         S_clip_vertex &cv = pClipVertBuf[*vi];
         if(cv.index < 0){
            cv.index = vert_index;
            *vi = vert_index++;
            ClippedVertAPos += cv.pos;
         }else
            *vi = (unsigned short)cv.index;
      }
   }
   int num_out = vert_index;
   if(num_out > CLIP_MAX_VERTS){
      dbgPrintf("!! Too many result vertices:%d  ClipThisMesh()  clipper.cpp", num_out);
      ClippedFaceNum -= ClippedFacesCount;
      ClippedFaceNumA -= ClipFacesNumA;
      return false;
   }
   if(ClippedVtxSize < num_out){
      if(num_out < CLIP_MIN_VERTS)
         num_out = CLIP_MIN_VERTS;
      S_vector *out_verts = new S_vector[num_out];
      if(!out_verts){
         dbgPrintf("!! Out of memory  ClipThisMesh()  result vertices:%d  clipper.cpp", num_out);
         return false;
      }
      if(ClippedVertNum)
         memcpy(out_verts, pClippedVerts, ClippedVertNum * sizeof(S_vector));
      delete[] pClippedVerts;
      pClippedVerts = out_verts;
      ClippedVtxSize = num_out;
   }
   int num_used = 0;
   const S_clip_vertex *cv = pClipVertBuf;
   for(int j = ClipVerticesCount; j; j--, cv++){
      if(cv->index >= 0){
         pClippedVerts[cv->index] = cv->pos;
         ++num_used;
      }
   }
   ClippedVertNum += num_used;
   if(ClippedVertNum > ClippedVtxSize){
      dbgPrintf("!! Too many vertices of projector/shadow (clipping.cpp)");
      return false;
   }
   return true;
}

inline bool ClipFacegroups(I3D_face_group *fg);

                              //ClipMesh: transform the vertices (verts, num_verts, type VERTEX) to projection space
                              // with m, set their flags
#define TRANSFORM_ORTHO(m) do{ \
   for(int i = num_verts; i; i--, cv++, v++){ \
      cv->pos = v->pos * m; \
      if(cv->pos.x < -1.0f) \
         cv->flags = CLIPF_LEFT; \
      else \
      if(cv->pos.x > 1.0f) \
         cv->flags = CLIPF_RIGHT; \
      else \
         cv->flags = 0; \
      if(cv->pos.y < -1.0f) \
         cv->flags |= CLIPF_BOTTOM; \
      else \
      if(cv->pos.y > 1.0f) \
         cv->flags |= CLIPF_TOP; \
      if(cv->pos.z < 0.0f) \
         cv->flags |= CLIPF_NEAR; \
      else \
      if(cv->pos.z > 1.0f) \
         cv->flags |= CLIPF_FAR; \
      cv->index = -1; \
   } \
}while(0)
                              //x and y flags of cv: out of -z .. z
#define SET_FLAGS_XY_PERSP(z) \
   if(fabs(cv->pos.x) > z){ \
      if(cv->pos.x < 0.0f) \
         cv->flags |= CLIPF_LEFT; \
      else \
         cv->flags |= CLIPF_RIGHT; \
   } \
   if(fabs(cv->pos.y) > z){ \
      if(cv->pos.y < 0.0f) \
         cv->flags |= CLIPF_BOTTOM; \
      else \
         cv->flags |= CLIPF_TOP; \
   }
#define TRANSFORM_PERSP(m) do{ \
   for(int i = num_verts; i; i--, cv++, v++){ \
      cv->pos = v->pos * m; \
      if(cv->pos.z < 0.0f){ \
         float z = -cv->pos.z; \
         cv->flags = CLIPF_NEAR; \
         SET_FLAGS_XY_PERSP(z); \
      }else{ \
         if(cv->pos.z > 1.0f) \
            cv->flags = CLIPF_FAR; \
         else \
            cv->flags = 0; \
         SET_FLAGS_XY_PERSP(cv->pos.z); \
      } \
      cv->index = -1; \
   } \
}while(0)

//----------------------------

// LS3DF 0x10003b40
bool ClipMesh(LS3DVERTEX *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent,
   const S_matrix &m){

   if(!ReserveClipArrays(num_verts, num_faces))
      return false;
   S_clip_vertex *cv = pClipVertBuf;
   const LS3DVERTEX *v = verts;
   ClipAlphaParam = transparent;
   if(ClipProjOrtho){
      S_matrix mt = m * *pClipTm;
      TRANSFORM_ORTHO(mt);
   }else{
      S_matrix mt = m * *pClipTm;
      TRANSFORM_PERSP(mt);
   }
   ClipVerticesCount = num_verts;
   return ClipFacegroups(fgroups);
}

//----------------------------
                              //clip the faces of the face group list fg (vertices in pClipVertBuf), add the
                              // results to the result lists
// LS3DF 0x10003dc0
inline bool ClipFacegroups(I3D_face_group *fg){

   pClipVertexNext = pClipVertBuf + ClipVerticesCount;
   pClipFaceFreePtr = pClippedFaces + ClippedFaceNum;
   pClipFacePosA = pClippedFacesA + ClippedFaceNumA;
   ClippedFacesCount = 0;
   ClipFacesNumA = 0;
   for(; fg; fg = fg->GetNextFGroup()){
      const I3D_material *mat = fg->GetMaterial();
      if(mat){
         if(!(mat->mat_flags & (MATF_CKEY | MATF_TXT_ALPHA | MATF_80000000)) && !(mat->GetAlpha() < 1.0f))
            ClipUseSecond = false;
         else{
            ClipUseSecond = true;
            if(!ClipAlphaParam)
               continue;
         }
         ClipperTwoSided = mat->mat_flags & MATF_2SIDED;
      }else{
         ClipperTwoSided = false;
         ClipUseSecond = false;
      }
      if(ClipperAnyFace)
         ClipperTwoSided = true;
      if(ClipProjOrtho)
         ClipFacesOrtho(fg->GetFaces(), fg->GetNumFaces());
      else
      if(!ClipFacesPersp(fg->GetFaces(), fg->GetNumFaces()))
         return false;
   }
   if(!ClippedFacesCount && !ClipFacesNumA)
      return false;
                              //give the used vertices their indices in pClippedVerts
                              //original bug: a short, so the 65000 check below never fires
   short vert_index = (short)ClippedVertNum;
   if(ClippedFacesCount){
      unsigned short *vi = pClippedFaces[ClippedFaceNum].vertex;
      ClippedFaceNum += ClippedFacesCount;
      if(ClippedFaceNum > ClipFacesSpace){
         dbgPrintf("!! Too many faces of projector/shadow (clipping.cpp)");
         return false;
      }
      for(int i = ClippedFacesCount * 3; i; i--, vi++){
         S_clip_vertex &cv = pClipVertBuf[*vi];
         if(cv.index < 0){
            cv.index = vert_index;
            *vi = vert_index++;
         }else
            *vi = (unsigned short)cv.index;
      }
   }
   if(ClipFacesNumA){
      unsigned short *vi = pClippedFacesA[ClippedFaceNumA].vertex;
      ClippedFaceNumA += ClipFacesNumA;
      for(int i = ClipFacesNumA * 3; i; i--, vi++){
         S_clip_vertex &cv = pClipVertBuf[*vi];
         if(cv.index < 0){
            cv.index = vert_index;
            *vi = vert_index++;
            ClippedVertAPos += cv.pos;
         }else
            *vi = (unsigned short)cv.index;
      }
   }
   int num_verts = vert_index;
   if(num_verts > CLIP_MAX_VERTS){
      dbgPrintf("!! Too many result vertices:%d  ClipFacegroups()  clipper.cpp", num_verts);
      ClippedFaceNum -= ClippedFacesCount;
      ClippedFaceNumA -= ClipFacesNumA;
      return false;
   }
   if(ClippedVtxSize < num_verts){
      if(num_verts < CLIP_MIN_VERTS)
         num_verts = CLIP_MIN_VERTS;
      S_vector *verts = new S_vector[num_verts];
      if(!verts){
         dbgPrintf("!! Out of memory  ClipFacegroups()  result vertices:%d  clipper.cpp", num_verts);
         return false;
      }
      if(ClippedVertNum)
         memcpy(verts, pClippedVerts, ClippedVertNum * sizeof(S_vector));
      delete[] pClippedVerts;
      ClippedVtxSize = num_verts;
      pClippedVerts = verts;
   }
   int num_used = 0;
   const S_clip_vertex *cv = pClipVertBuf;
   for(int i = ClipVerticesCount; i; i--, cv++){
      if(cv->index >= 0){
         pClippedVerts[cv->index] = cv->pos;
         ++num_used;
      }
   }
   ClippedVertNum += num_used;
   return true;
}

//----------------------------

                              //invented, unused (the linker removes it): its code size and relocations
                              // give identical code folding the survivors LS3DF has (docs/layout-matching.md)
int LayoutIcfPadClipping0(int a, int b){
   return a;
}

// LS3DF 0x10004110
bool ClipMesh(LS3DVERTEX *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent){

   if(!ReserveClipArrays(num_verts, num_faces))
      return false;
   S_clip_vertex *cv = pClipVertBuf;
   const LS3DVERTEX *v = verts;
   ClipAlphaParam = transparent;
   if(ClipProjOrtho)
      TRANSFORM_ORTHO(*pClipTm);
   else
      TRANSFORM_PERSP(*pClipTm);
   ClipVerticesCount = num_verts;
   return ClipFacegroups(fgroups);
}

//----------------------------

// LS3DF 0x10004370
bool ClipMesh(POS_NORM *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent,
   const S_matrix &m){

   if(!ReserveClipArrays(num_verts, num_faces))
      return false;
   S_clip_vertex *cv = pClipVertBuf;
   const POS_NORM *v = verts;
   ClipAlphaParam = transparent;
   if(ClipProjOrtho){
      S_matrix mt = m * *pClipTm;
      TRANSFORM_ORTHO(mt);
   }else{
      S_matrix mt = m * *pClipTm;
      TRANSFORM_PERSP(mt);
   }
   ClipVerticesCount = num_verts;
   return ClipFacegroups(fgroups);
}

//----------------------------

// LS3DF 0x100045f0
bool ClipMesh(POS_NORM *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent){

   if(!ReserveClipArrays(num_verts, num_faces))
      return false;
   S_clip_vertex *cv = pClipVertBuf;
   const POS_NORM *v = verts;
   ClipAlphaParam = transparent;
   if(ClipProjOrtho)
      TRANSFORM_ORTHO(*pClipTm);
   else
      TRANSFORM_PERSP(*pClipTm);
   ClipVerticesCount = num_verts;
   return ClipFacegroups(fgroups);
}

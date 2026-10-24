// Mesh clipping for projectors and shadows (LS3DF.dll, game 1.2): faces of meshes are clipped to the view volume of
// the projector (SetClipParams) and collected in pClippedVerts / pClippedFaces. Names from LS3D unless noted.

#ifndef __CLIPPING_H
#define __CLIPPING_H

#include "I3D\I3d_math.h"

struct I3D_triface;
struct LS3DVERTEX;
struct POS_NORM;
class I3D_face_group;

extern int ClippedVertNum;    //vertices in pClippedVerts
extern S_vector *pClippedVerts;  //result vertices, in projection space
extern int ClippedFaceNum;    //faces in pClippedFaces
extern I3D_triface *pClippedFaces;  //result faces of opaque materials
extern int ClippedFaceNumA;   //faces in pClippedFacesA
extern I3D_triface *pClippedFacesA; //result faces of transparent materials
extern S_vector ClippedVertAPos; //sum of the positions of the vertices of pClippedFacesA
extern int ClippedVertACnt;   //never counted in LS3DF (stays 0)

//----------------------------
// Set the clipping (names of the parameters are ours): inv_m = world -> projection space (inverse matrix of the
// projector), m = matrix of the projector, orthogonal or perspective view volume; new vertices are moved by
// normal_offset off the face and by center_offset away from the center of the clipped face; back faces are clipped
// only if the squared cosine of their angle to the projector direction is not over reverse_factor (0: none, over
// .999: all faces).
void SetClipParams(const S_matrix &inv_m, const S_matrix &m, bool orthogonal, float normal_offset,
   float center_offset, float reverse_factor);

//----------------------------
// Empty the result lists.
void BeginClipping();

//----------------------------
// Clip the faces of fgroups (num_faces in all); verts are in model space, m = model -> world matrix. With transparent
// set, faces of transparent materials are clipped too (into pClippedFacesA). Returns false on an error or when no
// face is left.
bool ClipMesh(LS3DVERTEX *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent,
   const S_matrix &m);

//----------------------------
// The same, verts in world space.
bool ClipMesh(LS3DVERTEX *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent);

//----------------------------
// The same with POS_NORM vertices (skinned meshes).
bool ClipMesh(POS_NORM *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent,
   const S_matrix &m);

//----------------------------
bool ClipMesh(POS_NORM *const verts, int num_verts, I3D_face_group *fgroups, int num_faces, int transparent);

#endif

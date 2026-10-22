// Loader of .4ds files (LS3DF.dll, game 1.2): Load.cpp and load4ds.cpp (file names from LS3D's Load.obj and
// load4ds.obj; this header's name is a guess). Function and variable names from the LS3D publics.

#ifndef __LOAD_H
#define __LOAD_H

#include <windows.h>          //LoadImage -> LoadImageA, as in LS3D's mangled name
#include "LS3D.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES

class I3D_animation_set;
class I3D_frame;
class I3D_material;
class I3D_mesh_object;
class I3D_target;
class ShadowDef;

                              //array sizes from the space between the variables in LS3DF (names are guesses)
#define LOAD_MAX_FRAMES       10000 //LoadFramy
#define LOAD_MAX_MATERIALS    5000  //LoadMaterialy

//----------------------------
// Load.cpp

                              //loader callback message for progress (value from LS3DF; name is a guess)
#define LOAD_CBM_PROGRESS     ((LS3D_CALLBACK_MESSAGE)8)
                              //LoadCBflags: report progress (as Insanity3D's I3DLOAD_PROGRESS)
#define LOADCBF_PROGRESS      2

extern LS3D_CALLBACK_PROC *pLoadCallback;
extern unsigned int LoadCBflags;
extern void *LoadCbContext;

//----------------------------
// Report the progress (0 .. 1) to the load callback, in steps of at least PROGRESS_STEP.
void LoadProgress(float progress);

//----------------------------
// Load the .4ds file (the name with its extension changed to .4ds) and link its frames to root (a model or
// the primary sector of a scene); then set the file's animation, if it has one.
LS3D_RESULT LoadHierarchy(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   I3D_frame *root);

//----------------------------
// Load the .5ds file (the name with its extension changed to .5ds) into the header of the animation set; its
// offsets are not relocated yet (I3D_animation_set::Open does that).
LS3D_RESULT LoadAnimation(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   I3D_animation_set *as);

//----------------------------
// Load the .6ds file (the name with its extension changed to .6ds) into def.
LS3D_RESULT LoadShadow(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   ShadowDef *def);

//----------------------------
// load4ds.cpp

                              //rw_data.dll (LS3D: _dtaRead@12); used by the LoadImage methods
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);

extern int LoadImageHandle;   //rw_data handle of the file being read by the LoadImage methods
extern LS3D_RESULT ImageErrFlg;  //error of the current LoadImage
                              //name of the file being loaded (not const in our source: LoadImage sets it;
                              // LS3D: const char *const)
extern const char *ImageFileName;
extern int LoadMaterialu;     //number of loaded materials
extern I3D_material *LoadMaterialy[LOAD_MAX_MATERIALS];  //loaded materials; material IDs start at 1
extern int LoadFramu;         //number of loaded frames
extern I3D_frame *LoadFramy[LOAD_MAX_FRAMES];   //loaded frames; frame IDs start at 1
extern int LoadAnimCount;     //the file has an animation (.5ds with the same name)
extern C_list<I3D_target*> LoadTargetList;   //loaded targets: their frame IDs are resolved at the end

//----------------------------
// Read the materials and frames of a .4ds file into LoadMaterialy and LoadFramy (the frames are not linked
// to a root yet). The file time is not checked any more (always NULL).
LS3D_RESULT LoadImage(const char *fname, const _FILETIME *ftime);

//----------------------------
// Read a mesh (or take the shared mesh of an earlier frame) from LoadImageHandle. NULL = none or error
// (ImageErrFlg).
I3D_mesh_object *LoadMeshImage();

//----------------------------
// Read the shadow mesh of a .6ds file into def. ftime: if not NULL, the file time stored in the file must be
// the same (LS3DF always passes NULL).
LS3D_RESULT LoadShadowImage(ShadowDef *def, const char *fname, const _FILETIME *ftime);

//----------------------------
// Load5ds.cpp

//----------------------------
// Read the data of a .5ds file into a new buffer (*data). ftime: if not NULL, the file time stored in the
// file must be the same (LS3DF always passes NULL).
LS3D_RESULT LoadAnimation5ds(const char *fname, void **data, const _FILETIME *ftime);

#endif   //!GHIDRA_TYPES

#endif

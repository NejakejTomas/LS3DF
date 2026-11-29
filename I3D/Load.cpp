// Scene loader (LS3DF.dll, game 1.2). The file name follows LS3D's Load.obj.

#include "I3D\Load.h"
#include <string.h>
#include "IGraph\IGraph.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_model.h"
#include "I3D\I3d_scene.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_animation.h"

                              //rw_data.dll (LS3D: _dtaDelete@4)
extern "C" int __stdcall dtaDelete(const char *name);
extern bool m_DisableSleeping;   //IGraph.cpp; IGraph doesn't sleep while a file loads

                              //report progress only after it grew by this much
#define PROGRESS_STEP         .02f
                              //LoadHierarchy waits this long for another load to end (ms)
#define LOAD_WAIT_TIME        4000

LS3D_CALLBACK_PROC *pLoadCallback;
unsigned int LoadCBflags;
                              //loader state (LS3D names; LS3D and LS3DF have them among this object's globals)
I3D_frame *LoadFramy[LOAD_MAX_FRAMES];
int LoadFramu;
I3D_material *LoadMaterialy[LOAD_MAX_MATERIALS];
int LoadMaterialu;
int LoadAnimCount;
void *LoadCbContext;

static float reported_progress;  //last progress sent to the callback (hash-fitted name)
static float prog_current;    //copy of the last reported progress (hash-fitted name)
static bool loading;          //a LoadHierarchy runs (name is a guess)
static bool load_anim;        //a LoadAnimation runs (hash-fitted name)

//----------------------------

// LS3DF 0x10060390
void LoadProgress(float progress){
   if(reported_progress + PROGRESS_STEP > progress)
      return;
   if(LoadCBflags & LOADCBF_PROGRESS){
      reported_progress = progress;
      prog_current = progress;
      pLoadCallback(LS3DCB_PROGRESS, *(unsigned int*)&progress, 1, LoadCbContext);
   }
}

//----------------------------
                              //report the end of the load (progress 1) and allow the next load (name is ours;
                              // LS3DF has the code at each return of LoadHierarchy)
static inline void EndLoad(){
   if(LoadCBflags & LOADCBF_PROGRESS){
      prog_current = 1.0f;
      pLoadCallback(LS3DCB_PROGRESS, *(unsigned int*)&prog_current, 2, LoadCbContext);
   }
   loading = false;
}

// LS3DF 0x100603e0
LS3D_RESULT LoadHierarchy(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   I3D_frame *root){

   if(!root || !fname || !*fname){
      dbgPrintf("!! INVALIDPARAM  load.cpp  ?::Open()  %s  pParent:0x%x", fname ? fname : "NULL", root);
      return I3DERR_INVALIDPARAMS;
   }
                              //wait for another load to end
   if(loading){
      DWORD start_time = timeGetTime();
      do{
         pGlobalIGraph->ProcessWinMessages();
         if(timeGetTime() - start_time > LOAD_WAIT_TIME){
            dbgPrintf("!! Load deadlock. Terminating load...  %s", fname);
            return I3DERR_GENERIC;
         }
      }while(loading);
   }
   loading = true;
   LoadCbContext = context;
   pLoadCallback = cb;
   LoadCBflags = flags;
   if(!cb)
      LoadCBflags &= 1;
   reported_progress = 0.0f;
   if(LoadCBflags & LOADCBF_PROGRESS){
      prog_current = 0.0f;
      pLoadCallback(LS3DCB_PROGRESS, *(unsigned int*)&prog_current, 0, LoadCbContext);
   }
   LoadAnimCount = 0;
   LoadFramu = 0;
                              //the file name with the extension .4ds
   char name[MAX_PATH + 16];
   strncpy(name, fname, MAX_PATH + 9);
   name[MAX_PATH + 9] = 0;
   int i = strlen(name) - 1;
   char *ext = name + i;
   while(i--){
      if(*ext == '.')
         break;
      --ext;
   }
   if(i <= 0 || !strcmpi(ext, ".4ds") || *ext == '\\'){
      dbgPrintf("!! Bad file name: %s  load.cpp  ?::Open()", fname);
      EndLoad();
      return I3DERR_INVALIDPARAMS;
   }
   strcpy(ext, ".4ds");

   m_DisableSleeping = true;
   LS3D_RESULT ret = LoadImage(name, NULL);
   m_DisableSleeping = false;
                              //give the loaded frames to the root's owner
   I3D_frame **frm = LoadFramy;
   if(root->GetType() == FRAME_MODEL){
      while(LoadFramu--){
         if(!(*frm)->GetParent())
            (*frm)->LinkTo(root, 0);
         ((I3D_model*)root)->AddFrame(*frm);
         (*frm)->Release();
         ++frm;
      }
   }else{
      I3D_scene *scene = ((I3D_sector*)root)->scene;
      while(LoadFramu--){
         if(!(*frm)->GetParent())
            (*frm)->LinkTo(root, 0);
         scene->AddFrame(*frm);
         (*frm)->Release();
         ++frm;
      }
   }
                              //error handling in a break-out block, left by continue on success (the error end
                              // must come before the I3D_OK end, in its own block; docs/codegen.md, "Which copy
                              // of an identical tail VC6 keeps")
   do{
      switch(ret){
      case I3D_OK:
         continue;
      case I3DERR_FILESYSTEM:
         dbgPrintf("!! Filesystem error while loading %s, deleting file  load.cpp  ?::Open()", name);
         dtaDelete(name);
         break;
      case I3DERR_BADVERSION:
         dbgPrintf("!! Bad file version load.cpp  ?::Open() %s", fname);
         break;
      }
      EndLoad();
      return ret;
   }while(false);
   if(LoadAnimCount){
                              //the animation of the file
      I3D_animation_set *as = pI3DDriver->CreateAnimationSet();
      if(!as){
         dbgPrintf(" !! Out of memory  load.cpp  ?::Open()  %s", fname);
         EndLoad();
         return I3DERR_OUTOFMEM;
      }
      ret = as->Open(fname, flags, NULL, NULL);
      if(ret == I3D_OK){
         as->default_options = I3DANIMOP_LOOP;
         if(root->GetType() == FRAME_MODEL)
            ((I3D_model*)root)->SetAnimation(as, 0, 1.0f, I3DANIMOP_SET);
         else
            ((I3D_sector*)root)->scene->SetAnimation(as, 0, 1.0f, I3DANIMOP_SET);
      }
      as->Release();
   }
   root->SetFrameFlags((root->GetFrameFlags() & ~FRMF_HR_BOUND_VALID_W) | FRMF_CHANGED_2);
   root->Update();
   EndLoad();
   return ret;
}

//----------------------------

// LS3DF 0x10060840
LS3D_RESULT LoadAnimation(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   I3D_animation_set *as){

   if(!as || !fname || !*fname){
      dbgPrintf("!! INVALIDPARAMS  load.cpp  ?::Open()  %s", fname ? fname : "fName:NULL");
      return I3DERR_INVALIDPARAMS;
   }
                              //wait for another load to end
   if(load_anim){
      DWORD start_time = timeGetTime();
      do{
         pGlobalIGraph->ProcessWinMessages();
         if(timeGetTime() - start_time > LOAD_WAIT_TIME){
            dbgPrintf("!! Load deadlock. Terminating anim. load...  %s", fname);
            return I3DERR_GENERIC;
         }
      }while(load_anim);
   }
   load_anim = true;
   pGlobalIGraph->ProcessWinMessages();
   LoadCbContext = context;
   pLoadCallback = cb;
   LoadCBflags = flags;
   if(!cb)
      LoadCBflags &= 1;
                              //the file name with the extension .5ds
   char name[MAX_PATH + 16];
   strncpy(name, fname, MAX_PATH + 9);
   name[MAX_PATH + 9] = 0;
   int i = strlen(name) - 1;
   char *ext = name + i;
   while(i--){
      if(*ext == '.')
         break;
      --ext;
   }
   if(i <= 0 || !strcmpi(ext, ".5ds") || *ext == '\\'){
      dbgPrintf("!! Bad file name: %s  I3D_animation_set::Open()", fname);
      load_anim = false;
      return I3DERR_INVALIDPARAMS;
   }
   strcpy(ext, ".5ds");

   LS3D_RESULT ret = LoadAnimation5ds(name, (void**)&as->header, NULL);
   switch(ret){
   case I3D_OK:
   case I3DERR_USERBREAK:
      break;
   case I3DERR_FILESYSTEM:
      dbgPrintf("!! Filesystem error while loading %s, deleting this file I3D_animation_set::Open()", name);
      dtaDelete(name);
      break;
   default:
      dbgPrintf("!! %s  load.cpp  I3D_animation_set::Open()  %s", I3DGetResultMessage(ret), fname);
   }
   load_anim = false;
   return ret;
}

//----------------------------

// LS3DF 0x10060a50
LS3D_RESULT LoadShadow(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb, void *context,
   ShadowDef *def){

   if(!def || !fname || !*fname){
      dbgPrintf("!! INVALIDPARAM  I3D_shadow::Open()   no fName");
      return I3DERR_INVALIDPARAMS;
   }
                              //wait for another load to end
   if(loading){
      DWORD start_time = timeGetTime();
      do{
         pGlobalIGraph->ProcessWinMessages();
         if(timeGetTime() - start_time > LOAD_WAIT_TIME){
            dbgPrintf("!! Load deadlock. Terminating load...  %s", fname);
            return I3DERR_GENERIC;
         }
      }while(loading);
   }
   loading = true;
   LoadCbContext = context;
   pLoadCallback = cb;
   LoadCBflags = flags;
                              //the file name with the extension .6ds
   char name[MAX_PATH + 16];
   strncpy(name, fname, MAX_PATH + 9);
   name[MAX_PATH + 9] = 0;
   int i = strlen(name) - 1;
   char *ext = name + i;
   while(i--){
      if(*ext == '.')
         break;
      --ext;
   }
   if(i <= 0 || !strcmpi(ext, ".6ds") || *ext == '\\'){
      dbgPrintf("!! Bad file name: %s  I3D_shadow::Open()", fname);
      loading = false;
      return I3DERR_INVALIDPARAMS;
   }
   strcpy(ext, ".6ds");

   LS3D_RESULT ret = LoadShadowImage(def, name, NULL);
   if(ret == I3DERR_BADVERSION)
      dbgPrintf("!! Bad file version  I3D_shadow::Open() %s", fname);
   loading = false;
   return ret;
}

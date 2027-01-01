// Frame: base class of all scene objects (LS3DF.dll, game 1.2). The file name is a guess.
// Virtual methods in LS3DF vtable order (I3D_frame 0x1009b9b8, 20 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names. Size 0x140 (I3D_visual's second base starts there).
// Flag names are not known (guesses from the method names).

#ifndef __I3D_FRAME_H
#define __I3D_FRAME_H

#include <windows.h>          //LoadImage -> LoadImageA, as in LS3D's mangled name
#include "LS3D.h"

                              //frm_flags
#define FRMF_ON               0x00000001
#define FRMF_0004             0x00000004  //guess: f_matrix valid (UpdateMatrix)
#define FRMF_0008             0x00000008  //guess: rot valid (else UpdateMatrix makes it from f_matrix)
#define FRMF_0010             0x00000010  //guess: f_matrix rotation valid (else made from rot)
#define FRMF_WMAT_VALID       0x00000020  //world matrix valid (UpdateWMatrixProc)
#define FRMF_HR_BOUND_VALID   0x00000040  //guess (DiscardHRBoundVol)
#define FRMF_POS_LOCKED       0x00000080  //guess: setting the position does nothing (LS3D SetPos)
#define FRMF_HR_BOUND_VALID_W 0x00000100  //guess
#define FRMF_CALLBACK_MASK    0x00001e00  //callback messages enabled by SetCallback
#define FRMF_CHANGED          0x00002000  //guess
#define FRMF_TARGET           0x00004000  //guess; in a target's list (LS3D: I3D_target::DeleteFromAnyTarget)
#define FRMF_SHADOW_FOLLOW    0x00008000  //guess; in a shadow's follow list (I3D_shadow::DeleteFromAnyShadow)
#define FRMF_IN_VIEW          0x00010000  //in the view frustum (portal culling; name is a guess)
#define FRMF_HAS_AREA         0x00040000  //guess: an area is in the subtree (LinkTo)
#define FRMF_HAS_SECTOR       0x00080000  //guess: a sector is in the subtree (LinkTo)
#define FRMF_HAS_OCCLUDER     0x00100000  //guess: an occluder is in the subtree (LinkTo)
#define FRMF_HAS_MASK         (FRMF_HAS_AREA | FRMF_HAS_SECTOR | FRMF_HAS_OCCLUDER)
#define FRMF_CLIP             0x00200000  //crosses a frustum plane: must be clipped (name is a guess)
#define FRMF_TICK_LIST        0x00400000  //guess; in the driver's scene tick list
#define FRMF_08000000         0x08000000  //meaning not known; set by I3D_camera::Duplicate
#define FRMF_INTERPOLATED     0x10000000  //guess: has an interpolator (I3D_IPolSet::GetFrameInterpolator)
#define FRMF_IN_FF_TREE       0x20000000  //in the fast-find tree (AddToFFTree, RemoveFromFFTree)
#define FRMF_CHANGED_2        0x40000000  //guess

                              //values from LS3D's FrameType2StringFunc; FRAME_NULL from Insanity3D
enum I3D_FRAME_TYPE{
   FRAME_NULL,
   FRAME_VISUAL,
   FRAME_LIGHT,
   FRAME_CAMERA,
   FRAME_SOUND,
   FRAME_SECTOR,
   FRAME_DUMMY,
   FRAME_TARGET,
   FRAME_USER,
   FRAME_MODEL,
   FRAME_JOINT,
   FRAME_VOLUME,
   FRAME_OCCLUDER,
   FRAME_SCENE,
   FRAME_AREA,
   FRAME_SHADOW,
   FRAME_LANDSCAPE,
   FRAME_EMITOR,
};

                              //EnumFrames callback return value (names from Insanity3D)
enum I3DENUMRET{
   I3DENUMRET_OK,
   I3DENUMRET_SKIPCHILDREN,
   I3DENUMRET_CANCEL,
};

                              //EnumFrames flags (names from Insanity3D; values from LS3DF's EnumSubtree)
#define ENUMF_VISUAL          0x0001
#define ENUMF_LIGHT           0x0002
#define ENUMF_CAMERA          0x0004
#define ENUMF_SOUND           0x0008
#define ENUMF_SECTOR          0x0010
#define ENUMF_DUMMY           0x0020
#define ENUMF_TARGET          0x0040
#define ENUMF_MODEL           0x0080
#define ENUMF_USER            0x0100
#define ENUMF_VOLUME          0x0200
#define ENUMF_JOINT           0x0400
#define ENUMF_OCCLUDER        0x0800      //guess (LinkTo enumerates the occluders with it)
#define ENUMF_AREA            0x1000
#define ENUMF_SHADOW          0x2000
#define ENUMF_ALL             0xffff
#define ENUMF_WILDMASK        0x10000     //mask has wildcards '*' and '?'
#define ENUMF_CASESENS        0x20000     //case-sensitive mask

                              //LinkTo flags (I3DLINK_UPDMATRIX from Insanity3D, the others are guesses)
#define I3DLINK_UPDMATRIX     0x0001      //keep the world matrix: make the local matrix relative to the new parent
#define I3DLINK_DISCARD_HR    0x0002      //discard the hierarchy bounding volumes (DiscardHRBoundVol)
#define I3DLINK_UPDATE        0x0004      //call Update after linking

                              //bounding box (from Insanity3D; the file is a guess)
struct I3D_bbox{
   S_vector min, max;
#ifndef GHIDRA_TYPES
   I3D_bbox(){}
   I3D_bbox(const S_vector &n, const S_vector &x){ min = n; max = x; }
                              //expand min to positive infinity and max to negative infinity
   inline void Invalidate(){
      min.x = min.y = min.z = 1e+16f;
      max.x = max.y = max.z = -1e+16f;
   }
   inline bool IsValid() const{ return (min.x <= max.x); }
                              //expand the box to contain v
   void Absorb(const S_vector &v);
#endif
};

#ifndef GHIDRA_TYPES
                              //the 8 corners of a box, in a static array (LS3D name)
S_vector *BBoxVertices(const I3D_bbox &bbox);

                              //expand the box to contain v; inline copy of I3D_bbox::Absorb, which is not
                              // inlined (name is ours)
inline void AbsorbVertex(I3D_bbox &bbox, const S_vector &v){
   if(bbox.min.x > v.x) bbox.min.x = v.x;
   if(bbox.max.x < v.x) bbox.max.x = v.x;
   if(bbox.min.y > v.y) bbox.min.y = v.y;
   if(bbox.max.y < v.y) bbox.max.y = v.y;
   if(bbox.min.z > v.z) bbox.min.z = v.z;
   if(bbox.max.z < v.z) bbox.max.z = v.z;
}
#endif

                              //bounding sphere (from Insanity3D)
struct I3D_bsphere{
   S_vector pos;
   float radius;
};

                              //bounding volume: box and sphere (from Insanity3D)
struct I3D_bvolume{
   I3D_bvolume(){}
   I3D_bbox bbox;
   I3D_bsphere bsphere;
};

#ifndef GHIDRA_TYPES

                              //report an error to the user callback; severity >= 3 exits the
                              // program (LS3DF 0x1006bce0, not in LS3D; name is a guess)
void ReportError(LS3D_RESULT err, int severity, const char *text = NULL);

class I3D_frame;

                              //frame where the enumeration doesn't go into the children (set by
                              // ~I3D_frame, cleared by EnumFrames; name is a guess)
extern I3D_frame *scan_deleted_frame;
                              //fast-find tree of all named frames, sorted by name (LS3D names)
extern I3D_frame *pFFRoot;
extern I3D_frame *pFFLastUp_; //parent of the last frame found by I3D_driver::FindFrameFast_
extern int ff_tree_changes;   //incremented by AddToFFTree (name is a guess)

typedef I3DENUMRET I3DAPI I3D_ENUMPROC(I3D_frame*, unsigned int user);
typedef unsigned int I3DAPI I3D_FRAME_CALLBACK_PROC(I3D_frame*, LS3D_CALLBACK_MESSAGE, unsigned int, unsigned int);

class I3D_frame{
                              //member reads, not getters: with IsOn, GetFirstChild or GetNextSibling in these two
                              // the inline decisions change and the code no longer matches
   friend void __fastcall TestColGeoFrame(I3D_frame*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFrame(I3D_frame*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColGeoVisual(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend void __fastcall TestColSphereFaces(class I3D_visual*);   //collision test (i3d_collision.cpp)
   friend class I3D_shadow;   //DeleteFromAnyShadow changes other frames' flags
   friend class I3D_scene;    //uses other frames' parent, type and flags
   friend class I3D_driver;   //fast-find tree (FindFrameFast, OFFD_RebuildBranchOfFFTree_)
   friend class I3D_visual;   //GetGeoMatrix calls UpdateWMatrixProc
   friend class I3D_projector;   //ProcessProjector reads change_count of the receivers
                              //these three stay friends: AddChild and UpdateHRBoundVolW are private in LS3D,
                              // and making them public would change their mangled names
   friend void __fastcall FindVisualsR(I3D_frame*);   //calls UpdateHRBoundVolW
   friend void __fastcall HideFrames(I3D_frame*);   //calls UpdateHRBoundVolW, marks hidden frames as not rendered
   friend LS3D_RESULT __fastcall duplicateChildren(I3D_frame*, I3D_frame*);   //calls AddChild
   friend class ShadowVisual;    //ProcessShadow: the same as I3D_projector
   friend class I3D_portal;   //UpdatePortal: world matrix of the portal's sector
   friend bool __fastcall LightingProcess(void*, unsigned int, class I3D_mesh_level*, void*, unsigned int,
      class I3D_object*, const struct S_matrix&, unsigned int, bool, class lod*);   //lights' flags and matrix
   friend class I3D_area;     //LinkTo, Duplicate: owner, parent and type of other frames
   friend class I3D_target;   //UpdateFrames changes the frames in the target
   friend class I3D_mirror;   //Tick: ref and parent of the copied visuals
   friend class I3D_interpolator;   //Update: flags and callback of the animated frame
   friend class I3D_IPolSet;  //Tick: flags and callback of the animated frames
   friend class I3D_model;    //AddFrame, DeleteFrame: owner and ref of the frame
   friend class I3D_sector;   //CheckPoint calls UpdateHRBoundVolW; MakeReady sets the occluder's matrix
   friend class I3D_occluder; //UpdateShadow, LinkTo: owner, parent, type and flags of other frames
                              //portal culling: flags, bounding volumes, visible frame lists
   friend void __fastcall ProcessPortals(class I3D_scene*);
   friend void __fastcall ParsePortalsInSector(class I3D_sector*, class I3D_portal*);
   friend void __fastcall CTP_EnumProcFirst(I3D_frame*);
   friend void __fastcall CTP_EnumProc(I3D_frame*);
   friend void __fastcall objEnumProc(I3D_frame*);
                              //links the loaded frames to the root, sets the root's flags
   friend class I3D_joint;    //GetMeshMatrix: parent, type and local matrix of the parents
                              //copies the children of a model (I3D_model::DuplicateHierarchy)
   friend class I3D_object;   //m_AddFGroups: sector of the source of a mirrored copy
   friend class I3D_lit_object;  //m_AddFGroups: sector of the source of a mirrored copy
   friend class I3D_singlemesh;  //m_AddFGroups: sector of the source of a mirrored copy
   friend class I3D_morph;    //m_AddFGroups: sector of the source of a mirrored copy
   friend class I3D_billboard;   //m_AddFGroups: sector of the source of a mirrored copy
protected:
   int ref;                   //+0x04
                              //+0x08, mirrored copy of a visual (VISF_MIRROR_COPY): its source visual
   int mirror_src;            //name is ours
   char *property;            //+0x0c, SetProperty text, NULL = none
   S_matrix matrix;           //+0x10, world matrix = f_matrix * parent's matrix (names from Insanity3D)
                              //+0x50, local matrix = scale * rot, row 3 = position; f_matrix, scale
                              // and rot are copied by Duplicate
   S_matrix f_matrix;
   S_vector scale;            //+0x90, scale per axis
   S_quat rot;                //+0x9c, rotation
   unsigned int frm_flags;    //+0xac
   I3D_bvolume hr_bound;      //+0xb0, bounding volume of the hierarchy (SetHRBBox)
   I3D_bvolume hr_bound_w;    //+0xd8, guess: hierarchy bounding volume in world space
   char *name;                //+0x100, NULL = no name
   const char *orig_name;     //+0x104, points into name: name without the model prefix (LS3D SetModelName)
   I3D_FRAME_CALLBACK_PROC *callback;  //+0x108
   I3D_frame *owner;          //+0x10c, model or scene owning the frame (name is a guess)
   I3D_FRAME_TYPE type;       //+0x110
                              //+0x114, average of scale times the parent's world_scale (UpdateWMatrixProc;
                              // name from Insanity3D's GetWorldScale); scales light and sound ranges and LOD
   float world_scale;
   int change_count;          //+0x118, incremented when the frame changes (name not known)
   int num_children;          //+0x11c
   I3D_frame *parent;         //+0x120
   I3D_frame *first_child;    //+0x124, children are a linked list
   I3D_frame *prev_sibling;   //+0x128
   I3D_frame *next_sibling;   //+0x12c
   I3D_frame *next_visible;   //+0x130, next frame in the visible frame list of a sector (ProcessPortals; name is
                              // a guess)
   I3D_frame *ff_left;        //+0x134, fast-find tree of the frames (names are guesses)
   I3D_frame *ff_right;       //+0x138
   int last_render;           //+0x13c, RenderNumber of the last frame in which the frame was visible (name is a
                              // guess)

protected:
   I3D_frame();

private:
//----------------------------
// Put frm at the start of the children list.
   void AddChild(I3D_frame *frm);

//----------------------------
// Remove frm from the children list (nothing if this is not its parent).
   void RemoveChild(I3D_frame *frm);

//----------------------------
   void RemoveFromFFTree();

//----------------------------
   void AddToFFTree();

//----------------------------
// Count the frames of the fast-find subtree (this one included); result also in OFFD_NumFrames.
   int OFFD_CountFrames();

//----------------------------
   void UpdateChildren();

//----------------------------
// Enumerate this frame and its subtree; flags and mask as in EnumFrames.
   LS3D_RESULT EnumSubtree(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags, const char *mask) const;

//----------------------------
   inline void OFFD_CountFrames_();
   void AlphabeticalListOfFrames_();

//----------------------------
// Update the world matrix (parents first) and the world scale.
   I3D_EXPORT void UpdateWMatrixProc();

//----------------------------
// Update hr_bound from the visual's bound volume and the children's boxes (nothing for sectors).
   I3D_EXPORT void I3DAPI UpdateHRBoundVol();

//----------------------------
// Update hr_bound_w: hr_bound in world space.
   I3D_EXPORT void I3DAPI UpdateHRBoundVolW();

public:
//----------------------------
// hr_bound_w, updated first if needed (name is ours).
   const I3D_bvolume &GetHRBoundVolW(){
      if(!(frm_flags & FRMF_HR_BOUND_VALID_W))
         UpdateHRBoundVolW();
      return hr_bound_w;
   }
protected:
//----------------------------
// Update f_matrix from rot and scale, or rot from f_matrix (not FRMF_0008).
// LS3DF 0x1001a6e0
   inline void UpdateMatrix(){
      if(!(frm_flags & FRMF_0010)){
         frm_flags |= FRMF_0010 | FRMF_0004;
         f_matrix.SetRot3(rot);
         f_matrix(0) *= scale.x;
         f_matrix(1) *= scale.y;
         f_matrix(2) *= scale.z;
      }else
      if(!(frm_flags & FRMF_0004)){
         if(!(frm_flags & FRMF_0008))
            rot.Make(f_matrix);
         frm_flags |= FRMF_0008 | FRMF_0004;
         f_matrix(0) *= scale.x;
         f_matrix(1) *= scale.y;
         f_matrix(2) *= scale.z;
      }
   }

   void SetHRBBox(const I3D_bbox &bbox);
public:
   void DiscardHRBoundVol();

//----------------------------
// Remove the frame from its owner (model or scene).
   void DeleteFromOwner();

//----------------------------
// Find this frame or a frame in its subtree by name; flags as in EnumFrames (ENUMF_*).
   I3D_frame *GetChildFrame(const char *name, unsigned int flags);

//----------------------------
// Set the name to "<model_name>.<orig_name>"; orig_name then points behind the dot.
   LS3D_RESULT SetModelName(const char *model_name);

//----------------------------
// Set the name back to orig_name (without the model prefix).
   LS3D_RESULT ResetModelName();

// LS3DF 0x10027570
   const char *GetName() const{ return name ? name : ""; }
                              //fast-find tree links (names are guesses; used by I3D_driver::EnumFFTree)
   I3D_frame *GetFFLeft() const{ return ff_left; }
   I3D_frame *const &GetParent() const{ return parent; }   //a reference
                              //children list and type (names are ours)
   I3D_frame *GetFirstChild() const{ return first_child; }
   I3D_frame *GetNextSibling() const{ return next_sibling; }
   const I3D_FRAME_TYPE &GetType() const{ return type; }   //a reference
   bool IsOn() const{ return (frm_flags & FRMF_ON); }   //name from Insanity3D's IsOn1
   unsigned int GetFrameFlags() const{ return frm_flags; }   //Insanity3D name
   void SetFrameFlags(unsigned int f){ frm_flags = f; }   //Insanity3D name
                              //visible frame list of a sector, last rendered frame (names are ours)
   I3D_frame *GetNextVisible() const{ return next_visible; }
   int GetLastRender() const{ return last_render; }
   void SetLastRender(int r){ last_render = r; }
   const S_vector &GetScale() const{ return scale; }   //name from Insanity3D
                              //set the local position (nothing for FRMF_POS_LOCKED), rotation, scale (names
                              // from LS3D's SetPos, SetRot, SetScale; inline in LS3DF)
   void SetPos(const S_vector &pos){
      if(frm_flags & FRMF_POS_LOCKED)
         return;
      f_matrix(3) = pos;
      frm_flags &= ~(FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_CHANGED_2;
   }
   void SetRot(const S_quat &q){
      rot = q;
      rot.Normalize();
      frm_flags &= ~(FRMF_0004 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_0008 | FRMF_CHANGED_2;
   }
                              //rot changed: f_matrix must be made from it (name ours; SetDir calls it, the
                              // flag stores alone give other inline decisions in its products)
   void RotChanged(){
      frm_flags &= ~(FRMF_0004 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_0008 | FRMF_CHANGED_2;
   }
   void SetScale(const S_vector &s){
      scale = s;
      if(!(frm_flags & FRMF_0008))
         rot.Make(f_matrix);
      frm_flags &= ~(FRMF_0004 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_0008 | FRMF_CHANGED_2;
   }
                              //the same scale for all axes (Insanity3D name)
   void SetScale(float s){
      scale = S_vector(s, s, s);
      if(!(frm_flags & FRMF_0008))
         rot.Make(f_matrix);
      frm_flags &= ~(FRMF_0004 | FRMF_0010 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_0008 | FRMF_CHANGED_2;
   }
                              //name is ours
   void UpdateWMatrix(){
      if(!(frm_flags & FRMF_WMAT_VALID))
         UpdateWMatrixProc();
   }
                              //world matrix, updated first if needed (name from Insanity3D)
   const S_matrix &GetMatrix(){
      UpdateWMatrix();
      return matrix;
   }
                              //normalized world direction (z axis); name from Insanity3D, there it returns
                              // a reference
   S_vector GetWorldDir(){
      S_vector dir = GetMatrix()(2);
      dir.Normalize();
      return dir;
   }
                              //local matrix, updated first if needed (name from Insanity3D)
   const S_matrix &GetLocalMatrix(){
      UpdateMatrix();
      return f_matrix;
   }
                              //world scale: scale, or the scale of the world matrix (name ours); returned by
                              // value, so GetScale writes straight into the caller's variable (as LS3DF)
   S_vector GetWorldScaleVector(){
      I3D_frame *const &prnt = parent;
      if(!prnt)
         return scale;
      return GetMatrix().GetScale();
   }
   I3D_frame *GetFFRight() const{ return ff_right; }
                              //reference count, owner (names ours); LS3D: AddRef
   const int &GetRef() const{ return ref; }
   void AddRef(){ ++ref; }
   I3D_frame *GetOwner() const{ return owner; }
                              //user data (Insanity3D names; mirror_src)
   int GetData() const{ return mirror_src; }
   void SetData(int data){ mirror_src = data; }
                              //text of SetProperty, name without the model prefix; "" = none (names ours)
   const char *GetProperty() const{ return property ? property : ""; }
   const char *GetOrigName() const{ return orig_name ? orig_name : ""; }
                              //local position, rotation (Insanity3D names)
   const S_vector &GetPos() const{ return f_matrix(3); }
   const S_quat &GetRot(){
      unsigned int flags = frm_flags;
      if(!(flags & FRMF_0008)){
         frm_flags |= FRMF_0008;
         rot.Make(f_matrix);
      }
      return rot;
   }
                              //normalized local direction (z axis; Insanity3D name, there it returns a reference)
   S_vector GetDir(){
      if(!(frm_flags & FRMF_0010)){
         frm_flags |= FRMF_0010;
         rot.Normalize();
         f_matrix.SetRot3(rot);
         return f_matrix(2);
      }
      S_vector dir = f_matrix(2);
      dir.Normalize();
      return dir;
   }
                              //members used by programs that use the DLL
   const int &NumChildren() const{ return num_children; }   //Insanity3D name
                              //world position and rotation (names from Insanity3D)
   const S_vector &GetWorldPos(){
      UpdateWMatrix();
      return matrix(3);
   }
   S_quat GetWorldRot(){
      S_quat q;
      q.Make(GetMatrix());
      return q;
   }
                              //SetPos from 3 values (name is a guess)
   void SetPos(const float &x, const float &y, const float &z){
      unsigned int flags = frm_flags;
      if(flags & FRMF_POS_LOCKED)
         return;
      f_matrix(3).x = x;
      f_matrix(3).y = y;
      f_matrix(3).z = z;
      frm_flags = (flags & ~(FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W)) | FRMF_CHANGED_2;
   }
                              //local direction and up vector (S_matrix::SetDir3; name is ours)
   void SetDir3(const S_vector &dir, const S_vector &up){
      f_matrix.SetDir3(dir, up);
      frm_flags &= ~(FRMF_0004 | FRMF_0008 | FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_0010 | FRMF_CHANGED_2;
   }
                              //hr_bound, updated first if needed (LS3D name; LS3D returns a reference,
                              // this one writes into bvol)
   void GetHRBoundVolume(I3D_bvolume &bvol){
      if(!(frm_flags & FRMF_HR_BOUND_VALID))
         UpdateHRBoundVol();
      bvol = hr_bound;
   }
                              //name ours
   void UpdateHRBoundVolume(){
      if(!(frm_flags & FRMF_HR_BOUND_VALID))
         UpdateHRBoundVol();
   }
                              //the same as above without a copy (LS3D's form)
   const I3D_bvolume &GetHRBoundVolume(){
      UpdateHRBoundVolume();
      return hr_bound;
   }

   virtual int I3DAPI Release();
   virtual void I3DAPI SetWorldPos(const S_vector &pos);
   virtual void I3DAPI SetWorldPosDir(const S_vector &pos, const S_vector &dir, float roll);
   virtual void I3DAPI SetDir(const S_vector &dir, float roll);
   virtual void I3DAPI SetWorldDir(const S_vector &dir, float roll);
// LS3DF 0x10005240
   virtual void I3DAPI Tick(int time){}
   virtual void I3DAPI Update();
   virtual void I3DAPI SetCallback(I3D_FRAME_CALLBACK_PROC *cb, unsigned int msg_mask);
   virtual LS3D_RESULT I3DAPI SetProperty(const char *prop);
   virtual void I3DAPI SetOn(bool on);
   virtual LS3D_RESULT I3DAPI SetName(const char *name);
   virtual LS3D_RESULT I3DAPI LinkTo(I3D_frame *frm, unsigned int flags);
   virtual I3D_frame *I3DAPI GetChild(int index) const;
   virtual LS3D_RESULT I3DAPI EnumFrames(I3D_ENUMPROC *proc, unsigned int user, unsigned int flags,
      const char *mask) const;
   virtual I3D_frame *I3DAPI FindChildFrame(const char *name, unsigned int flags) const;
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
protected:
// LS3DF 0x1001a980 I3D_frame::`scalar deleting destructor'
   virtual ~I3D_frame();      //LS3D: ??_GI3D_frame@@MAEPAXI@Z
public:
                              //SetPos from 3 values, by value; the flags are read again for the change
                              // (name ours)
   void SetPosXYZ(float x, float y, float z){
      if(frm_flags & FRMF_POS_LOCKED)
         return;
      f_matrix.m[3][0] = x;
      f_matrix.m[3][1] = y;
      f_matrix.m[3][2] = z;
      frm_flags &= ~(FRMF_WMAT_VALID | FRMF_HR_BOUND_VALID_W);
      frm_flags |= FRMF_CHANGED_2;
   }
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
};

#endif   //!GHIDRA_TYPES

#endif

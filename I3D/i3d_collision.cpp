// Collision tests (LS3DF.dll, game 1.2). The file name follows LS3D's i3d_collision.obj.

#include "I3D\I3d_scene.h"

//----------------------------

// LS3DF 0x10014dd0
void I3D_bbox::Absorb(const S_vector &v){
   if(min.x > v.x)
      min.x = v.x;
   if(max.x < v.x)
      max.x = v.x;
   if(min.y > v.y)
      min.y = v.y;
   if(max.y < v.y)
      max.y = v.y;
   if(min.z > v.z)
      min.z = v.z;
   if(max.z < v.z)
      max.z = v.z;
}

//----------------------------

// LS3DF 0x100153b0
float I3D_scene::SphereToSphereD(float radius1, const S_vector &from1, const S_vector &to1, float radius2,
   const S_vector &from2, const S_vector &to2) const{

   S_vector dir1 = to1 - from1;
   S_vector dir2 = to2 - from2;
   S_vector rel_pos = from2 - from1;
   S_vector rel_dir = dir2 - dir1;
   float radius = radius1 + radius2;
                              //solve |rel_pos + rel_dir * t| = radius for t
   float a = rel_dir.Dot(rel_dir);
   float radius_2 = radius * radius;
   if(a <= radius_2)
      return 0.0f;
   float b = rel_dir.Dot(rel_pos) * 2.0f;
   float d = b * b - (rel_pos.Dot(rel_pos) - radius_2) * a * 4.0f;
   if(!(d < 0.0f)){
      d = (float)sqrt(d);
      float t = (d - b) * (.5f / a);
      float t2 = (-b - d) * (.5f / a);
      if(t > t2)
         t = t2;
      if(t <= 1.0f && t >= 0.0f)
         return t;
   }
   return -1.0f;
}

//----------------------------
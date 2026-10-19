// Sectors (LS3DF.dll, game 1.2). The file name follows LS3D's I3d_sector.obj.
// Virtual methods in LS3DF vtable order (I3D_sector 0x1009ca88, 28 entries): LS3D's order without AddRef and
// DebugDraw. Signatures from the LS3D mangled names.

#ifndef __I3D_SECTOR_H
#define __I3D_SECTOR_H

#include "I3D\I3d_frame.h"
#include "C_list.h"

#ifndef GHIDRA_TYPES
class I3D_light;
class I3D_sound;

                              //empty enums are not valid C (Ghidra parser)
enum I3D_SECTOR_SOUND_DATA_INDEX{
};
#endif

                              //sound environment of a sector (size 0x68, SetupDefaults); member names not known
struct S_sector_sound_properties{
   float unknown_00;
   float unknown_04;
   int unknown_08;
   float unknown_0c;
   float unknown_10;
   int unknown_14;
   float unknown_18;
   int unknown_1c;
   float unknown_20;
   int unknown_24;
   float unknown_28;
   int unknown_2c;
   int unknown_30;
   int unknown_34;
   int unknown_38;
   int unknown_3c;
   int unknown_40;
   float unknown_44;
   float unknown_48;
   float unknown_4c;
   S_vector unknown_50;       //GetSoundData index 20 returns its address
   S_vector unknown_5c;       //GetSoundData index 21 returns its address
#ifndef GHIDRA_TYPES
   void SetupDefaults();
#endif
};

#ifndef GHIDRA_TYPES

class I3D_sector: public I3D_frame{
   friend class I3D_light;
   friend class I3D_scene;
   friend class I3D_driver;
protected:
   int sct_change_count;      //+0x140, incremented when a light in the sector or the group bits change
                              // (name is a guess)
   C_list<I3D_light*> lights; //+0x144, I3D_scene::SetGlobalColor sets their color
   unsigned char unknown_154[0x168 - 0x154];
   S_sector_sound_properties sound_props; //+0x168
   unsigned int sct_flags;    //+0x1d0 (name is a guess; I3D_scene tests 0x200, 0x1000, 0x2000)
   unsigned int group_bits;   //+0x1d4
   unsigned char unknown_1d8[0x214 - 0x1d8];
   class I3D_scene *scene;    //+0x214, scene of a primary sector (I3D_driver::FindFrameFast)
   int unknown_218;
   int unknown_21c;
   I3D_sector *next_sector;   //+0x220, list of the scene's sectors (I3D_scene::GetSector)

public:
   virtual LS3D_RESULT I3DAPI SetName(const char *name);
private:
   virtual LS3D_RESULT I3DAPI Duplicate(I3D_frame *const src);
   virtual ~I3D_sector();     //LS3D: ??_EI3D_sector@@EAEPAXI@Z
   virtual void UpdateV();
   virtual void SaveImage();
   virtual void LoadImage();
public:
   virtual void I3DAPI AddLight(I3D_light *lp);
   virtual LS3D_RESULT I3DAPI DeleteLight(I3D_light *lp);
   virtual void I3DAPI AddSound(I3D_sound *sp);
   virtual LS3D_RESULT I3DAPI DeleteSound(I3D_sound *sp);
   virtual LS3D_RESULT I3DAPI SetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index, unsigned int data);
   virtual unsigned int I3DAPI GetSoundData(I3D_SECTOR_SOUND_DATA_INDEX index) const;
   virtual bool I3DAPI CheckPoint(const S_vector &pos);
   virtual void I3DAPI SetGroupBits(unsigned int bits);
};

#endif   //!GHIDRA_TYPES

#endif

#include "IGraph\ITexture.h"

//----------------------------

// LS3DF 0x10078670
bool ITexture::IsInit(){
   return init;
}

//----------------------------

// LS3DF 0x10078850
void ITexture::UpdateToVRAM(RECT *rc){
   d3d_texture->AddDirtyRect(rc);
}

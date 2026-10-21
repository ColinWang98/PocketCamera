#include "local_preview.h"
#include <cassert>
#include <vector>
#include <cstdio>
using namespace pocket;
int main(){
 std::vector<uint16_t> pixels(240*135,0x1234);
 const auto* lut=FilmLuts[1];
 for(unsigned n=0;n<65536;n++){
  uint16_t swapped=uint16_t(n<<8|n>>8);
  auto p=Pixel{uint8_t(((n>>11)&31)*255/31),uint8_t(((n>>5)&63)*255/63),uint8_t((n&31)*255/31)};
  auto expected=sampleFilmLut(lut,p);
  unsigned rgb=((expected.r>>3)<<11)|((expected.g>>2)<<5)|(expected.b>>3);
  assert(localPreviewPixel(lut,swapped)==uint16_t(rgb<<8|rgb>>8));
 }
 filterPreviewPixels(pixels.data(),240,135,4,18,20,10,lut);
 for(int y=0;y<135;y++)for(int x=0;x<240;x++)
  assert(pixels[y*240+x]==(x>=4&&x<24&&y>=18&&y<28?localPreviewPixel(lut,0x1234):0x1234));
 puts("PASS: all RGB565 colors, byte order, LUT mapping and bounded preview-only filtering");
}

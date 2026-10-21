#include "camera_core.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>
using namespace pocket;
int main() {
 assert(StyleCount==25);
 assert(!std::strcmp(StyleNames[14],"GB-Red"));
 assert(!std::strcmp(StyleNames[15],"GB-Green"));
 assert(!std::strcmp(StyleNames[16],"GB-Blue"));
 std::vector<uint8_t> source(320*240*3),gray(128*112*3),colored(gray.size()+2,0xA5);
 for(int y=0;y<240;++y) for(int x=0;x<320;++x)
  for(int c=0;c<3;++c) source[(y*320+x)*3+c]=uint8_t(x*255/319);
 assert(renderGameBoy(source.data(),320,240,0,gray.data()));
 for(int palette=1;palette<=3;++palette) {
  assert(renderGameBoy(source.data(),320,240,0,colored.data()+1,palette));
  assert(colored.front()==0xA5&&colored.back()==0xA5);
  bool seen[4]{}; bool chromatic=false;
  for(size_t i=0;i<gray.size();i+=3) {
   int level=gray[i]/85; seen[level]=true;
   Pixel expected=gameBoyColor(gray[i],palette);
   assert(colored[i+1]==expected.b&&colored[i+2]==expected.g&&colored[i+3]==expected.r);
   chromatic|=expected.r!=expected.g||expected.g!=expected.b;
  }
  assert(seen[0]&&seen[1]&&seen[2]&&seen[3]&&chromatic);
  for(int level=0;level<3;++level) {
   Pixel a=gameBoyColor(level*85,palette),b=gameBoyColor((level+1)*85,palette);
   assert(77*a.r+150*a.g+29*a.b<77*b.r+150*b.g+29*b.b);
  }
 }
 puts("PASS: red/green/blue four-tone palettes preserve grayscale dither geometry and BGR output bounds");
}

#include "camera_core.h"
#include <fstream>
#include <vector>
int main(int argc,char** argv) {
 if(argc!=2) return 2;
 std::vector<uint8_t> source(320*240*3),image(128*112*3);
 for(int y=0;y<240;++y) for(int x=0;x<320;++x) {
  int value=255-x*180/319-y*45/239;
  if((x-225)*(x-225)+(y-55)*(y-55)<28*28) value=245;
  if(y>170-x/3 || y>95+x/2) value=65+(x+y)%90;
  if(x>105&&x<155&&y>120&&y<210) value=25;
  for(int c=0;c<3;++c) source[(y*320+x)*3+c]=value;
 }
 for(int palette=0;palette<4;++palette) {
  if(!pocket::renderGameBoy(source.data(),320,240,0,image.data(),palette)) return 3;
  std::ofstream out(std::string(argv[1])+"/gb-palette-"+std::to_string(palette)+".ppm",std::ios::binary);
  out<<"P6\n128 112\n255\n";
  for(size_t i=0;i<image.size();i+=3) { out.put(image[i+2]);out.put(image[i+1]);out.put(image[i]); }
  if(!out.good()) return 4;
 }
}

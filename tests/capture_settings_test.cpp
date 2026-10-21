#include "capture_settings.h"
#include <cassert>
int main(){
 using namespace pocket;
 CaptureSettings s;assert(s.wb()==0&&s.previewQuality()==2&&s.photoQuality()==1&&!s.mirror()&&!s.flip());
 for(unsigned n=0;n<1024;n++){
  CaptureSettings a;bool valid=a.load(n);
  assert(valid==(n<512&&(n&7)<5&&((n>>3)&3)<3&&((n>>5)&3)<3));
 }
 for(int row=0;row<5;row++) {auto before=s.bits;s.adjust(row,1);assert(s.bits!=before);s.adjust(row,-1);assert(s.bits==before);}
 assert(jpegQuality(0)==90&&jpegQuality(1)==80&&jpegQuality(2)==65);
}

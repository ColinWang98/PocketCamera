#include "camera_core.h"
#include <cassert>
#include <vector>
#include <cstdio>
uint32_t reference(uint32_t c,const uint8_t* p,size_t n){while(n--){c^=*p++;for(int i=0;i<8;i++)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return c;}
int main(){
 std::vector<uint8_t> bytes(2*1024*1024);uint32_t rng=13;
 for(auto& b:bytes){rng=rng*1664525+1013904223;b=rng>>24;}
 for(size_t n:{size_t(0),size_t(1),size_t(1020),size_t(4913*3),bytes.size()}){
  auto expected=reference(0xffffffffu,bytes.data(),n);
  assert(pocket::crcUpdate(0xffffffffu,bytes.data(),n)==expected);
  auto state=0xffffffffu;for(size_t pos=0;pos<n;pos+=768)state=pocket::crcUpdate(state,bytes.data()+pos,std::min(size_t(768),n-pos));
  assert(state==expected);
 }
 assert(pocket::crc32(reinterpret_cast<const uint8_t*>("123456789"),9)==0xcbf43926);
 puts("PASS: CRC known vector, split chunks, LUT and 2MB image match bitwise reference");
}

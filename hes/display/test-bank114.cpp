#include "bank114.h"
#include <vector>
#include <cassert>
int main(){
 std::vector<uint32_t> p(panelW*panelH,0);
 HesRoute s={0x4c017e74,0x60000051,0x002d0406,0,1,0,0x80000060,0};
 std::vector<uint32_t> expected(panelW*80,0xff101d32);
 hesRow(expected.data(),0,'E',1,0x0a9f00e0);
 for(unsigned pass:{1,2}){
  assert(hesBankPanel(p.data(),pass,s,0x410c88010a9f00e0ULL)==8);
  unsigned start=((pass==1?340:1060)+568)*panelW;
  for(unsigned i=0;i<expected.size();++i) assert(p[start+i]==expected[i]);
  assert(hesBankPanel(p.data(),pass,s,0x410c88010a9f00e1ULL)==9);
  for(unsigned code:{1,2,3})assert(hesBankPanel(p.data(),pass,s,0x410c000000000000ULL|code)==code);
 }
 assert(!p[339*panelW] && !p[1760*panelW]);
}

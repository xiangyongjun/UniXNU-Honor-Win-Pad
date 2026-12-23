#include "audit130.h"
#include <cassert>
int main(){
    Audit130 a={},b={};
    assert(!a.diff(b));
    b.tm=1;assert(a.diff(b)==1);
    b.task=1;assert(a.diff(b)==3);
    b.ie=1;assert(a.diff(b)==7);
    b.sctlr=1;assert(a.diff(b)==15);
    b.base=1;assert(a.diff(b)==31);
    b.fsr=1;assert(a.diff(b)==63);
    b={1,0,1,0,1,0,1,0,0,1,1,0};assert(a.diff(b)==63);
}

#include "plan153.h"
#include <cassert>
using namespace hesufs;
int main(){
    for(unsigned i=0;i<10;i++){
        Registry r{};
        r.instance=1;r.usb.sid=0x40;r.ufs.sid=0x60;
        Plan153 plan,rival;
        if(i==0)r.asid3Reservation=7;
        if(i==1)r.cb3Reservation=8;
        if(i<3){
            assert(!plan.take(r,0x340,i==2?4:3));
            assert(r.asid3Reservation==(i==0?7u:0u) && r.cb3Reservation==(i==1?8u:0u));
            continue;
        }
        assert(plan.take(r,0x340,3) && plan.owns(r));
        assert(r.asid3Reservation && r.cb3Reservation==r.asid3Reservation);
        assert(!rival.take(r,0x340,3) && !rival.take(r,0x340) && !rival.drop(r));
        Registry copy=r;
        assert(!plan.drop(copy) && !plan.take(copy,0x340,3));
        if(i==3)r.asid3Reservation=9;
        if(i==4)r.cb3Reservation=0;
        if(i==5)r.instance=2;
        if(i==6)r.usbQuarantined=true;
        if(i==7)r.usb.active=true;
        if(i==8)r.usbRoot=4096;
        if(i<9){
            auto a=r.asid3Reservation,b=r.cb3Reservation;
            assert(!plan.drop(r) && a==r.asid3Reservation && b==r.cb3Reservation);
        }else{
            assert(plan.drop(r) && !r.asid3Reservation && !r.cb3Reservation);
            assert(!plan.drop(r) && rival.take(r,0x340,3) && rival.drop(r));
        }
    }
}

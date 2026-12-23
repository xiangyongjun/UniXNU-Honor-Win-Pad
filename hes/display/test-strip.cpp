#include "pattern.h"
#include "../../upstream/drivers/GopFramebuffer/NativeLegacyRequest.h"
#include <cassert>
#include <vector>
int main(){
    std::vector<uint32_t> screen(1440*2304,0), frame(stripW*stripH);
    for(unsigned n=0;n<120;n++){
        paintStrip(frame.data(),n);
        auto dst=screen.data()+stripOffset/4;
        assert(!native_legacy_copy_pixels(dst,5760*(stripH-1)+stripStride-1,5760,
                 frame.data(),frame.size()*4,stripStride,stripW,stripH));
        assert(native_legacy_copy_pixels(dst,screen.size()*4-stripOffset,5760,
                 frame.data(),frame.size()*4,stripStride,stripW,stripH));
        for(unsigned y=0;y<stripH;y++){
            assert(!(dst+y*1440)[-1] && !dst[y*1440+stripW]);
            for(unsigned x=0;x<stripW;x++)assert(dst[1440*y+x]==frame[y*stripW+x]);
        }
        assert(dst[1440*100+64]==(n%30==0?0xffffffff:0xff102039));
        assert(dst[1440*100+1204]==(n%30==15?0xffffffff:0xff102039));
    }
}

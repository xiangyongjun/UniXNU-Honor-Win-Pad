#pragma once
#include <stdint.h>

// Single bounded ASCII record for IOLog, the display and host-side ingestion.
// CRC-32 covers the prefix, ten big-endian hex words and trailing hyphen.
struct Report154 {
    char text[97]{};
    explicit Report154(const uint32_t (&words)[10],unsigned revision=154){
        const char prefix[]="HES154-";
        for(unsigned i=0;i<7;i++)text[i]=prefix[i];
        if(revision>=155 && revision<=159)text[5]=char('0'+revision%10);
        if(revision==164 || revision==165 || revision==166 || revision==167 || revision==168 || revision==169){text[4]='6';text[5]=char('0'+revision%10);}
        if(revision==170 || revision==171 || revision==172 || revision==173 || revision==174 || revision==175 || revision==176 || revision==177 || revision==178 || revision==179){text[4]='7';text[5]=char('0'+revision%10);}
        if(revision==180 || revision==181 || revision==182 || revision==183 || revision==184 || revision==185 || revision==186 || revision==187 || revision==188 || revision==189){text[4]='8';text[5]=char('0'+revision%10);}
        if(revision==190 || revision==191 || revision==192 || revision==193 || revision==194 || revision==195 || revision==196 || revision==197 || revision==198 || revision==199){text[4]='9';text[5]=char('0'+revision%10);}
        if(revision==200){text[3]='2';text[4]='0';text[5]='0';}
        if(revision==201){text[3]='2';text[4]='0';text[5]='1';}
        if(revision==0xde00){text[3]='2';text[4]='D';text[5]='E';}
        if(revision==243){text[3]='2';text[4]='4';text[5]='3';}
        if(revision==242){text[3]='2';text[4]='4';text[5]='2';}
        if(revision==241){text[3]='2';text[4]='4';text[5]='1';}
        if(revision==240){text[3]='2';text[4]='4';text[5]='0';}
        if(revision==239){text[3]='2';text[4]='3';text[5]='9';}
        if(revision==238){text[3]='2';text[4]='3';text[5]='8';}
        if(revision==237){text[3]='2';text[4]='3';text[5]='7';}
        if(revision==236){text[3]='2';text[4]='3';text[5]='6';}
        if(revision==235){text[3]='2';text[4]='3';text[5]='5';}
        if(revision==234){text[3]='2';text[4]='3';text[5]='4';}
        if(revision==233){text[3]='2';text[4]='3';text[5]='3';}
        if(revision==232){text[3]='2';text[4]='3';text[5]='2';}
        if(revision==231){text[3]='2';text[4]='3';text[5]='1';}
        if(revision==230){text[3]='2';text[4]='3';text[5]='0';}
        if(revision==229){text[3]='2';text[4]='2';text[5]='9';}
        if(revision==228){text[3]='2';text[4]='2';text[5]='8';}
        if(revision==227){text[3]='2';text[4]='2';text[5]='7';}
        if(revision==226){text[3]='2';text[4]='2';text[5]='6';}
        if(revision==225){text[3]='2';text[4]='2';text[5]='5';}
        if(revision==224){text[3]='2';text[4]='2';text[5]='4';}
        if(revision==223){text[3]='2';text[4]='2';text[5]='3';}
        if(revision==222){text[3]='2';text[4]='2';text[5]='2';}
        if(revision==221){text[3]='2';text[4]='2';text[5]='1';}
        if(revision==220){text[3]='2';text[4]='2';text[5]='0';}
        if(revision==219){text[3]='2';text[4]='1';text[5]='9';}
        if(revision==218){text[3]='2';text[4]='1';text[5]='8';}
        if(revision==217){text[3]='2';text[4]='1';text[5]='7';}
        if(revision==216){text[3]='2';text[4]='1';text[5]='6';}
        if(revision==215){text[3]='2';text[4]='1';text[5]='5';}
        if(revision==214){text[3]='2';text[4]='1';text[5]='4';}
        if(revision==213){text[3]='2';text[4]='1';text[5]='3';}
        if(revision==212){text[3]='2';text[4]='1';text[5]='2';}
        if(revision==211){text[3]='2';text[4]='1';text[5]='1';}
        if(revision==210){text[3]='2';text[4]='1';text[5]='0';}
        if(revision==209){text[3]='2';text[4]='0';text[5]='9';}
        if(revision==208){text[3]='2';text[4]='0';text[5]='8';}
        if(revision==207){text[3]='2';text[4]='0';text[5]='7';}
        if(revision==206){text[3]='2';text[4]='0';text[5]='6';}
        if(revision==205){text[3]='2';text[4]='0';text[5]='5';}
        if(revision==204){text[3]='2';text[4]='0';text[5]='4';}
        if(revision==203){text[3]='2';text[4]='0';text[5]='3';}
        if(revision==202){text[3]='2';text[4]='0';text[5]='2';}
        auto hex=[&](unsigned at,uint32_t v){
            for(unsigned i=0;i<8;i++)text[at+i]="0123456789ABCDEF"[(v>>(28-i*4))&15];
        };
        for(unsigned i=0;i<10;i++)hex(7+i*8,words[i]);
        text[87]='-';
        uint32_t crc=~0u;
        for(unsigned i=0;i<88;i++){
            crc^=uint8_t(text[i]);
            for(unsigned j=0;j<8;j++)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        hex(88,~crc);
    }
};

// Fixed QR version 5, M, alphanumeric, mask 0. Two RS(67,43) blocks.
// Matrix rows are bitsets so the encoder never allocates from the heap.
struct Qr154 {
    static constexpr unsigned side=37;
    uint64_t bits[side]{}, reserved[side]{};
    static uint8_t mul(uint8_t a,uint8_t b){
        uint8_t v=0;
        while(b){
            if(b&1)v^=a;
            a=uint8_t((a<<1)^((a&128)?0x11d:0));
            b>>=1;
        }
        return v;
    }
    static void encode(const Report154 &src,uint8_t (&stream)[134]){
        uint8_t data[86]{};
        unsigned used=0;
        auto put=[&](unsigned value,unsigned size){
            while(size--){
                data[used>>3]|=((value>>size)&1)<<(7-(used&7));
                ++used;
            }
        };
        auto symbol=[](char c)->unsigned{return c=='-'?41u:c<='9'?unsigned(c-'0'):unsigned(c-'A'+10);};
        put(2,4);put(96,9);
        for(unsigned i=0;i<96;i+=2)put(45*symbol(src.text[i])+symbol(src.text[i+1]),11);
        put(0,4);
        unsigned next=(used+7)/8;
        for(unsigned i=next;i<86;i++)data[i]=((i-next)&1)?0x11:0xec;
        uint8_t poly[25]{1}, power=1;
        for(int i=0;i<24;i++){
            for(int j=i+1;j>0;j--)poly[j]^=mul(poly[j-1],power);
            power=mul(power,2);
        }
        for(unsigned b=0;b<2;b++){
            uint8_t ecc[25]{};
            for(unsigned i=0;i<43;i++){
                uint8_t x=data[b*43+i], factor=x^ecc[0];
                stream[2*i+b]=x;
                for(unsigned j=0;j<24;j++)ecc[j]=ecc[j+1]^mul(factor,poly[j+1]);
            }
            for(unsigned i=0;i<24;i++)stream[86+2*i+b]=ecc[i];
        }
    }
    bool dark(unsigned x,unsigned y)const{return (bits[y]>>x)&1;}
    explicit Qr154(const Report154 &src){
        auto mark=[&](int x,int y,bool v){
            if(unsigned(x)>=side || unsigned(y)>=side)return;
            uint64_t bit=1ULL<<x;
            reserved[y]|=bit;
            if(v)bits[y]|=bit;else bits[y]&=~bit;
        };
        auto target=[&](int x,int y,int r){
            for(int i=-r;i<=r;i++)for(int j=-r;j<=r;j++){
                int a=i<0?-i:i,b=j<0?-j:j,d=a>b?a:b;
                mark(x+i,y+j,r==4?(d!=2 && d!=4):d!=1);
            }
        };
        for(int i=8;i<29;i++){mark(6,i,!(i&1));mark(i,6,!(i&1));}
        target(3,3,4);target(33,3,4);target(3,33,4);target(30,30,2);
        for(int i=0;i<15;i++){
            bool f=(0x5412>>i)&1;
            if(i<8)mark(8,i<6?i:i+1,f);
            else mark(i==8?7:14-i,8,f);
            if(i<8)mark(36-i,8,f);
            else mark(8,22+i,f);
        }
        mark(8,29,true);
        uint8_t stream[134];
        encode(src,stream);
        unsigned p=0;
        bool up=true;
        for(int col=36;col>0;col-=2){
            if(col==6)--col;
            for(unsigned i=0;i<side;i++)for(int j=0;j<2;j++){
                unsigned x=col-j,y=up?36-i:i;
                if((reserved[y]>>x)&1)continue;
                bool value=p<1072 && ((stream[p/8]>>(7-p%8))&1);
                if(value!=(((x+y)&1)==0))bits[y]|=1ULL<<x;
                ++p;
            }
            up=!up;
        }
    }
    // Place two non-overlapping codes in D243's center strip.
    void drawPair(volatile uint32_t *dst,bool live)const{
        constexpr unsigned scale=10,span=(side+8)*scale,top=1310;
        static_assert(span==450 && 240+span<750 && 750+span<=1200);
        unsigned left=live?750:240;
        for(unsigned y=0;y<span;y++)for(unsigned x=0;x<span;x++){
            unsigned u=x/scale-4,v=y/scale-4;
            bool on=u<side && v<side && dark(u,v);
            dst[(top+y)*1440+left+x]=on?0xff000000u:0xffffffffu;
        }
    }
    void draw(volatile uint32_t *dst,unsigned width,unsigned height)const{
        constexpr unsigned scale=13, span=(side+8)*scale, top=1250;
        if(!dst || width<span || height<top+span)return;
        for(unsigned y=0;y<span;y++)for(unsigned x=0;x<span;x++){
            unsigned u=x/scale-4,v=y/scale-4;
            bool on=u<side && v<side && dark(u,v);
            dst[(top+y)*width+(width-span)/2+x]=on?0xff000000u:0xffffffffu;
        }
    }
};

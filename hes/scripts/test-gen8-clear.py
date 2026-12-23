"""Use NativeMetal's synthetic BGRA and FP16 passes and the HES kernel parser. CPU only."""
from pathlib import Path
import tempfile,subprocess as sp,concurrent.futures as cf
import os, hes_metal
os.chdir(Path(__file__).resolve().parents[2])
staged=tempfile.TemporaryDirectory()
native=hes_metal.stage(Path(staged.name))
p=native/'cpp/pm4-a740'
s=(p/'tests/pm4_a740_test.cpp').read_text()
src=s[:s.index('void test_standalone_scanout()')]+''' }
#include <string>
#include "AdrenoPM4.h"
#include "ib_summary.inc"
#include "pm4_a740/pm4_chip_select.h"
int main(){
for(unsigned fmt:{NM_FMT_BGRA8_UNORM,NM_FMT_RGBA16_FLOAT})
for(unsigned mode:{0u,1u,2u})
for(unsigned chip:{NM_ADRENO840_CHIP_ID})for(unsigned height:{2304u,2303u})for(unsigned load:{NM_LOAD_ACTION_CLEAR,NM_LOAD_ACTION_LOAD}){
''' + s[s.index('        const uint64_t as_gen = 0x780u;',s.index('void test_dynamic_guardband')):s.index('        uint32_t gb_val = 0;',s.index('void test_dynamic_guardband'))].replace('3048u, h = 2032u','1440u, h = height').replace('w * 4u + 63u','w * (fmt==NM_FMT_RGBA16_FLOAT?8u:4u) + (mode==2?64u:0u) + 63u').replace('NM_FMT_BGRA8_UNORM','fmt').replace('rp.render_width = w;', 'rp.render_width = w - (mode==1?16:0);').replace('rp.colors[0].layout =', 'const float rgba[]={1.0f,0.5f,0.25f,0.0f}; std::memcpy(rp.colors[0].clear_value,rgba,sizeof rgba); rp.colors[0].layout =').replace('= NM_LOAD_ACTION_LOAD;', '= load;').replace('assert(nm_pm4_a740_emit_batch','cfg.chip_id=chip; assert(nm_pm4_a740_emit_batch') + '''
 HesIbSummary a{};a.size=words.size();a.status=1;a.feed(0,words.data(),a.size);
 assert(!a.status && a.seen==a.size && a.size<=1024);
 const bool eligible=chip==NM_ADRENO840_CHIP_ID && height==2304 && mode!=1 && load==NM_LOAD_ACTION_CLEAR &&
     getenv("NM_A840_FORCE_A2D_CLEAR")[0]=='0';
 assert(a.resolve==eligible && a.group==eligible && a.clean==eligible);
 assert(a.blit==(!eligible && load==NM_LOAD_ACTION_CLEAR));
 const std::string tail(a.events());
 assert(tail.ends_with("IMW")== (chip==NM_ADRENO840_CHIP_ID));
 assert(!a.wait_reg && !a.wait_ts);
 assert(bool(a.first_blit)==bool(a.blit));
 if(a.blit)assert((a.blit_flags & 0x310000u)==0x210000u);
 if(a.blit){
    assert((a.geometry&7)==7 && !a.a2d_tl && a.a2d_pitch==stride);
    assert(a.a2d_br==((h-1)<<16 | (rp.render_width-1)));
 }
 if(eligible){
    assert((a.geometry&120)==120 && !a.res_tl && a.res_pitch==stride);
    assert(a.res_br==((h-1)<<16 | (w-1)));
    if(fmt==NM_FMT_RGBA16_FLOAT)assert(a.res_fmt==0x62);
 }
 if(fmt==NM_FMT_RGBA16_FLOAT){
    if(a.blit)assert(a.blit_flags==0x210062);
    if(eligible){
       auto reg=[&](unsigned addr){
          for(size_t i=0;i<words.size();){
             uint32_t head=words[i++], n=(head>>28)==4?head&127:head&0x3fff;
             uint32_t base=(head>>8)&0x3ffff;
             assert(i+n<=words.size());
             if((head>>28)==4 && base<=addr && addr-base<n)return words[i+addr-base];
             i+=n;
          }
          std::abort();
       };
       assert(((reg(0x88d7)>>7)&255)==0x62);
       assert(reg(0x88da)==stride/64 && reg(0x88d2)==((h-1)<<16 | (w-1)));
       assert(reg(0x88df)==0x38003c00 && reg(0x88e0)==0x3400);
    }
 }
 HesIbSummary chunks{};chunks.size=a.size;chunks.status=1;
 for(unsigned k=0;k<a.size;k++)chunks.feed(k,words.data()+k,1);
 assert(!chunks.status && chunks.first_blit==a.first_blit && chunks.blit_flags==a.blit_flags);
 assert(chunks.geometry==a.geometry && chunks.a2d_br==a.a2d_br && chunks.res_br==a.res_br);
 assert(a.ccu840==2 && !a.ccu_other);
 printf("fmt=%u mode=%u chip=%x height=%u load=%u words=%u resolve=%u blit=%u tail=%s\\n",
        fmt,mode,chip,height,load,a.size,a.resolve,a.blit,a.events());
}}
'''
# Replay a real pair of draw packets as well as the clear-only cases.
start=s.index('            const uint64_t as_gen_fb = 985u')
draw=s[start:s.index('            nm::pm4::IbLimits lim_fb',start)]
draw=draw.replace('256u, H = 256u','1440u, H = 2304u').replace('W * 4u','W * 8u').replace('NM_FMT_BGRA8_UNORM','NM_FMT_RGBA16_FLOAT').replace('19B100000','19D100000').replace('19B110000','19D110000').replace('cmds.push_back(drw);','cmds.push_back(drw); cmds.push_back(drw);').replace('pso.fs_flags = (1u << 8u);','pso.fs_flags = fetch << 8u;')
draw=draw.replace('pso.vs_instrlen = 1u;', 'pso.vs_instrlen = 1u; pso.vs_branchstack=stack; pso.fs_branchstack=stack;')
draw=draw.replace('pso.color_write_mask = 0xFu;', '''
            pso.vfd_vertex_regid = stack ? 0u : 0xFCu;
            pso.vfd_instance_regid = fetch ? 4u : 0xFCu;
            pso.color_write_mask = pass_load ? 5u : 15u;
            pso.blend_enable = pass_load;
            pso.fill_mode = fill;
''')
draw=draw.replace('cmds.push_back(bind);','''cmds.push_back(bind);
            if(stack==64){
                NmDepthStencilPayload ds{};
                NmCommandRecord depth=bind;
                depth.opcode=NM_CMD_SET_DEPTH_STENCIL_STATE;
                depth.resource_count=0;
                depth.payload_offset=push_pod(ds).first;
                depth.payload_bytes=sizeof(ds);
                cmds.push_back(depth);
            }
            if(stack==63){
                NmVertexInputPayload vi{};
                vi.binding_count=1; vi.attr_count=1;
                vi.bindings[0].va=ress[1].gpu_addr.va;
                vi.bindings[0].size_bytes=256; vi.bindings[0].stride=16;
                vi.attrs[0].vertex_format=NM_VTX_FMT_FLOAT4;
                vi.attrs[0].dst_regid=8;
                NmCommandRecord vertex=bind;
                vertex.opcode=NM_CMD_SET_VERTEX_BUFFERS;
                vertex.resource_count=1;
                vertex.payload_offset=push_pod(vi).first;
                vertex.payload_bytes=sizeof(vi);
                cmds.push_back(vertex);
            }''')
src=src.replace('int main(){','''int main(){
for(unsigned chip:{NM_ADRENO840_CHIP_ID})
for(unsigned stack:{0u,63u,64u,65u,127u,128u})
for(unsigned fill:{0u,1u})for(unsigned fetch:{0u,1u})for(int pass_load:{0,1}){
''' + draw + '''
 NmPm4SegmentedResult result{};
 NmPm4EmitConfig cfg{16384,256,1024,128}; cfg.chip_id=chip;
 auto rc=nm_pm4_a740_emit_batch(batch_bytes.data(),batch_bytes.size(),as_gen_fb,&cfg,&result);
 if(stack>(chip==NM_ADRENO840_CHIP_ID?64u:63u)){
  assert(rc==NM_EMIT_ERR_INVALID_ARGUMENT);
  continue;
 }
 assert(rc==NM_EMIT_OK);
 HesIbSummary a{};a.size=result.word_count;a.status=1;a.feed(0,result.words,a.size);
 assert(!a.status && a.seen==a.size && a.draw==2);
 unsigned cuts[5]={};
 if(chip==NM_ADRENO840_CHIP_ID){
  auto scan=[](const uint32_t *words,unsigned limit,unsigned reg){
   unsigned val=~0u;
   for(unsigned i=0;i<limit;){
    unsigned h=words[i++],t=h>>28,n=t==4?h&127:h&0x3fff,b=(h>>8)&0x3ffff;
    assert(i+n<=limit);
    if(t==4 && b<=reg && reg-b<n)val=words[i+reg-b];
    if(t==7 && ((h>>16)&127)==0x5c)
     for(unsigned j=0;j+1<n;j+=2)if(words[i+j]==reg)val=words[i+j+1];
    i+=n;
   }
   return val;
  };
  auto before_draw=[&](unsigned reg){return scan(result.words,a.first_draw-1,reg);};
  assert(a.target_mask==15);
  assert(a.target_info==(before_draw(0x8822)&0x16fff) && (a.target_info&255)==0x62);
  assert(a.target_pitch==11520 && a.target_pitch==(before_draw(0x8823)<<6));
  assert(a.window_tl==0 && a.window_br==0x08ff059f);
  HesIbSummary split{};split.size=a.size;split.status=1;
  for(unsigned k=0;k<a.size;k++)split.feed(k,result.words+k,1);
  assert(split.target_mask==15 && split.target_info==a.target_info && split.target_pitch==a.target_pitch);
  assert(split.window_tl==a.window_tl && split.window_br==a.window_br);
  assert(split.clip_mask==a.clip_mask);
  unsigned idx=0;
  for(unsigned reg:{0x8240u,0x8241u,0x8270u,0x8271u}){
   const unsigned vals[]={a.screen_tl,a.screen_br,a.viewport_tl,a.viewport_br};
   const unsigned other[]={split.screen_tl,split.screen_br,split.viewport_tl,split.viewport_br};
   unsigned ref=before_draw(reg);
   assert(bool(a.clip_mask&(1u<<idx))==(ref!=~0u));
   if(ref!=~0u)assert(vals[idx]==ref && other[idx]==ref);
   ++idx;
  }
  assert(nm_pm4_select_chip(chip)==0);
  uint32_t baked[1024],count=0;
  NmRenderPipelineLinkageExtPayload link{};
  link.flags=NM_LINK_FLAG_NEED_PIXLOD|NM_LINK_FLAG_NEED_FULL_QUAD;
  assert(nm_pm4_a740_compile_pso_draw_state(&pso,nullptr,&link,nullptr,baked,1024,&count)==NM_EMIT_OK);
  const unsigned mode=fill?2u:3u;
  for(unsigned reg:{0x930eu,0x9812u,0x9306u,0x8211u})assert(before_draw(reg)==mode);
  assert(before_draw(0x820c)==0);
  assert(scan(baked,count,0x8211)==~0u);
  assert(before_draw(0x8871)!=~0u && (before_draw(0x8871)&0x100));
  assert(before_draw(0x8866)==7 && scan(baked,count,0x8866)==7);
  assert(scan(baked,count,0x881f)==3 && scan(baked,count,0xaa04)==before_draw(0xaa04));
  assert(scan(baked,count,0x9b0c)==~0u);
  assert(nm_pm4_select_chip(0)==0);
  assert(before_draw(0x9b0c)==((((stack!=0)+fetch)<<6)|(stack==63)) && before_draw(0x881f)==0 && before_draw(0xaa04)==(pass_load ? 0x283u : 0x780u));
  for(unsigned i=1;i<8;++i)assert(before_draw(0xaa04+i)==0);
 }
 if(a.resolve==1 && chip==NM_ADRENO840_CHIP_ID){
  assert(hesDrawCuts(a,result.words,cuts));
  assert(cuts[1]+1==a.first_draw && cuts[2]==cuts[1]+4 && cuts[3]==cuts[2]+4);
  // Two draws, SET_DRAW_STATE, COLOR and DEPTH cleans, WAIT_MEM_WRITES, WFI.
  // The split point must include both clean events before either invalidate.
  assert(cuts[4]==cuts[3]+10);
  const auto *post=result.words+cuts[3];
  assert(((post[0]>>16)&127)==0x43 && (post[0]&0x3fff)==3);
  assert(((post[4]>>16)&127)==0x46 && (post[5]&63)==0x21);
  assert(((post[6]>>16)&127)==0x46 && (post[7]&63)==0x20);
  assert(((post[8]>>16)&127)==0x12 && ((post[9]>>16)&127)==0x26);
  for(unsigned op:{0x32u,0x34u,0x36u,0x47u}){
   std::vector<uint32_t> stream(result.words,result.words+a.size);
   uint32_t h=0;
   assert(!AdrenoPM4Type7(op,3,&h));
   stream.insert(stream.begin()+cuts[2],{h,0x70970001u,0x703d8003u,0u});
   HesIbSummary replay{}; replay.size=stream.size(); replay.status=1;
   replay.feed(0,stream.data(),replay.size);
   unsigned actual[5]={},why=99;
   bool ok=hesDrawCuts(replay,stream.data(),actual,&why);
   if(op==0x47)assert(!ok && why==0x147);
   else assert(ok && !why && actual[2]==cuts[2] && actual[3]==cuts[3]+4 && actual[4]==cuts[4]+4);
  }
  for(unsigned total:{1024u,1025u,8192u,8193u}){
   std::vector<uint32_t> stream(result.words,result.words+a.size);
   uint32_t nop=0;
   assert(!AdrenoPM4Type7(0x10,total-a.size-1,&nop));
   stream.push_back(nop);stream.resize(total,0x70970001);
   uint32_t buf[8192]={};
   HesIbSummary replay{};replay.size=total;replay.status=1;
   unsigned calls=0;
   auto rc=hesReadDraw(replay,buf,[&](unsigned off,uint32_t *dst,unsigned take){
    assert(off==calls++*1024 && take<=1024 && off+take<=total);
    std::memcpy(dst,stream.data()+off,4*take);return 0u;
   });
   if(total>8192){assert(rc==11 && calls==0);continue;}
   unsigned actual[5]={};
   assert(!rc && calls==(total+1023)/1024 && hesDrawCuts(replay,buf,actual));
   for(int k=0;k<5;k++)assert(actual[k]==cuts[k]);
   replay={};replay.size=total;replay.status=1;
   assert(hesReadDraw(replay,buf,[](unsigned,uint32_t *,unsigned){return 81u;})==81);
  }
  auto bad=a; bad.size--;
  assert(!hesDrawCuts(bad,result.words,cuts));
  printf("split %u %u %u %u %u ",cuts[0],cuts[1],cuts[2],cuts[3],cuts[4]);
 }
 const std::string end(a.events());
 assert(end.ends_with(chip==NM_ADRENO840_CHIP_ID ? "CDMWcdIW" : "CMW"));
 assert(!a.wait_reg && !a.wait_ts);
 // Keep full thread flags. The screen summary only records the low two bits.
 for(unsigned i=0;i<a.size;){
  const unsigned h=result.words[i], n=(h>>28)==7 ? h&0x3fff : h&127;
  assert(n<a.size-i);
  if((h>>28)==7 && ((h>>16)&127)==0x17){
   assert(n==1);
   printf("thread[%u]=%08x ",i,result.words[i+1]);
  }
  i+=n+1;
 }
 printf("pair chip=%x fetch=%u load=%d words=%u tail=%s\\n",chip,fetch,pass_load,a.size,a.events());
 nm_pm4_a740_result_free(&result);
}
''')
# Have the emitter build a load pass followed by two A2D clear passes.
mixed=draw.replace('cmds.push_back(drw); cmds.push_back(drw);','cmds.push_back(drw);').replace('auto batch_bytes =', '''
            rp.colors[0].load_action = NM_LOAD_ACTION_CLEAR;
            bp.payload_offset = push_pod(rp).first;
            for(unsigned pass=2;pass<=3;++pass){
                bp.pass_id=bind.pass_id=drw.pass_id=ep.pass_id=pass;
                cmds.push_back(bp);cmds.push_back(bind);
                for(unsigned j=0;j<pass;++j)cmds.push_back(drw);
                cmds.push_back(ep);
            }
            auto batch_bytes =''')
# TfHlVC F=4 has inclusive A2D BR 0xd205b0 and pitch 5888.
mixed=mixed.replace('1440u, H = 2304u','logged?1457u:1440u, H = height').replace('W * 8u','logged?5888u:W * 8u').replace('NM_FMT_RGBA16_FLOAT','(logged?NM_FMT_BGRA8_UNORM:NM_FMT_RGBA16_FLOAT)')
mixed=mixed.replace('NM_LAYOUT_LINEAR','(logged?NM_LAYOUT_UBWC_4:NM_LAYOUT_LINEAR)').replace('static_cast<uint64_t>(stride) * H','logged?0x200000ull:static_cast<uint64_t>(stride) * H')
mixed=mixed.replace('0x000000019B000000ULL', '(view?0x19b010000ull:0x19b000000ull)').replace('auto [rp_off, rp_sz] = push_pod(rp);','''
            if(view){
              rp.colors[0].flags=NM_ATT_FLAG_HAS_EXPLICIT_UBWC |
                 (2u<<NM_ATT_FLAG_EXPLICIT_UBWC_PITCH_SHIFT) |
                 (4u<<NM_ATT_FLAG_EXPLICIT_UBWC_LAYSZ_SHIFT);
              rp.colors[0].array_pitch_bytes=0x10000;
            }
            auto [rp_off, rp_sz] = push_pod(rp);''')
src=src.replace('int main(){',r'''int main(){
for(unsigned height:{2304u,2303u,211u,272u})
for(unsigned fetch:{0u,1u})for(bool view:{false,true}){
 if(view && height>272)continue;
 const bool logged=height==211 || height==272;
 const bool resolve=height==2304 && getenv("NM_A840_FORCE_A2D_CLEAR")[0]=='0';
 const unsigned stack=0,pass_load=1,fill=0;
''' + mixed.replace('rp.render_height = H;', 'rp.render_height = logged?211u:H;') + r'''
 NmPm4SegmentedResult result{};
 NmPm4EmitConfig cfg{16384,256,1024,128}; cfg.chip_id=NM_ADRENO840_CHIP_ID;
 assert(nm_pm4_a740_emit_batch(batch_bytes.data(),batch_bytes.size(),as_gen_fb,&cfg,&result)==NM_EMIT_OK);
 HesIbSummary a{};a.size=result.word_count;a.status=1;a.feed(0,result.words,a.size);
 unsigned cuts[5]={},why=0;
 bool ok=hesDrawCuts(a,result.words,cuts,&why);
 fprintf(stderr,"mixed h=%u size=%u draw=%u blit=%u resolve=%u first=%u/%u why=%x\n",height,a.size,a.draw,a.blit,a.resolve,a.first_draw,a.first_blit,why);
 assert(a.draw==6 && a.seen==a.size && !a.status);
 if(logged){
   fprintf(stderr,"geometry flags=%x br=%x pitch=%u\n",a.blit_flags,a.a2d_br,a.a2d_pitch);
   assert((a.geometry&7)==7 && !a.a2d_tl && a.a2d_br==0xd205b0 && a.a2d_pitch==5888);
   assert(a.blit_flags==0x211330);
   // Independent single-level BGRA8 reference: Mesa fd6_layout.c and fd6_view.
   // 92 x 53 blocks -> 128 x 64 bytes, flags before pixel data.
   // 272 rows -> 128 x 80 metadata padded to 12 KiB, same clear rect.
   const unsigned flag_bytes=view?16384:(height==211?8192:12288);
   const uint64_t flags=0x19b000000ull, pixels=flags+(view?0x10000:flag_bytes);
   const unsigned pitch=128/64 | ((flag_bytes/512)<<11);
   if(fetch){
     // One FS load and one SP base relocation per render pass.
     assert(result.segment_count==1 && result.ib2_word_count==48 && result.ib2_patch_count==6);
     // Match backend-xnu-adreno validation, including PM4 parity and unit count.
     for(unsigned j=0;j<result.ib2_patch_count;j++){
       const auto &patch=result.ib2_patches[j];
       const unsigned off=patch.ib2_word_offset;
       assert(patch.segment_index==0 && patch.ib2_word_count==16 && off==16*(j/2));
       unsigned k=patch.ib1_word_offset;
       assert(k>=2 && k+1<result.word_count);
       if(j%2)assert(result.words[k-1]==0x48a9e402);
       else{
         assert(result.words[k-2]==0x70348003);
         assert((result.words[k-1]&0x003fc000)==0x00124000);
         assert((result.words[k-1]>>22)==1);
       }
       const auto *d=result.ib2_words+off;
       auto va=[&](unsigned k){return (uint64_t(d[k+1]&0x1ffff)<<32)|(d[k]&~63u);};
       assert(va(0)==pixels && va(4)==flags && (d[4]&4));
       assert(((d[5]>>17)&255)==2 && (d[8]&0x7fff)==flag_bytes/4096);

     }

   }
   unsigned regs[0x500]={}, draws=0, blits=0;
   auto addr=[&](unsigned r){return uint64_t(regs[r])|(uint64_t(regs[r+1])<<32);};
   bool after_clear=false;
   std::string sync;
   for(unsigned i=0;i<a.size;){
     unsigned h=result.words[i++], t=h>>28, n=t==4?h&127:h&0x3fff;
     unsigned op=(h>>16)&127, b=(h>>8)&0x3ffff;
     assert(n<=a.size-i);
     auto write=[&](unsigned r,unsigned v){if(r>=0x8800 && r<0x8d00)regs[r-0x8800]=v;};
     if(t==4)for(unsigned j=0;j<n;j++)write(b+j,result.words[i+j]);
     if(t==7 && op==0x5c)for(unsigned j=0;j+1<n;j+=2)write(result.words[i+j],result.words[i+j+1]);
     if(t==7 && op==0x46 && n){
       unsigned ev=result.words[i]&255;
       if(ev==33)sync+='C';
       if(ev==25)sync+='I';
     }
     if(t==7 && op==0x26)sync+='W';
     if(t==7 && (op==0x2c || op==0x38)){
       bool clear=op==0x2c;
       unsigned r=clear?0x418:0x25, f=clear?0x420:0x103;
       fprintf(stderr,"ubwc clear=%d pixel=%llx flag=%llx pitch=%x sync=%s\n",clear,(unsigned long long)addr(r),(unsigned long long)addr(f),regs[f+2],sync.c_str());
       assert(addr(r)==pixels && addr(f)==flags && regs[f+2]==pitch);
       assert(regs[clear?0x41a:0x23]==5888/64);
       if(clear || after_clear)assert(sync==(after_clear && fetch?"CIWW":"CIW"));
       after_clear=clear;
       if(clear)++blits;else ++draws;
       sync.clear();
     }
     i+=n;
   }
   assert(draws==6 && blits==2);
 }
 // Re-read the emitted stream with the same chunk limit as the VM observer.
 uint32_t copy[8192]={};
 HesIbSummary staged{}; staged.size=a.size; staged.status=1;
 unsigned calls=0,actual[5]={},reason=99;
 assert(!hesReadDraw(staged,copy,[&](unsigned off,uint32_t *out,unsigned count){
   assert(off==1024*calls && count<=1024 && off+count<=a.size);
   ++calls;
   std::memcpy(out,result.words+off,count*sizeof(*out));
   return 0u;
 }));
 assert(calls==(a.size+1023)/1024 && calls>1 && !staged.status && staged.seen==a.size);
 assert(hesDrawCuts(staged,copy,actual,&reason)==ok && reason==why);
 if(ok)assert(!std::memcmp(actual,cuts,sizeof cuts));
 if(resolve){
   assert(!ok && why==1 && !a.blit && a.resolve==2);
   nm_pm4_a740_result_free(&result);
   continue;
 }
 assert(ok && a.draw==6 && a.blit==2 && cuts[0]+1==a.first_draw && cuts[2]+1==a.first_blit);
 assert(((result.words[cuts[4]-1]>>16)&127)==0x26);
 nm_pm4_a740_result_free(&result);
}
''')
strict=os.environ.get('HES_A840_ONLY','1')=='1'
if strict:
 src=src.replace('int main(){', """int main(){
 assert(nm_pm4_selected_chip()==NM_ADRENO840_CHIP_ID);
 for(unsigned other:{0x43050a01u,0x43051401u,0x44010000u})assert(nm_pm4_select_chip(other)==-1);
 assert(nm_pm4_selected_chip()==NM_ADRENO840_CHIP_ID);
 assert(nm_pm4_select_chip(0)==0 && nm_pm4_selected_chip()==NM_ADRENO840_CHIP_ID);
 """,1)
 src=src.replace(' auto rc=nm_pm4_a740_emit_batch', """ for(unsigned other:{0x43050a01u,0x43051401u,0x44010000u}){
 cfg.chip_id=other;
 assert(nm_pm4_a740_emit_batch(batch_bytes.data(),batch_bytes.size(),as_gen_fb,&cfg,&result)==NM_EMIT_ERR_INVALID_ARGUMENT);
 }
 cfg.chip_id=0;
 auto rc=nm_pm4_a740_emit_batch""")
src=src.replace('int main(){','void test_hes_tier2();\nint main(){test_hes_tier2();')
with staged, tempfile.TemporaryDirectory() as d:
 t=Path(d);(t/'test.cpp').write_text(src)
 flags=['c++','-std=c++20','-O1','-I'+str(native/'schema/include'),'-I'+str(p/'include'),'-I'+str(p/'third_party/mesa-registers/generated'),'-Iupstream/kits/AdrenoPM4','-Ihes/gpu']
 if strict:flags.append('-DNM_HES_A840_ONLY=1')
 def compile(f):
  o=t/(f.stem+'.o');sp.run(flags+['-c',f,'-o',o],check=True);return o
 sp.run(['clang','-c','upstream/kits/AdrenoPM4/AdrenoPM4.c','-o',t/'pm4.o'],check=True)
 with cf.ThreadPoolExecutor(6) as pool:
  objs=list(pool.map(compile,[t/'test.cpp',Path('hes/tests/gen8_tier2.cpp')]+[p/f for f in (p/'sources.txt').read_text().splitlines() if f.endswith('.cpp') and not (strict and f.endswith('_g7.cpp'))]))
 sp.run(['c++',*objs,t/'pm4.o','-o',t/'test'],check=True)
 for v in ['0','1']:
  print('force A2D',v,flush=True)
  sp.run([t/'test'],env=dict(os.environ,NM_A840_FORCE_A2D_CLEAR=v),check=True)

      if (Result == 8) {
        UINT32 Total127 = 0, Match127 = 0, First127 = 0, Last127 = 0, Runs127 = 0, Prev127 = 0;
        for (UINT32 I127=0; I127<2048; ++I127) {
          UINT64 B127=0xB8000000ULL+((UINT64)I127<<16);
          UINT32 Ok127=Free127(Map,Bytes,Step,I127) &&
            Address<=MAX_UINT64-WindowSize && Q<=MAX_UINT64-1024 &&
            !(B127<Address+WindowSize && Address<B127+65536) &&
            !(B127<Q+1024 && Q<B127+65536);
          if (Ok127) {
            if (!Prev127) ++Runs127;
            if (!Total127) First127=I127;
            Last127=I127;
            ++Total127;
            if (I127==0x522) Match127|=1;
            if (I127==0x543) Match127|=2;
            if (I127==0x521) Match127|=4;
          }
          Prev127=Ok127;
        }
        Info127=0x40000000U|(Runs127<<15)|(Total127<<3)|Match127;
        Bounds127=0x40000000U|(First127<<11)|Last127;
      }

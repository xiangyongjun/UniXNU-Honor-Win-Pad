// Describe the inherited window only. No mappings, transfers or ownership change.
static bool hesInstallRange(IOService *node){
    auto *mem=IODeviceMemory::withRange(0x01d84000UL,0x1000UL);
    if(!mem)return false;
    auto *ranges=OSArray::withCapacity(1);
    bool ok=ranges && ranges->setObject(mem);
    if(ok)node->setDeviceMemory(ranges);
    if(ranges)ranges->release();
    mem->release();
    return ok;
}
static unsigned hesCheckRange(IOService *node,unsigned found){
    if(found!=1 || !node)return 0x10000|found;
    auto *mem=node->getDeviceMemoryWithIndex(0);
    if(!mem)return 2;
    if(mem->getPhysicalAddress()!=0x01d84000UL)return 3;
    if(mem->getLength()!=0x1000UL)return 4;
    auto *data=OSDynamicCast(OSData,node->getProperty("HESPassiveHCI"));
    if(!data || data->getLength()!=sizeof(hesHciReport))return 5;
    auto *bytes=static_cast<const unsigned char *>(data->getBytesNoCopy());
    if(!bytes)return 6;
    for(unsigned i=0;i<sizeof(hesHciReport);++i)
        if(bytes[i]!=reinterpret_cast<const unsigned char *>(hesHciReport)[i])return 0x20+i;
    return 1;
}

// Test only the IOService open policy. No controller ownership is implied.
static unsigned hesClientCheck(IOService *node){
    if(!node || node->isOpen())return 2;
    auto *a=new IOService;
    auto *b=new IOService;
    unsigned code=3;
    if(a && b && a->init() && b->init()){
        code=4;
        if(node->open(a)){
            bool held=node->isOpen(a);
            bool other=node->open(b);
            if(other)node->close(b);
            bool single=held && !other && node->isOpen(a) && !node->isOpen(b);
            node->close(a);
            code=!single?5:node->isOpen()?6:1;
        }
    }
    if(b)b->release();
    if(a)a->release();
    return code;
}

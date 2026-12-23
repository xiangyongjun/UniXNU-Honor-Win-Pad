// Lifetime is the current diagnostic boot. No storage provider or DMA grant.
static IOService *hesObserver;
static unsigned hesPublishObserver(){
    if(hesObserver)return 7;
    if(hesUfsSamples!=3)return 1;
    IOService *parent=IOService::getResourceService();
    if(!parent)return 2;
    IOService *node=new IOService;
    if(!node)return 3;
    unsigned error=4;
    if(node->init()){
        node->setName("HESUFSObserver");
        if(!hesInstallRange(node)){node->release();return 8;}
        if(node->setProperty("HESPassiveHCI",hesHciReport,sizeof(hesHciReport))){
            error=5;
            if(node->attach(parent)){
                if(node->start(parent)){
                    hesObserver=node;
                    node->registerService();
                    return 0;
                }
                node->detach(parent);
                error=6;
            }
        }
    }
    node->release();
    return error;
}
static unsigned hesFindObserver(){
    if(!hesObserver)return 0;
    auto *match=IOService::nameMatching("HESUFSObserver");
    if(!match)return 2;
    auto *it=IOService::getMatchingServices(match);
    match->release();
    if(!it)return 3;
    unsigned code=4;
    for(unsigned n=0;n<16;n++){
        auto *obj=it->getNextObject();
        if(!obj)break;
        if(obj==hesObserver){
            code=hesObserver->getProperty("HESPassiveHCI")?1:5;
            break;
        }
    }
    if(!it->isValid())code=6;
    it->release();
    return code;
}

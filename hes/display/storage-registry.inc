// S: class counts. K: traversal status, class registration mask, entry count.
static unsigned hesStorageServices(unsigned &info){
    const char *classes[]={"IOResources","IOStorage","IOBlockStorageDevice",
        "IOBlockStorageDriver","IOMedia","IOMediaBSDClient","IOGUIDPartitionScheme","IOHDIXController"};
    const OSSymbol *names[8]={};
    unsigned mask=0, status=0, visited=0, result=~0u;
    for(unsigned i=0;i<8;i++){
        names[i]=OSSymbol::withCString(classes[i]);
        if(!names[i]){status=1;break;}
        if(OSMetaClass::getMetaClassWithName(names[i]))mask|=128u>>i;
    }
    if(!status){
        for(unsigned attempt=0;attempt<2;attempt++){
            unsigned counts[8]={};
            visited=0;
            IORegistryIterator *it=IORegistryIterator::iterateOver(gIOServicePlane,kIORegistryIterateRecursively);
            if(!it){status=2;break;}
            status=0;
            while(auto *entry=it->getNextObject()){
                if(visited==4096){status=3;break;}
                ++visited;
                for(unsigned i=0;i<8;i++)
                    if(counts[i]<14 && entry->metaCast(names[i]))++counts[i];
            }
            bool valid=it->isValid();
            it->release();
            if(status)break;
            if(!valid){status=4;continue;}
            if(!visited){status=5;break;}
            result=0;
            for(unsigned count:counts)result=(result<<4)|count;
            break;
        }
    }
    for(auto *name:names)if(name)name->release();
    info=(status<<24)|(mask<<16)|visited;
    return result;
}

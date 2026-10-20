#include "scrape/DiscIdentity.h"
#include "scrape/MetadataIndex.h"
#include <iostream>
int main(int argc,char** argv){
 try{
  if(argc<3 || argc>4)return 2;
  const auto id=identifyDisc(argv[2],argv[1]);
  std::cout<<"serial="<<id.serial<<" region="<<id.region<<" trackBytes="<<id.trackBytes<<'\n';
  if(argc==4){const auto records=readLibretroDatabase(argv[3]);const MetadataIndex index(records,argv[1]);const auto match=index.findSerial(id.serial,argv[1],id.trackBytes,id.region);if(!match){std::cout<<"No unambiguous database match\n";return 1;}std::cout<<match->record.name<<'\n';}
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

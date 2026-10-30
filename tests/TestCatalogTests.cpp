#ifdef NDEBUG
#undef NDEBUG
#endif
#include "testsuite/TestCatalog.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <unistd.h>
using namespace emulator_tests;
int main(int argc,char** argv){
 assert(argc==2);auto catalog=loadCatalog(argv[1]);assert(catalog.entries.size()>=10);unsigned available=0;for(auto& e:catalog.entries)if(e.available())++available;assert(available==5);
 auto tmp=std::filesystem::temp_directory_path()/("retrorun-checksum-"+std::to_string(getpid()));{std::ofstream f(tmp);f<<"abc";}
 assert(sha256File(tmp)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");assert(!verified(tmp,std::string(64,'0')));
 auto link=tmp.string()+".link";std::filesystem::create_symlink(tmp,link);assert(!verified(link,sha256File(tmp)));std::filesystem::remove(link);std::filesystem::remove(tmp);
 assert(!safeName("../escape") && !safeName("..") && safeName("gb-test"));
 auto missing=parseCatalog(R"({"version":1,"entries":[{"id":"test","system":"gb","name":"Test","type":"test"}]})");assert(!missing.entries.front().available());
 for(auto text:{R"({"version":2,"entries":[]})",R"({"version":1,"entries":[{"id":"../x","system":"gb","name":"x"}]})",R"({"version":1,"entries":[{"id":"x","system":"gb","name":"x"},{"id":"x","system":"gb","name":"x"}]})"}){bool rejected=false;try{parseCatalog(text);}catch(...){rejected=true;}assert(rejected);}
 std::cout<<"Catalog, fail-closed metadata, paths and streaming SHA256 checks passed\n";
}

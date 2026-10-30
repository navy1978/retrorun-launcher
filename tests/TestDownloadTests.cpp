#ifdef NDEBUG
#undef NDEBUG
#endif
#include "testsuite/TestDownload.h"
#include <archive.h>
#include <archive_entry.h>
#include <cassert>
#include <fstream>
#include <iostream>
#include <unistd.h>
using namespace emulator_tests;
namespace fs=std::filesystem;
int main(){
 auto root=fs::temp_directory_path()/("rr-test-download-"+std::to_string(getpid()));fs::create_directories(root);struct Cleanup{fs::path p;~Cleanup(){fs::remove_all(p);}}cleanup{root};
 Entry e;e.id="fixture";e.system="gb";e.file="test.gb";e.archive="none";e.url="https://invalid.example/test";e.notice="Test fixture, public domain";e.maxBytes=1024;e.sha256=e.payloadSha256="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
 int calls=0;auto transfer=[&](const std::string&,const https_stream::Sink& sink,long,https_stream::Progress progress){++calls;sink("abc",3);if(progress && !progress(3,3))throw std::runtime_error("Download cancelled");};
 download(e,root/"cache",{},transfer);assert(verified(root/"cache/test.gb",e.sha256));assert(fs::exists(root/"cache/LICENSE.txt"));download(e,root/"cache",{},transfer);assert(calls==1);
 fs::remove(root/"cache/test.gb");bool rejected=false;try{download(e,root/"cache",{},[](const auto&,const auto& sink,long,auto){sink("bad",3);});}catch(...){rejected=true;}assert(rejected && !fs::exists(root/"cache/test.gb") && !fs::exists(root/"cache/test.gb.part"));
 rejected=false;try{download(e,root/"cache",[](auto,auto){return false;},transfer);}catch(...){rejected=true;}assert(rejected && !fs::exists(root/"cache/test.gb.part"));
 int attempts=0;download(e,root/"cache",{},[&](const auto& u,const auto& sink,long t,auto p){if(++attempts==1){sink("a",1);throw std::runtime_error("Interrupted");}transfer(u,sink,t,p);});assert(attempts==2 && verified(root/"cache/test.gb",e.sha256));
 fs::create_directory_symlink(root/"cache",root/"escape");rejected=false;try{download(e,root/"escape",{},transfer);}catch(...){rejected=true;}assert(rejected);
 auto zip=root/"fixture.zip";auto* a=archive_write_new();archive_write_set_format_zip(a);assert(archive_write_open_filename(a,zip.c_str())==ARCHIVE_OK);auto* item=archive_entry_new();archive_entry_set_pathname(item,"folder/test.gb");archive_entry_set_size(item,3);archive_entry_set_filetype(item,AE_IFREG);archive_entry_set_perm(item,0644);assert(archive_write_header(a,item)==ARCHIVE_OK);archive_write_data(a,"abc",3);archive_entry_free(item);archive_write_close(a);archive_write_free(a);
 e.archive="zip";e.member="folder/test.gb";e.sha256=sha256File(zip);std::ifstream input(zip,std::ios::binary);std::string zipped((std::istreambuf_iterator<char>(input)),{});
 download(e,root/"unpacked",{},[&](const auto&,const auto& sink,long,auto){sink(zipped.data(),zipped.size());});assert(verified(root/"unpacked/test.gb",e.payloadSha256));assert(!fs::exists(root/"unpacked/test.gb.part"));
 e.member="missing.gb";rejected=false;try{download(e,root/"missing",{},[&](const auto&,const auto& sink,long,auto){sink(zipped.data(),zipped.size());});}catch(...){rejected=true;}assert(rejected && !fs::exists(root/"missing/test.gb"));
 std::cout<<"Download: cache, checksum rejection, cancellation, retry, ZIP member, missing member and symlink checks passed\n";
}

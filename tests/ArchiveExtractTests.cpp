#include "ArchiveExtract.h"
#include <archive.h>
#include <archive_entry.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
namespace fs=std::filesystem;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F>void rejects(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("Unsafe extraction accepted");}
struct Item{std::string name,text;bool link=false;};
void create(const fs::path& path,bool seven,const std::vector<Item>& files){
 auto* w=archive_write_new();check(w,"writer");if(seven)archive_write_set_format_7zip(w);else archive_write_set_format_zip(w);check(archive_write_open_filename(w,path.c_str())==ARCHIVE_OK,"fixture open");
 for(const auto& f:files){auto* e=archive_entry_new();archive_entry_set_pathname(e,f.name.c_str());archive_entry_set_filetype(e,f.link?AE_IFLNK:AE_IFREG);archive_entry_set_perm(e,0644);archive_entry_set_size(e,f.link?0:f.text.size());if(f.link)archive_entry_set_symlink(e,"../outside");check(archive_write_header(w,e)==ARCHIVE_OK,"fixture header");if(!f.link)check(archive_write_data(w,f.text.data(),f.text.size())==static_cast<la_ssize_t>(f.text.size()),"fixture data");archive_entry_free(e);}
 check(archive_write_close(w)==ARCHIVE_OK,"fixture close");archive_write_free(w);
}
int main(){char tmp[]="/tmp/rr-extract-tests-XXXXXX";const fs::path root=mkdtemp(tmp);try{
 int parent=open(root.c_str(),O_RDONLY|O_DIRECTORY);auto extract=[&](const char* source,const char* target){int fd=open((root/source).c_str(),O_RDONLY);try{auto out=file_operations::extractArchive(fd,parent,target);close(fd);return out;}catch(...){close(fd);throw;}};
 for(bool seven:{false,true}){const auto input=seven?"sample.7z":"sample.zip";const auto target=seven?"seven":"zip";create(root/input,seven,{{"folder/hello.txt","hello"},{"data.bin",std::string(65536,'x')}});auto out=extract(input,target);check(out.entries==2 && out.bytes==65541,"extraction size/count");check(fs::file_size(root/target/"folder/hello.txt")==5 && fs::file_size(root/target/"data.bin")==65536,"missing output");rejects([&]{extract(input,target);});}
 for(auto bad:{"../escape.txt","/absolute.txt","folder/../../escape","C:/escape","..\\escape"}){create(root/"bad.zip",false,{{bad,"bad"}});rejects([&]{extract("bad.zip","unsafe");});check(!fs::exists(root/"unsafe"),"partial unsafe folder published");}
 create(root/"unicode.zip",false,{{u8"cartella/caffè.txt","ok"}});extract("unicode.zip","unicode");check(fs::file_size(root/u8"unicode/cartella/caffè.txt")==2,"Unicode filename lost");
 create(root/"links.zip",false,{{"link","",true}});rejects([&]{extract("links.zip","unsafe");});
 create(root/"duplicate.zip",false,{{"same","one"},{"same","two"}});rejects([&]{extract("duplicate.zip","unsafe");});
 create(root/"corrupt.7z",true,{{"hello","payload"}});fs::resize_file(root/"corrupt.7z",12);rejects([&]{extract("corrupt.7z","unsafe");});
 // Interrupted marked staging is reclaimed, unrelated similarly named data kept.
 fs::create_directory(root/".retrorun-extract-stale");std::ofstream(root/".retrorun-extract-stale/.retrorun-extraction-owner")<<"RetroRun extraction staging v1\n";std::ofstream(root/".retrorun-extract-stale/partial")<<"partial";
 fs::create_directory(root/".retrorun-extract-user");std::ofstream(root/".retrorun-extract-user/keep")<<"keep";extract("sample.zip","again");check(!fs::exists(root/".retrorun-extract-stale") && fs::exists(root/".retrorun-extract-user/keep"),"staging cleanup changed unrelated files");
 close(parent);fs::remove_all(root);std::cout<<"ZIP/7z streaming, bounds, links/traversal, duplicates, corruption, existing destination and interrupted cleanup passed\n";return 0;
 }catch(const std::exception& e){fs::remove_all(root);std::cerr<<e.what()<<'\n';return 1;}}

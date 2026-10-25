#include "archive/PreviewCache.h"
#include "archive/InternetArchiveClient.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
using namespace internet_archive;
namespace fs=std::filesystem;
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
template<class F>void rejects(F action){bool failed=false;try{action();}catch(const std::exception&){failed=true;}check(failed,"Unsafe/invalid input accepted");}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-archive-tests-"+std::to_string(getpid()));fs::create_directory(root);
 try{
  std::string requested;
  InternetArchiveClient client([&](const std::string& url){requested=url;return R"({"response":{"numFound":101,"docs":[{"identifier":"fixture-item","title":"Title","creator":["Alice","Bob"],"year":2020,"mediatype":"texts"}]}})";});
  const auto found=client.search("  arbitrary + quoted \"value\"  ",2);
  check(found.total==101 && found.page==2 && found.results.size()==1,"Pagination/results failed");
  check(found.results[0].creator=="Alice · Bob" && found.results[0].date=="2020","Optional metadata array/number failed");
  check(requested.find("q=%20%20arbitrary%20%2B%20quoted%20%22value%22%20%20&")!=std::string::npos,"Query was modified");
  check(requested.find("&page=2")!=std::string::npos && requested.find("&rows=25")!=std::string::npos,"Pagination URL failed");
  rejects([&]{client.search("x",401);});rejects([&]{client.search("",1);});
  for(const auto* id:{"../item","_item","item/x","item?x","https://x"})rejects([&]{InternetArchiveClient::validateIdentifier(id);});
  for(const auto* name:{"../secret","x/../../secret","/absolute","x\\y","x/./y","x//y","x/","x\n"})rejects([&]{InternetArchiveClient::getDownloadUrl("fixture-item",name);});
  check(InternetArchiveClient::getDownloadUrl("fixture-item","folder/file # ? %.txt")=="https://archive.org/download/fixture-item/folder/file%20%23%20%3F%20%25.txt","Filename encoding failed");
  InternetArchiveClient metadata([](const std::string&){return R"({"metadata":{"title":"<b>Example</b>","creator":"Alice","description":["A","B"],"licenseurl":"https://example.test/license"},"files":[{"name":"folder/a<b.txt","size":"3","format":"Text"},{"name":"unknown.dat"},{"name":"bad\u0001name"}]})";});
  auto item=metadata.getItemMetadata("fixture-item");
  check(item.summary.title=="Example" && item.files.size()==2 && item.files[0].name=="folder/a<b.txt" && item.files[0].sizeKnown && !item.files[1].sizeKnown,"Metadata parsing/name fidelity failed");
  for(const std::string text:std::vector<std::string>{"{broken}","{}","[]",R"({"response":{"numFound":18446744073709551615,"docs":[]}})","{\"response\":{\"numFound\":1,\"docs\":[]}}garbage",std::string(33,'[')+std::string(33,']')}){
   InternetArchiveClient invalid([&](const std::string&){return text;});rejects([&]{invalid.search("x");});
  }
  InternetArchiveClient badEncoding([](const std::string&){return std::string("{\"response\":{\"numFound\":0,\"docs\":[]},\"unknown\":\"")+char(255)+"\"}";});
  rejects([&]{badEncoding.search("x");});
  std::uint64_t progress=0;
  InternetArchiveClient transfer({},[](const std::string& url,const Sink& write){check(url.find("a%3Cb.txt")!=std::string::npos,"Raw filename changed");write("abc",3);});
  const auto path=transfer.download(item,item.files[0],root/"downloads",[&](std::uint64_t n,std::uint64_t){progress=n;});
  std::ifstream input(path);std::string contents;input>>contents;check(contents=="abc" && progress==3,"Streamed download failed");
  rejects([&]{transfer.download(item,item.files[0],root/"downloads");});
  item.files[0].name="short.txt";item.files[0].bytes=4;
  InternetArchiveClient shortFile({},[](const std::string&,const Sink& write){write("abc",3);});
  rejects([&]{shortFile.download(item,item.files[0],root/"downloads");});check(!fs::exists(root/"downloads/fixture-item/short.txt"),"Incomplete download published");
  InternetArchiveClient broken({},[](const std::string&,const Sink& write){write("abc",3);throw std::runtime_error("Interrupted");});
  rejects([&]{broken.download(item,item.files[0],root/"downloads");});
  fs::create_directory(root/"outside");fs::create_directory_symlink(root/"outside",root/"downloads/fixture-item/link");item.files[0].name="link/file.txt";item.files[0].bytes=3;
  rejects([&]{shortFile.download(item,item.files[0],root/"downloads");});check(fs::is_empty(root/"outside"),"Symlink escape wrote external content");
  item.files[0].name="cancelled.txt";item.files[0].bytes=3;
  const pid_t child=fork();check(child>=0,"Cannot create interrupted download fixture");
  if(!child){InternetArchiveClient killed({},[](const std::string&,const Sink& write){write("abc",3);kill(getpid(),SIGKILL);});killed.download(item,item.files[0],root/"downloads");_exit(2);}
  int status=0;waitpid(child,&status,0);check(WIFSIGNALED(status),"Interrupted fixture did not stop");
  check(!fs::exists(root/"downloads/fixture-item/cancelled.txt"),"Killed download acquired final name");
  item.files[0].name="another-folder/complete.txt";shortFile.download(item,item.files[0],root/"downloads");
  check(fs::is_empty(root/"downloads/.ia-staging"),"Later transfer did not reclaim interrupted data");
  item.files[0].name="concurrent.txt";
  InternetArchiveClient concurrent({},[&](const std::string&,const Sink& write){write("abc",3);std::ofstream(root/"downloads/fixture-item/concurrent.txt")<<"user data";});
  rejects([&]{concurrent.download(item,item.files[0],root/"downloads");});std::ifstream kept(root/"downloads/fixture-item/concurrent.txt");std::getline(kept,contents);check(contents=="user data","Concurrent file was overwritten");
  item.files[0].bytes=8ULL*1024*1024*1024+1;rejects([&]{shortFile.download(item,item.files[0],root/"downloads");});
  check(downloadDirectory("/storage/.config/retrorun-launcher/launcher.xml")=="/storage/downloads/internet-archive","OS downloads policy failed");
  check(downloadDirectory("/storage/.config/retrorun-launcher/launcher.xml","/storage/roms")=="/storage/roms/download","GAMES download policy failed");
  pugi::xml_document result;rejects([&]{handle(result.append_child("result"),{{"--operation","archive-download"},{"--identifier","fixture-item"},{"--filename","folder/a<b.txt"},{"--preferences",(root/"missing.xml").string()}},metadata);});
  fs::create_directories(root/"games/download/fixture-item");std::ofstream(root/"games/download/fixture-item/image.jpg")<<"image";
  pugi::xml_document local;
  auto request=std::map<std::string,std::string>{{"--operation","archive-local"},{"--identifier","fixture-item"},{"--filename","image.jpg"},{"--preferences",(root/"launcher.xml").string()},{"--root",(root/"games").string()}};
  handle(local.append_child("result"),request,InternetArchiveClient([](const std::string&)->std::string{throw std::runtime_error("Cache probe used network");}));check(local.child("result").attribute("found").as_bool(),"Cached image not found");
  fs::remove(root/"games/download/fixture-item/image.jpg");fs::create_symlink(root/"downloads/fixture-item/concurrent.txt",root/"games/download/fixture-item/image.jpg");local.reset();handle(local.append_child("result"),request);check(!local.child("result").attribute("found").as_bool(),"Cached symlink accepted");
  item.files[0].name="preview.jpg";item.files[0].bytes=3;
  const auto temporary=shortFile.preview(item,item.files[0]);check(temporary.parent_path()=="/tmp" && fs::file_size(temporary)==3,"Preview did not use bounded temporary storage");
  rejects([&]{broken.preview(item,item.files[0]);});check(fs::file_size(temporary)==3,"Interrupted preview replaced existing image");
  check(!fs::exists(temporary.string()+".part"),"Failed preview left partial file");internet_archive::clearPreview(getppid());
  fs::remove_all(root);std::cout<<"Archive query fidelity, JSON, pagination, metadata, encoding, safe atomic downloads and interruption passed\n";
 }catch(const std::exception& error){fs::remove_all(root);std::cerr<<error.what()<<'\n';return 1;}
}

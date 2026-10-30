#include "TestCatalog.h"
#include "../ServiceJson.h"
#include <openssl/evp.h>
#include <array>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>
#include <memory>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace emulator_tests {
bool safeName(const std::string& s){return !s.empty() && s.size()<=120 && s!="." && s!=".." && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-")==std::string::npos;}
static bool hash(const std::string& s){return s.size()==64 && s.find_first_not_of("0123456789abcdef")==std::string::npos;}
static bool https(const std::string& s){return s.rfind("https://",0)==0 && s.size()<2048 && s.find_first_of("\r\n\t ")==std::string::npos && s.find('@')==std::string::npos;}
Catalog parseCatalog(const std::string& text){
 ServiceJson root(text);if(root.number("version")!=1)throw std::runtime_error("Unsupported test catalog version");
 Catalog out;out.version=root.get("catalog_version");out.notice=root.get("notice");std::set<std::string> ids;
 for(const auto& item:root.array("entries",256)){
  auto j=item.object("value");Entry e;
  e.id=j.get("id");e.system=j.get("system");e.name=j.get("name");e.description=j.get("description");e.type=j.get("type");e.author=j.get("author");e.version=j.get("version");e.license=j.get("license");e.licenseUrl=j.get("license_url");e.notice=j.get("license_notice");e.source=j.get("source");e.url=j.get("download");e.file=j.get("file");e.archive=j.get("archive");e.member=j.get("member");e.sha256=j.get("sha256");e.payloadSha256=j.get("payload_sha256");e.reason=j.get("unavailable_reason");e.bios=j.get("bios_requirement");e.recommendedCore=j.get("recommended_core");e.maxBytes=j.number("max_bytes");
  if(!safeName(e.id) || !safeName(e.system) || !ids.insert(e.id).second || e.name.empty())throw std::runtime_error("Invalid or duplicate test catalog identifier");
  for(const auto& a:j.array("launch_arguments",16)){auto value=a.get("value");if(value.empty() || value.size()>512 || value.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Invalid test argument");e.arguments.push_back(value);}
  for(const auto& a:j.array("architectures",16))e.architectures.push_back(a.get("value"));
  for(const auto& a:j.array("devices",16))e.devices.push_back(a.get("value"));
  std::string license=e.license;std::transform(license.begin(),license.end(),license.begin(),[](unsigned char c){return char(std::tolower(c));});
  if(e.reason.empty() && (license.find_first_not_of(" \t\r\n")==std::string::npos || license=="unknown" || license=="unlicensed" || license=="none" || !https(e.licenseUrl) || e.notice.empty() || !https(e.source) || !https(e.url) || !hash(e.sha256) || !hash(e.payloadSha256)))e.reason="Verified download and license metadata unavailable";
  if(e.reason.empty() && (!safeName(e.file) || !e.maxBytes || e.maxBytes>256ULL*1024*1024 || (e.archive!="none" && e.archive!="zip")))e.reason="Unsupported test package";
  if(e.reason.empty() && e.archive=="zip"){
   std::filesystem::path p(e.member);if(e.member.empty() || p.is_absolute() || e.member.find('\\')!=std::string::npos)e.reason="Invalid archive member";
   for(const auto& c:p)if(c==".." || c==".")e.reason="Invalid archive member";
  }
  const std::set<std::string> types{"test","homebrew","shareware","freeware","open_source"};if(!types.count(e.type))e.reason="Unknown content type";
  // Catalog arguments cannot override the normal runtime's configuration, core,
  // save namespace or ROM. Reserve the schema until the core service supports
  // explicitly typed per-test options; never concatenate a command string.
  if(!e.arguments.empty())e.reason="This build does not support per-test launch arguments";
  out.entries.push_back(std::move(e));
 }return out;
}
Catalog loadCatalog(const std::filesystem::path& path){std::ifstream f(path,std::ios::binary);if(!f)throw std::runtime_error("Test catalog unavailable");std::string s;std::array<char,4096>b{};while(f){f.read(b.data(),b.size());s.append(b.data(),f.gcount());if(s.size()>1024*1024)throw std::runtime_error("Test catalog too large");}return parseCatalog(s);}
std::string sha256File(const std::filesystem::path& path){
 int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW);if(fd<0)throw std::runtime_error("Test file unavailable");struct Close{int fd;~Close(){close(fd);}}closeFd{fd};struct stat st{};if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size>256LL*1024*1024)throw std::runtime_error("Invalid test file");
 std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);if(!ctx || EVP_DigestInit_ex(ctx.get(),EVP_sha256(),nullptr)!=1)throw std::runtime_error("Checksum unavailable");std::array<unsigned char,32768>b{};
 for(;;){auto n=read(fd,b.data(),b.size());if(n<0){if(errno==EINTR)continue;throw std::runtime_error("Cannot read test file");}if(!n)break;if(EVP_DigestUpdate(ctx.get(),b.data(),n)!=1)throw std::runtime_error("Checksum failed");}
 unsigned char digest[32];unsigned size=0;if(EVP_DigestFinal_ex(ctx.get(),digest,&size)!=1 || size!=32)throw std::runtime_error("Checksum failed");std::string result;const char* hex="0123456789abcdef";for(auto c:digest){result+=hex[c>>4];result+=hex[c&15];}return result;
}
bool verified(const std::filesystem::path& path,const std::string& expected){try{return hash(expected) && sha256File(path)==expected;}catch(...){return false;}}
}

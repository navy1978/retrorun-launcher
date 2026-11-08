// Test-only trust injection for a local HTTPS fixture. Production TLS verification
// stays unchanged; no HTTP downgrade or bypass is added to HttpsStream.
#include <curl/curl.h>
#include <dlfcn.h>
#include <cstdlib>
extern "C" CURLcode curl_easy_perform(CURL* handle){
 using Perform=CURLcode(*)(CURL*);using Set=CURLcode(*)(CURL*,CURLoption,...);
 static auto perform=reinterpret_cast<Perform>(dlsym(RTLD_NEXT,"curl_easy_perform"));
 static auto set=reinterpret_cast<Set>(dlsym(RTLD_NEXT,"curl_easy_setopt"));
 if(const auto* certificate=std::getenv("RETRORUN_TEST_TLS_CA"))set(handle,CURLOPT_CAINFO,certificate);
 return perform(handle);
}
#include <sys/statvfs.h>
extern "C" int fstatvfs(int descriptor,struct statvfs* info) noexcept {
 using Stat=int(*)(int,struct statvfs*);static auto real=reinterpret_cast<Stat>(dlsym(RTLD_NEXT,"fstatvfs"));
 const int result=real(descriptor,info);if(!result && std::getenv("RETRORUN_TEST_NO_SPACE"))info->f_bavail=0;if(!result && std::getenv("RETRORUN_TEST_READ_ONLY"))info->f_flag|=ST_RDONLY;return result;
}

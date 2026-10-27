#include "NetworkDiagnostics.h"
#include <curl/curl.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <string>
#include <memory>

namespace network_diagnostics {
namespace {
std::string localAddress(){
    ifaddrs* interfaces=nullptr;if(getifaddrs(&interfaces)!=0)return {};
    std::unique_ptr<ifaddrs,decltype(&freeifaddrs)> cleanup(interfaces,freeifaddrs);
    for(auto* item=interfaces;item;item=item->ifa_next){
        if(!item->ifa_addr || !(item->ifa_flags&IFF_UP) || (item->ifa_flags&IFF_LOOPBACK) || item->ifa_addr->sa_family!=AF_INET)continue;
        char address[INET_ADDRSTRLEN]{};
        const auto* ipv4=reinterpret_cast<const sockaddr_in*>(item->ifa_addr);
        if(inet_ntop(AF_INET,&ipv4->sin_addr,address,sizeof(address)))return address;
    }
    return {};
}
size_t receive(char* bytes,size_t size,size_t count,void* data){
    if(count && size>128/count)return 0;const auto length=size*count;
    auto& body=*static_cast<std::string*>(data);if(length>128-body.size())return 0;
    body.append(bytes,length);return length;
}
}
std::string parsePublicAddress(const std::string& body){
    if(body.size()>128 || body.find('\0')!=std::string::npos)return {};
    const auto first=body.find_first_not_of(" \t\r\n"),last=body.find_last_not_of(" \t\r\n");
    if(first==std::string::npos)return {};const auto text=body.substr(first,last-first+1);
    unsigned char address[sizeof(in6_addr)]{};
    return inet_pton(AF_INET,text.c_str(),address)==1 || inet_pton(AF_INET6,text.c_str(),address)==1?text:std::string{};
}
void inspect(pugi::xml_node result){
    const auto local=localAddress();result.append_attribute("localIp")=local.c_str();
    result.append_attribute("publicIpStatus")="Unavailable";
    if(local.empty())return;
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)return;
    struct GlobalCleanup{~GlobalCleanup(){curl_global_cleanup();}} globalCleanup;
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> request(curl_easy_init(),curl_easy_cleanup);if(!request)return;
    // Documented universal IPv4/IPv6 plain-text endpoint; no account or token.
    // Never log the returned address or perform this query from a render loop.
    curl_easy_setopt(request.get(),CURLOPT_URL,"https://api64.ipify.org");
    curl_easy_setopt(request.get(),CURLOPT_CONNECTTIMEOUT,3L);
    curl_easy_setopt(request.get(),CURLOPT_TIMEOUT,8L);
    curl_easy_setopt(request.get(),CURLOPT_NOSIGNAL,1L);
    curl_easy_setopt(request.get(),CURLOPT_FOLLOWLOCATION,0L);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(request.get(),CURLOPT_PROTOCOLS_STR,"https");
#else
    curl_easy_setopt(request.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(request.get(),CURLOPT_USERAGENT,"RetroRunOS network diagnostics");
    std::string body;curl_easy_setopt(request.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(request.get(),CURLOPT_WRITEDATA,&body);
    const auto status=curl_easy_perform(request.get());long http=0;curl_easy_getinfo(request.get(),CURLINFO_RESPONSE_CODE,&http);
    if(status!=CURLE_OK || http!=200)return;
    body=parsePublicAddress(body);if(body.empty())return;
    result.append_attribute("publicIp")=body.c_str();result.attribute("publicIpStatus")="Verified";
}
}

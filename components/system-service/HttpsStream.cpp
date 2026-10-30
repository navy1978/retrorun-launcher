#include "HttpsStream.h"
#include <curl/curl.h>
#include <memory>
#include <stdexcept>
#include <exception>
namespace https_stream {
namespace {
struct Transfer {const Sink& sink;const Progress& progress;std::exception_ptr failure;};
std::size_t receive(char* p,std::size_t a,std::size_t b,void* raw){auto& t=*static_cast<Transfer*>(raw);if(a && b>SIZE_MAX/a)return 0;try{t.sink(p,a*b);return a*b;}catch(...){t.failure=std::current_exception();return 0;}}
int progress(void* raw,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t){auto& t=*static_cast<Transfer*>(raw);try{return t.progress && !t.progress(now>0?now:0,total>0?total:0)?1:0;}catch(...){t.failure=std::current_exception();return 1;}}
}
void get(const std::string& url,const Sink& sink,long timeout,Progress report){
 if(url.rfind("https://",0)!=0 || url.find_first_of("\r\n\t ")!=std::string::npos)throw std::runtime_error("Invalid HTTPS address");
 std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> c(curl_easy_init(),curl_easy_cleanup);if(!c)throw std::runtime_error("Network unavailable");Transfer transfer{sink,report,{}};
 curl_easy_setopt(c.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(c.get(),CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(c.get(),CURLOPT_TIMEOUT,timeout);
 curl_easy_setopt(c.get(),CURLOPT_LOW_SPEED_LIMIT,100L);curl_easy_setopt(c.get(),CURLOPT_LOW_SPEED_TIME,30L);curl_easy_setopt(c.get(),CURLOPT_NOSIGNAL,1L);
 curl_easy_setopt(c.get(),CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(c.get(),CURLOPT_MAXREDIRS,5L);curl_easy_setopt(c.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(c.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
 curl_easy_setopt(c.get(),CURLOPT_FAILONERROR,1L);curl_easy_setopt(c.get(),CURLOPT_USERAGENT,"RetroRunOS/1.0");curl_easy_setopt(c.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c.get(),CURLOPT_WRITEDATA,&transfer);
 curl_easy_setopt(c.get(),CURLOPT_NOPROGRESS,0L);curl_easy_setopt(c.get(),CURLOPT_XFERINFOFUNCTION,progress);curl_easy_setopt(c.get(),CURLOPT_XFERINFODATA,&transfer);
 auto code=curl_easy_perform(c.get());long status=0;curl_easy_getinfo(c.get(),CURLINFO_RESPONSE_CODE,&status);if(transfer.failure)std::rethrow_exception(transfer.failure);
 if(code==CURLE_ABORTED_BY_CALLBACK)throw std::runtime_error("Download cancelled");
 if(code==CURLE_OPERATION_TIMEDOUT)throw std::runtime_error("Download timed out; please retry");
 if(code==CURLE_COULDNT_RESOLVE_HOST || code==CURLE_COULDNT_CONNECT)throw std::runtime_error("Network unavailable");
 if(status==429)throw std::runtime_error("Too many requests; try again later");
 if(status==401 || status==403)throw std::runtime_error("This file is not publicly available");
 if(status==404)throw std::runtime_error("Download no longer available from its publisher");
 if(code!=CURLE_OK || status!=200)throw std::runtime_error("Download failed; please retry later");
}
}

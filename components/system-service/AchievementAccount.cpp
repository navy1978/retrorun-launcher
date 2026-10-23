#include "AchievementAccount.h"
#include "config/config_file.h"
#include <curl/curl.h>
#include "rc_api_user.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

namespace achievement_account {
namespace fs=std::filesystem;
namespace {
constexpr std::size_t limit=1024*1024;
const std::string prefix="retrorun_achievements_";
bool clean(const std::string& text,std::size_t maximum){return !text.empty() && text.size()<=maximum && std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});}
std::string read(const fs::path& file){
    int fd=open(file.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);if(fd<0)throw std::runtime_error("RetroRun configuration unavailable");
    struct stat info{};if(fstat(fd,&info) || !S_ISREG(info.st_mode) || info.st_size<0 || info.st_size>static_cast<off_t>(limit)){close(fd);throw std::runtime_error("Invalid RetroRun configuration");}
    std::string text;char buffer[4096];ssize_t size;
    while((size=::read(fd,buffer,sizeof(buffer)))>0){text.append(buffer,size);if(text.size()>limit){close(fd);throw std::runtime_error("RetroRun configuration is too large");}}
    close(fd);if(size<0)throw std::runtime_error("Cannot read RetroRun configuration");return text;
}
void replace(const fs::path& file,const std::string& old,const std::map<std::string,std::string>& changes,bool allowMissing=false){
    // Preserve unrelated settings/comments; remove every duplicate owned key.
    std::istringstream source(old);std::string line,output;
    while(std::getline(source,line)){
        std::istringstream one(line);const auto parsed=rr::config::parse(one);
        bool owned=false;for(const auto& item:parsed.values)if(changes.count(item.first))owned=true;
        if(!owned)output+=line+'\n';
    }
    for(const auto& item:changes)output+=item.first+" = "+rr::config::encodeValue(item.second)+"\n";
    if(output.size()>limit)throw std::runtime_error("RetroRun configuration is too large");
    if((allowMissing && !fs::exists(file)?std::string():read(file))!=old)throw std::runtime_error("RetroRun configuration changed; try again");
    auto temporary=(file.parent_path()/".retrorun-account-XXXXXX").string();int fd=mkstemp(temporary.data());
    if(fd<0)throw std::runtime_error("Cannot save RetroRun account");
    bool ok=true;std::size_t used=0;
    while(used<output.size()){const auto n=write(fd,output.data()+used,output.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}used+=n;}
    if(ok && fsync(fd))ok=false;if(close(fd))ok=false;
    if(ok && rename(temporary.c_str(),file.c_str()))ok=false;
    unlink(temporary.c_str());std::fill(output.begin(),output.end(),'\0');
    if(!ok)throw std::runtime_error("Cannot save RetroRun account");
}
std::size_t receive(char* bytes,std::size_t size,std::size_t count,void* data){
    auto& text=*static_cast<std::string*>(data);if(size && count>65536/size)return 0;
    const auto n=size*count;if(text.size()+n>65536)return 0;text.append(bytes,n);return n;
}
}
Login credentials(const std::string& config){
    std::istringstream input(read(config));const auto values=rr::config::parse(input).values;
    const auto user=values.find(prefix+"username"),token=values.find(prefix+"token");
    if(user==values.end() || token==values.end() || !clean(user->second,128) || !clean(token->second,512))
        throw AuthenticationRequired("Sign in to RetroAchievements first");
    return {user->second,token->second};
}
Login parseLogin(const std::string& text){
    if(text.size()>65536)throw std::runtime_error("Invalid account response");
    rc_api_login_response_t response{};
    const int result=rc_api_process_login_response(&response,text.c_str());
    struct Cleanup{rc_api_login_response_t* value;~Cleanup(){rc_api_destroy_login_response(value);}} cleanup{&response};
    if(result!=RC_OK || !response.response.succeeded || !response.username || !response.api_token)
        throw std::runtime_error("RetroAchievements sign-in failed; check account details");
    Login login{response.username,response.api_token};
    if(!clean(login.username,128) || !clean(login.token,512))throw std::runtime_error("Invalid account response");
    return login;
}
Login loginResponse(long status,const std::string& response){
    if(status==401)throw std::runtime_error("RetroAchievements sign-in failed; check account details");
    if(status==429)throw std::runtime_error("Too many sign-in attempts; try again later");
    if(status>=500)throw std::runtime_error("RetroAchievements is temporarily unavailable");
    if(status!=200)throw std::runtime_error("RetroAchievements rejected the sign-in request");
    return parseLogin(response);
}
Login authenticate(const std::string& username,const std::string& password){
    rc_api_request_t request{};rc_api_login_request_t login{};login.username=username.c_str();login.password=password.c_str();
    const int result=rc_api_init_login_request(&request,&login);
    struct RequestCleanup{rc_api_request_t* value;~RequestCleanup(){rc_api_destroy_request(value);}} requestCleanup{&request};
    if(result!=RC_OK)throw std::runtime_error("Cannot prepare account request");
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)throw std::runtime_error("Account network service unavailable");
    CURL* curl=curl_easy_init();if(!curl)throw std::runtime_error("Account network service unavailable");
    struct CurlCleanup{CURL* value;~CurlCleanup(){curl_easy_cleanup(value);curl_global_cleanup();}} curlCleanup{curl};
    std::string response;
    curl_easy_setopt(curl,CURLOPT_URL,"https://retroachievements.org/dorequest.php");
    curl_easy_setopt(curl,CURLOPT_POSTFIELDS,request.post_data);
    curl_easy_setopt(curl,CURLOPT_POSTFIELDSIZE,static_cast<long>(std::char_traits<char>::length(request.post_data)));
    curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,8L);curl_easy_setopt(curl,CURLOPT_TIMEOUT,20L);
    curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,0L);
    curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl,CURLOPT_WRITEDATA,&response);
    curl_easy_setopt(curl,CURLOPT_USERAGENT,"RetroRunOS Account Settings");
    const auto status=curl_easy_perform(curl);long code=0;curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&code);
    if(status!=CURLE_OK)throw std::runtime_error("Cannot contact RetroAchievements; check Internet and device time");
    return loginResponse(code,response);
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args,std::istream& input,Authenticate login){
    const auto operation=args.at("--operation");const auto file=fs::path(args.at("--config"));
    if(!file.is_absolute())throw std::runtime_error("An absolute RetroRun configuration is required");
    const auto original=read(file);std::istringstream config(original);const auto parsed=rr::config::parse(config);
    auto values=parsed.values;auto value=[&](const char* key){const auto it=values.find(prefix+key);return it==values.end()?std::string():it->second;};
    std::map<std::string,std::string> changes;
    if(operation=="achievements-login"){
        std::string secret;char c;while(input.get(c)){if(secret.size()>=2048)throw std::runtime_error("Invalid account request");secret+=c;}
        pugi::xml_document request;
        if(!request.load_buffer(secret.data(),secret.size()))throw std::runtime_error("Invalid account request");
        const auto account=request.child("account");std::string username=account.attribute("username").value(),password=account.attribute("password").value();
        if(!clean(username,128) || !clean(password,128))throw std::runtime_error("Username and password are required");
        Login accepted;
        try{accepted=login(username,password);}catch(...){std::fill(password.begin(),password.end(),'\0');std::fill(secret.begin(),secret.end(),'\0');throw;}
        std::fill(password.begin(),password.end(),'\0');std::fill(secret.begin(),secret.end(),'\0');
        if(!clean(accepted.username,128) || !clean(accepted.token,512))throw std::runtime_error("Invalid account response");
        changes={{prefix+"username",accepted.username},{prefix+"token",accepted.token},{prefix+"password",""},{prefix+"enabled","true"}};
    }else if(operation=="achievements-enable" || operation=="achievements-encore"){
        const auto enabled=args.at("--enabled");if(enabled!="true" && enabled!="false")throw std::runtime_error("Invalid account setting");
        if(operation=="achievements-enable" && enabled=="true" && (value("username").empty() || value("token").empty()))throw std::runtime_error("Sign in before enabling RetroAchievements");
        changes[prefix+(operation=="achievements-encore"?"encore":"enabled")]=enabled;
    }else if(operation=="achievements-logout")changes={{prefix+"username",""},{prefix+"password",""},{prefix+"token",""},{prefix+"enabled","false"}};
    else if(operation!="achievements-status")throw std::runtime_error("Unsupported account operation");
    if(!changes.empty()){replace(file,original,changes);for(const auto& item:changes)values[item.first]=item.second;}
    if(operation=="achievements-logout")unlink((file.string()+".web-api").c_str());
    bool enabled=false;rr::config::parseBoolean(value("enabled"),enabled);
    bool encore=false;rr::config::parseBoolean(value("encore"),encore);result.append_attribute("encore")=encore;
    result.append_attribute("enabled")=enabled;result.append_attribute("username")=value("username").c_str();
    result.append_attribute("configured")=!value("username").empty() && !value("token").empty();
}
}

#include "AchievementActivity.h"
#include "AchievementAccount.h"
#include "AchievementConsoles.h"
extern "C" {
#include "rc_api_common.h"
#include "rc_api_user.h"
}
#include <curl/curl.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <charconv>
#include <ctime>
#include <set>
#include <vector>
#include <fcntl.h>
#include <unistd.h>

namespace achievement_activity {
namespace fs=std::filesystem;
namespace {
constexpr std::size_t limit=2*1024*1024;
struct Json {
    rc_api_response_t response{};
    Json(){rc_buffer_init(&response.buffer);}
    ~Json(){rc_buffer_destroy(&response.buffer);}
    void parse(const std::string& text,rc_json_field_t* fields,std::size_t count){
        if(text.size()>limit)throw std::runtime_error("Achievement response limit reached");
        rc_api_server_response_t server{text.c_str(),text.size(),200};
        if(rc_json_parse_server_response(&response,&server,fields,count)!=RC_OK || !response.succeeded || (response.error_message && *response.error_message))throw std::runtime_error("Invalid RetroAchievements activity response");
    }
    std::string string(const rc_json_field_t& field){const char* value=nullptr;rc_json_get_optional_string(&value,&response,&field,field.name,"");return value?value:"";}
    unsigned number(const rc_json_field_t& field){unsigned value=0;rc_json_get_optional_unum(&value,&field,field.name,0);return value;}
};
std::string escaped(const std::string& text){
    std::string result;const char* hex="0123456789ABCDEF";
    for(unsigned char c:text){if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c=='.')result+=c;
        else{result+='%';result+=hex[c>>4];result+=hex[c&15];}}
    return result;
}
const std::string connectUrl="https://retroachievements.org/dorequest.php";
std::string connect(const achievement_account::Login& account,const std::string& method,const std::string& extra){
    return "r="+method+"&u="+escaped(account.username)+"&t="+escaped(account.token)+extra;
}
std::size_t receive(char* bytes,std::size_t size,std::size_t count,void* output){
    auto& text=*static_cast<std::string*>(output);if(size && count>limit/size)return 0;
    const auto n=size*count;if(text.size()+n>limit)return 0;text.append(bytes,n);return n;
}
unsigned number(const std::map<std::string,std::string>& args,const char* key,unsigned fallback=0){
    auto found=args.find(key);if(found==args.end())return fallback;
    unsigned result=0;const auto parsed=std::from_chars(found->second.data(),found->second.data()+found->second.size(),result);
    if(parsed.ec!=std::errc{} || parsed.ptr!=found->second.data()+found->second.size() || found->second.empty() || result>10000000)throw std::runtime_error("Invalid achievement identifier");return result;
}
void atomic(const fs::path& path,const std::string& text){
    fs::create_directories(path.parent_path());auto temp=(path.parent_path()/".ra-cache-XXXXXX").string();int fd=mkstemp(temp.data());
    if(fd<0)throw std::runtime_error("Cannot write achievement cache");
    bool ok=true;std::size_t used=0;while(used<text.size()){const auto n=write(fd,text.data()+used,text.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}used+=n;}
    if(ok && fsync(fd))ok=false;if(close(fd))ok=false;if(ok && rename(temp.c_str(),path.c_str()))ok=false;unlink(temp.c_str());
    if(!ok)throw std::runtime_error("Cannot write achievement cache");
}
bool load(pugi::xml_document& document,const fs::path& path){
    std::error_code error;const auto status=fs::symlink_status(path,error);
    return !error && fs::is_regular_file(status) && fs::file_size(path)<=limit && document.load_file(path.c_str()) && document.child("activityResults");
}
}
std::string download(const std::string& url,const std::string& body){
    if(url!=connectUrl && url.rfind("https://media.retroachievements.org/Badge/",0)!=0)throw std::runtime_error("Invalid achievement source");
    if(curl_global_init(CURL_GLOBAL_DEFAULT)!=CURLE_OK)throw std::runtime_error("Achievement network service unavailable");
    CURL* curl=curl_easy_init();if(!curl)throw std::runtime_error("Achievement network service unavailable");
    struct Cleanup{CURL* curl;~Cleanup(){curl_easy_cleanup(curl);curl_global_cleanup();}} cleanup{curl};
    std::string text;curl_easy_setopt(curl,CURLOPT_URL,url.c_str());curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,8L);curl_easy_setopt(curl,CURLOPT_TIMEOUT,10L);
    curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
    curl_easy_setopt(curl,CURLOPT_USERAGENT,"RetroRunOS/0.1.0 (Linux; RetroRun companion)");curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl,CURLOPT_WRITEDATA,&text);
    if(!body.empty()){curl_easy_setopt(curl,CURLOPT_POSTFIELDS,body.data());curl_easy_setopt(curl,CURLOPT_POSTFIELDSIZE,static_cast<long>(body.size()));}
    const auto status=curl_easy_perform(curl);long http=0;curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&http);
    if(status!=CURLE_OK)throw std::runtime_error(std::string("Cannot contact RetroAchievements: ")+curl_easy_strerror(status));
    if(url==connectUrl && (http==401 || http==403))throw achievement_account::AuthenticationRequired("RetroAchievements session expired; sign in again");
    if(http==429)throw std::runtime_error("Too many requests; try again later");
    if(http!=200)throw std::runtime_error("RetroAchievements activity unavailable");return text;
}
namespace {
// Read-only emulator protocol: never start a session, ping or award an unlock.
void progress(pugi::xml_node root,const std::string& text,const Console& console){
    Json json;rc_json_field_t fields[]={RC_JSON_NEW_FIELD("Success"),RC_JSON_NEW_FIELD("Error"),RC_JSON_NEW_FIELD("Response")};json.parse(text,fields,3);
    if(fields[2].value_start && *fields[2].value_start=='[' && !fields[2].array_size)return;
    if(!fields[2].value_start || *fields[2].value_start!='{' || fields[2].array_size>50000)throw std::runtime_error("Invalid achievement progress response");
    rc_json_iterator_t iterator{fields[2].value_start,fields[2].value_end};rc_json_field_t item{};
    rc_json_field_t entry[]={RC_JSON_NEW_FIELD("Achievements"),RC_JSON_NEW_FIELD("Unlocked"),RC_JSON_NEW_FIELD("UnlockedHardcore")};
    unsigned added=0;
    while(rc_json_get_next_object_field(&iterator,&item)){
        if(!rc_json_get_required_object(entry,3,&json.response,&item,"game"))throw std::runtime_error("Invalid game progress");
        const auto earned=json.number(entry[1]),hardcore=json.number(entry[2]);if(!earned && !hardcore)continue;
        const std::string key(item.name,item.name_len);unsigned id=0;const auto parsed=std::from_chars(key.data(),key.data()+key.size(),id);
        if(parsed.ec!=std::errc{} || parsed.ptr!=key.data()+key.size() || !id)throw std::runtime_error("Invalid achievement game ID");
        if(++added>10000)throw std::runtime_error("Achievement list limit reached");
        auto game=root.append_child("game");game.append_attribute("id")=id;game.append_attribute("system")=console.name;
        game.append_attribute("total")=json.number(entry[0]);game.append_attribute("earned")=std::max(earned,hardcore);game.append_attribute("hardcore")=hardcore;
    }
}
void titles(pugi::xml_node root,const std::string& text){
    Json json;rc_json_field_t fields[]={RC_JSON_NEW_FIELD("Success"),RC_JSON_NEW_FIELD("Error"),RC_JSON_NEW_FIELD("Response")};json.parse(text,fields,3);
    unsigned count=0;rc_json_field_t array{};
    if(!rc_json_get_required_array(&count,&array,&json.response,&fields[2],"Response") || count>100)throw std::runtime_error("Invalid game titles response");
    rc_json_iterator_t iterator{array.value_start,array.value_end};rc_json_field_t entry[]={RC_JSON_NEW_FIELD("ID"),RC_JSON_NEW_FIELD("Title")};
    while(rc_json_get_array_entry_object(entry,2,&iterator)){
        const auto id=json.number(entry[0]);for(auto game:root.children("game"))if(game.attribute("id").as_uint()==id)game.append_attribute("title")=json.string(entry[1]).c_str();
    }
}
std::set<unsigned> unlocks(const std::string& text){
    rc_api_fetch_user_unlocks_response_t response{};
    const auto status=rc_api_process_fetch_user_unlocks_response(&response,text.c_str());
    struct Cleanup{rc_api_fetch_user_unlocks_response_t* value;~Cleanup(){rc_api_destroy_fetch_user_unlocks_response(value);}} cleanup{&response};
    if(status!=RC_OK || !response.response.succeeded || response.num_achievement_ids>10000)throw std::runtime_error("Invalid achievement unlock response");
    std::set<unsigned> ids;for(unsigned i=0;i<response.num_achievement_ids;++i)ids.insert(response.achievement_ids[i]);return ids;
}
void trophies(pugi::xml_node root,const std::string& text,const std::set<unsigned>& soft,const std::set<unsigned>& hard){
    Json json;rc_json_field_t fields[]={RC_JSON_NEW_FIELD("Success"),RC_JSON_NEW_FIELD("Error"),RC_JSON_NEW_FIELD("PatchData")};json.parse(text,fields,3);
    rc_json_field_t patch[]={RC_JSON_NEW_FIELD("Title"),RC_JSON_NEW_FIELD("Achievements")};
    if(!rc_json_get_required_object(patch,2,&json.response,&fields[2],"PatchData"))throw std::runtime_error("Invalid game details response");
    unsigned count=0;rc_json_field_t array{};
    if(!rc_json_get_required_array(&count,&array,&json.response,&patch[1],"Achievements") || count>5000)throw std::runtime_error("Achievement list limit reached");
    root.append_attribute("title")=json.string(patch[0]).c_str();
    rc_json_iterator_t iterator{array.value_start,array.value_end};
    rc_json_field_t entry[]={RC_JSON_NEW_FIELD("ID"),RC_JSON_NEW_FIELD("Title"),RC_JSON_NEW_FIELD("Description"),RC_JSON_NEW_FIELD("Points"),RC_JSON_NEW_FIELD("BadgeName"),RC_JSON_NEW_FIELD("Flags")};
    while(rc_json_get_array_entry_object(entry,6,&iterator)){
        const auto id=json.number(entry[0]);if(!id || json.number(entry[5])!=3)continue;
        const bool hardcore=hard.count(id),earned=hardcore || soft.count(id);
        auto trophy=root.append_child("trophy");trophy.append_attribute("id")=id;trophy.append_attribute("title")=json.string(entry[1]).c_str();
        trophy.append_attribute("description")=json.string(entry[2]).c_str();trophy.append_attribute("points")=json.number(entry[3]);
        trophy.append_attribute("badge")=(json.string(entry[4])+(earned?"":"_lock")).c_str();
        trophy.append_attribute("unlocked")=earned;trophy.append_attribute("hardcore")=hardcore;
    }
}
void copyResult(pugi::xml_node result,pugi::xml_node root){
    for(auto child:root.children())result.append_copy(child);
    for(const char* key:{"more","next","title"})if(root.attribute(key))result.append_attribute(key)=root.attribute(key).value();
}
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args,Fetch fetch){
    const auto account=achievement_account::credentials(args.at("--config"));
    auto cache=fs::path(args.at("--cache"));if(!cache.is_absolute())throw std::runtime_error("An absolute achievement cache is required");
    std::uint64_t hash=14695981039346656037ULL;for(unsigned char c:account.username){hash^=c;hash*=1099511628211ULL;}
    cache/="connect-v1";cache/=std::to_string(hash);
    const auto operation=args.at("--operation");
    if(operation=="achievements-badge"){
        const auto found=args.find("--badge");if(found==args.end())throw std::runtime_error("Invalid badge identifier");
        const auto badge=found->second;const auto suffix=badge.size()>5 && badge.compare(badge.size()-5,5,"_lock")==0;
        const auto digits=suffix?badge.substr(0,badge.size()-5):badge;
        if(digits.empty() || digits.size()>12 || digits.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Invalid badge identifier");
        const auto path=cache/(badge+".png");std::error_code error;const auto status=fs::symlink_status(path,error);
        if(error || !fs::is_regular_file(status) || fs::file_size(path)>1024*1024){
            const auto bytes=fetch("https://media.retroachievements.org/Badge/"+badge+".png",{});
            const std::string signature("\211PNG\r\n\032\n",8);
            if(bytes.size()<24 || bytes.size()>1024*1024 || bytes.compare(0,8,signature))throw std::runtime_error("Invalid badge image");
            atomic(path,bytes);
        }
        result.append_attribute("preview")=path.c_str();return;
    }
    const bool list=operation=="achievements-games";if(!list && operation!="achievements-trophies")throw std::runtime_error("Unsupported achievement activity operation");
    const auto identifier=number(args,list?"--offset":"--game");
    if((!list && !identifier) || (list && identifier>consoles.size()))throw std::runtime_error("Invalid game identifier");
    const auto path=cache/((list?"games-":"trophies-")+std::to_string(identifier)+".xml");
    pugi::xml_document cached;const bool available=load(cached,path);const auto stamp=available?cached.child("activityResults").attribute("fetched").as_ullong():0;
    const auto now=static_cast<std::uint64_t>(std::time(nullptr));const bool refresh=args.count("--refresh");
    if(available && !refresh && now>=stamp && now-stamp<300){copyResult(result,cached.child("activityResults"));result.append_attribute("cached")=true;return;}
    pugi::xml_document document;auto root=document.append_child("activityResults");
    try{
        if(list){
            const auto end=std::min<unsigned>(identifier+4,consoles.size());
            for(auto i=identifier;i<end;++i)progress(root,fetch(connectUrl,connect(account,"allprogress","&c="+std::to_string(consoles[i].id))),consoles[i]);
            root.append_attribute("more")=end<consoles.size();root.append_attribute("next")=end;
            std::vector<unsigned> ids;for(auto game:root.children("game"))ids.push_back(game.attribute("id").as_uint());
            for(std::size_t start=0;start<ids.size();start+=50){
                std::string games;for(auto j=start;j<std::min(start+50,ids.size());++j){if(!games.empty())games+=',';games+=std::to_string(ids[j]);}
                titles(root,fetch(connectUrl,connect(account,"gameinfolist","&g="+games)));
            }
            for(auto game:root.children("game"))if(!game.attribute("title"))throw std::runtime_error("Missing achievement game title");
        }else{
            const auto game="&g="+std::to_string(identifier);
            const auto patch=fetch(connectUrl,connect(account,"patch",game));
            const auto soft=unlocks(fetch(connectUrl,connect(account,"unlocks",game+"&h=0")));
            const auto hard=unlocks(fetch(connectUrl,connect(account,"unlocks",game+"&h=1")));
            trophies(root,patch,soft,hard);
        }
        root.append_attribute("fetched")=static_cast<unsigned long long>(now);
        std::ostringstream output;document.save(output,"",pugi::format_raw);if(output.str().size()>limit)throw std::runtime_error("Achievement cache limit reached");atomic(path,output.str());
    }catch(const achievement_account::AuthenticationRequired&){throw;}catch(const std::exception&){if(!available)throw;document.reset(cached);root=document.child("activityResults");result.append_attribute("offline")=true;}
    copyResult(result,root);
}
}

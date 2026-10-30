#pragma once
#include "SafeText.h"
extern "C" {
#include "rcheevos-auth/src/rapi/rc_api_common.h"
}
#include <array>
#include <charconv>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>

// Bounded JSON adapter around the parser already shipped with the OS workers.
// No remote/control response is ever included in parser exceptions or logs.
class ServiceJson {
 std::string text_;
public:
 explicit ServiceJson(std::string text="{}"):text_(std::move(text)){
  if(text_.empty() || text_.size()>2*1024*1024 || !service_text::validUtf8(text_))bad();
  std::array<char,40> stack{};int depth=0;bool quoted=false,escape=false,done=false;
  for(unsigned char c:text_){
   if(quoted){if(escape)escape=false;else if(c=='\\')escape=true;else if(c=='"')quoted=false;else if(c<32)bad();continue;}
   if(done && c!=' ' && c!='\r' && c!='\n' && c!='\t')bad();
   if(c=='"')quoted=true;else if(c=='{' || c=='['){if(depth==40)bad();stack[depth++]=char(c);}
   else if(c=='}' || c==']'){if(!depth || stack[--depth]!=(c=='}'?'{':'['))bad();if(!depth)done=true;}
  }
  if(depth || quoted || !done)bad();
 }
 static void bad(){throw std::runtime_error("Invalid cloud service response");}
 const std::string& text()const{return text_;}
 std::string get(const std::string& key,bool decoded=true)const{
  rc_api_response_t data{};rc_buffer_init(&data.buffer);
  struct Cleanup{rc_api_response_t* p;~Cleanup(){rc_buffer_destroy(&p->buffer);}}cleanup{&data};
  rc_json_field_t fields[]={RC_JSON_NEW_FIELD("Success"),RC_JSON_NEW_FIELD("Error"),{nullptr,nullptr,key.c_str(),key.size(),0}};
  auto& field=fields[2];
  rc_api_server_response_t response{text_.c_str(),text_.size(),200};
  if(rc_json_parse_server_response(&data,&response,fields,3)!=RC_OK)bad();
  if(!field.value_start)return {};
  if(!decoded || *field.value_start!='"')return std::string(field.value_start,field.value_end-field.value_start);
  const char* value=nullptr;
  rc_json_get_optional_string(&value,&data,&field,key.c_str(),"");
  return value?value:"";
 }
 ServiceJson object(const std::string& key)const{auto value=get(key,false);return ServiceJson(value.empty() || value=="null"?"{}":std::move(value));}
 bool boolean(const std::string& key)const{return get(key,false)=="true";}
 std::uint64_t number(const std::string& key)const{
  auto value=get(key,false);std::uint64_t out=0;
  auto parsed=std::from_chars(value.data(),value.data()+value.size(),out);
  return parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size()?out:0;
 }
 std::vector<ServiceJson> array(const std::string& key,std::size_t maximum=256)const{
  auto raw=get(key,false);if(raw.empty() || raw=="null")return {};if(raw.front()!='[')bad();
  std::vector<ServiceJson> result;std::size_t start=1;int depth=0;bool quote=false,escape=false;
  for(std::size_t i=1;i<raw.size();++i){char c=raw[i];
   if(quote){if(escape)escape=false;else if(c=='\\')escape=true;else if(c=='"')quote=false;continue;}
   if(c=='"'){quote=true;continue;}if(c=='{' || c=='[')++depth;
   else if((c==',' && depth==0) || (c==']' && depth==0)){
    auto part=raw.substr(start,i-start);if(part.find_first_not_of(" \n\r\t")!=std::string::npos){
     if(result.size()>=maximum)bad();result.emplace_back("{\"value\":"+part+"}");
    }start=i+1;
   }else if(c=='}' || c==']')--depth;
  }return result;
 }
 static std::string quote(const std::string& value){
  std::string out="\"";const char* hex="0123456789abcdef";
  for(unsigned char c:value){if(c=='"' || c=='\\'){out+='\\';out+=char(c);}else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}
  return out+'"';
 }
};

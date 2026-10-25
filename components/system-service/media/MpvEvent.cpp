#include "MpvEvent.h"
#include "../SafeText.h"
extern "C" {
#include "rc_api_common.h"
}
#include <array>
#include <cmath>
#include <sstream>
#include <locale>
namespace media {
namespace {
struct Json {
 rc_api_response_t response{};rc_json_field_t fields[5]={RC_JSON_NEW_FIELD("event"),RC_JSON_NEW_FIELD("name"),RC_JSON_NEW_FIELD("data"),RC_JSON_NEW_FIELD("reason"),RC_JSON_NEW_FIELD("error")};
 Json(){rc_buffer_init(&response.buffer);}~Json(){rc_buffer_destroy(&response.buffer);}
 bool parse(const std::string& s){if(s.empty() || s.size()>16384 || !service_text::validUtf8(s))return false;std::array<char,16> stack{};int depth=0;bool quoted=false,escaped=false,done=false;for(unsigned char c:s){if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;else if(c<32)return false;continue;}if(done && c!=' ' && c!='\r' && c!='\t')return false;if(c=='"')quoted=true;else if(c=='{' || c=='['){if(depth==16)return false;stack[depth++]=c;}else if(c=='}' || c==']'){if(!depth || stack[--depth]!=(c=='}'?'{':'['))return false;if(!depth)done=true;}}if(depth || quoted || !done)return false;rc_api_server_response_t input{s.c_str(),s.size(),200};return rc_json_parse_server_response(&response,&input,fields,5)==RC_OK;}
 std::string text(int i){const char* out=nullptr;if(!fields[i].value_start || *fields[i].value_start!='"' || !rc_json_get_string(&out,&response.buffer,&fields[i],fields[i].name))return {};return out?out:"";}


};
}
std::optional<MpvEvent> MpvEvent::parse(const std::string& text){
 Json j;if(!j.parse(text))return {};MpvEvent event;event.type=j.text(0);event.name=j.text(1);event.text=j.text(2);event.reason=j.text(3);
 const auto& data=j.fields[2];
 if(data.value_start && data.value_end-data.value_start<=64 && (*data.value_start=='-' || (*data.value_start>='0' && *data.value_start<='9'))){
  // Avoid the vendored API helper's int32/fraction limits. Unsupported JSON
  // is ignored above; valid scalars are parsed without global locale changes.
  std::string raw(data.value_start,data.value_end);while(!raw.empty() && (raw.back()==' ' || raw.back()=='\t' || raw.back()=='\r'))raw.pop_back();
  std::istringstream input(raw);input.imbue(std::locale::classic());double value=0;if(input>>value && input.peek()==std::char_traits<char>::eof() && std::isfinite(value))event.number=value;
 }
 if(data.value_start && (*data.value_start=='t' || *data.value_start=='f')){int value=0;if(rc_json_get_bool(&value,&data,data.name))event.boolean=value!=0;}
 return event;
}
}

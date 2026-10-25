#include "M3UParser.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <stdexcept>
#include <unordered_map>
namespace media {
namespace {
std::string_view trim(std::string_view text){while(!text.empty() && (text.front()==' ' || text.front()=='\t' || text.front()=='\r'))text.remove_prefix(1);while(!text.empty() && (text.back()==' ' || text.back()=='\t' || text.back()=='\r'))text.remove_suffix(1);return text;}
bool valid(std::string_view text){return std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});}
std::string_view closingQuote(std::string_view text,std::size_t& bytes){
 bytes=0;if(text.empty())return {};
 if(text.front()=='"' || text.front()=='\''){bytes=1;return text.substr(0,1);}
 if(text.substr(0,3)=="\xe2\x80\x9c"){bytes=3;return "\xe2\x80\x9d";}
 if(text.substr(0,3)=="\xe2\x80\x98"){bytes=3;return "\xe2\x80\x99";}
 return {};
}
std::size_t comma(std::string_view text){
 std::string_view quote;
 for(std::size_t i=0;i<text.size();){
  if(!quote.empty()){if(text.substr(i,quote.size())==quote){i+=quote.size();quote={};}else ++i;continue;}
  std::size_t bytes=0;quote=closingQuote(text.substr(i),bytes);if(bytes){i+=bytes;continue;}
  if(text[i]==',')return i;++i;
 }return std::string_view::npos;
}
std::string group(std::string_view attributes){
 while(!attributes.empty()){
  attributes=trim(attributes);const auto end=attributes.find_first_of("= \t");if(end==std::string_view::npos)break;
  const auto key=attributes.substr(0,end);attributes.remove_prefix(end);attributes=trim(attributes);
  if(attributes.empty())break;if(attributes.front()!='=')continue;
  attributes.remove_prefix(1);attributes=trim(attributes);std::size_t opening=0;const auto quote=closingQuote(attributes,opening);std::string_view value;
  if(opening){attributes.remove_prefix(opening);const auto close=attributes.find(quote);if(close==std::string_view::npos)break;value=attributes.substr(0,close);attributes.remove_prefix(close+quote.size());}
  else{const auto close=attributes.find_first_of(" \t");value=attributes.substr(0,close);attributes.remove_prefix(close==std::string_view::npos?attributes.size():close);}
  if(key=="group-title" && value.size()<=256 && valid(value))return std::string(trim(value));
 }return {};
}
}
namespace {
Playlist parseLines(const std::function<bool(std::string_view&)>& next,std::size_t maximumEntries){
 Playlist playlist;playlist.entries.reserve(1024);playlist.groups.push_back({{}, {}});
 std::unordered_map<std::string,std::size_t> groups{{"",0}};std::string name,pendingGroup;
 bool first=true;std::string_view line;
 while(next(line)){
  if(first){first=false;if(line.substr(0,3)=="\xef\xbb\xbf")line.remove_prefix(3);}line=trim(line);
  if(line.empty())continue;
  if(line.size()>8192){++playlist.warnings;name.clear();pendingGroup.clear();continue;}
  if(line.substr(0,7)=="#EXT-X-"){playlist.hlsManifest=true;playlist.entries.clear();playlist.groups.clear();return playlist;}
  if(line.substr(0,8)=="#EXTINF:"){
   const auto split=comma(line);name.clear();pendingGroup.clear();
   if(split==std::string_view::npos){++playlist.warnings;continue;}
   const auto title=trim(line.substr(split+1));if(title.size()<=1024 && valid(title))name=std::string(title);else ++playlist.warnings;
   pendingGroup=group(line.substr(8,split-8));continue;
  }
  if(line.front()=='#')continue;
  if(!valid(line)){++playlist.warnings;name.clear();pendingGroup.clear();continue;}
  if(playlist.entries.size()>=maximumEntries)throw std::runtime_error("Playlist contains too many entries");
  const auto found=groups.try_emplace(pendingGroup,playlist.groups.size());if(found.second)playlist.groups.push_back({pendingGroup,{}});
  const auto index=playlist.entries.size(),groupIndex=found.first->second;
  playlist.entries.push_back({std::move(name),std::string(line),groupIndex,MediaType::Unknown});playlist.groups[groupIndex].entries.push_back(index);name.clear();pendingGroup.clear();
 }
 // HLS uses M3U syntax too, but its URIs are segments/variants, not channels.
 // The future source manager must pass the manifest itself to mpv.
 if(playlist.hlsManifest){playlist.entries.clear();playlist.groups.clear();}
 return playlist;
}
}
Playlist parseM3U(std::string_view text){
 if(text.size()>16*1024*1024)throw std::runtime_error("Playlist exceeds the 16 MiB parser limit");
 return parseLines([&](std::string_view& line){if(text.empty())return false;const auto end=text.find('\n');line=text.substr(0,end);text.remove_prefix(end==std::string_view::npos?text.size():end+1);return true;},100000);
}
Playlist parseM3UStream(std::istream& input,std::size_t maximumEntries){
 char buffer[8194];return parseLines([&](std::string_view& line){
  if(!input.good())return false;input.getline(buffer,sizeof(buffer));const auto count=input.gcount();
  if(input.bad())throw std::runtime_error("Cannot read playlist file");
  if(input.fail() && !input.eof()){input.clear();input.ignore(std::numeric_limits<std::streamsize>::max(),'\n');line=std::string_view(buffer,8193);return true;}
  if(!count && input.eof())return false;line=std::string_view(buffer,static_cast<std::size_t>(count)-(input.eof()?0:1));return true;
 },maximumEntries);
}
}

#include "M3UParser.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <stdexcept>
#include <unordered_map>
namespace media {
namespace {
std::string_view trim(std::string_view text){while(!text.empty() && (text.front()==' ' || text.front()=='\t' || text.front()=='\r'))text.remove_prefix(1);while(!text.empty() && (text.back()==' ' || text.back()=='\t' || text.back()=='\r'))text.remove_suffix(1);return text;}
bool equal(std::string_view a,std::string_view b){return a.size()==b.size() && std::equal(a.begin(),a.end(),b.begin(),[](unsigned char x,unsigned char y){return (x>='A' && x<='Z'?x+32:x)==(y>='A' && y<='Z'?y+32:y);});}
bool starts(std::string_view text,std::string_view prefix){return text.size()>=prefix.size() && equal(text.substr(0,prefix.size()),prefix);}
bool valid(std::string_view text){return std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});}
std::string_view closingQuote(std::string_view text,std::size_t& bytes){
 bytes=0;if(text.empty())return {};
 if(text.front()=='"' || text.front()=='\''){bytes=1;return text.substr(0,1);}
 if(text.substr(0,3)=="\xe2\x80\x9d"){bytes=3;return "\xe2\x80\x9d";}
 if(text.substr(0,3)=="\xe2\x80\x9c"){bytes=3;return "\xe2\x80\x9d";}
 if(text.substr(0,3)=="\xe2\x80\x98"){bytes=3;return "\xe2\x80\x99";}
 return {};
}
std::size_t comma(std::string_view text){
 std::string_view quote;
 for(std::size_t i=0;i<text.size();){
  if(!quote.empty()){if(text.substr(i,quote.size())==quote){i+=quote.size();quote={};}else ++i;continue;}
  // Quotes delimit attribute values only. An apostrophe in an unquoted
  // group (Kids' TV) must not swallow the title delimiter.
  std::size_t bytes=0;
  if(text[i]=='"' || text[i]=='\'' || static_cast<unsigned char>(text[i])==0xe2){
   std::size_t before=i;while(before && (text[before-1]==' ' || text[before-1]=='\t'))--before;
   if(before && text[before-1]=='=')quote=closingQuote(text.substr(i),bytes);
  }
  if(bytes){i+=bytes;continue;}
  if(text[i]==',')return i;++i;
 }return std::string_view::npos;
}
std::string attribute(std::string_view attributes,std::string_view wanted,std::size_t maximum){
 while(!attributes.empty()){
  attributes=trim(attributes);const auto end=attributes.find_first_of("= \t");if(end==std::string_view::npos)break;
  const auto key=attributes.substr(0,end);attributes.remove_prefix(end);attributes=trim(attributes);
  if(attributes.empty())break;if(attributes.front()!='=')continue;
  attributes.remove_prefix(1);attributes=trim(attributes);std::size_t opening=0;const auto quote=closingQuote(attributes,opening);std::string_view value;
  if(opening){attributes.remove_prefix(opening);const auto close=attributes.find(quote);if(close==std::string_view::npos)break;value=attributes.substr(0,close);attributes.remove_prefix(close+quote.size());}
  else{const auto close=attributes.find_first_of(" \t");value=attributes.substr(0,close);attributes.remove_prefix(close==std::string_view::npos?attributes.size():close);}
  if(equal(key,wanted) && value.size()<=maximum && valid(value))return std::string(trim(value));
 }return {};
}
}
namespace {
Playlist parseLines(const std::function<bool(std::string_view&)>& next,std::size_t maximumEntries){
 Playlist playlist;playlist.entries.reserve(1024);playlist.groups.push_back({{}, {}});
 std::unordered_map<std::string,std::size_t> groups{{"",0}};std::string name,pendingGroup,persistentGroup,tvgId,tvgName,tvgLogo;
 bool first=true;std::string_view line;
 while(next(line)){
  if(first){first=false;if(line.substr(0,3)=="\xef\xbb\xbf")line.remove_prefix(3);}line=trim(line);
  if(line.empty())continue;
  if(line.size()>65536){++playlist.warnings;name.clear();pendingGroup.clear();tvgId.clear();tvgName.clear();tvgLogo.clear();continue;}
  if(starts(line,"#EXT-X-") && !starts(line,"#EXT-X-PLAYLIST-TYPE:")){playlist.hlsManifest=true;playlist.entries.clear();playlist.groups.clear();playlist.epgUrls.clear();return playlist;}
  if(starts(line,"#EXTM3U") && (line.size()==7 || line[7]==' ' || line[7]=='\t')){
   for(const auto key:{"url-tvg","x-tvg-url","tvg-url"}){
    auto urls=attribute(line.substr(7),key,65536);std::string_view remaining=urls;
    while(!remaining.empty()){
     const auto split=remaining.find(',');const auto url=trim(remaining.substr(0,split));
     remaining.remove_prefix(split==std::string_view::npos?remaining.size():split+1);
     if(url.empty())continue;
     if(url.size()>4096 || !(starts(url,"https://") || starts(url,"http://")) || url.find_first_of(" \t")!=std::string_view::npos || !valid(url)){++playlist.warnings;continue;}
     if(std::find(playlist.epgUrls.begin(),playlist.epgUrls.end(),url)!=playlist.epgUrls.end())continue;
     std::size_t bytes=url.size();for(const auto& saved:playlist.epgUrls)bytes+=saved.size();
     if(playlist.epgUrls.size()>=64 || bytes>32768){++playlist.warnings;break;}
     playlist.epgUrls.emplace_back(url);
    }
   }continue;
  }
  if(starts(line,"#EXTGRP:")){const auto value=trim(line.substr(8));if(value.size()<=1024 && valid(value))persistentGroup=std::string(value);else ++playlist.warnings;continue;}
  if(starts(line,"#EXTINF:")){
   const auto split=comma(line);name.clear();pendingGroup.clear();tvgId.clear();tvgName.clear();tvgLogo.clear();
   if(split==std::string_view::npos){++playlist.warnings;continue;}
   const auto title=trim(line.substr(split+1));if(title.size()<=1024 && valid(title))name=std::string(title);else ++playlist.warnings;
   const auto attributes=line.substr(8,split-8);
   pendingGroup=attribute(attributes,"group-title",1024);
   tvgId=attribute(attributes,"tvg-id",1024);tvgName=attribute(attributes,"tvg-name",1024);tvgLogo=attribute(attributes,"tvg-logo",8192);
   if(name.empty())name=tvgName;
   continue;
  }
  if(line.front()=='#')continue;
  if(line.size()>8192 || !valid(line)){++playlist.warnings;name.clear();pendingGroup.clear();tvgId.clear();tvgName.clear();tvgLogo.clear();continue;}
  if(playlist.entries.size()>=maximumEntries)throw std::runtime_error("Playlist contains too many entries");
  if(pendingGroup.empty())pendingGroup=persistentGroup;
  const auto found=groups.try_emplace(pendingGroup,playlist.groups.size());if(found.second)playlist.groups.push_back({pendingGroup,{}});
  const auto index=playlist.entries.size(),groupIndex=found.first->second;
  playlist.entries.push_back({std::move(name),std::string(line),groupIndex,MediaType::Unknown,std::move(tvgId),std::move(tvgName),std::move(tvgLogo)});playlist.groups[groupIndex].entries.push_back(index);name.clear();pendingGroup.clear();tvgId.clear();tvgName.clear();tvgLogo.clear();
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
 char buffer[65538];return parseLines([&](std::string_view& line){
  if(!input.good())return false;input.getline(buffer,sizeof(buffer));const auto count=input.gcount();
  if(input.bad())throw std::runtime_error("Cannot read playlist file");
  if(input.fail() && !input.eof()){input.clear();input.ignore(std::numeric_limits<std::streamsize>::max(),'\n');line=std::string_view(buffer,65537);return true;}
  if(!count && input.eof())return false;line=std::string_view(buffer,static_cast<std::size_t>(count)-(input.eof()?0:1));return true;
 },maximumEntries);
}
}

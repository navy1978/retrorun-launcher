#include "media/M3UParser.h"
#include <iostream>
#include <stdexcept>
void check(bool value,const char* text){if(!value)throw std::runtime_error(text);}
int main(){try{
 auto list=media::parseM3U("\xef\xbb\xbf#EXTM3U\r\n#EXTINF:-1 tvg-name=\"ignored, attribute\" group-title=\"Sport\",Caffè TV\r\nhttps://user:password@example.invalid/live?token=secret\r\n#EXTINF:-1 group-title=“Movies”,Film\nhttps://example.invalid/movie.mkv\n#EXTINF:-1 group-title=Sport,Second\nhttps://example.invalid/second\n");
 check(list.entries.size()==3 && list.groups.size()==3,"M3U entries/group interning failed");
 check(list.entries[0].name=="Caffè TV" && list.groups[list.entries[0].group].name=="Sport","BOM/CRLF/Unicode/quoted commas failed");
 check(list.groups[list.entries[1].group].name=="Movies" && list.groups[list.entries[0].group].entries.size()==2,"Curly/unquoted group attributes failed");
 check(list.entries[0].url=="https://user:password@example.invalid/live?token=secret","Parser changed a sensitive URL");
 for(const auto& entry:list.entries)check(entry.type==media::MediaType::Unknown,"Parser invented Live/VOD evidence");
 const auto tolerant=media::parseM3U("#EXTM3U\n#EXTINF:broken\nhttps://example.invalid/a\n\n#comment\nhttps://example.invalid/b\n#EXTINF:-1 group-title=\"unterminated,Oops\nhttps://example.invalid/c\n");
 check(tolerant.entries.size()==3 && tolerant.warnings==2,"Malformed metadata tolerance failed");
 check(tolerant.entries[1].name.empty(),"Missing name must not expose a credential-bearing URL as its label");
 const auto hls=media::parseM3U("#EXTM3U\n#EXT-X-VERSION:3\n#EXTINF:5,\nsegment1.ts\n#EXTINF:5,\nsegment2.ts\n#EXT-X-ENDLIST\n");
 check(hls.hlsManifest && hls.entries.empty(),"HLS segments were mistaken for channels");
 std::string large="#EXTM3U\n";
 for(int i=0;i<100000;++i)large+="#EXTINF:-1 group-title=\"Group\",Entry "+std::to_string(i)+"\nhttps://example.invalid/"+std::to_string(i)+"\n";
 const auto many=media::parseM3U(large);check(many.entries.size()==100000 && many.groups.size()==2 && many.groups[1].entries.back()==99999,"Large playlist indexing failed");
 bool rejected=false;try{media::parseM3U(large+"https://example.invalid/extra\n");}catch(...){rejected=true;}check(rejected,"Entry bound ignored");
 check(media::parseM3U(std::string(9000,'x')+"\nhttps://example.invalid/valid\n").entries.size()==1,"Oversized line did not recover");
 std::cout<<"M3U Unicode/attributes/malformed input/HLS/100000 entries and opaque sensitive URLs passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "media/M3UParser.h"
#include <iostream>
#include <sstream>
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
 const auto extended=media::parseM3U("#EXTM3U\n#EXTGRP:News\n#EXTINF:-1,First\nhttps://example.invalid/1\n#EXTINF:-1 TVG-NAME=\"Fallback name\",\nhttps://example.invalid/2\n#extinf:-1 GROUP-TITLE=Kids' TV,Third\nhttps://example.invalid/3\n#EXTGRP:\n#EXTINF:-1,Fourth\nhttps://example.invalid/4\n");
 check(extended.entries.size()==4 && extended.groups[extended.entries[0].group].name=="News" && extended.entries[1].group==extended.entries[0].group,"EXTGRP persistence failed");
 check(extended.entries[1].name=="Fallback name" && extended.entries[2].name=="Third" && extended.groups[extended.entries[2].group].name=="Kids'","Case/attribute quote parsing failed");
 check(extended.entries[3].group==0,"Empty EXTGRP did not reset grouping");
 const std::string metadata="#EXTM3U\n#EXTINF:-1 tvg-logo=\""+std::string(12000,'x')+"\" group-title=\"Long metadata\",Visible\nhttps://example.invalid/long\n";
 std::istringstream metadataStream(metadata);auto streamed=media::parseM3UStream(metadataStream);
 check(streamed.entries.size()==1 && streamed.entries[0].name=="Visible" && streamed.groups[streamed.entries[0].group].name=="Long metadata","Long metadata lost title/group");
 check(media::parseM3U("#EXTM3U\n#EXT-X-PLAYLIST-TYPE:VOD\n#EXTINF:-1,Movie\nhttps://example.invalid/movie\n").entries.size()==1,"IPTV VOD marker collapsed the channel list");
 auto guides=media::parseM3U("#EXTM3U url-tvg=\"https://example.test/a.xml.gz, https://example.test/b.xml\" x-tvg-url='https://example.test/a.xml.gz' tvg-url=https://example.test/c.xml\nhttps://example.test/live\n");
 check(guides.epgUrls==std::vector<std::string>({"https://example.test/a.xml.gz","https://example.test/b.xml","https://example.test/c.xml"}),"EPG header aliases/order/dedup failed");
 check(media::parseM3U("#EXTM3U url-tvg=\"file:///etc/passwd,/tmp/private.xml,ftp://invalid,https://example.test/ok\"\n").epgUrls==std::vector<std::string>({"https://example.test/ok"}),"Unsafe declared EPG accepted");
 check(media::parseM3U("#EXTM3U url-tvg=\"https://example.test/guide\"\n#EXT-X-TARGETDURATION:10\n").epgUrls.empty(),"HLS declared EPG leaked");
 std::string manyGuides="#EXTM3U url-tvg=\"";for(int i=0;i<80;++i)manyGuides+="https://example.test/"+std::to_string(i)+",";manyGuides+="\"\n";
 check(media::parseM3U(manyGuides).epgUrls.size()==64,"EPG source bound ignored");
 std::string large="#EXTM3U\n";
 for(int i=0;i<100000;++i)large+="#EXTINF:-1 group-title=\"Group\",Entry "+std::to_string(i)+"\nhttps://example.invalid/"+std::to_string(i)+"\n";
 const auto many=media::parseM3U(large);check(many.entries.size()==100000 && many.groups.size()==2 && many.groups[1].entries.back()==99999,"Large playlist indexing failed");
 bool rejected=false;try{media::parseM3U(large+"https://example.invalid/extra\n");}catch(...){rejected=true;}check(rejected,"Entry bound ignored");
 check(media::parseM3U(std::string(9000,'x')+"\nhttps://example.invalid/valid\n").entries.size()==1,"Oversized line did not recover");
 std::cout<<"M3U Unicode/attributes/malformed input/HLS/100000 entries and opaque sensitive URLs passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

#include "media/EpgBackend.h"
#include <zlib.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <cstdlib>
using namespace media;namespace fs=std::filesystem;
void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
template<class F>void rejects(F run){bool failed=false;try{run();}catch(...){failed=true;}check(failed,"Invalid input accepted");}
int main(){const auto root=fs::temp_directory_path()/("rr-epg-test-"+std::to_string(getpid()));fs::create_directory(root);try{
 check(epgNeedsRefresh(0,0,100000),"Missing guide should refresh");
 check(!epgNeedsRefresh(99000,0,100000),"Fresh guide refreshed");
 check(epgNeedsRefresh(10000,0,100000),"Daily refresh missing");
 check(!epgNeedsRefresh(0,99999,100000),"Failure retry storm");
 check(epgNeedsRefresh(99000,0,100000,true),"Invalidated guide not refreshed");
 check(epgNeedsRefresh(200000,200000,100000),"Clock rollback prevents recovery");
 const auto utc=xmltvTime("20261025120000 +0000");check(bool(utc),"UTC timestamp failed");check(*xmltvTime("20261025130000 +0100")==*utc,"Offset conversion failed");check(*xmltvTime("202610251200")==*utc,"Minute resolution/default UTC failed");
 check(*xmltvTime("20261025023000 +0100")-*xmltvTime("20261025023000 +0200")==3600,"DST offset handling failed");
 for(const auto* bad:{"20260230010000 +0000","20261025250000 +0000","bad","20261025120000 +2500","20261025120000 Europe/Rome"})check(!xmltvTime(bad),"Invalid timestamp accepted");
 std::vector<EpgChannel> channels{{"rai1",{"Rai 1"}},{"rai2",{"Rai 2"}},{"one-hd",{"One HD"}},{"plus",{"Canal+"}}};EpgMatcher matcher(channels);MediaEntry e;e.name="Unknown";e.tvgId="rai1";check(matcher.match(e)=="rai1","Exact tvg-id failed");e.tvgId.clear();e.tvgName="  RAI  2 ";check(matcher.match(e)=="rai2","Normalized tvg-name failed");e.tvgName.clear();e.name="Rai1";check(matcher.match(e)=="rai1","Conservative fallback failed");e.name="Rai 3";check(matcher.match(e).empty(),"Different channel matched");e.name="One";check(matcher.match(e).empty(),"HD/SD incorrectly merged");e.name="Canal";check(matcher.match(e).empty(),"Plus variant incorrectly merged");
 EpgMatcher ambiguous({{"a",{"News"}},{"b",{"News"}}});e.name="News";check(ambiguous.match(e).empty(),"Ambiguous names matched");EpgMatcher duplicate({{"id",{"One"}},{"id",{"Two"}}});e.tvgId="id";check(duplicate.match(e).empty(),"Duplicate IDs matched");e.tvgId.clear();
 const auto now=*utc;std::vector<Programme> shows{{now-100,now+100,"Current","Description","News"},{now+100,now+300,"Next",{},{}},{now-500,now-400,"Old",{},{}}};auto info=nowNext(shows,now);check(info.current && info.current->title=="Current" && info.next && info.next->title=="Next" && info.progress==.5,"Now/next/progress failed");check(!nowNext(shows,now+301).current,"Ended programme remained current");
 auto playlist=parseM3U("#EXTM3U\n#EXTINF:-1 tvg-id=\"rai1\" tvg-name=\"Rai 1\" tvg-logo=\"https://example.invalid/logo.png\" group-title=\"Italy\",Rai One\nhttps://example.invalid/live\n");check(playlist.entries[0].tvgId=="rai1" && playlist.entries[0].tvgName=="Rai 1" && !playlist.entries[0].tvgLogo.empty(),"M3U EPG metadata lost");
 const std::string xml="<?xml version=\"1.0\"?><!DOCTYPE tv SYSTEM \"xmltv.dtd\"><tv><channel id=\"rai1\"><display-name>Rai 1</display-name></channel><channel id=\"unused\"><display-name>Other</display-name></channel><programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Current &amp; live</title><desc><![CDATA[Useful description]]></desc><category>News</category></programme><programme channel=\"rai1\" start=\"20261025130000 +0000\" stop=\"20261025140000 +0000\"><title>Next</title></programme><programme channel=\"unused\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Discard</title></programme><programme channel=\"rai1\" start=\"20261025110000 +0000\"><title>Missing stop</title></programme></tv>";
 const auto source=root/"guide.xml";std::ofstream(source)<<xml;auto parsed=parseXmltv(source,playlist,now);check(parsed.channels.size()==1 && parsed.programmes.at("rai1").size()==2 && parsed.programmes.at("rai1")[0].description=="Useful description","Relevant XMLTV filtering failed");
 auto gz=root/"guide.xml.gz";auto stream=gzopen(gz.c_str(),"wb");check(stream && gzwrite(stream,xml.data(),xml.size())==int(xml.size()) && gzclose(stream)==Z_OK,"Cannot create gzip fixture");auto compressed=parseXmltv(gz,playlist,now);check(compressed.programmes.at("rai1")[0].title=="Current & live","Gzip/CDATA/entity parsing failed");
 std::ofstream(source)<<"<tv><programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Without optional channel block</title></programme></tv>";check(parseXmltv(source,playlist,now).programmes.at("rai1").size()==1,"Optional XMLTV channel block was required");
 {std::ofstream output(source);output<<"<tv><channel id=\"rai1\"><display-name>Rai 1</display-name></channel>";for(int i=0;i<50000;++i)output<<"<programme channel=\"irrelevant\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Ignored</title><desc>Not retained</desc></programme>";output<<"<programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Retained</title></programme></tv>";}
 check(parseXmltv(source,playlist,now).programmes.size()==1,"Irrelevant large-guide programmes were retained");
 const auto cache=root/"cache.xml";writeEpg(cache,parsed);auto saved=readEpg(cache);check(saved.updated==now && saved.programmes.at("rai1").size()==2 && saved.bindingsPrepared && saved.bindings.at(epgEntryKey(playlist.entries[0]))=="rai1","EPG cache/binding roundtrip failed");
 const auto ambiguousSource=root/"ambiguous.xml";
 std::ofstream(ambiguousSource)<<"<tv><channel id=\"a\"><display-name>News</display-name></channel><channel id=\"b\"><display-name>News</display-name></channel><programme channel=\"a\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>A</title></programme><programme channel=\"b\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>B</title></programme></tv>";
 const auto ambiguousPlaylist=parseM3U("#EXTM3U\n#EXTINF:-1 tvg-id=\"a\",Specific\nhttps://example.invalid/a\n#EXTINF:-1,News\nhttps://example.invalid/news\n");
 const auto ambiguousData=parseXmltv(ambiguousSource,ambiguousPlaylist,now);
 check(ambiguousData.bindings.count(epgEntryKey(ambiguousPlaylist.entries[0]))==1 && ambiguousData.bindings.count(epgEntryKey(ambiguousPlaylist.entries[1]))==0,"Filtered channels introduced an ambiguous match");
 std::ofstream(source)<<"<tv><programme>";rejects([&]{parseXmltv(source,playlist,now);});check(readEpg(cache).updated==now,"Failed parse destroyed cache");std::ofstream(source)<<"<!DOCTYPE tv [<!ENTITY bomb 'forbidden'>]><tv/>";rejects([&]{parseXmltv(source,playlist,now);});
 std::ofstream(gz,std::ios::binary)<<"\x1f\x8b";rejects([&]{parseXmltv(gz,playlist,now);});
 fs::remove_all(root);std::cout<<"EPG matching/timezones/DST/current-next/progress/XMLTV/gzip/cache/error tests passed\n";return 0;
}catch(const std::exception& e){fs::remove_all(root);std::cerr<<e.what()<<'\n';return 1;}}

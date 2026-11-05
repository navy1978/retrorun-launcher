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
 std::vector<EpgChannel> channels{{"rai1",{"Rai 1"}},{"rai2",{"Rai 2"}},{"one-hd",{"One HD"}},{"plus",{"Canal+"}}};EpgMatcher matcher(channels);MediaEntry e;e.name="Unknown";e.tvgId="rai1";check(matcher.match(e)=="rai1","Exact tvg-id failed");e.tvgId.clear();e.tvgName="  RAI  2 ";check(matcher.match(e)=="rai2","Normalized tvg-name failed");e.tvgName.clear();e.name="Rai1";check(matcher.match(e)=="rai1","Conservative fallback failed");e.name="Rai 3";check(matcher.match(e).empty(),"Different channel matched");e.name="One";check(matcher.match(e)=="one-hd","Quality suffix not normalized");e.name="Canal";check(matcher.match(e).empty(),"Plus variant incorrectly merged");
 EpgMatcher ambiguous(std::vector<EpgChannel>{{"a",{"News"}},{"b",{"News"}}});e.name="News";check(ambiguous.match(e).empty(),"Ambiguous names matched");EpgMatcher duplicate(std::vector<EpgChannel>{{"id",{"One"}},{"id",{"Two"}}});e.tvgId="id";check(duplicate.match(e).empty(),"Duplicate IDs matched");e.tvgId.clear();
 EpgMatcher italian({{"rai",{"Rai 1"}},{"five",{"Canale 5"}},{"seven",{"La7"}}},"it");
 for(const auto* name:{"Rai 1","RAI1","RAI 1 HD","Rai 1 SD","Rai 1 FHD","Rai 1 1080p","IT: Rai 1 HD","IT | RAI1 FHD","[IT] Rai Uno HD"}){e={};e.name=name;check(italian.match(e)=="rai",name);}
 for(const auto* name:{"Canale5","Canale 5 HD"}){e={};e.name=name;check(italian.match(e)=="five",name);}
 e={};e.name="LA7 HD";check(italian.match(e)=="seven","La7 normalization");
 EpgMatcher numeric({{"ten",{"Rai 10"}},{"twenty",{"Rai 20"}},{"bbc",{"BBC 10"}}},"it");
 for(const auto* name:{"Rai 1","Rai 2","BBC 1"}){e={};e.name=name;check(numeric.match(e).empty(),"Numeric collision");}
 e={};e.name="Rai Uno";check(italian.resolve(e).type==MatchType::Alias,"Alias classification");
 EpgMatcher fuzzy(std::vector<EpgChannel>{{"n",{"National Geographic"}},{"s",{"Sky Sports 10"}}});e={};e.name="National Geographik";check(fuzzy.resolve(e).type==MatchType::Fuzzy,"Strong typo not matched");
 e.name="Sky Sports 1";check(fuzzy.match(e).empty(),"Fuzzy numeric collision");
 EpgMatcher close(std::vector<EpgChannel>{{"a",{"National Geographic A"}},{"b",{"National Geographic B"}}});e.name="National Geographic C";check(close.resolve(e).ambiguous && close.match(e).empty(),"Close candidates were not rejected");
 check(ChannelNameNormalizer::normalize("ITV 1 HD","it")=="itv 1","Legitimate prefix removed");
 check(ChannelNameNormalizer::normalize("Rai 1 (IT)","it")=="rai 1","Country suffix");
 check(ChannelNameNormalizer::normalize("Télévision HD")=="television","Latin accents");
 EpgMatcher qualityAmbiguous(std::vector<EpgChannel>{{"a",{"News HD"}},{"b",{"News SD"}}});e={};e.name="News";check(qualityAmbiguous.resolve(e).ambiguous,"Quality variants picked arbitrarily");
 e.tvgId="a";check(qualityAmbiguous.match(e)=="a","Exact ID must beat ambiguous quality names");
 e={};e.name="Wrong";check(italian.resolve(e,"rai").id=="rai","Manual override hook");
 std::vector<EpgChannel> many;for(int i=0;i<10000;++i)many.push_back({"id"+std::to_string(i),{"Station "+std::to_string(i)}});EpgMatcher large(many);
 for(int i=0;i<10000;++i){e={};e.name="Station "+std::to_string(i)+" HD";check(large.match(e)=="id"+std::to_string(i),"Large index mismatch");}
 const auto now=*utc;std::vector<Programme> shows{{now-100,now+100,"Current","Description","News"},{now+100,now+300,"Next",{},{}},{now-500,now-400,"Old",{},{}}};auto info=nowNext(shows,now);check(info.current && info.current->title=="Current" && info.next && info.next->title=="Next" && info.progress==.5,"Now/next/progress failed");check(!nowNext(shows,now+301).current,"Ended programme remained current");
 auto playlist=parseM3U("#EXTM3U\n#EXTINF:-1 tvg-id=\"rai1\" tvg-name=\"Rai 1\" tvg-logo=\"https://example.invalid/logo.png\" group-title=\"Italy\",Rai One\nhttps://example.invalid/live\n");check(playlist.entries[0].tvgId=="rai1" && playlist.entries[0].tvgName=="Rai 1" && !playlist.entries[0].tvgLogo.empty(),"M3U EPG metadata lost");
 const std::string xml="<?xml version=\"1.0\"?><!DOCTYPE tv SYSTEM \"xmltv.dtd\"><tv><channel id=\"rai1\"><display-name>Rai 1</display-name></channel><channel id=\"unused\"><display-name>Other</display-name></channel><programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Current &amp; live</title><desc><![CDATA[Useful description]]></desc><category>News</category></programme><programme channel=\"rai1\" start=\"20261025130000 +0000\" stop=\"20261025140000 +0000\"><title>Next</title></programme><programme channel=\"unused\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Discard</title></programme><programme channel=\"rai1\" start=\"20261025110000 +0000\"><title>Missing stop</title></programme></tv>";
 const auto source=root/"guide.xml";std::ofstream(source)<<xml;auto parsed=parseXmltv(source,playlist,now);check(parsed.channels.size()==1 && parsed.programmes.at("rai1").size()==2 && parsed.programmes.at("rai1")[0].description=="Useful description","Relevant XMLTV filtering failed");
 auto gz=root/"guide.xml.gz";auto stream=gzopen(gz.c_str(),"wb");check(stream && gzwrite(stream,xml.data(),xml.size())==int(xml.size()) && gzclose(stream)==Z_OK,"Cannot create gzip fixture");auto compressed=parseXmltv(gz,playlist,now);check(compressed.programmes.at("rai1")[0].title=="Current & live","Gzip/CDATA/entity parsing failed");
 std::ofstream(source)<<"<tv><programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Without optional channel block</title></programme></tv>";rejects([&]{parseXmltv(source,playlist,now);});
 {std::ofstream output(source);output<<"<tv><channel id=\"rai1\"><display-name>Rai 1</display-name></channel>";for(int i=0;i<50000;++i)output<<"<programme channel=\"irrelevant\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Ignored</title><desc>Not retained</desc></programme>";output<<"<programme channel=\"rai1\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>Retained</title></programme></tv>";}
 check(parseXmltv(source,playlist,now).programmes.size()==1,"Irrelevant large-guide programmes were retained");
 unsigned attempts=0;auto fallback=loadEpgWithFallback({"broken","valid"},[&](const std::string& candidate){++attempts;if(candidate=="broken")throw std::runtime_error("HTTP or XML invalid");return parsed;});check(attempts==2 && fallback.updated==now,"Provider fallback failed");
 rejects([&]{loadEpgWithFallback({"bad"},[](const std::string&)->EpgData{throw std::runtime_error("Unavailable");});});
 const auto cache=root/"cache.xml";writeEpg(cache,parsed);auto saved=readEpg(cache);check(saved.updated==now && saved.programmes.at("rai1").size()==2 && saved.bindingsPrepared && saved.bindings.at(epgEntryKey(playlist.entries[0]))=="rai1","EPG cache/binding roundtrip failed");
 check(saved.coverageEnd==now+7200,"Guide coverage must follow programme end, not download time");
 const auto ambiguousSource=root/"ambiguous.xml";
 std::ofstream(ambiguousSource)<<"<tv><channel id=\"a\"><display-name>News</display-name></channel><channel id=\"b\"><display-name>News</display-name></channel><programme channel=\"a\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>A</title></programme><programme channel=\"b\" start=\"20261025110000 +0000\" stop=\"20261025130000 +0000\"><title>B</title></programme></tv>";
 const auto ambiguousPlaylist=parseM3U("#EXTM3U\n#EXTINF:-1 tvg-id=\"a\",Specific\nhttps://example.invalid/a\n#EXTINF:-1,News\nhttps://example.invalid/news\n");
 const auto ambiguousData=parseXmltv(ambiguousSource,ambiguousPlaylist,now);
 check(ambiguousData.bindings.count(epgEntryKey(ambiguousPlaylist.entries[0]))==1 && ambiguousData.bindings.count(epgEntryKey(ambiguousPlaylist.entries[1]))==0,"Filtered channels introduced an ambiguous match");
 std::ofstream(source)<<"<tv><channel id=\"rai1\"/><programme channel=\"rai1\" start=\"20200101000000 +0000\" stop=\"20200101010000 +0000\"><title>Stale</title></programme></tv>";rejects([&]{parseXmltv(source,playlist,now);});
 std::ofstream(source)<<"<tv><channel id=\"rai1\"/><programme channel=\"rai1\" start=\"20261025100000 +0000\" stop=\"20261025110000 +0000\"><title>Recently expired</title></programme></tv>";rejects([&]{parseXmltv(source,playlist,now);});
 std::ofstream(source)<<"<tv><programme>";rejects([&]{parseXmltv(source,playlist,now);});check(readEpg(cache).updated==now,"Failed parse destroyed cache");std::ofstream(source)<<"<!DOCTYPE tv [<!ENTITY bomb 'forbidden'>]><tv/>";rejects([&]{parseXmltv(source,playlist,now);});
 std::ofstream(gz,std::ios::binary)<<"\x1f\x8b";rejects([&]{parseXmltv(gz,playlist,now);});
 fs::remove_all(root);std::cout<<"EPG matching/timezones/DST/current-next/progress/XMLTV/gzip/cache/error tests passed\n";return 0;
}catch(const std::exception& e){fs::remove_all(root);std::cerr<<e.what()<<'\n';return 1;}}

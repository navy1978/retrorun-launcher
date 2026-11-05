#include "scrape/DiscIdentity.h"
#include "scrape/MetadataIndex.h"
#include "scrape/LibretroScraper.h"
#include "catalog/SystemCatalog.h"
#include <pugixml.hpp>
#include <cstring>
#include <zlib.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
using Bytes=std::string;
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
void put(const fs::path& p,const Bytes& b){fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary).write(b.data(),b.size());}
void number(Bytes& s,std::size_t at,std::uint64_t n,unsigned size,bool big=false){for(unsigned i=0;i<size;++i)s[at+i]=static_cast<char>(n>>((big?size-1-i:i)*8));}
void append(Bytes& s,std::uint64_t n,unsigned size){auto p=s.size();s.resize(p+size);number(s,p,n,size);}
Bytes boot(const std::string& system){Bytes data(2048,'\0');if(system=="dreamcast"){data.replace(0,16,"SEGA SEGAKATANA  ");data.replace(0x40,10,"MK-51049  ");data.replace(0x30,8,"E       ");}else if(system=="saturn"){data.replace(0,16,"SEGA SEGASATURN ");data.replace(0x20,10,"MK-81000  ");data.replace(0x40,10,"E         ");}else{data.replace(0,14,"SEGADISCSYSTEM ");data.replace(0x180,14,"GM MK-4407 -00");}return data;}
Bytes psx(){
 Bytes data(32*2048,'\0');data[16*2048]=1;data.replace(16*2048+1,5,"CD001");data[16*2048+6]=1;
 number(data,16*2048+158,17,4);number(data,16*2048+166,2048,4);
 const auto p=17*2048;data[p]=46;number(data,p+2,18,4);number(data,p+10,64,4);data[p+32]=12;data.replace(p+33,12,"SYSTEM.CNF;1");
 const Bytes cnf="BOOT = cdrom:\\SLUS_123.45;1\r\n";data.replace(18*2048,cnf.size(),cnf);return data;
}
Bytes psp(){
 Bytes data=psx();const auto p=17*2048;data[p]=48;number(data,p+10,32,4);data[p+32]=14;data.replace(p+33,14,"UMD_DATA.BIN;1");data.replace(18*2048,32,Bytes(32,'\0'));data.replace(18*2048,10,"ULES12345|");return data;
}
Bytes cso(const Bytes& data){
 const auto count=data.size()/2048;Bytes output(24+(count+1)*4,'\0');output.replace(0,4,"CISO");number(output,4,24,4);number(output,8,data.size(),8);number(output,16,2048,4);output[20]=1;
 for(unsigned i=0;i<count;++i){number(output,24+i*4,output.size()|(i==0?0x80000000u:0u),4);const auto block=data.substr(i*2048,2048);
  if(i==0)output+=block;else{Bytes packed(4096,'\0');z_stream stream{};require(deflateInit2(&stream,6,Z_DEFLATED,-15,8,Z_DEFAULT_STRATEGY)==Z_OK,"CSO fixture compression setup");stream.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(block.data()));stream.avail_in=block.size();stream.next_out=reinterpret_cast<Bytef*>(packed.data());stream.avail_out=packed.size();require(deflate(&stream,Z_FINISH)==Z_STREAM_END,"CSO fixture compression");packed.resize(stream.total_out);deflateEnd(&stream);output+=packed;}}
 number(output,24+count*4,output.size(),4);return output;
}
Bytes pspPbp(){
 Bytes out(100,'\0');out.replace(0,4,Bytes("\0PBP",4));number(out,8,40,4);number(out,12,100,4);out.replace(40,4,Bytes("\0PSF",4));number(out,48,36,4);number(out,52,44,4);number(out,56,1,4);number(out,64,10,4);out.replace(76,8,Bytes("DISC_ID\0",8));out.replace(84,9,"ULES12345");return out;
}
Bytes raw(const Bytes& data,unsigned stride=2352,unsigned header=16){Bytes out(data.size()/2048*stride,'\0');for(std::size_t i=0;i<data.size()/2048;++i){out[i*stride+15]=header==24?2:1;out.replace(i*stride+header,2048,data.substr(i*2048,2048));}return out;}
Bytes chd(const Bytes& data,bool gd=false){
 const unsigned hunk=2448*4,frames=(data.size()/2048+3)/4*4,blocks=frames/4+(gd?2:0);
 Bytes out((blocks+1)*hunk,'\0');out.replace(0,8,"MComprHD");number(out,8,124,4,true);number(out,12,5,4,true);number(out,32,std::uint64_t(blocks)*hunk,8,true);number(out,40,124,8,true);number(out,48,256,8,true);number(out,56,hunk,4,true);number(out,60,2448,4,true);
 for(unsigned i=0;i<blocks;++i)number(out,124+i*4,i+1,4,true);
 unsigned meta=256;
 for(unsigned i=0;i<(gd?3u:1u);++i){const std::string type=gd && i==1?"AUDIO":"MODE1_RAW";const std::string text="TRACK:"+std::to_string(i+1)+" TYPE:"+type+" SUBTYPE:NONE FRAMES:"+std::to_string(gd && i<2?4:frames)+" PREGAP:0 PGTYPE:MODE1 PGSUB:NONE POSTGAP:0";out.replace(meta,4,"CHT2");number(out,meta+4,text.size()+1,4,true);number(out,meta+8,gd && i<2?meta+16+text.size()+1:0,8,true);out.replace(meta+16,text.size(),text);meta+=16+text.size()+1;}
 const auto first=hunk*(gd?3:1);
 for(unsigned i=0;i<data.size()/2048;++i)out.replace(first+i*2448+16,2048,data.substr(i*2048,2048));return out;
}
Bytes cdi(){
 Bytes out=Bytes(2048,'\0')+boot("dreamcast"),meta;append(meta,2,2);
 for(unsigned session=0;session<2;++session){append(meta,1,2);append(meta,0,4);const Bytes marker("\0\0\1\0\0\0\xff\xff\xff\xff",10);meta+=marker+marker;meta+=Bytes(4,'\0');meta+='\0';meta+=Bytes(19,'\0');append(meta,0,4);meta+=Bytes(2,'\0');append(meta,0,4);append(meta,1,4);meta+=Bytes(6,'\0');append(meta,1,4);meta+=Bytes(12,'\0');append(meta,150,4);append(meta,1,4);meta+=Bytes(16,'\0');append(meta,0,4);meta+=Bytes(29+5,'\0');append(meta,0,4);meta+=Bytes(13,'\0');}
 out+=meta;append(out,0x80000006,4);append(out,meta.size()+8,4);return out;
}
Bytes pbp(bool compressed=false){
 const auto sectors=raw(psx(),2352,24);Bytes out(0x100000+40,'\0');out.replace(0,4,Bytes("\0PBP",4));number(out,36,40,4);out.replace(40,10,"PSISOIMG00");
 for(unsigned i=0;i<2;++i){
  const auto input=sectors.substr(i*16*2352,16*2352);Bytes block=input;
  if(compressed){
   block.resize(compressBound(input.size()));z_stream stream{};
   require(deflateInit2(&stream,6,Z_DEFLATED,-15,8,Z_DEFAULT_STRATEGY)==Z_OK,"Fixture compressor init failed");
   stream.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));stream.avail_in=input.size();stream.next_out=reinterpret_cast<Bytef*>(block.data());stream.avail_out=block.size();
   const int result=deflate(&stream,Z_FINISH);const auto count=stream.total_out;deflateEnd(&stream);require(result==Z_STREAM_END,"Fixture compression failed");block.resize(count);
  }
  number(out,40+0x4000+i*32,out.size()-40-0x100000,4);number(out,40+0x4000+i*32+4,block.size(),4);out+=block;
 }return out;
}
Bytes field(const Bytes& value){Bytes s(1,char(0xda));append(s,0,0);s.resize(3);number(s,1,value.size(),2,true);return s+value;}
Bytes database(const Bytes& name,const Bytes& serial,bool disc,const Bytes& hash={}){
 Bytes rec(1,char(0x85));rec+=field("name")+field(name)+field("serial")+field(serial)+field("sha1")+field(!hash.empty()?hash:disc?Bytes():"a9993e364706816aba3e25717850c26c9cd0d89d")+field("developer")+field("Fixture Studio")+field("region")+field((serial=="MK-51049-50" || serial=="MK-81000-50")?"Europe":"");rec+=char(0xc0);Bytes out("RARCHDB\0",8);out.resize(16);number(out,8,16+rec.size(),8,true);return out+rec+Bytes("\x81\xa5" "count\x01",8);
}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-disc-"+std::to_string(getpid()));struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 try{
  fs::create_directories(root);
  const auto neoData=Bytes(2048*4,'x');const auto neoRaw=raw(neoData);
  put(root/"neo.bin",neoRaw);put(root/"neo-audio.bin",Bytes(2352*2,'a'));
  put(root/"neo.cue","FILE \"neo.bin\" BINARY\n TRACK 01 MODE1/2352\n INDEX 01 00:00:00\nFILE \"neo-audio.bin\" BINARY\n TRACK 02 AUDIO\n INDEX 01 00:00:00\n");
  auto neoChd=chd(neoData);for(unsigned i=0;i<4;++i)neoChd[2448*4+i*2448+15]=1;put(root/"neo.chd",neoChd);
  for(const char* file:{"neo.cue","neo.chd"}){const auto id=identifyNeoCdTrack(root/file);require(id.sha1=="5ee4c3dba13fbca00ffce9e3fbfdbeadbed777dc" && id.bytes==2352*4,"Neo CD exact raw data track differs across CUE/CHD");}
  bool neoCancelled=false;try{identifyNeoCdTrack(root/"neo.chd",[]{return true;});}catch(...){neoCancelled=true;}require(neoCancelled,"Neo CD hash cancellation ignored");
  put(root/"dc.bin",raw(boot("dreamcast")));put(root/"dc.cue","FILE \"dc.bin\" BINARY\n TRACK 01 MODE1/2352\n INDEX 01 00:00:00\n");
  put(root/"dc.chd",chd(boot("dreamcast"),true));put(root/"dc.cdi",cdi());
  put(root/"a.bin",Bytes(2352,'\0'));put(root/"dc.gdi","3\n1 0 4 2352 a.bin 0\n2 450 0 2352 a.bin 0\n3 45000 4 2352 dc.bin 0\n");
  put(root/"disc.m3u","# playlist\ndc.chd\n");
  for(const char* file:{"dc.cue","dc.chd","dc.gdi","dc.cdi","disc.m3u"}){const auto id=identifyDisc(root/file,"dreamcast");require(id.serial=="MK-51049" && id.region=="Europe","Dreamcast boot identity differs across formats");}
  put(root/"cd.bin",raw(boot("segacd")));put(root/"cd.cue","FILE \"cd.bin\" BINARY\n TRACK 01 MODE1/2352\n INDEX 01 00:00:00\n");put(root/"cd.chd",chd(boot("segacd")));
  for(const char* file:{"cd.cue","cd.chd"})require(identifyDisc(root/file,"segacd").serial=="MK-4407","Mega CD product number invalid");
  put(root/"ps.bin",raw(psx(),2352,24));put(root/"ps.cue","FILE \"ps.bin\" BINARY\n TRACK 01 MODE2/2352\n INDEX 01 00:00:00\n");put(root/"ps.chd",chd(psx()));put(root/"ps.pbp",pbp());put(root/"ps-compressed.pbp",pbp(true));
  {const auto original=pbp(true);Bytes multi(40+0x1000,'\0');multi.replace(0,4,Bytes("\0PBP",4));number(multi,36,40,4);multi.replace(40,10,"PSTITLEIMG");number(multi,40+0x200,0x1000,4);multi+=original.substr(40);put(root/"ps-multi.pbp",multi);}put(root/"ps.m3u","ps.cue\n");
  for(const char* file:{"ps.cue","ps.chd","ps.pbp","ps-compressed.pbp","ps-multi.pbp","ps.m3u"})require(identifyDisc(root/file,"psx").serial=="SLUS-12345","PSX boot identity differs across formats");
  auto rejects=[&](const fs::path& p,const std::string& system){try{identifyDisc(p,system);}catch(...){return true;}return false;};
  put(root/"bad.chd","broken");require(rejects(root/"bad.chd","dreamcast"),"Corrupt CHD accepted");
  put(root/"loop.m3u","loop.m3u\n");require(rejects(root/"loop.m3u","psx"),"Recursive playlist accepted");
  put(root/"escape.cue","FILE \"../outside.bin\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 00:00:00\n");require(rejects(root/"escape.cue","psx"),"Track traversal accepted");
  bool cancelled=false;try{identifyDisc(root/"dc.chd","dreamcast",[]{return true;});}catch(...){cancelled=true;}require(cancelled,"Disc cancellation ignored");
  LibretroRecord eu;eu.name="EU game";eu.serial="MK-51049-50";eu.region="Europe";eu.size=100;
  LibretroRecord us=eu;us.name="US game";us.serial="51049";us.region="USA";us.size=200;
  std::vector<LibretroRecord> records{eu,us};MetadataIndex index(records);
  require(!index.findSerial("MK-51049","dreamcast"),"Ambiguous regional serial must not guess");
  require(index.findSerial("MK-51049","dreamcast",100,"Europe")->record.name=="EU game","Region/track size must distinguish packaging serials");
  require(!index.findSerial("MK-51049","dreamcast",100,"Japan"),"Contradictory boot region accepted");
  LibretroRecord soul;soul.name="Soulcalibur (USA)";soul.serial="T-1401N";soul.region="USA";
  const std::vector<LibretroRecord> dreamcastLabels{soul};MetadataIndex dcLabels(dreamcastLabels,"dreamcast");
  require(dcLabels.findSerial("T1401N","dreamcast",0,"")->record.name==soul.name,"Dreamcast T product prefix formatting");
  LibretroRecord daytona;daytona.name="Daytona USA (Europe) (1S)";daytona.serial="MK81200-50";daytona.region="Europe";
  const std::vector<LibretroRecord> saturnLabels{daytona};MetadataIndex saturnIndex(saturnLabels,"saturn");
  require(saturnIndex.findSerial("MK_8120050","saturn",0,"Europe")->record.name==daytona.name,"Saturn underscore/attached territory product formatting");
  auto daytonaUS=daytona;daytonaUS.name="Daytona USA (USA)";daytonaUS.serial="81200";daytonaUS.region="USA";daytonaUS.size=123;
  auto daytonaEU=daytona;daytonaEU.size=456;
  const std::vector<LibretroRecord> mixedRegions{daytonaUS,daytonaEU};MetadataIndex saturnRegions(mixedRegions,"saturn");
  require(saturnRegions.findSerial("MK_8120050","saturn",123,"Europe")->record.region=="Europe","Boot region must outrank a coincidentally matching track size");
  require(!saturnIndex.findSerial("MK_8120050","saturn",0,"USA"),"Sega formatting must not ignore contradictory region");
  auto saturnHeader=boot("saturn");saturnHeader.replace(0x20,10,"MK_8120050");put(root/"saturn-underscore.iso",saturnHeader);
  require(identifyDisc(root/"saturn-underscore.iso","saturn").serial=="MK_8120050","Saturn product underscore rejected");
  put(root/"saturn.iso",boot("saturn"));require(identifyDisc(root/"saturn.iso","saturn").serial=="MK-81000","Saturn IP identity");
  put(root/"psp.iso",psp());require(identifyDisc(root/"psp.iso","psp").serial=="ULES12345","PSP ISO identity");
  put(root/"psp.cso",cso(psp()));require(identifyDisc(root/"psp.cso","psp").serial=="ULES12345","PSP CSO identity");
  put(root/"psp.pbp",pspPbp());require(identifyDisc(root/"psp.pbp","psp").serial=="ULES12345","PSP PBP identity");
  for(const auto& entry:systemCatalog){
   const auto dir=root/std::string(entry.id);fs::create_directories(dir);System system;system.name=entry.id;system.path=dir;
   const auto name=std::string("Fixture ")+std::string(entry.id);std::string serial;
   if(entry.id=="neogeocd"){system.extensions={".chd"};put(dir/"game.chd",neoChd);}
   else if(entry.disc){system.extensions={".chd"};serial=entry.id=="psx"?"SLUS-12345":entry.id=="segacd"?"4407":entry.id=="saturn"?"MK-81000-50":entry.id=="psp"?"ULES-12345":"MK-51049-50";put(dir/"game.chd",entry.id=="psx"?chd(psx()):entry.id=="psp"?chd(psp()):chd(boot(std::string(entry.id)),entry.id=="dreamcast"));}
   else{system.extensions={".rom"};put(dir/"game.rom","abc");}
   const auto cache=root/"cache";put(cache/(std::string(entry.database)+"-"+LibretroDatabaseCommit+".rdb"),database(name,serial,entry.disc,entry.id=="neogeocd"?"5ee4c3dba13fbca00ffce9e3fbfdbeadbed777dc":""));
   auto download=[&](const std::string&,const fs::path& p,std::size_t){Bytes png("\x89PNG\r\n\x1a\n",8);png+=Bytes("\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x01",16);put(p,png);return true;};
   const auto stats=scrapeLibretroSystem(system,root,cache,download);if(stats.matched!=1 || stats.failed!=0)throw std::runtime_error("System scraper coverage failed: "+std::string(entry.id)+" matched="+std::to_string(stats.matched)+" failed="+std::to_string(stats.failed));
   pugi::xml_document doc;require(doc.load_file((dir/"gamelist.xml").c_str()),"Scrape XML invalid");auto game=doc.child("gameList").child("game");require(name==game.child_value("name") && *game.child_value("image"),"Scrape result missing name/artwork");
   if(entry.id=="neogeocd")require(std::string(game.child("retrorunScrape").attribute("identification").value())=="disc-track-sha1-v1","Neo CD track provenance missing");
   else if(entry.disc)require(!game.child("retrorunScrape").attribute("sha1") && game.child("retrorunScrape").attribute("serial"),"Serial identity must not masquerade as a ROM hash");
  }
  std::cout<<"Disc formats, serial ambiguity, cancellation, traversal and all configured system pipelines passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

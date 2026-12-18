#include "MediaOverlay.h"
#include "../SafeText.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <vector>
namespace media {
namespace {
std::string colour(std::uint32_t rgb){char out[16];std::snprintf(out,sizeof(out),"&H%02X%02X%02X&",rgb&255,(rgb>>8)&255,(rgb>>16)&255);return out;}
std::string ass(const std::string& text){std::string out;for(unsigned char c:text){if(c=='\\')out+="\\\xE2\x81\xA0";else if(c=='{'){out+='\\';out+=char(c);}else if(c>=32 && c!=127)out+=char(c);else out+=' ';}return out;}
// Titles keep the same font size. Long names scroll by Unicode code point.
std::string window(const std::string& text,double seconds){
 std::vector<std::size_t> points;std::vector<double> widths;
 for(std::size_t i=0;i<text.size();++i){const auto c=static_cast<unsigned char>(text[i]);if((c&0xc0)==0x80)continue;points.push_back(i);widths.push_back(c>=128?1.0:c=='W' || c=='M'?.95:c==' '? .3:c>='A' && c<='Z'?.72:.6);}
 points.push_back(text.size());double total=0;for(auto width:widths)total+=width;
 constexpr double budget=28.5;if(total<=budget)return text;
 std::size_t last=widths.size();double tail=0;while(last && tail+widths[last-1]<=budget)tail+=widths[--last];
 const auto tick=static_cast<std::size_t>(std::max(0.0,seconds-1.5)*4);const auto begin=std::min(last,tick%(last+9));auto end=begin;double width=0;while(end<widths.size() && width+widths[end]<=budget)width+=widths[end++];
 return text.substr(points[begin],points[end]-points[begin]);
}

}
void MediaOverlay::configure(std::string title,OverlayPalette palette,OverlayLabels labels){title_=service_text::validUtf8(title)?std::move(title):std::string{};if(title_.size()>2048){title_.resize(2048);while(!service_text::validUtf8(title_))title_.pop_back();}palette_=palette;labels_=std::move(labels);}
void MediaOverlay::programme(std::string title,std::string time,std::string description,std::string next){
 if(title!=programme_ || time!=programmeTime_)programmePage_=0;
 auto bounded=[](std::string text){if(!service_text::validUtf8(text))return std::string{};if(text.size()>8192){text.resize(8192);while(!service_text::validUtf8(text))text.pop_back();}return text;};
 description_=bounded(std::move(description));nextProgramme_=bounded(std::move(next));
 programme_=service_text::validUtf8(title)?std::move(title):std::string{};
 if(programme_.size()>2048){programme_.resize(2048);while(!service_text::validUtf8(programme_))programme_.pop_back();}
 programmeTime_=service_text::validUtf8(time)?time.substr(0,64):std::string{};
}
void MediaOverlay::start(double seconds,bool preserveVolume){const auto volume=status_.volume;const auto muted=status_.muted;const auto aspect=status_.aspect;const auto aspectKnown=status_.aspectKnown;status_={};if(preserveVolume){status_.volume=volume;status_.muted=muted;status_.aspect=aspect;status_.aspectKnown=aspectKnown;}failed_=closing_=false;visible_=false;controls_=statistics_=programmeDetails_=false;programmePage_=0;last_.clear();opened_=seconds;until_=seconds+5;}
void MediaOverlay::reveal(double seconds){until_=seconds+5;opened_=seconds;}
void MediaOverlay::show(double seconds){controls_=statistics_=programmeDetails_=false;reveal(seconds);}
void MediaOverlay::showControls(double seconds){controls_=!controls_;statistics_=programmeDetails_=false;reveal(seconds);}
void MediaOverlay::showStatistics(double seconds){statistics_=!statistics_;controls_=programmeDetails_=false;reveal(seconds);}
void MediaOverlay::showProgramme(double seconds){programmeDetails_=!programmeDetails_;statistics_=controls_=false;programmePage_=0;reveal(seconds);}
bool MediaOverlay::dismissPanel(double seconds){if(!controls_ && !statistics_ && !programmeDetails_)return false;controls_=statistics_=programmeDetails_=false;reveal(seconds);return true;}
void MediaOverlay::brightness(int percent,double seconds){brightness_=percent;brightnessUntil_=seconds+2;reveal(seconds);}
bool MediaOverlay::scrollProgramme(int direction){if(!programmeDetails_)return false;programmePage_=std::clamp(programmePage_+direction,0,500);return true;}
void MediaOverlay::battery(int percent,bool charging){battery_=percent>=0 && percent<=100?percent:-1;charging_=charging;}
void MediaOverlay::event(const std::string& text,double seconds){if(auto event=MpvEvent::parse(text))this->event(*event,seconds);}
void MediaOverlay::event(const MpvEvent& j,double seconds){const auto& type=j.type;if(type=="playback-restart"){if(!status_.started || status_.buffering)reveal(seconds);status_.started=true;status_.buffering=false;}else if(type=="end-file"){failed_=j.reason=="error";closing_=true;}else if(type=="shutdown")closing_=true;else if(type=="property-change"){const auto name=j.name;if(name=="paused-for-cache"){const bool value=j.boolean.value_or(false);if(value!=status_.buffering)reveal(seconds);status_.buffering=value;}else if(name=="pause"){const bool value=j.boolean.value_or(false);if(value!=status_.paused)reveal(seconds);status_.paused=value;}else if(name=="cache-buffering-state")status_.bufferPercent=int(std::clamp(j.number.value_or(-1),-1.0,100.0));else if(name=="width")status_.width=int(std::clamp(j.number.value_or(0),0.0,32768.0));else if(name=="height")status_.height=int(std::clamp(j.number.value_or(0),0.0,32768.0));else if(name=="hwdec-current")status_.decoder=j.text;
 else if(name=="video-format")status_.codec=j.text.size()<=24?j.text:std::string{};
 else if(name=="container-fps")status_.fps=std::clamp(j.number.value_or(0),0.0,1000.0);
 else if(name=="estimated-vf-fps")status_.outputFps=j.number.value_or(-1);
 else if(name=="frame-drop-count")status_.dropped=j.number.value_or(-1);
 else if(name=="decoder-frame-drop-count")status_.decoderDropped=j.number.value_or(-1);
 else if(name=="avsync"){status_.syncKnown=bool(j.number);status_.sync=j.number.value_or(0);}
 else if(name=="demuxer-cache-duration")status_.cache=j.number.value_or(-1);
 else if(name=="cache-speed")status_.speed=j.number.value_or(-1);
 else if(name=="time-pos")status_.position=j.number.value_or(-1);
 else if(name=="duration")status_.duration=j.number.value_or(-1);
 else if(name=="seekable")status_.seekable=j.boolean.value_or(false);
 else if(name=="volume")status_.volume=int(std::clamp(j.number.value_or(-1),-1.0,1000.0));
 else if(name=="video-aspect-override" && j.number){const bool changed=status_.aspectKnown && std::fabs(status_.aspect-*j.number)>.001;status_.aspect=*j.number;status_.aspectKnown=true;if(changed)reveal(seconds);}
 else if(name=="mute")status_.muted=j.boolean.value_or(false);}}
std::string MediaOverlay::jsonString(const std::string& text){std::string out="\"";for(unsigned char c:text){if(c=='"' || c=='\\'){out+='\\';out+=char(c);}else if(c<32){char hex[7];std::snprintf(hex,sizeof(hex),"\\u%04x",c);out+=hex;}else out+=char(c);}return out+'"';}
std::string MediaOverlay::render(double seconds,bool portraitPanel){
 const std::string canvas=portraitPanel?",480,640]}":",640,480]}";
 const bool loading=!status_.started || status_.buffering;const bool showNow=!closing_ && (controls_ || statistics_ || programmeDetails_ || loading || status_.paused || seconds<until_);
 if(!showNow){if(!visible_)return {};visible_=false;last_.clear();return "{\"command\":[\"osd-overlay\",1,\"none\",\"\""+canvas;}
 const bool hasProgramme=!programme_.empty();
 const int panelTop=(statistics_ || programmeDetails_)?104:controls_?104:(hasProgramme?314:362);
 std::ostringstream a;
 auto rect=[&](int x,int y,int w,int h,std::uint32_t c,int alpha=0){if(portraitPanel){const int oldX=x;x=y;y=640-oldX-w;std::swap(w,h);}a<<"{\\an7\\pos("<<x<<','<<y<<")\\bord0\\shad0\\1c"<<colour(c)<<"\\alpha&H";char hex[4];std::snprintf(hex,sizeof(hex),"%02X",alpha);a<<hex<<"&\\p1}m 0 0 l "<<w<<" 0 "<<w<<' '<<h<<" 0 "<<h<<"{\\p0}\n";};
 auto label=[&](int x,int y,int size,std::uint32_t c,const std::string& text,bool right=false){
  if(portraitPanel){
   const int oldX=x;x=y;y=640-oldX;
   a<<"{\\clip("<<panelTop<<",12,468,628)\\org("<<x<<','<<y<<")\\frz90";
  }else a<<"{\\clip(12,"<<panelTop<<",628,468)";
  a<<"\\an"<<(right?9:7)<<"\\pos("<<x<<','<<y<<")\\fs"<<size<<"\\bord0\\shad0\\alpha&H00&\\1c"<<colour(c)<<"}"<<ass(text)<<'\n';
 };
 if(statistics_){
  rect(12,panelTop,616,468-panelTop,palette_.panel,16);label(26,116,20,palette_.text,labels_.statistics);rect(26,146,588,1,palette_.track);
  auto number=[&](double value,int decimals=0){if(!std::isfinite(value) || value<0)return labels_.unavailable;char text[48];std::snprintf(text,sizeof(text),"%.*f",decimals,value);return std::string(text);};
  const std::string keys[]={"Video",labels_.sourceFps,labels_.outputFps,labels_.dropped,labels_.decoderDropped,labels_.sync,labels_.cache,labels_.speed};
  const std::string values[]={std::to_string(status_.width)+" x "+std::to_string(status_.height)+"  "+status_.codec+"  "+status_.decoder,number(status_.fps>0?status_.fps:-1,2),number(status_.outputFps,2),number(status_.dropped),number(status_.decoderDropped),status_.syncKnown?std::to_string(int(status_.sync*1000))+" ms":labels_.unavailable,status_.cache<0?labels_.unavailable:number(status_.cache,2)+" s",status_.speed<0?labels_.unavailable:number(status_.speed/1024,1)+" KiB/s"};
  for(int i=0;i<8;++i){label(26,160+i*30,17,palette_.secondary,keys[i]);label(608,160+i*30,17,palette_.text,values[i],true);}
  label(26,440,15,palette_.status,"SELECT + B: "+labels_.statsControl+"   B: "+labels_.close);
 }else if(programmeDetails_){
  rect(12,panelTop,616,468-panelTop,palette_.panel,16);label(26,116,20,palette_.text,window(title_,seconds-opened_));rect(26,146,588,1,palette_.track);
  // Bound by Unicode code points, never split a multibyte character. Preserve paragraphs.
  const std::string body=(programme_.empty()?labels_.noEpg:programmeTime_+"\n"+programme_+"\n\n"+description_)+(nextProgramme_.empty()?"":"\n\n"+labels_.next+"\n"+nextProgramme_);
  std::vector<std::string> lines;std::string line;int columns=0;
  for(std::size_t i=0;i<body.size();){const auto begin=i;const auto c=static_cast<unsigned char>(body[i++]);while(i<body.size() && (static_cast<unsigned char>(body[i])&0xc0)==0x80)++i;if(c=='\n'){lines.push_back(line);line.clear();columns=0;}else{line+=body.substr(begin,i-begin);if(++columns>=48){lines.push_back(line);line.clear();columns=0;}}}if(!line.empty())lines.push_back(line);
  const int pages=std::max(1,int((lines.size()+9)/10));programmePage_=std::min(programmePage_,pages-1);
  for(int i=0;i<10 && programmePage_*10+i<int(lines.size());++i)label(26,158+i*25,18,i==1 && programmePage_==0?palette_.status:palette_.text,lines[programmePage_*10+i]);
  label(26,440,15,palette_.secondary,labels_.scroll);label(608,440,15,palette_.status,std::to_string(programmePage_+1)+" / "+std::to_string(pages),true);
 }else if(controls_){
  rect(12,panelTop,616,468-panelTop,palette_.panel,32);label(26,116,20,palette_.text,labels_.controls);rect(26,146,588,1,palette_.track);
  const std::string keys[]={"A","B",labels_.leftRight,"L1 / R1","L2 / R2",labels_.upDown,"X / SELECT + A","Y","START","SELECT","SELECT + B",labels_.brightnessKeys};
  const std::string actions[]={labels_.playPause,labels_.back,labels_.seek10,labels_.seek30,labels_.seek300,labels_.volume,labels_.epgControl,labels_.changeAspect,labels_.information,labels_.toggleControls,labels_.statsControl,labels_.brightness};
  for(int i=0;i<12;++i){label(26,155+i*22,16,palette_.status,keys[i]);label(226,155+i*22,16,palette_.text,actions[i]);}
  const auto value=battery_>=0?std::to_string(battery_)+"%":labels_.unavailable;
  label(26,429,18,palette_.text,labels_.battery+": "+value);
  if(battery_>=0){const auto colour=battery_<=5 && !charging_?palette_.warning:palette_.status;rect(245,431,100,16,palette_.track);rect(247,433,96*battery_/100,12,colour);}
  if(charging_)label(365,429,16,palette_.status,labels_.charging);
 }else{
  rect(12,panelTop,616,468-panelTop,palette_.panel,32);label(26,panelTop+11,20,palette_.text,window(title_,seconds-opened_));
  if(hasProgramme){label(26,353,18,palette_.status,window(programme_,seconds-opened_));label(26,377,16,palette_.secondary,programmeTime_);}
  std::string detail;
  if(status_.width && status_.height)detail=std::to_string(status_.width)+" x "+std::to_string(status_.height);
  if(status_.fps>0){char fps[24];std::snprintf(fps,sizeof(fps),std::fabs(status_.fps-std::round(status_.fps))<.01?"%.0f fps":"%.2f fps",status_.fps);if(!detail.empty())detail+="  ";detail+=fps;}
  if(!status_.decoder.empty()){if(!detail.empty())detail+="  ";detail+=status_.decoder=="no"?labels_.software:labels_.hardware;}
  std::string state;if(loading)state=!status_.started?labels_.connecting:labels_.buffering;else if(status_.paused)state=labels_.paused;
  if(loading && status_.bufferPercent>=0)state+=' '+std::to_string(status_.bufferPercent)+'%';
  if(!state.empty())label(26,401,16,palette_.secondary,state);
  if(!detail.empty())label(608,401,13,palette_.secondary,detail,true);
  if(loading){rect(26,430,582,3,palette_.track);if(status_.bufferPercent>=0)rect(26,430,582*status_.bufferPercent/100,3,palette_.status);else {const auto x=static_cast<int>(std::fmod(std::max(0.0,seconds-opened_)*120,650.0))-68;const auto left=std::max(0,x),right=std::min(582,x+68);if(right>left)rect(26+left,430,right-left,3,palette_.status);}}
  else{std::string format=status_.codec;if(status_.aspectKnown){if(!format.empty())format+=" · ";format+=labels_.aspect+": "+(status_.aspect<0?labels_.automatic:(std::fabs(status_.aspect-16.0/9)<.01?"16:9":(std::fabs(status_.aspect-4.0/3)<.01?"4:3":"?")));}if(!format.empty())label(608,421,13,palette_.secondary,format,true);}
  if(!loading && status_.seekable && std::isfinite(status_.duration) && status_.duration>0 && std::isfinite(status_.position) && status_.position>=0){
   auto time=[](double value){const auto n=static_cast<long long>(std::clamp(value,0.0,31536000.0));char text[40];std::snprintf(text,sizeof(text),"%02lld:%02lld:%02lld",n/3600,n/60%60,n%60);return std::string(text);};
   label(26,421,14,palette_.text,time(status_.position)+" / "+time(status_.duration));
   rect(26,441,582,3,palette_.track);rect(26,441,int(582*std::clamp(status_.position/status_.duration,0.0,1.0)),3,palette_.status);
  }
  label(26,449,13,palette_.secondary,labels_.hint);
 }
 if(seconds<brightnessUntil_){
  rect(18,386,260,60,palette_.panel,16);
  label(26,391,15,palette_.text,labels_.brightness+": "+(brightness_>=0?std::to_string(brightness_)+"%":labels_.unavailable));
  label(28,416,22,palette_.text,"☀");rect(68,427,190,8,palette_.track);
  if(brightness_>=0)rect(68,427,190*std::clamp(brightness_,0,100)/100,8,palette_.status);
 }
 const auto data=a.str();if(visible_ && data==last_)return {};visible_=true;last_=data;return "{\"command\":[\"osd-overlay\",1,\"ass-events\","+jsonString(data)+canvas;
}
}

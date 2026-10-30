#include "MediaOverlay.h"
#include <iostream>
#include <stdexcept>
using namespace media;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int main(){try{
 MediaOverlay o;o.configure("Channel {\\pos(0,0)} \"test\" à");o.start(0);o.battery(82,false);
 auto first=o.render(0);check(first.find("Connecting...")!=std::string::npos,"connecting missing");check(first.find("82%") == std::string::npos && first.find("Battery") == std::string::npos,"battery leaked into normal bar");check(first.find("100%") == std::string::npos,"invented buffer percentage");check(first.find("\\\\{")!=std::string::npos,"ASS title not escaped");check(first.find("\\\"test\\\"")!=std::string::npos,"JSON title not escaped");
 o.event(R"({"event":"property-change","name":"cache-buffering-state","data":42})",.1);check(o.render(.1).find("42%")!=std::string::npos,"actual buffer unavailable");
 o.event(R"({"event":"playback-restart"})",1);o.event(R"({"event":"property-change","name":"width","data":1920})",1);o.event(R"({"event":"property-change","name":"height","data":1080})",1);o.event(R"({"event":"property-change","name":"hwdec-current","data":"rkmpp"})",1);o.event(R"({"event":"property-change","name":"container-fps","data":25})",1);o.event(R"({"event":"property-change","name":"video-format","data":"h264"})",1);o.event(R"({"event":"property-change","name":"volume","data":75})",1);
 auto info=o.render(1);check(info.find("1920 x 1080  25 fps  HW")!=std::string::npos && info.find("h264")!=std::string::npos && info.find("Player volume")==std::string::npos,"stream metadata missing");check(info.find("Battery")==std::string::npos,"battery in playback info");check(o.render(1).empty(),"unchanged OSD resent");check(o.render(7).find("none")!=std::string::npos,"OSD not hidden");check(o.render(8).empty(),"repeated hide");o.show(9);check(o.render(9).find("ass-events")!=std::string::npos,"START not restored");
 o.event(R"({"event":"property-change","name":"paused-for-cache","data":true})",10);check(o.render(20).find("Buffering...")!=std::string::npos,"buffering auto-hidden");o.event(R"({"event":"property-change","name":"cache-buffering-state","data":null})",20);check(o.render(20.1).find("42%") == std::string::npos,"stale percentage retained");
 o.showControls(20.2);auto guide=o.render(20.2);check(guide.find("PLAYBACK CONTROLS")!=std::string::npos && guide.find("Battery: 82%")!=std::string::npos,"SELECT guide missing labelled battery");
 for(auto key:{"A","B","LEFT / RIGHT","L1 / R1","L2 / R2","UP / DOWN","X","START","SELECT"})check(guide.find(key)!=std::string::npos,"control omitted from guide");
 o.event(R"({"event":"property-change","name":"pause","data":true})",21);auto persistent=o.render(80);check(persistent.empty() || persistent.find("PLAYBACK CONTROLS")!=std::string::npos,"guide auto-hidden or closed by pause");
 o.battery(-1,false);check(o.render(80.1).find("Battery: Unavailable")!=std::string::npos,"unknown battery invented");o.battery(3,false);check(o.render(20.3).find("&H1900C3&")!=std::string::npos,"critical battery not red");o.battery(3,true);check(o.render(20.4).find("Charging")!=std::string::npos,"charging not represented");
 o.show(81);auto normal=o.render(81);check(normal.find("PLAYBACK CONTROLS")==std::string::npos && normal.find("Battery")==std::string::npos,"START did not restore battery-free info");check(o.status().paused,"info button changed pause state");
 o.showControls(82);o.showControls(83);check(o.render(83).empty(),"SELECT did not toggle guide off");
 o.programme("Current programme", "12:00 - 13:00");o.show(84);auto epg=o.render(84);check(epg.find("Current programme")!=std::string::npos && epg.find("12:00 - 13:00")!=std::string::npos,"EPG missing from information bar");check(o.render(84).empty(),"Unchanged EPG resent");
 o.programme({},{});check(o.render(84).find("Current programme")==std::string::npos,"Previous channel EPG retained");
 o.event(R"({"event":"playback-restart"})",85);o.event(R"({"event":"property-change","name":"duration","data":7200})",85);o.event(R"({"event":"property-change","name":"time-pos","data":3600})",85);o.event(R"({"event":"property-change","name":"seekable","data":true})",85);o.show(85);auto vod=o.render(85);check(vod.find("01:00:00 / 02:00:00")!=std::string::npos,"VOD timeline missing");check(vod.find("291 0")!=std::string::npos,"VOD progress incorrect");check(vod.find("pos(608,401)")!=std::string::npos,"Technical details not right aligned");
 o.event(R"({"event":"property-change","name":"duration","data":null})",86);check(o.render(86).find("01:00:00 / 02:00:00")==std::string::npos,"Unknown live duration fabricated");
 o.event("{invalid}",21);o.event(R"({"event":"end-file","reason":"error"})",22);check(o.failed() && o.closing(),"error event lost");check(o.render(22).find("none")!=std::string::npos,"closed player OSD retained");
 o.event(R"({"event":"property-change","name":"video-aspect-override","data":1.3333333333333333})",23);check(o.status().aspectKnown && o.status().aspect>1.3,"Applied aspect event missing");
 o.start(10,true);check(o.status().volume==75,"channel switch lost player volume");
 o.start(0);o.event(R"({"event":"playback-restart"}) trailing)",1);check(!o.status().started,"trailing JSON accepted");o.event(R"({"event":"property-change","name":"height","data":-99})",1);check(!o.status().height,"invalid dimension accepted");
 std::cout<<"OSD state, buffering, battery, escaping, real decoder and auto-hide passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

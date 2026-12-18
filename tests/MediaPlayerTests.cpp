#include "MediaPlayer.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdlib>
using namespace media;namespace fs=std::filesystem;
void check(bool v,const char* message){if(!v)throw std::runtime_error(message);}
int main(){try{char tmp[]="/tmp/rr-player-tests-XXXXXX";fs::path root=mkdtemp(tmp);auto fake=root/"mpv";std::ofstream(fake)<<R"PY(#!/usr/bin/python3
import sys,socket,os,json,time
path=next(a.split('=',1)[1] for a in sys.argv if a.startswith('--input-ipc-server='))
with open(os.environ['RR_MEDIA_TEST_LOG'],'w') as f:f.write(json.dumps(sys.argv)+'\n')
if os.environ.get('RR_MEDIA_TEST_FAIL')=='1':sys.exit(1)
s=socket.socket(socket.AF_UNIX);s.bind(path);s.listen(1);c,_=s.accept()
with c.makefile() as stream:
 for line in stream:
  value=json.loads(line)
  with open(os.environ['RR_MEDIA_TEST_LOG'],'a') as f:f.write(json.dumps(value)+'\n')
  if value['command'][0]=='loadfile':
   c.sendall(b'{"event":"end-file","reason":"stop"}\n{"event":"start-file"}\n{"event":"playback-restart"}\n')
  if value['command'][0]=='quit':break
)PY";chmod(fake.c_str(),0755);auto log=root/"log";setenv("RR_MEDIA_TEST_LOG",log.c_str(),1);
 unsetenv("DEVICE_NAME");unsetenv("RETRORUN_MPV_SOFTWARE");setenv("RETRORUN_MPV_TS_RECOVERY","1",1);unsetenv("RETRORUN_MPV_TS_THRESHOLD");
 MpvExternalPlayer p(fake);p.presentation("Channel \"quoted\" {title}");check(!p.play("ftp://bad"),"unsupported source accepted");
 const auto url="https://example.test/media?token=fixture&name=$(touch%20NO)";check(p.play(url),"spawn failed");
 auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 for(int i=0;i<10;++i){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 p.showControls();for(int i=0;i<4;++i){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(40));}p.showInformation();
 p.cycleAspect();p.cycleAspect();p.cycleAspect();p.togglePause();p.seekRelative(300);p.volume(-1);for(int i=0;i<15;++i){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 check(!p.load("ftp://bad"),"invalid replacement accepted");
 check(p.load("https://example.test/skipped"),"first replacement rejected");
 check(p.load("https://example.test/next?name=\"quoted\""),"replacement rejected");
 for(int i=0;i<30;++i){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 check(p.running() && !p.failed(),"replacement ended player");
 std::ifstream in(log);std::string text((std::istreambuf_iterator<char>(in)),{});check(text.find(url)!=std::string::npos,"URL changed");check(text.find("cycle")!=std::string::npos && text.find("seek")!=std::string::npos && text.find("volume")!=std::string::npos,"IPC commands missing");
 check(text.find("1.7777777777777777")!=std::string::npos && text.find("1.3333333333333333")!=std::string::npos && text.find("video-aspect-override\", -1")!=std::string::npos,"Aspect ratio cycle missing");
 check(text.find("skipped")==std::string::npos && text.find("loadfile")!=std::string::npos && text.find("replace")!=std::string::npos,"rapid switching was not coalesced");
 for(const auto* option:{"--cache=yes","--cache-secs=10","--cache-pause=yes","--cache-pause-initial=yes","--cache-pause-wait=2","--demuxer-max-bytes=100663296","--demuxer-max-back-bytes=4194304"})check(text.find(option)!=std::string::npos,"network buffer policy missing");
 std::size_t cycles=0,from=0;while((from=text.find("\"cycle\"",from))!=std::string::npos){++cycles;from+=7;}check(text.find("PLAYBACK CONTROLS")!=std::string::npos && cycles==1,"info/controls changed playback");
#ifdef __linux__
 check(text.find("--opengl-glfinish=yes")!=std::string::npos,"DRM/Mali synchronization guard missing");
#endif
 check(text.find("estimated-vf-fps")!=std::string::npos && text.find("frame-drop-count")!=std::string::npos && text.find("avsync")!=std::string::npos,"video statistics subscriptions missing");
 check(text.find("--demuxer-lavf-ts-discontinuity-threshold=5.000000")!=std::string::npos,"OS MPEG-TS recovery capability missing");
 check(text.find("correct-pts")==std::string::npos && text.find("audio-delay")==std::string::npos,"manual channel calibration leaked into defaults");
 check(text.find("observe_property")!=std::string::npos && text.find("osd-overlay")!=std::string::npos,"status subscription/OSD missing");
 auto at=text.find("--input-ipc-server=");check(at!=std::string::npos,"private socket missing");auto end=text.find('"',at);auto socket=text.substr(at+19,end-at-19);p.stop();check(!p.running(),"stop failed");check(!fs::exists(fs::path(socket).parent_path()),"IPC directory leaked");
 fs::remove(log);check(p.play((root/"local.mp4").string()),"local source spawn failed");
 until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 std::ifstream local(log);std::string localArgs((std::istreambuf_iterator<char>(local)),{});p.stop();check(localArgs.find("--demuxer-lavf-ts-discontinuity-threshold") == std::string::npos,"network timestamp recovery forced on local files");check(localArgs.find("--cache-pause-initial") == std::string::npos && localArgs.find("--demuxer-max-bytes=16777216")!=std::string::npos,"network prebuffer applied to local playback");
 // Invalid overrides fall back to the production threshold; local files never
 // inherit TS recovery, regardless of the last network session.
 for(const auto& example:std::initializer_list<std::pair<const char*,const char*>>{{"1.25","1.250000"},{"0","5.000000"},{"61","5.000000"},{"nan","5.000000"},{"garbage","5.000000"}}){
  setenv("RETRORUN_MPV_TS_THRESHOLD",example.first,1);fs::remove(log);check(p.play(url),"threshold fixture spawn failed");
  until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
  p.stop();std::ifstream overrideLog(log);std::string arguments((std::istreambuf_iterator<char>(overrideLog)),{});
  check(arguments.find(std::string("--demuxer-lavf-ts-discontinuity-threshold=")+example.second)!=std::string::npos,"threshold validation failed");
 }
 unsetenv("RETRORUN_MPV_TS_THRESHOLD");
#ifdef __linux__
 setenv("DEVICE_NAME","RG552",1);fs::remove(log);check(p.play(url),"RG552 stream spawn failed");
 until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 for(int i=0;i<20;++i){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 p.stop();
 std::ifstream rg552Log(log);std::string rg552Args((std::istreambuf_iterator<char>(rg552Log)),{});
 check(rg552Args.find("--vf=lavfi=[transpose=2]")!=std::string::npos &&
       rg552Args.find("--vo=drm")!=std::string::npos && rg552Args.find("--hwdec=rkmpp-copy")!=std::string::npos,
       "RG552 requires counterclockwise video rotation and MPP copy-back");
 check(rg552Args.find("frz90")!=std::string::npos,"RG552 controls must rotate with the panel");
 fs::remove(log);check(p.playWithSoftwareDecoder(url),"RG552 software fallback spawn failed");
 until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 p.stop();
 std::ifstream fallbackLog(log);std::string fallbackArgs((std::istreambuf_iterator<char>(fallbackLog)),{});
 check(fallbackArgs.find("--hwdec=no")!=std::string::npos && fallbackArgs.find("--vf=lavfi=[transpose=2]")!=std::string::npos,
       "RG552 software fallback lost its panel rotation");
 setenv("DEVICE_NAME","RG353",1);fs::remove(log);check(p.play(url),"RG353 stream spawn failed");
 until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
 while(!fs::exists(log) && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}
 p.stop();unsetenv("DEVICE_NAME");
 std::ifstream rg353Log(log);std::string rg353Args((std::istreambuf_iterator<char>(rg353Log)),{});
 check(rg353Args.find("--hwdec=no")!=std::string::npos && rg353Args.find("transpose")==std::string::npos,
       "RG353 network playback must use software decoding in its native orientation");
#endif
 setenv("RR_MEDIA_TEST_FAIL","1",1);check(p.play(url),"failure fixture spawn failed");until=std::chrono::steady_clock::now()+std::chrono::seconds(3);while(p.running() && std::chrono::steady_clock::now()<until){p.update();std::this_thread::sleep_for(std::chrono::milliseconds(10));}check(!p.running() && p.failed(),"exit failure not detected");unsetenv("RR_MEDIA_TEST_FAIL");
 MpvExternalPlayer missing(root/"absent");check(!missing.play(url),"missing executable accepted");fs::remove_all(root);std::cout<<"mpv argv/IPC, commands, cleanup and crash handling passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

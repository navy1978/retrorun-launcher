#include "ui/NativeTheme.h"
#include "ui/ScreenEffect.h"
#include <fstream>
#include <iostream>
#include <unistd.h>
void require(bool yes,const char* why){if(!yes)throw std::runtime_error(why);}
void put(const std::filesystem::path& path,const std::string& text){std::filesystem::create_directories(path.parent_path());std::ofstream(path)<<text;}
int main(){
 namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/("native-theme-"+std::to_string(getpid()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 try{
  SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0,"Effect SDL init");
  auto* surface=SDL_CreateRGBSurfaceWithFormat(0,480,320,32,SDL_PIXELFORMAT_ARGB8888);
  auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Effect renderer");
  {
   ScreenEffect effect;
   const auto pixel=[&](int x,int y){Uint32 p=0;SDL_Rect area{x,y,1,1};require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,&p,4)==0,"Effect readback");return p;};
   const auto white=[&]{SDL_SetRenderDrawColor(renderer,255,255,255,255);SDL_RenderClear(renderer);};
   white();effect.render(renderer,480,320,"off");require((pixel(240,160)&0xffffff)==0xffffff,"Off altered the image");
   effect.render(renderer,480,320,"scanlines");const auto bright=pixel(240,160)&255,dark=pixel(240,161)&255;
   require(bright>dark && dark>150,"Scanlines must alternate without blacking out text");
   white();effect.render(renderer,480,320,"crt");const auto centre=pixel(240,160),edge=pixel(0,0);
   require((centre&255)>(edge&255),"CRT vignette missing");
   require(((centre>>16)&255)>(centre&255),"CRT RGB grille missing");
   white();effect.render(renderer,480,320,"off");require((pixel(240,161)&0xffffff)==0xffffff,"Disabling effects retained a mask");
   effect.clear();white();effect.render(renderer,480,320,"scanlines");require((pixel(240,161)&255)==dark,"Effect failed after renderer cache reset");
  }
  SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();
  for(const auto viewport:{SDL_Point{480,320},SDL_Point{640,480},SDL_Point{960,544},SDL_Point{1280,720},SDL_Point{1920,1152}}){
   const auto normal=responsiveThemeMetrics({},viewport.x,viewport.y),big=responsiveThemeMetrics({},viewport.x,viewport.y,true);
   require(normal.heading>normal.menu && normal.menu>normal.secondary && normal.secondary>normal.footer,"Responsive type hierarchy collapsed");
   require(normal.menu<big.menu && normal.secondary<big.secondary,"Normal must be more compact than Bigger at every resolution");
   require(normal.menu>=14 && normal.footer>=10,"Compact typography became unreadable");
   require(normal.menu<viewport.y/8,"Typography consumed excessive vertical space");
  }
  const auto compact=responsiveThemeMetrics({},480,320,true);
  require(compact.heading==22 && compact.menu==18 && compact.secondary==16 && compact.footer==13,"P/M font adjustment");
  require(responsiveThemeMetrics({},640,480,true).menu==20,"MP fonts changed");
  const auto bundled=root/"bundled",user=root/"user";NativeThemeRepository themes(bundled,user);
  require(themes.load("default").id=="default","Missing old manifest must preserve default");
  put(bundled/"default/theme.xml","<theme version='1' name='Default'><colors focus='#C30019' active='#FFCD40'/></theme>");
  const auto normal=themes.load("default");require(sameColor(normal.colors.focus,defaultThemeColors.focus) && sameColor(normal.colors.active,defaultThemeColors.active),"Default red/gold changed");
  put(bundled/"contrast/theme.xml","<theme version='1' name='Contrast'><colors text='#FFFFFF' overlay='#01020380'/></theme>");
  const auto contrast=themes.load("contrast");require(contrast.colors.text.r==255 && contrast.colors.overlay.a==128,"Palette parsing/alpha");
  require(sameColor(contrast.colors.active,defaultThemeColors.active),"Missing semantic token must inherit default");
  put(user/"contrast/theme.xml","<theme version='1' name='User contrast'><colors text='#112233'/></theme>");
  require(themes.load("contrast").colors.text.r==17,"Writable theme must override bundled theme");
  require(themes.list().size()==2 && themes.list()[0].id=="default","Deduplication/default order");
  for(const char* invalid:{"<theme version='2'/>","<theme version='1'><colors text='red'/></theme>","<theme version='1'><colors typo='#ffffff'/></theme>","broken"}){
   put(user/"contrast/theme.xml",invalid);bool rejected=false;try{themes.load("contrast");}catch(...){rejected=true;}
   require(rejected && themes.list().size()==1,"Invalid override must not masquerade as applied bundled theme");
  }
  put(user/"contrast/theme.xml",std::string(65537,'x'));bool rejected=false;try{themes.load("contrast");}catch(...){rejected=true;}require(rejected,"Oversize manifest");
  for(const char* id:{"../escape","/absolute","bad.name",""}){bool rejected=false;try{themes.load(id);}catch(...){rejected=true;}require(rejected,"Theme path traversal accepted");}
  put(user/"styled/theme.xml","<theme version='1' name='Styled'><typography menu='23' secondary='18' font='fonts/main.ttf'/><layout rowGap='5' contentInset='0.10' illustrationWidth='0.35'/><assets><asset name='icons/systems/gb.png' path='gb.png'/></assets></theme>");
  const auto styled=themes.load("styled");require(styled.metrics.menu==23 && styled.metrics.rowGap==5 && styled.metrics.font=="fonts/main.ttf","Typography/layout missing");
  require(styled.assets.at("icons/systems/gb.png")==user/"styled/gb.png","Asset mapping missing");
  for(const char* invalid:{"<typography menu='99'/>","<typography font='../secret'/>","<layout contentInset='nan'/>","<assets><asset name='ok.png' path='../secret'/></assets>"}){
   put(user/"invalid/theme.xml",std::string("<theme version='1'>")+invalid+"</theme>");bool rejected=false;try{themes.load("invalid");}catch(...){rejected=true;}require(rejected,"Unsafe/unreadable style accepted");
  }
  put(user/"audio/theme.xml","<theme version='1'><audio inheritSounds='false'><track id='night' label='Night' path='music/night.ogg'/></audio></theme>");
  const auto audio=themes.load("audio");
  require(!audio.inheritSounds && audio.tracks.size()==1 && audio.tracks.front().path==user/"audio/music/night.ogg","Custom soundtrack or sound isolation missing");
  put(user/"audio/theme.xml","<theme version='1'><audio><track id='invalid' label='Invalid' path='../invalid.ogg'/></audio></theme>");
  bool rejectedTrack=false;try{themes.load("audio");}catch(...){rejectedTrack=true;}
  require(rejectedTrack,"Soundtrack accepted a path outside the theme");
  const auto selected=root/"selected",fallback=root/"fallback";fs::create_directories(selected);fs::create_directories(fallback);
  auto* image=SDL_CreateRGBSurfaceWithFormat(0,4,4,32,SDL_PIXELFORMAT_RGBA32);require(image,"Image fixture allocation");
  SDL_FillRect(image,nullptr,SDL_MapRGBA(image->format,12,34,56,255));require(IMG_SavePNG(image,(fallback/"icon.png").c_str())==0,"Image fixture write");SDL_FreeSurface(image);
  put(selected/"icon.png","corrupt image");configureThemeAssets({selected,fallback});
  image=loadThemeImage("icon.png");require(image && image->w==4,"Corrupted theme image must fall back to valid asset");SDL_FreeSurface(image);
  require(themeAssetCandidates("../secret").empty(),"Asset traversal accepted");
  const auto first=themeAssetCandidates("icon.png");fs::remove(selected/"icon.png");
  require(themeAssetCandidates("icon.png")==first,"Unchanged asset lookup must use cached paths, not rescan");
  put(user/"blue/theme.xml","<theme version='1' name='Blue'><artwork neon='#3399FF'/></theme>");
  const auto blue=themes.load("blue");require(blue.neon.b==255 && blue.neon.g==153 && blue.neon.a==255,"Neon manifest missing");
  put(user/"invalid/theme.xml","<theme version='1'><artwork neon='#3399FF80'/></theme>");
  bool badNeon=false;try{themes.load("invalid");}catch(...){badNeon=true;}require(badNeon,"Partial tint alpha accepted");
  image=SDL_CreateRGBSurfaceWithFormat(0,4,1,32,SDL_PIXELFORMAT_RGBA32);require(image,"Neon fixture");
  const Uint8 fixture[16]={220,30,30,90,200,200,200,255,20,180,40,255,255,0,0,0};
  std::copy(fixture,fixture+16,static_cast<Uint8*>(image->pixels));
  fs::create_directories(fallback/"systems/test");
  require(!IMG_SavePNG(image,(fallback/"systems/test/console.png").c_str()),"Neon artwork fixture write");
  require(!IMG_SavePNG(image,(fallback/"logo.png").c_str()),"Neon logo fixture write");
  image=recolorNeonArtwork(image,blue.neon);const auto* tinted=static_cast<Uint8*>(image->pixels);
  require(tinted[0]==68 && tinted[1]==144 && tinted[2]==220 && tinted[3]==90,"Neon color/alpha conversion");
  require(std::equal(fixture+4,fixture+16,tinted+4),"Neutral, non-red or transparent pixels modified");SDL_FreeSurface(image);
  image=SDL_CreateRGBSurfaceWithFormat(0,4,1,32,SDL_PIXELFORMAT_RGBA32);
  std::copy(fixture,fixture+16,static_cast<Uint8*>(image->pixels));
  image=recolorNeonArtwork(image,{255,255,255,255});
  const auto* gray=static_cast<Uint8*>(image->pixels);
  for(int i=0;i<4;++i)require(gray[i*4]==gray[i*4+1] && gray[i*4+1]==gray[i*4+2] && gray[i*4+3]==fixture[i*4+3],"Monochrome artwork must preserve alpha and remove all hues");
  SDL_FreeSurface(image);
  configureThemeAssets({fallback},{},blue.neon);
  image=loadThemeImage("systems/test/console.png");require(image && static_cast<Uint8*>(image->pixels)[2]==220,"Illustration not recolored");SDL_FreeSurface(image);
  image=loadThemeImage("logo.png");auto* raw=SDL_ConvertSurfaceFormat(image,SDL_PIXELFORMAT_RGBA32,0);require(raw && std::equal(fixture,fixture+16,static_cast<Uint8*>(raw->pixels)),"Original logo altered");SDL_FreeSurface(raw);SDL_FreeSurface(image);
  configureThemeAssets({fallback});image=loadThemeImage("systems/test/console.png");raw=SDL_ConvertSurfaceFormat(image,SDL_PIXELFORMAT_RGBA32,0);require(raw && std::equal(fixture,fixture+16,static_cast<Uint8*>(raw->pixels)),"Switching back retained tint");SDL_FreeSurface(raw);SDL_FreeSurface(image);
  for(const char* id:{"default","neon-green","neon-blue"}){
   NativeTheme neon;neon.id=id;neon.colors.focus={12,110,210,255};neon.colors.heading={20,140,240,255};neon.neon={20,140,240,255};
   const auto accessible=withHighContrast(neon,true);
   require(sameColor(accessible.colors.focus,neon.colors.focus) && sameColor(accessible.colors.heading,neon.colors.heading) && sameColor(accessible.neon,neon.neon),"Contrast must preserve theme accents and artwork tint");
   require(accessible.colors.text.r==255 && accessible.colors.background.r==8,"Contrast neutral palette missing");
  }
  put(bundled/"high-contrast/theme.xml","<theme version='1' name='Legacy'/>");
  put(bundled/"art-book-water-native/theme.xml","<theme version='1' name='Legacy adapter'/>");
  for(const auto& option:themes.list())require(option.id!="high-contrast" && option.id!="art-book-water-native","Retired choices leaked into theme picker");
  NativeTheme lcd;lcd.highContrastOwn=true;lcd.colors.background={155,188,15,255};
  require(sameColor(withHighContrast(lcd,true).colors.background,lcd.colors.background),"Intrinsic LCD contrast was replaced by a dark palette");
  configureThemeAssets({});
  std::cout<<"Native theme manifests, semantic defaults, user precedence, bounded invalid XML and identifiers passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

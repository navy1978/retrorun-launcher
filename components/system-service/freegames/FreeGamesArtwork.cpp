#include "FreeGames.h"
#include "ui/FileImage.h"
#include "../NewEntry.h"
#include "config/GamelistParser.h"
#include "library/RomScanner.h"
#include <algorithm>
#include <SDL_image.h>
#include <cmath>
#include <memory>
#include <fcntl.h>
#include <unistd.h>
namespace free_games {
// Owned by the service process, never the UI renderer. FileImage bounds decode
// before SDL_image sees the file; output is at most 512px on its longest side.
std::string frameArtwork(const Entry& entry,const System& system,const std::filesystem::path& config,const std::filesystem::path& content,const std::string& original){
 namespace fs=std::filesystem;
 std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> source(readFileImage(content/original),SDL_FreeSurface);
 if(!source)throw std::runtime_error("Invalid catalog artwork");
 auto* rgba=SDL_ConvertSurfaceFormat(source.get(),SDL_PIXELFORMAT_RGBA32,0);if(!rgba)throw std::runtime_error("Cannot convert catalog artwork");source.reset(rgba);
 double aspect=entry.coverWidth>0?double(entry.coverWidth)/entry.coverHeight:1.;
 // Prefer a real existing system cover, just as the shared artwork resolver
 // does. Ignore our managed screenshots/derivatives as shape references.
 const auto metadata=GamelistParser().parse(RomScanner::resolveRomPath(system,config)/"gamelist.xml");std::vector<std::string> references;
 for(const auto& item:metadata)if(!item.second.image.empty() && item.second.image.find("RETROrun-")==std::string::npos)references.push_back(item.second.image);
 std::sort(references.begin(),references.end());unsigned attempts=0;
 for(const auto& reference:references){if(++attempts>8)break;std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> existing(readFileImage(reference),SDL_FreeSurface);if(existing){aspect=double(existing->w)/existing->h;break;}}
 aspect=std::clamp(aspect,.25,4.);

 const int width=aspect>=1?512:std::max(1,int(std::lround(512*aspect))),height=aspect<=1?512:std::max(1,int(std::lround(512/aspect)));
 std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> output(SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_RGBA32),SDL_FreeSurface);
 if(!output)throw std::runtime_error("Cannot allocate cover frame");
 SDL_FillRect(output.get(),nullptr,SDL_MapRGBA(output->format,8,8,10,255));
 const double scale=std::min(double(width)/source->w,double(height)/source->h);
 SDL_Rect image{0,0,std::max(1,int(std::lround(source->w*scale))),std::max(1,int(std::lround(source->h*scale)))};image.x=(width-image.w)/2;image.y=(height-image.h)/2;
 SDL_SetSurfaceBlendMode(source.get(),SDL_BLENDMODE_BLEND);
 if(SDL_BlitScaled(source.get(),nullptr,output.get(),&image))throw std::runtime_error("Cannot fit catalog artwork");
 const std::string name="RETROrun-COVER.png";auto pattern=(content/".retrorun-cover.XXXXXX").string();int descriptor=mkstemp(pattern.data());if(descriptor<0)throw std::runtime_error("Cannot save framed artwork");close(descriptor);
 struct Cleanup{std::string path;~Cleanup(){unlink(path.c_str());}}cleanup{pattern};
 if(IMG_SavePNG(output.get(),pattern.c_str()))throw std::runtime_error("Cannot encode framed artwork");
 descriptor=open(pattern.c_str(),O_RDONLY|O_CLOEXEC);if(descriptor<0)throw std::runtime_error("Cannot save framed artwork");const int synced=fsync(descriptor);close(descriptor);if(synced)throw std::runtime_error("Cannot save framed artwork");
 descriptor=open(content.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(descriptor<0)throw std::runtime_error("Cannot publish framed artwork");const int published=publishNewEntry(descriptor,fs::path(pattern).filename().c_str(),descriptor,name.c_str());close(descriptor);if(published)throw std::runtime_error("Existing cover was preserved");return name;
}
}

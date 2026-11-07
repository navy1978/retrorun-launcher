#pragma once
#include "model/Game.h"
#include <filesystem>
#include <pugixml.hpp>
#include <optional>
namespace free_game_index {
inline bool relative(const std::string& text){
 if(text.empty() || text.size()>512 || text.front()=='/' || text.find_first_of("\\:\r\n")!=std::string::npos)return false;
 for(const auto& p:std::filesystem::path(text))if(p=="." || p==".." || p.empty() || p.string().front()=='.')return false;return true;
}
inline std::optional<Game> game(const std::filesystem::path& root,pugi::xml_node item){
 namespace fs=std::filesystem;const std::string file=item.attribute("file").value();if(!relative(file))return {};
 auto path=root;std::error_code error;for(const auto& part:fs::path(file)){path/=part;if(fs::is_symlink(fs::symlink_status(path,error)) || error)return {};}
 if(!fs::is_regular_file(path,error) || error)return {};
 Game g;g.path=fs::absolute(path).lexically_normal().string();g.name=item.attribute("title").value();g.description=item.child("description").text().as_string();g.developer=item.attribute("developer").value();g.genre=item.attribute("genre").value();g.metadataState=MetadataState::Partial;
 const std::string image=item.attribute("image").value();if(relative(image)){auto media=root;bool safe=true;for(const auto& part:fs::path(image)){media/=part;if(fs::is_symlink(fs::symlink_status(media,error)) || error){safe=false;break;}}if(safe && fs::is_regular_file(media,error) && !error){g.image=fs::absolute(media).lexically_normal().string();g.artworkOrigin=ArtworkOrigin::Original;}}
 return g;
}
inline bool load(pugi::xml_document& document,const std::filesystem::path& root){
 namespace fs=std::filesystem;std::error_code error;const auto path=root/"Free Games/.retrorun-free-games.xml";
 return !fs::is_symlink(fs::symlink_status(root/"Free Games",error)) && !fs::is_symlink(fs::symlink_status(path,error)) && fs::is_regular_file(path,error) && fs::file_size(path,error)<=1024*1024 && !error && document.load_file(path.c_str()) && document.child("freeGames");
}
}

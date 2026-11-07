#pragma once
#include "model/Game.h"
#include "artwork/VintageCover.h"
#include <list>
#include <memory>
#include <string_view>

// UI-thread-only ownership. A current entry pins its texture across eviction.
// Three list views have at most 12 MiB of cached cover textures in total.
class ArtworkTextureCache {
public:
    struct Texture {
        SDL_Texture* value=nullptr;std::string key;bool generated=false;std::size_t bytes=0;
        ~Texture(){SDL_DestroyTexture(value);}
    };
    using Handle=std::shared_ptr<Texture>;
    Handle find(const Game& game,std::string_view system={}){
        for(auto it=items_.begin();it!=items_.end();++it)if(matches(*it,game,system)){
            auto result=it->texture;items_.splice(items_.begin(),items_,it);return result;
        }
        return {};
    }
    Handle put(SDL_Renderer* renderer,const Game& game,const vintage::Result& result,std::string_view system={}){
        auto old=find(game,system);if(old && old->key==result.key)return old;
        if(!result.surface || result.surface->w>512 || result.surface->h>512)return old;
        Handle texture;
        for(const auto& entry:items_)if(entry.texture->key==result.key){texture=entry.texture;break;}
        if(!texture){
            auto* raw=SDL_CreateTextureFromSurface(renderer,result.surface.get());if(!raw)return old;
            texture=std::make_shared<Texture>();texture->value=raw;texture->key=result.key;texture->generated=result.generated;
            texture->bytes=std::size_t(result.surface->w)*result.surface->h*4;
        }
        for(auto it=items_.begin();it!=items_.end();)if(matches(*it,game,system)){bytes_-=it->texture->bytes;it=items_.erase(it);}else ++it;
        items_.push_front({game.path,game.name,std::string(system.empty()?std::string_view(game.systemId):system),game.image,game.logicalRoot,game.relativePath,texture});bytes_+=texture->bytes;
        while((bytes_>budget || items_.size()>32) && items_.size()>1){bytes_-=items_.back().texture->bytes;items_.pop_back();}
        return texture;
    }
    void clear(){items_.clear();bytes_=0;}
    std::size_t bytes()const{return bytes_;}
    static constexpr std::size_t budget=4*1024*1024;
private:
    struct Entry{std::string path,title,system,image,root,relative;Handle texture;};
    static bool matches(const Entry& entry,const Game& game,std::string_view system){return entry.path==game.path && entry.title==game.name && entry.system==(system.empty()?std::string_view(game.systemId):system) && entry.image==game.image && entry.root==game.logicalRoot && entry.relative==game.relativePath;}
    std::list<Entry> items_;std::size_t bytes_=0;
};

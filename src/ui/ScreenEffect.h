#pragma once
#include <SDL.h>
#include <algorithm>
#include <string>
#include <vector>
// Cached modulation texture: scanlines and the same RGB grille/vignette as
// FE's software CRT effect. No framebuffer readback or idle animation loop.
class ScreenEffect {
#if SDL_VERSION_ATLEAST(2,0,18)
    SDL_Texture* scene_=nullptr;SDL_Texture* previous_=nullptr;bool capturing_=false;
    int sceneWidth_=0,sceneHeight_=0;
    std::vector<SDL_Vertex> vertices_;std::vector<int> indices_;
#endif
    SDL_Texture* mask_=nullptr;int width_=0,height_=0;std::string mode_;
public:
    ~ScreenEffect(){clear();}
    void clear(){
        SDL_DestroyTexture(mask_);mask_=nullptr;width_=height_=0;mode_.clear();
#if SDL_VERSION_ATLEAST(2,0,18)
        SDL_DestroyTexture(scene_);scene_=nullptr;capturing_=false;sceneWidth_=sceneHeight_=0;vertices_.clear();indices_.clear();
#endif
    }
    void begin(SDL_Renderer* renderer,int width,int height,const std::string& mode){
#if SDL_VERSION_ATLEAST(2,0,18)
        if(mode!="crt" || !SDL_RenderTargetSupported(renderer))return;
        if(!scene_ || sceneWidth_!=width || sceneHeight_!=height){
            SDL_DestroyTexture(scene_);scene_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,width,height);
            if(!scene_)return;SDL_SetTextureBlendMode(scene_,SDL_BLENDMODE_NONE);SDL_SetTextureScaleMode(scene_,SDL_ScaleModeLinear);
            sceneWidth_=width;sceneHeight_=height;vertices_.clear();indices_.clear();
            constexpr int columns=32,rows=24;
            for(int y=0;y<=rows;++y)for(int x=0;x<=columns;++x){
                const float u=float(x)/columns,v=float(y)/rows,sx=2*u-1,sy=2*v-1;
                float dx=sx,dy=sy;
                // Invert FE's radial warp once per mesh, not once per pixel/frame.
                for(int n=0;n<6;++n){const float radial=1+.05f*(dx*dx+dy*dy);dx=sx/radial;dy=sy/radial;}
                vertices_.push_back({{(dx+1)*width/2,(dy+1)*height/2},{255,255,255,255},{u,v}});
                if(x<columns && y<rows){const int a=y*(columns+1)+x,b=a+1,c=a+columns+1,d=c+1;indices_.insert(indices_.end(),{a,b,c,b,d,c});}
            }
        }
        previous_=SDL_GetRenderTarget(renderer);capturing_=SDL_SetRenderTarget(renderer,scene_)==0;
#else
        (void)renderer;(void)width;(void)height;(void)mode;
#endif
    }
    void render(SDL_Renderer* renderer,int width,int height,const std::string& mode){
#if SDL_VERSION_ATLEAST(2,0,18)
        if(capturing_){
            SDL_SetRenderTarget(renderer,previous_);capturing_=false;
            SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
            if(SDL_RenderGeometry(renderer,scene_,vertices_.data(),int(vertices_.size()),indices_.data(),int(indices_.size()))!=0)SDL_RenderCopy(renderer,scene_,nullptr,nullptr);
        }
#endif
        if(mode=="off")return;
        if(!mask_ || width_!=width || height_!=height || mode_!=mode){
            SDL_DestroyTexture(mask_);mask_=nullptr;if(width<1 || height<1 || width>8192 || height>8192)return;
            std::vector<Uint32> pixels(std::size_t(width)*height);
            for(int y=0;y<height;++y)for(int x=0;x<width;++x){
                float gain=y%2?.68f:1.f;
                if(mode=="crt"){
                    const float nx=width>1?2.f*x/(width-1)-1:0,ny=height>1?2.f*y/(height-1)-1:0;
                    gain*=std::max(.62f,1.f-.18f*(nx*nx+ny*ny));
                }
                unsigned channels[3];for(int c=0;c<3;++c)channels[c]=unsigned(255*gain*(mode=="crt" && x%3!=c?.93f:1.f));
                pixels[std::size_t(y)*width+x]=0xff000000u|(channels[0]<<16)|(channels[1]<<8)|channels[2];
            }
            mask_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,width,height);
            if(!mask_)return;
            if(SDL_UpdateTexture(mask_,nullptr,pixels.data(),width*4)!=0 || SDL_SetTextureBlendMode(mask_,SDL_BLENDMODE_MOD)!=0){SDL_DestroyTexture(mask_);mask_=nullptr;return;}
            width_=width;height_=height;mode_=mode;
        }
        SDL_RenderCopy(renderer,mask_,nullptr,nullptr);
    }
};

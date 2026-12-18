#pragma once
#include "UiViewport.h"
#include "ThemeAssets.h"
#include <SDL.h>
#include "TextRenderer.h"
#include "ResponsiveCase.h"
#include "CoverReflection.h"
#include "CoverGloss.h"
#include "model/ThemeOptions.h"
#include "i18n/Messages.h"
#include <algorithm>

inline SDL_Rect fittedArtworkRect(const SDL_Rect& bounds, int width, int height)
{
    if (bounds.w<=0 || bounds.h<=0 || width<=0 || height<=0) return {bounds.x,bounds.y,0,0};
    const float scale=std::min(static_cast<float>(bounds.w)/width,static_cast<float>(bounds.h)/height);
    SDL_Rect dest{0,bounds.y,static_cast<int>(width*scale),static_cast<int>(height*scale)};
    dest.x=bounds.x+(bounds.w-dest.w)/2;
    return dest;
}

inline void drawArtworkFrame(SDL_Renderer* renderer, const SDL_Rect& picture)
{
    SDL_Rect frame{picture.x-2,picture.y-2,picture.w+4,picture.h+4};
    SDL_SetRenderDrawColor(renderer,150,150,155,255);
    SDL_RenderDrawRect(renderer,&frame);
}

inline SDL_Rect drawFramedImage(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect& bounds,
                                bool framed = true)
{
    int width=0,height=0;
    if (bounds.w<=0 || bounds.h<=0 || !texture ||
        SDL_QueryTexture(texture,nullptr,nullptr,&width,&height)!=0 || width<=0 || height<=0)
        return {bounds.x,bounds.y,0,0};
    const auto dest=fittedArtworkRect(bounds,width,height);
    if (dest.w<=0 || dest.h<=0 || SDL_RenderCopy(renderer,texture,nullptr,&dest)!=0)
        return {bounds.x,bounds.y,0,0};
    if (framed) drawArtworkFrame(renderer,dest);
    return dest;
}

// Native missing-image state. Two lazy text entries, no image asset or owned
// font. Geometry is relative to the caller's artwork bounds, never the screen.
class FramedImage {
public:
    explicit FramedImage(bool uniform=false):uniform_(uniform){}
    void setAnimationsEnabled(bool enabled){reflection_.setEnabled(enabled);}
    bool updateReflection(Uint32 now,bool visible){return reflection_.update(now,visible);}
    bool reflectionMoving()const{return reflection_.moving();}
    void resetReflection(){reflection_.reset();}
    SDL_Rect draw(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect& available, TTF_Font* font, SDL_Point referenceSize = {0,0}, bool /*synthetic*/ = false, int outputHeightHint=0, SDL_Color accent = defaultThemeColors.focus) {
        reflection_.available(texture!=nullptr);
        if(style_==CoverStyle::Case && available.w>0 && available.h>0) {
            if(available.w<=16 || available.h<=16) {
                if(uniform_)return copyCover(renderer,texture,available)?available:drawMissing(renderer,available,font,false);
                const auto tiny=drawFramedImage(renderer,texture,available,false);
                if(tiny.w>0 && tiny.h>0)return tiny;
                const auto fallback=referenceSize.x>0 && referenceSize.y>0?fittedArtworkRect(available,referenceSize.x,referenceSize.y):available;
                return drawMissing(renderer,fallback,font,false);
            }
            int outputWidth=0,outputHeight=0;getUiViewportSize(renderer,&outputWidth,&outputHeight);
            const int margin=std::min({case_.margin(outputHeightHint>0?outputHeightHint:outputHeight),available.w/4,available.h/4});
            const SDL_Rect inner{available.x+margin,available.y+margin,available.w-2*margin,available.h-2*margin};
            int width=0,height=0;
            const bool loaded=texture && SDL_QueryTexture(texture,nullptr,nullptr,&width,&height)==0 && width>0 && height>0;
            const auto picture=uniform_?inner:loaded?fittedArtworkRect(inner,width,height):
                referenceSize.x>0 && referenceSize.y>0?fittedArtworkRect(inner,referenceSize.x,referenceSize.y):inner;
            const auto neon=themeAssetContext().neon;
            const auto tint=neon.a?neon:accent;
            if(tint.r!=caseTint_.r || tint.g!=caseTint_.g || tint.b!=caseTint_.b || !caseTint_.a){
                caseTint_={tint.r,tint.g,tint.b,255};
                case_.setTheme({{tint.r,tint.g,tint.b,125},{tint.r,tint.g,tint.b,220},6,false});
            }
            const auto visual=case_.prepare(renderer,picture,std::max(1,margin-2));
            if(!loaded || !copyCover(renderer,texture,picture))drawMissing(renderer,picture,font,false);
            if(loaded)reflection_.draw(renderer,picture);
            if(loaded)CoverGloss::draw(renderer,picture);
            case_.draw(renderer);
            return visual;
        }
        const auto& bounds=available;
        // Custodia trasparente anche in modalita' piatta: ombra appena percettibile,
        // copertina invariata, riflesso del vetro, poi la cornice sottile esistente.
        const bool cover=texture!=nullptr;
        if(cover && bounds.w>0 && bounds.h>0) {
            SDL_BlendMode oldMode;SDL_GetRenderDrawBlendMode(renderer,&oldMode);
            Uint8 pr=0,pg=0,pb=0,pa=0;SDL_GetRenderDrawColor(renderer,&pr,&pg,&pb,&pa);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer,0,0,0,40);
            int width=0,height=0;SDL_QueryTexture(texture,nullptr,nullptr,&width,&height);
            const auto fitted=uniform_?bounds:fittedArtworkRect(bounds,width,height);
            const SDL_Rect shade{fitted.x+2,fitted.y+2,fitted.w,fitted.h};SDL_Rect clipped{};
            if(SDL_IntersectRect(&shade,&bounds,&clipped))SDL_RenderFillRect(renderer,&clipped);
            SDL_SetRenderDrawColor(renderer,pr,pg,pb,pa);
            SDL_SetRenderDrawBlendMode(renderer,oldMode);
        }
        const auto picture=uniform_?(copyCover(renderer,texture,bounds)?bounds:SDL_Rect{}):
            drawFramedImage(renderer,texture,bounds,false);
        if (picture.w>0 && picture.h>0) {
            reflection_.draw(renderer,picture);
            if(cover)CoverGloss::draw(renderer,picture);
            drawArtworkFrame(renderer,picture);
            return picture;
        }
        if (bounds.w<=0 || bounds.h<=0) return {bounds.x,bounds.y,0,0};
        const SDL_Rect fallback=!uniform_ && referenceSize.x>0 && referenceSize.y>0
            ? fittedArtworkRect(bounds,referenceSize.x,referenceSize.y) : bounds;
        return drawMissing(renderer,fallback,font);
    }
    void setCoverStyle(CoverStyle style) { style_=style; }
    void setCaseTheme(const CoverCaseTheme& theme) { case_.setTheme(theme); }
    void clear() {
        case_.clear();reflection_.available(false);reflection_.reset();
        first_.clear(); second_.clear(); font_=nullptr; width_=height_=0;
    }
private:
    bool copyCover(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect& picture)const{
        if(!texture || picture.w<=0 || picture.h<=0)return false;
        if(!uniform_)return SDL_RenderCopy(renderer,texture,nullptr,&picture)==0;
        int width=0,height=0;
        if(SDL_QueryTexture(texture,nullptr,nullptr,&width,&height)!=0 || width<=0 || height<=0)return false;
        // One physical cover size, with a centered crop for artwork of a different aspect ratio.
        const int cropWidth=static_cast<int>(std::clamp(1LL*height*picture.w/picture.h,1LL,1LL*width));
        const int cropHeight=static_cast<int>(std::clamp(1LL*width*picture.h/picture.w,1LL,1LL*height));
        const SDL_Rect source{(width-cropWidth)/2,(height-cropHeight)/2,cropWidth,cropHeight};
        return SDL_RenderCopy(renderer,texture,&source,&picture)==0;
    }
    bool uniform_;
    SDL_Rect drawMissing(SDL_Renderer* renderer,const SDL_Rect& bounds,TTF_Font* font,bool framed=true) {
        if (bounds.w<=0 || bounds.h<=0) return bounds;
        if (bounds.w!=width_ || bounds.h!=height_ || font!=font_ || language_!=Messages::language())
            prepare(bounds.w,bounds.h,font);
        SDL_SetRenderDrawColor(renderer,0,0,0,255);
        SDL_RenderFillRect(renderer,&bounds);
        if(framed) drawArtworkFrame(renderer,bounds);
        SDL_SetRenderDrawColor(renderer,235,235,240,255);
        if (icon_.w>=5 && icon_.h>=5) {
            const SDL_Rect icon{bounds.x+icon_.x,bounds.y+icon_.y,icon_.w,icon_.h};
            SDL_RenderDrawRect(renderer,&icon);
            const SDL_Point mountains[]={{icon.x+1,icon.y+icon.h-3},
                {icon.x+icon.w/3,icon.y+icon.h/2},
                {icon.x+icon.w/2,icon.y+icon.h*2/3},
                {icon.x+icon.w*2/3,icon.y+icon.h/3},
                {icon.x+icon.w-2,icon.y+icon.h-3}};
            SDL_RenderDrawLines(renderer,mountains,5);
            const int sunSize=std::max(1,std::min(icon.w,icon.h)/10);
            SDL_Rect sun{icon.x+icon.w/5,icon.y+icon.h/5,sunSize,sunSize};
            SDL_RenderFillRect(renderer,&sun);
            SDL_SetRenderDrawColor(renderer,195,0,25,255);
            SDL_RenderDrawLine(renderer,icon.x+1,icon.y+icon.h-2,icon.x+icon.w-2,icon.y+1);
        }
        if (lines_>0) first_.draw(renderer,font,tr("NO IMAGE"),bounds.x+bounds.w/2,
                                bounds.y+firstY_,255,textWidth_,lineHeight_);
        if (lines_>1) second_.draw(renderer,font,tr("AVAILABLE"),bounds.x+bounds.w/2,
                                 bounds.y+secondY_,255,textWidth_,lineHeight_);
        return bounds;
    }
    void prepare(int width,int height,TTF_Font* font) {
        if (font_!=font || language_!=Messages::language()) { first_.clear(); second_.clear(); }
        width_=width; height_=height; font_=font; language_=Messages::language();
        const int padding=std::max(1,std::min(width,height)/12);
        const int innerWidth=std::max(0,width-2*padding), innerHeight=std::max(0,height-2*padding);
        textWidth_=innerWidth;
        const int gap=std::max(1,std::min(innerWidth,innerHeight)/16);
        const int iconWidth=std::min(innerWidth,innerHeight)/2;
        const int iconHeight=iconWidth*3/4;
        lines_=0;
        lineHeight_=font?TTF_FontHeight(font):0;
        int firstWidth=0,firstHeight=0,secondWidth=0,secondHeight=0;
        if (font && TTF_SizeUTF8(font,tr("NO IMAGE"),&firstWidth,&firstHeight)==0 &&
            TTF_SizeUTF8(font,tr("AVAILABLE"),&secondWidth,&secondHeight)==0 && firstHeight>0 && secondHeight>0) {
            const auto fits=[&](int w,int h) {
                return w<=innerWidth && h<=lineHeight_;
            };
            if (fits(firstWidth,firstHeight) && iconHeight+gap+lineHeight_<=innerHeight) {
                lines_=1;
                if (fits(secondWidth,secondHeight) && iconHeight+gap+2*lineHeight_+gap<=innerHeight) lines_=2;
            }
        }
        const int contentHeight=iconHeight+(lines_?gap+lines_*lineHeight_+(lines_-1)*gap:0);
        icon_={(width-iconWidth)/2,(height-contentHeight)/2,iconWidth,iconHeight};
        firstY_=icon_.y+iconHeight+gap+lineHeight_/2;
        secondY_=firstY_+lineHeight_+gap;
    }
    CoverStyle style_=CoverStyle::Flat;
    SDL_Color caseTint_{};
    ResponsiveCase case_;
    CoverReflection reflection_;
    CenteredText first_,second_;
    TTF_Font* font_=nullptr;
    std::string language_;
    int width_=0,height_=0,lines_=0,textWidth_=0,lineHeight_=0,firstY_=0,secondY_=0;
    SDL_Rect icon_{};
};

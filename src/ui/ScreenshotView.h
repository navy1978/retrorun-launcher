#pragma once
#include "SectionHeading.h"
#include "library/ScreenshotCatalog.h"
#include "model/DateTimeOptions.h"
#include "FramedImage.h"
#include <array>

// One decoded/downsized image texture, plus bounded visible text. No scanning or
// decoding on unchanged frames; all input comes through Application's dispatcher.
class ScreenshotView {
public:
    ~ScreenshotView(){shutdown();}
    bool initialize();
    void reloadThemeFonts(){if(font_){shutdown();initialize();}}
    void setThemeColors(const ThemeColors& colors){colors_=colors;for(auto& text:text_)text.clear();}
    void refresh(const std::vector<std::filesystem::path>& roots);
    void previous();
    void next();
    void toggleExpanded(){if(!catalog_.entries.empty()){expanded_=!expanded_;zoom_=panX_=panY_=0;}}
    void zoom(int direction);
    void pan(int x,int y);
    bool zoomed()const{return expanded_ && zoom_>0;}
    bool expanded()const{return expanded_;}
    const ScreenshotEntry* selected()const{return selected_<catalog_.entries.size()?&catalog_.entries[selected_]:nullptr;}
    bool loaded()const{return loaded_;}
    void collapse(){expanded_=false;zoom_=panX_=panY_=0;}
    void resetSelection(){expanded_=false;if(selected_){selected_=0;clearTextures();}}
    void setClockStyle(bool clock,DateFormat format){clock24Hour_=clock;dateFormat_=format;detailsDirty_=true;}
    void render(SDL_Renderer* renderer,int width,int height);
    void clearTextures();
    void shutdown();
private:
    SectionHeading heading_;
    void move(int direction);
    void loadImage(SDL_Renderer* renderer,int width,int height);
    void prepareDetails();
    ThemeColors colors_=defaultThemeColors;
    ScreenshotCatalog catalog_;
    std::size_t selected_=0;
    SDL_Texture* image_=nullptr;
    bool attempted_=false,loaded_=false,expanded_=false,detailsDirty_=true;
    int zoom_=0,panX_=0,panY_=0;
    int imageWidth_=0,imageHeight_=0,viewportWidth_=0,viewportHeight_=0;
    TTF_Font* font_=nullptr;
    std::array<CenteredText,9> text_;
    std::array<std::string,5> filenames_;
    std::string detail_,position_,filename_;
    int visibleCount_=5;
    FramedImage missing_;
    bool clock24Hour_=true;
    DateFormat dateFormat_=DateFormat::YearMonthDay;
};

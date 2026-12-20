#include "UiStyle.h"
#include "ControlHints.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <iterator>

namespace {
using Button=ControlHints::Button;
struct Spec { Button button; const char* action; };
constexpr Spec systems[]={{Button::Vertical,"System"},{Button::A,"Open"},{Button::X,"Options"},{Button::Y,"Search"},{Button::Start,"Menu"},{Button::Select,"Info"}};
constexpr Spec games[]={{Button::A,"Play"},{Button::X,"Options"},{Button::Y,"Search"},{Button::Shoulder,"Page"},{Button::B,"Back"}};
constexpr Spec favorites[]={{Button::Vertical,"Game"},{Button::A,"Play"},{Button::X,"Options"},{Button::Shoulder,"Page"},{Button::Start,"Menu"},{Button::Select,"Info"}};
constexpr Spec tools[]={{Button::Vertical,"Navigate"},{Button::A,"Open"},{Button::Start,"Menu"},{Button::Select,"Info"}};
constexpr Spec activity[]={{Button::Vertical,"Collection"},{Button::A,"Open"},{Button::Horizontal,"Sections"},{Button::Start,"Menu"},{Button::Select,"Info"}};
constexpr Spec recentGames[]={{Button::Vertical,"Game"},{Button::A,"Play"},{Button::X,"Options"},{Button::Shoulder,"Page"},{Button::B,"Collections"}};
constexpr Spec screenshots[]={{Button::Vertical,"Image"},{Button::A,"Enlarge"},{Button::X,"Options"},{Button::B,"Collections"}};
constexpr Spec screenshotExpanded[]={{Button::RightShoulder,"Zoom +"},{Button::RightTrigger,"Zoom -"},{Button::Vertical,"Pan"},{Button::Horizontal,"Pan"},{Button::B,"Back"}};
constexpr Spec menu[]={{Button::Vertical,"Navigate"},{Button::A,"Select"},{Button::B,"Back"}};
constexpr Spec confirm[]={{Button::Horizontal,"Navigate"},{Button::A,"Select"},{Button::B,"Cancel"}};
constexpr Spec info[]={{Button::Select,"Close"},{Button::B,"Back"}};
constexpr Spec dateTimePicker[]={{Button::Horizontal,"Field"},{Button::Vertical,"Change"},{Button::A,"Apply"},{Button::B,"Cancel"}};
constexpr Spec fileManager[]={{Button::A,"Open"},{Button::X,"Options"},{Button::Y,"Mark"},{Button::Shoulder,"Page"},{Button::B,"Back"}};
constexpr Spec fileImageFit[]={{Button::Horizontal,"Previous / next"},{Button::A,"Original size"},{Button::B,"Back"}};
constexpr Spec fileImageNative[]={{Button::Vertical,"Pan"},{Button::Horizontal,"Pan"},{Button::A,"Fit screen"},{Button::B,"Back"}};
constexpr Spec manual[]={{Button::A,"Zoom +"},{Button::X,"Zoom -"},{Button::Shoulder,"Page"},{Button::Vertical,"Pan"},{Button::B,"Exit"}};
constexpr Spec textViewer[]={{Button::Vertical,"Scroll"},{Button::Trigger,"Page"},{Button::B,"Back"}};
constexpr Spec fileText[]={{Button::Vertical,"Scroll"},{Button::Shoulder,"Page"},{Button::B,"Back"}};
constexpr Spec back[]={{Button::B,"Back"}};
constexpr Spec gameDetails[]={{Button::Vertical,"Scroll"},{Button::A,"Artwork"},{Button::B,"Back"}};
constexpr Spec gameArtwork[]={{Button::A,"Details"},{Button::B,"Back"}};
constexpr Spec zonePicker[]={{Button::Vertical,"Select"},{Button::Shoulder,"Page"},{Button::A,"Apply"},{Button::B,"Back"}};
constexpr Spec logs[]={{Button::Vertical,"Scroll"},{Button::Trigger,"Page"},{Button::Horizontal,"Older / newer"},{Button::A,"Refresh"},{Button::B,"Back"}};
constexpr Spec credits[]={{Button::A,"Faster"},{Button::B,"Back"}};
constexpr Spec creditsFast[]={{Button::A,"Normal speed"},{Button::B,"Back"}};
constexpr Spec demoScene[]={{Button::A,"Play"},{Button::X,"Options"},{Button::Shoulder,"Page"},{Button::B,"Back"}};
constexpr Spec freeGames[]={{Button::A,"Play"},{Button::X,"Options"},{Button::Y,"Search"},{Button::Shoulder,"Page"},{Button::B,"Back"}};
constexpr Spec demoCatalog[]={{Button::A,"Open"},{Button::X,"Options"},{Button::Shoulder,"Page"},{Button::B,"Library"}};
constexpr Spec freeGameCatalog[]={{Button::A,"Open"},{Button::X,"Options"},{Button::Y,"Search"},{Button::Shoulder,"Page"},{Button::B,"Library"}};
constexpr Spec archive[]={{Button::A,"Open"},{Button::B,"Back"},{Button::X,"Search"},{Button::Shoulder,"Page"}};
constexpr Spec scraping[]={{Button::A,"Cancel"},{Button::B,"Hide"}};
constexpr Spec result[]={{Button::A,"Close"},{Button::B,"Back"}};

// Fixed circular end caps, extended horizontally for START/SELECT/shoulders.
void badge(SDL_Renderer* renderer,int x,int y,int width)
{
    const float scale=std::max(1.f,float(UiStyle::footer)/14.f);
    const int inset=int(std::lround(11*scale)),left=x+inset,right=x+width-inset;
    SDL_Point points[]={{right,y-10},{right+4,y-9},{right+7,y-7},{right+9,y-4},
        {right+10,y},{right+9,y+4},{right+7,y+7},{right+4,y+9},{right,y+10},
        {left,y+10},{left-4,y+9},{left-7,y+7},{left-9,y+4},{left-10,y},
        {left-9,y-4},{left-7,y-7},{left-4,y-9},{left,y-10},{right,y-10}};
    for(int i=0;i<19;++i){const int anchor=i<9 || i==18?right:left;points[i].x=anchor+int(std::lround((points[i].x-anchor)*scale));points[i].y=y+int(std::lround((points[i].y-y)*scale));}
    SDL_RenderDrawLines(renderer,points,19);
}
void arrows(SDL_Renderer* renderer,int x,int y,bool horizontal)
{
    SDL_Point first[]={{-4,-3},{0,-7},{4,-3}};
    SDL_Point second[]={{-4,3},{0,7},{4,3}};
    for (auto* line:{first,second}) for (int i=0;i<3;++i) {
        if (horizontal) std::swap(line[i].x,line[i].y);
        line[i].x+=x;line[i].y+=y;
    }
    SDL_RenderDrawLines(renderer,first,3);SDL_RenderDrawLines(renderer,second,3);
    SDL_RenderDrawLine(renderer,x-(horizontal?7:0),y-(horizontal?0:7),
                       x+(horizontal?7:0),y+(horizontal?0:7));
}
}

void ControlHints::prepare(TTF_Font* font,int width,Context context)
{
    const Spec* specs=nullptr;
    const auto use=[&](const auto& list){specs=list;count_=static_cast<int>(std::size(list));};
    count_=0;
    switch (context) {
    case Context::MediaChannels:{static const Spec items[]={{Button::A,"Play"},{Button::X,"EPG"},{Button::Shoulder,"Page"},{Button::B,"Back"}};use(items);break;}
    case Context::Media:{static const Spec items[]={{Button::A,"Open"},{Button::Shoulder,"Page"},{Button::B,"Back"}};use(items);break;}
    case Context::ArchiveImageFit:{static const Spec image[]={{Button::A,"Original size"},{Button::B,"Back"}};use(image);break;}
    case Context::Archive:use(archive);break;
    case Context::SaveStates: { static const Spec states[]={{Button::Vertical,"Select"},{Button::A,"Select"},{Button::X,"Options"},{Button::B,"Back"}};use(states);break; }
    case Context::DateTimePicker:use(dateTimePicker);break;
    case Context::FileManager:use(fileManager);break;
    case Context::FileImageFit:use(fileImageFit);break;
    case Context::FileImageNative:use(fileImageNative);break;
    case Context::FileText:use(fileText);break;
    case Context::TextViewer:use(textViewer);break;
    case Context::Manual:use(manual);break;
    case Context::Systems:use(systems);break;
    case Context::Ports:use(demoScene);break;
    case Context::DemoScene:use(demoScene);break;
    case Context::FreeGames:use(freeGames);break;
    case Context::DemoCatalog:use(demoCatalog);break;
    case Context::FreeGameCatalog:use(freeGameCatalog);break;
    case Context::Games:use(games);break;
    case Context::Favorites:use(favorites);break;
    case Context::Tools:use(tools);break;
    case Context::Activity:use(activity);break;
    case Context::RecentGames:use(recentGames);break;
    case Context::Screenshots:use(screenshots);break;
    case Context::ScreenshotExpanded:use(screenshotExpanded);break;
    case Context::Menu:use(menu);break;
    case Context::Display: { static const Spec display[]={{Button::Vertical,"Navigate"},{Button::Horizontal,"Adjust"},{Button::A,"Select"},{Button::B,"Back"}};use(display);break; }
    case Context::Confirm:use(confirm);break;
    case Context::Info:use(info);break;
    case Context::Back:use(back);break;
    case Context::GameDetails:use(gameDetails);break;
    case Context::GameArtwork:use(gameArtwork);break;
    case Context::Logs:use(logs);break;
    case Context::ZonePicker:use(zonePicker);break;
    case Context::Credits:use(credits);break;
    case Context::CreditsFast:use(creditsFast);break;
    case Context::Scraping:use(scraping);break;
    case Context::Result:use(result);break;
    case Context::Search:{static const Spec search[]={{Button::A,"Play"},{Button::X,"Refresh"},{Button::Y,"Search"},{Button::Shoulder,"Page"},{Button::B,"Back"}};use(search);break;}
    case Context::Achievements:{static const Spec achievements[]={{Button::Vertical,"Navigate"},{Button::A,"Open"},{Button::X,"Refresh"},{Button::Shoulder,"Page"},{Button::B,"Back"}};use(achievements);break;}
    case Context::ControllerTest:{static const Spec controller[]={{Button::B,"Hold 1s to exit"}};use(controller);break;}
    case Context::Busy:break;
    }
    int total=0;
    for (int i=0;i<count_;++i) {
        auto& hint=hints_[i];hint.button=specs[i].button;hint.action=tr(specs[i].action);
        switch (hint.button) {
        case Button::A:hint.key=swapMenuAB_?"B":"A";break;
        case Button::B:hint.key=swapMenuAB_ && context!=Context::ControllerTest?"A":"B";break;
        case Button::X:hint.key="X";break;
        case Button::Y:hint.key="Y";break;
        case Button::RightShoulder:hint.key="R1";break;
        case Button::RightTrigger:hint.key="R2";break;
        case Button::Shoulder:hint.key="L1/R1";break;
        case Button::Trigger:hint.key="L2/R2";break;
        case Button::Start:hint.key="START";break;
        case Button::Select:hint.key="SELECT";break;
        default:hint.key="";break;
        }
        int unused=0,keyWidth=0;
        TTF_SizeUTF8(font,hint.action.c_str(),&hint.labelWidth,&unused);
        if (*hint.key) TTF_SizeUTF8(font,hint.key,&keyWidth,&unused);
        hint.badgeWidth=(hint.button==Button::A || hint.button==Button::B || hint.button==Button::X || hint.button==Button::Y ||
            hint.button==Button::Vertical || hint.button==Button::Horizontal)?std::max(22,int(std::ceil(UiStyle::footer*22.f/14))):std::max(38,keyWidth+14);
        total+=hint.badgeWidth+6+hint.labelWidth;
    }
    // Compact displays show fewer hints rather than unreadably small glyphs.
    while(count_>2){int minimum=(count_-1)*16;for(int i=0;i<count_;++i)minimum+=hints_[i].badgeWidth+6+24;if(minimum<=width-24)break;--count_;}
    int fixed=std::max(0,count_-1)*16,labelTotal=0;
    for(int i=0;i<count_;++i){fixed+=hints_[i].badgeWidth+6;labelTotal+=hints_[i].labelWidth;}
    const int available=std::max(count_,width-24-fixed);
    const float share=labelTotal?std::min(1.0f,float(available)/labelTotal):1.0f;
    total=fixed;
    for(int i=0;i<count_;++i){hints_[i].labelWidth=std::max(1,int(hints_[i].labelWidth*share));total+=hints_[i].labelWidth;}
    int x=std::max(0,(width-total)/2);
    for(int i=0;i<count_;++i){auto& hint=hints_[i];hint.gap=6;hint.x=x;x+=hint.badgeWidth+hint.gap+hint.labelWidth+16;}
    width_=width;context_=context;font_=font;language_=Messages::language();
}

void ControlHints::render(SDL_Renderer* renderer,TTF_Font* font,int width,int screenHeight,Context context)
{
    if(height==0)return;
    if (!font) return;
    if (width_!=width || context_!=context || font_!=font || language_!=Messages::language()) prepare(font,width,context);
    UiStyle::color(renderer,colors_.overlay);
    SDL_Rect band{0,screenHeight-height,width,height};SDL_RenderFillRect(renderer,&band);
    UiStyle::color(renderer,colors_.separator);
    SDL_RenderDrawLine(renderer,0,band.y,width-1,band.y);
    SDL_Rect previousClip{};SDL_RenderGetClipRect(renderer,&previousClip);
    const bool clipped=SDL_RenderIsClipEnabled(renderer);
    SDL_RenderSetClipRect(renderer,&band);
    const int y=screenHeight-std::max(18,UiStyle::footer+4)+1;
    for (int i=0;i<count_;++i) {
        auto& hint=hints_[i];
        UiStyle::color(renderer,colors_.text);badge(renderer,hint.x,y,hint.badgeWidth);
        if (hint.button==Button::Vertical || hint.button==Button::Horizontal)
            arrows(renderer,hint.x+hint.badgeWidth/2,y,hint.button==Button::Horizontal);
        else hint.keyText.draw(renderer,font,hint.key,hint.x+hint.badgeWidth/2,y,255,hint.badgeWidth-6,0,TextAlign::Center,colors_.text);
        hint.actionText.draw(renderer,font,hint.action,hint.x+hint.badgeWidth+hint.gap+hint.labelWidth/2,
                             y,220,hint.labelWidth,0,TextAlign::Center,colors_.text);
    }
    SDL_RenderSetClipRect(renderer,clipped?&previousClip:nullptr);
}
void ControlHints::clear()
{
    for (auto& hint:hints_) {hint.keyText.clear();hint.actionText.clear();}
    width_=0;font_=nullptr;
}

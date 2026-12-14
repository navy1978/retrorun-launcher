#include "ui/VolumeOverlay.h"
#include "ui/ActionToast.h"
#include "ui/NotificationLayout.h"
#include <SDL_image.h>
#include <iostream>
#include <filesystem>
#include <stdexcept>
#include <vector>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv)
{
    try {
        NotificationMotion motion(2200);
        motion.show(100);require(motion.isAnimating() && motion.hiddenFraction()==1,"Entry must start offscreen");
        motion.update(190);const auto halfway=motion.hiddenFraction();
        require(halfway>0 && halfway<1,"Entry did not advance");
        motion.show(190);require(motion.hiddenFraction()==halfway,"Repeated notification jumped during entry");
        motion.update(370);require(!motion.isAnimating() && motion.hiddenFraction()==0,"Hold should stop animation");
        motion.show(500);require(!motion.isAnimating(),"Repeated notification must extend hold without restarting entry");
        require(!motion.update(1000),"Holding notification requested continuous redraw");
        require(motion.update(2520) && motion.isAnimating(),"Exit did not start");
        motion.update(2610);require(motion.hiddenFraction()>0,"Exit did not advance");
        require(motion.update(2700) && !motion.visible(),"Notification did not expire");
        motion.setAnimationsEnabled(false);motion.show(3000);
        require(!motion.isAnimating() && motion.hiddenFraction()==0,"Animations OFF must show immediately");
        require(!motion.update(5100) && motion.update(5200),"Static notification lifetime wrong");
        motion.show(0xfffffff0u);require(motion.update(2200) && !motion.visible(),"Motion expiry failed across tick wrap");
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL init failed");
        IMG_Init(IMG_INIT_PNG);
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface failed");
        auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Renderer failed");
        VolumeOverlay overlay;
        overlay.setAnimationsEnabled(false);
        auto capture=[&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            overlay.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");return pixels;
        };
        const auto closed=capture();
        const NotificationLayout layout(640,480,260);
        const auto panel=layout.panel(640,false);
        overlay.show(60,100);const auto visible=capture();
        require(visible!=closed && overlay.visible(),"Volume notification not visible");
        bool icon=false;for(int y=panel.y+12;y<panel.y+40;++y)for(int x=panel.x+8;x<panel.x+36;++x)
            icon=icon || visible[y*640+x]!=0xff0c0c10u;
        require(icon,"Theme volume icon missing");
        const int barY=panel.y+24,filledX=panel.x+50,emptyX=panel.x+180;
        require(visible[barY*640+filledX]==0xffffcd40u && visible[barY*640+emptyX]==0xff414146u,"Bar level incorrect");
        require(visible[(panel.y+panel.h/2-UiStyle::statusMeterHeight/2)*640+filledX]==0xff919196u,
                "The meter must use the Quick Info outline");
        if(argc>1)require(IMG_SavePNG(surface,argv[1])==0,"Preview failed");
        require(!overlay.update(1899),"Volume hid too soon");
        overlay.show(60,1800);require(!overlay.update(1900),"Repeated key failed to extend lifetime");
        require(overlay.update(3600) && !overlay.visible(),"Volume did not expire");
        require(capture()==closed,"Expired overlay left pixels behind");
        overlay.showBrightness(60,3700);const auto brightness=capture();
        require(brightness!=visible,"Brightness must use a sun instead of the speaker");
        require(brightness[barY*640+filledX]==visible[barY*640+filledX] && brightness[barY*640+emptyX]==visible[barY*640+emptyX],"Brightness and volume must share the same bar geometry");
        if(const char* file=std::getenv("RETRORUN_BRIGHTNESS_PREVIEW"))require(IMG_SavePNG(surface,file)==0,"Brightness preview failed");
        overlay.show(60,3750);require(capture()==visible,"Brightness feedback leaked into later volume feedback");
        overlay.show(0,4000);const auto muted=capture();
        require(muted[barY*640+filledX]==0xff414146u,"Zero volume bar not empty");
        overlay.show(100,4100);require(capture()[barY*640+emptyX]==0xffffcd40u,"Full bar incorrect");
        overlay.show(-1,4200);require(capture()[barY*640+emptyX]==0xffffcd40u,"Invalid level changed overlay");
        overlay.show(50,0xfffffff0u);require(overlay.update(1800),"Expiry failed across SDL tick wrap");
        overlay.show(25,5000);capture();
        overlay.clearTextures();SDL_DestroyRenderer(renderer);renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer!=nullptr,"Renderer recreation failed");capture();
        for (const auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}) {
            overlay.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
            surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(surface!=nullptr,"Notification resize surface failed");
            renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Notification resize renderer failed");
            ActionToast toast;toast.setAnimationsEnabled(false);toast.show("Settings saved",100);
            overlay.setAnimationsEnabled(false);overlay.show(60,100);
            const NotificationLayout toastLayout(size.x,size.y,400),volumeLayout(size.x,size.y,260);
            const auto left=volumeLayout.panel(size.x,false),right=toastLayout.panel(size.x,true);
            require(left.y==right.y && left.h==right.h && left.x+left.w<right.x &&
                    right.y+right.h<size.y-ControlHints::height,"Notification lanes overlap or cover controls");
            const auto render=[&] {
                SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                toast.render(renderer,nullptr,size.x,size.y);overlay.render(renderer,size.x,size.y);
            };
            const auto pixel=[&](int x,int y) {
                SDL_Rect at{x,y,1,1};Uint32 color=0;
                require(SDL_RenderReadPixels(renderer,&at,SDL_PIXELFORMAT_ARGB8888,&color,4)==0,"Notification read failed");return color;
            };
            render();
            require(pixel(left.x+left.w/2,left.y)==0xffffcd40u && pixel(right.x+right.w/2,right.y)==0xffffcd40u,"Both informational overlays must share the gold top accent");
            require(pixel((left.x+left.w+right.x)/2,left.y)==0xff121216u,"Notification gap must stay clear");
            require(pixel(left.x,size.y-ControlHints::height)==0xff121216u,"Notifications covered button hints");
            toast.setAnimationsEnabled(true);overlay.setAnimationsEnabled(true);
            toast.update(4100);overlay.update(1900);toast.show("Settings saved",3000);overlay.show(60,3000);
            render();require(pixel(left.x+left.w/2,left.y)==0xff121216u && pixel(right.x+right.w/2,right.y)==0xff121216u,"Slide entry must start beyond each screen edge");
            toast.update(3180);overlay.update(3180);render();
            require(pixel(left.x+left.w/2,left.y)==0xffffcd40u && pixel(right.x+right.w/2,right.y)==0xffffcd40u,"Slide entry did not reach both lanes");
            toast.update(6999);overlay.update(4819);render();
            require(pixel(left.x+left.w/2,left.y)==0xff121216u && pixel(right.x+right.w/2,right.y)==0xff121216u,"Slide exit did not return toward screen edges");
            toast.clearTextures();
        }
        const auto fontPath=std::filesystem::path(__FILE__).parent_path().parent_path()/
            "resources/themes/art-book-water-native/fonts/main.ttf";
        auto* font=TTF_OpenFont(fontPath.c_str(),17);
        require(font!=nullptr,"Toast test font failed");
        {
            ActionToast toast;
            toast.setAnimationsEnabled(false);
            const std::string label="App terminata forzatamente. Ritorno al launcher.";
            const NotificationLayout compact(480,320,400);
            const int viewport=compact.panelWidth-2*UiStyle::padding-17-8;
            int labelWidth=0;
            require(TTF_SizeUTF8(font,label.c_str(),&labelWidth,nullptr)==0 && labelWidth>viewport,"Long test label must overflow");
            const int overflow=labelWidth-viewport;
            const auto duration=TextMotion::oneWayDuration(overflow);
            const auto finish=TextMotion::pause+TextMotion::travelTime(overflow);
            require(TextMotion::position(overflow,0,28,false).offset==0 &&
                    TextMotion::position(overflow,finish,28,false).offset==overflow &&
                    TextMotion::position(overflow,duration+500,28,false).offset==overflow,
                    "Long toast should scroll once and stay at the end");
            constexpr Uint32 start=10000;
            toast.show(label,start);
            toast.render(renderer,font,480,320);
            toast.show("Second notification",start+50,true);
            toast.show("Second notification",start+60,true);
            toast.show(label,start+70);
            require(!toast.update(start+finish) && toast.visible(),"Toast closed before reaching the end");
            require(!toast.update(start+duration) && toast.visible(),"Last word did not get its full reading time");
            require(toast.update(start+duration+180) && toast.visible(),"Queued notification did not appear");
            toast.render(renderer,font,480,320);
            const auto panel=compact.panel(480,true);
            const SDL_Rect at{panel.x+panel.w/2,panel.y,1,1};Uint32 accent=0;
            require(SDL_RenderReadPixels(renderer,&at,SDL_PIXELFORMAT_ARGB8888,&accent,4)==0 &&
                    accent==0xffe6001eu,"Queued error did not replace the informational message");
            require(toast.update(start+duration+4180) && !toast.visible(),"Duplicate was queued");
        }
        TTF_CloseFont(font);
        overlay.shutdown();overlay.shutdown();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        IMG_Quit();TTF_Quit();SDL_Quit();
        std::cout<<"Volume overlay pixels, timeout, repeat, mute and resource lifetime passed\n";
    } catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}

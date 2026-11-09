#include "app/NavigationRepeat.h"
#include "ui/PageRepeat.h"
#include <stdexcept>
#include <iostream>
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){
    try{
        NavigationRepeat repeat;
        for(const unsigned control:{NavigationRepeat::Up,NavigationRepeat::Down,NavigationRepeat::Previous,NavigationRepeat::Next,NavigationRepeat::Left,NavigationRepeat::Right}){
            repeat.reset();
            require(!repeat.update(control,100),"Initial press must use the normal event handler only");
            require(!repeat.update(control,449),"Repeat fired before initial delay");
            require(repeat.update(control,450)==control,"Held navigation did not repeat");
            require(!repeat.update(control,559) && repeat.update(control,560)==control,"Held repeat interval changed");
            require(!repeat.update(0,561) && !repeat.update(0,1000),"Released control kept navigating");
        }
        require(!repeat.update(NavigationRepeat::Up|NavigationRepeat::Down,2000) &&
            !repeat.update(NavigationRepeat::Up|NavigationRepeat::Down,3000),"Conflicting input must not repeat");
        repeat.reset();repeat.update(NavigationRepeat::Left|NavigationRepeat::Right,100);
        require(!repeat.update(NavigationRepeat::Left|NavigationRepeat::Right,1000),"Opposite horizontal controls repeated");
        repeat.reset();repeat.update(NavigationRepeat::Down,0xffffff00u);
        require(repeat.update(NavigationRepeat::Down,0x5eu)==NavigationRepeat::Down,"SDL tick wrap broke held navigation");
        repeat.reset();require(!repeat.update(NavigationRepeat::Down,1000),"Wake/context reset must restart the delay");
        NavigationRepeat quick;quick.update(NavigationRepeat::Down,100,true);
        require(quick.update(NavigationRepeat::Down,320,true)==NavigationRepeat::Down,"Text reader initial repeat is too slow");
        require(quick.update(NavigationRepeat::Down,390,true)==NavigationRepeat::Down,"Text reader sustained repeat is too slow");
        PageRepeat pages;require(pages.set(false,true,100)==1,"Trigger did not page immediately");
        require(!pages.update(449) && pages.update(450)==1 && pages.update(570)==1,"Shared page cadence changed");
        require(!pages.set(true,true,600) && !pages.update(1000),"Opposite triggers did not cancel");
        require(pages.set(true,false,1100)==-1,"Up trigger did not page");pages.reset();require(!pages.update(9999),"Closed reader kept paging");
        std::cout<<"Held navigation timing, release, conflicts and clock wrap passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}

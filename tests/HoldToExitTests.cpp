#include "app/HoldToExit.h"
#include <iostream>
int main(){
    HoldToExit hold;
    if(hold.update(true,10) || hold.update(true,2000))return 1;
    hold.update(false,2010);
    if(hold.update(true,2020) || hold.update(true,3019) || hold.progress(2520)!=50)return 2;
    if(!hold.update(true,3020) || hold.update(true,5000))return 3;
    hold.update(false,5010);hold.update(true,5020);hold.update(false,5500);
    if(hold.update(true,6000) || hold.update(true,6999) || !hold.update(true,7000))return 4;
    hold.reset();hold.update(false,0xfffffff0u);hold.update(true,0xfffffff8u);
    if(hold.update(true,991u) || !hold.update(true,992u))return 5;
    std::cout<<"Hold-to-exit release arming, progress, cancellation, single firing and tick wrap passed\n";
}

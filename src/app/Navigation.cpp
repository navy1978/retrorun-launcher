#include "Navigation.h"

// Catalog pages belong to X-TRA.
std::size_t Navigation::tabIndex(Section section) {
    for(std::size_t i=0;i<tabs.size();++i)
        if(tabs[i].section==section)return i;
    return 3;
}
bool Navigation::setHiddenTabs(unsigned mask) {
    hiddenTabs_=validHiddenTabs(mask);
    if(!(hiddenTabs_&tabBit(tabIndex(section_))))return false;
    next();
    return true;
}
void Navigation::step(int direction) {
    const auto count=static_cast<int>(tabs.size());
    auto index=static_cast<int>(tabIndex(section_));
    do { index=(index+direction+count)%count; } while(hiddenTabs_&tabBit(index));
    section_=tabs[index].section;
}
void Navigation::previous(){step(-1);}
void Navigation::next(){step(1);}
bool Navigation::back(){return false;}

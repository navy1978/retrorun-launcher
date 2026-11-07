#include "Navigation.h"
// FreeGames is a nested Tools page, not a top-level tab.
void Navigation::previous() {
    switch(section_){case Section::Systems:section_=Section::Tools;break;case Section::Favorites:section_=Section::Systems;break;case Section::Activity:section_=Section::Favorites;break;default:section_=Section::Activity;break;}
}
void Navigation::next() {
    switch(section_){case Section::Systems:section_=Section::Favorites;break;case Section::Favorites:section_=Section::Activity;break;case Section::Activity:section_=Section::Tools;break;default:section_=Section::Systems;break;}
}
bool Navigation::back(){return false;}

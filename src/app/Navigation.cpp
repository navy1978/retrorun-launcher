#include "Navigation.h"
// Catalog pages belong to X-TRA; top-level order is explicit, independent of enum IDs.
void Navigation::previous() {
    switch(section_){case Section::Systems:section_=Section::Tools;break;case Section::Favorites:section_=Section::Systems;break;case Section::Activity:section_=Section::Favorites;break;case Section::Tools:section_=Section::Extra;break;default:section_=Section::Activity;break;}
}
void Navigation::next() {
    switch(section_){case Section::Systems:section_=Section::Favorites;break;case Section::Favorites:section_=Section::Activity;break;case Section::Tools:section_=Section::Systems;break;case Section::Activity:section_=Section::Extra;break;default:section_=Section::Tools;break;}
}
bool Navigation::back(){return false;}

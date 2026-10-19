#include "Navigation.h"

void Navigation::previous() {
    section_ = static_cast<Section>((static_cast<int>(section_)+3)%4);
}
void Navigation::next() {
    section_ = static_cast<Section>((static_cast<int>(section_)+1)%4);
}
bool Navigation::back() {
    if (section_ == Section::Systems) return false;
    section_ = Section::Systems;
    return true;
}

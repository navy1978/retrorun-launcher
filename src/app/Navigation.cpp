#include "Navigation.h"

void Navigation::previous() {
    section_ = static_cast<Section>((static_cast<int>(section_)+3)%4);
}
void Navigation::next() {
    section_ = static_cast<Section>((static_cast<int>(section_)+1)%4);
}
bool Navigation::back() {
    // Top-level sections are peers; Back belongs to nested views/overlays.
    return false;
}

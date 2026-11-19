#pragma once

// Top-level location is independent of the Systems -> Games browsing state.
// It owns no library data, renderer resources or platform services.
class Navigation {
public:
    enum class Section { Systems, Favorites, Activity, Tools, FreeGames, DemoScene, Extra, Ports };
    Section section() const { return section_; }
    void select(Section section) { section_=section; }
    void previous();
    void next();
    bool back(); // No-op at every top-level section; nested views own Back.
private:
    Section section_ = Section::Systems;
};

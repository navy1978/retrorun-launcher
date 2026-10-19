#pragma once

// Top-level location is independent of the Systems -> Games browsing state.
// It owns no library data, renderer resources or platform services.
class Navigation {
public:
    enum class Section { Systems, Favorites, Activity, Tools };
    Section section() const { return section_; }
    void previous();
    void next();
    bool back(); // Root Systems is a no-op; other sections return to Systems.
private:
    Section section_ = Section::Systems;
};

#pragma once
#include <array>
#include <cstddef>

// Top-level location is independent of the Systems -> Games browsing state.
// It owns no library data, renderer resources or platform services.
class Navigation {
public:
    enum class Section { Systems, Favorites, Activity, Tools, FreeGames, DemoScene, Extra, Ports };
    struct Tab { Section section; const char* label; };
    static constexpr std::array<Tab,5> tabs{{
        {Section::Systems,"SYSTEMS"},{Section::Favorites,"FAVORITES"},{Section::Activity,"ACTIVITY"},
        {Section::Extra,"EXTRA"},{Section::Tools,"TOOLS"}
    }};
    static constexpr unsigned allTabs=(1u<<tabs.size())-1;
    static constexpr unsigned tabBit(std::size_t index) { return 1u<<index; }
    static constexpr unsigned validHiddenTabs(unsigned mask) {
        mask &= allTabs;
        return mask==allTabs ? 0u : mask;
    }
    static std::size_t tabIndex(Section section);
    bool setHiddenTabs(unsigned mask);
    Section section() const { return section_; }
    void select(Section section) { section_=section; }
    void previous();
    void next();
    bool back(); // No-op at every top-level section; nested views own Back.
private:
    void step(int direction);
    unsigned hiddenTabs_=0;
    Section section_ = Section::Systems;
};

#pragma once
#include <array>
#include <vector>

// Stable setting IDs preserve callers returning from a worker or subdialog.
inline const std::array<std::vector<int>,4> settingsSections{{
    {0,16,1,2,21,19,22}, {6,10,11,12}, {5,8,9,4,14,13}, {7,15,3,17,18,23,20}
}};
inline constexpr const char* settingsSectionNames[]={"Appearance","Library","System","Audio"};
inline int sectionForSetting(int setting){
    for(int group=0;group<4;++group)for(int id:settingsSections[group])if(id==setting)return group;
    return 0;
}

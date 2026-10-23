#pragma once
#include "ThemeAssets.h"
#include "ThemeMetrics.h"
#include <initializer_list>
inline std::string activeThemeFont(){
    if(activeThemeMetrics().font.empty())return {};
    const auto file=themeAsset(activeThemeMetrics().font);std::error_code error;
    if(file.empty() || std::filesystem::file_size(file,error)>4*1024*1024 || error)return {};
    return file.string();
}
inline std::vector<const char*> themeFontCandidates(std::initializer_list<const char*> defaults){
    static std::string selected;selected=activeThemeFont();
    std::vector<const char*> result;if(!selected.empty())result.push_back(selected.c_str());
    result.insert(result.end(),defaults.begin(),defaults.end());return result;
}

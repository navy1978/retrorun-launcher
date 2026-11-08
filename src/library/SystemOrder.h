#pragma once
#include "model/System.h"
#include <algorithm>
#include <string_view>
#include <vector>

// Display names, not internal IDs or theme-logo filenames. ASCII case folding
// is explicit and locale independent; UTF-8 bytes otherwise retain their order.
inline void sortSystemsByDisplayName(std::vector<System>& systems){
    auto compare=[](std::string_view a,std::string_view b){
        const auto fold=[](unsigned char c){return c>='A' && c<='Z'?c+('a'-'A'):int(c);};
        for(std::size_t i=0;i<std::min(a.size(),b.size());++i){
            const auto left=fold(a[i]),right=fold(b[i]);if(left!=right)return left<right?-1:1;
        }
        return a.size()==b.size()?0:a.size()<b.size()?-1:1;
    };
    std::stable_sort(systems.begin(),systems.end(),[&](const System& a,const System& b){
        const auto order=compare(a.fullName.empty()?a.name:a.fullName,b.fullName.empty()?b.name:b.fullName);
        return order?order<0:compare(a.name,b.name)<0;
    });
}

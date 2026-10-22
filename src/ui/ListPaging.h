#pragma once
#include <algorithm>

// Paging clamps; ordinary single-row navigation may keep its existing wrapping.
inline int pagedListIndex(int selected,int count,int visible,int direction) {
    if(count<=0)return 0;
    const auto next=static_cast<long long>(selected)+(direction<0?-1LL:1LL)*std::max(1,visible);
    return static_cast<int>(std::clamp(next,0LL,static_cast<long long>(count-1)));
}

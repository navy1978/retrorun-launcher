#include "platform/LogReader.h"
#include "platform/TimeService.h"
#include <chrono>
#include <iostream>

// Read-only target diagnostic, excluded from the launcher/OS default build.
int main(){
    const auto start=std::chrono::steady_clock::now();
    LogReader reader;reader.openSystem();const auto page=reader.latest();
    if(!page.error.empty() || page.text.empty()){std::cerr<<page.error<<" (empty="<<page.text.empty()<<")\n";return 1;}
    std::cout<<"Journal page bytes="<<page.text.size()<<" older="<<page.older<<" newer="<<page.newer<<'\n';
    if(page.older){const auto older=reader.older();if(!older.error.empty() || older.text.empty())return 2;const auto newer=reader.newer();if(!newer.error.empty() || newer.text.empty())return 3;std::cout<<"Journal history paging passed\n";}
    reader.close();
    TimeService time;
    if(!time.supported() || time.zones().empty())return 4;
    std::cout<<"Timezone="<<time.timezone()<<" choices="<<time.zones().size()<<'\n';
    std::cout<<"Read-only services probe ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<'\n';
}

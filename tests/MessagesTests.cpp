#include "i18n/Messages.h"
#include <clocale>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <unistd.h>

static void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
int main(int argc,char** argv)
{
    namespace fs=std::filesystem;
    const auto directory=fs::temp_directory_path()/("retrorun-messages-"+std::to_string(getpid()));
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{directory};
    try {
        require(argc==2,"Catalog directory required");
        require(Messages::language()=="en" && std::string(tr("SYSTEMS"))=="SYSTEMS","English default lost");
        const std::string numeric=std::setlocale(LC_NUMERIC,nullptr);
        require(Messages::select("it",argv[1]),"GNU msgfmt catalog did not load");
        require(std::string(tr("SYSTEMS"))=="SISTEMI","Italian translation missing");
        require(std::string(tr("ACTIVITY"))=="ATTIVITÀ","UTF-8 translation corrupted");
        require(std::string(tr("Year: "))=="Anno: ","Trailing spaces lost");
        require(std::string(tr("Unknown message"))=="Unknown message","Missing translation must use English");
        const auto* cached=tr("SYSTEMS");
        for (int i=0;i<1000;++i) require(cached==tr("SYSTEMS"),"Lookup must reuse cached storage");
        require(!Messages::select("../it",argv[1]) && Messages::language()=="it","Invalid language changed state");
        require(!Messages::select("it",directory) && std::string(tr("SYSTEMS"))=="SISTEMI","Missing catalog changed active language");
        const auto path=directory/"it/LC_MESSAGES/retrorun-launcher.mo";
        fs::create_directories(path.parent_path());
        std::ifstream input(fs::path(argv[1])/"it/LC_MESSAGES/retrorun-launcher.mo",std::ios::binary);
        std::vector<char> good((std::istreambuf_iterator<char>(input)),{});
        require(good.size()>28,"Test catalog too short");
        auto write=[&](const std::vector<char>& bytes) { std::ofstream out(path,std::ios::binary);out.write(bytes.data(),bytes.size()); };
        // Check both standard byte orders, not just the host msgfmt output.
        auto big=good;
        auto word=[&](std::size_t offset) {
            std::uint32_t result=0;
            for (int i=0;i<4;++i) result|=std::uint32_t(static_cast<unsigned char>(good[offset+i]))<<(i*8);
            return result;
        };
        const auto count=word(8), originals=word(12), translations=word(16);
        for (std::size_t offset=0;offset<28;offset+=4) std::reverse(big.begin()+offset,big.begin()+offset+4);
        for (const auto table:{originals,translations})
            for (std::uint32_t i=0;i<count*2;++i) std::reverse(big.begin()+table+i*4,big.begin()+table+i*4+4);
        write(big); require(Messages::select("it",directory),"Big-endian catalog failed");
        auto damaged=good; damaged[0]=0;
        write(damaged); require(!Messages::select("it",directory),"Bad magic accepted");
        damaged=good; damaged[12]=damaged[13]=damaged[14]=damaged[15]=static_cast<char>(255);
        write(damaged); require(!Messages::select("it",directory),"Out-of-range table accepted");
        write(std::vector<char>(good.begin(),good.begin()+28));
        require(!Messages::select("it",directory),"Truncated catalog accepted");
        write(std::vector<char>(262145,'x'));
        require(!Messages::select("it",directory),"Unbounded catalog accepted");
        for(const auto* code:{"es","fr","nl","de","pt"}){
            require(Messages::select(code,argv[1]),"New language catalog did not load");
            require(std::string(tr("SYSTEMS"))!="SYSTEMS","New language section heading missing");
            require(std::string(tr("Unknown message"))=="Unknown message","English fallback lost");
        }
        require(Messages::select("en",directory) && std::string(tr("SYSTEMS"))=="SYSTEMS","English fallback failed");
        require(Messages::select("it",argv[1]) && Messages::select("en",argv[1]),"Repeated switching failed");
        require(numeric==std::setlocale(LC_NUMERIC,nullptr),"UI language changed numeric locale");
        std::cout << "GNU MO catalogs, UTF-8, byte orders, bounds, fallback and language switching passed\n";
    } catch(const std::exception& error) { std::cerr<<error.what()<<'\n';return 1; }
}

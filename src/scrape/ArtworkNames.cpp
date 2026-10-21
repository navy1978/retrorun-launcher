#include "ArtworkNames.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace {
// Streaming clrmamepro token reader: bounded file/token/depth/record counts.
class Reader {
public:
    Reader(const std::filesystem::path& path,const ScrapeCancelled& cancelled)
        : input_(path,std::ios::binary),cancelled_(cancelled) {
        if(!input_ || std::filesystem::file_size(path)<2 || std::filesystem::file_size(path)>32*1024*1024)
            throw std::runtime_error("Invalid artwork DAT size/read");
    }
    bool ended()const{return input_.eof();}
    std::string token(){
        if(cancelled_ && cancelled_())throw std::runtime_error("Scrape cancelled");
        int c;
        while((c=input_.get())!=EOF){
            if(std::isspace(static_cast<unsigned char>(c)))continue;
            if(c=='#'){input_.ignore(65536,'\n');continue;}
            if(c=='/' && input_.peek()=='/'){input_.ignore(65536,'\n');continue;}
            break;
        }
        if(c==EOF)return {};
        if(c=='(' || c==')')return std::string(1,static_cast<char>(c));
        const bool quoted=c=='"';std::string text;
        if(!quoted)text+=static_cast<char>(c);
        while((c=input_.get())!=EOF){
            if(quoted && c=='"')return text;
            if(quoted && c=='\\'){
                c=input_.get();
                if(c!='"' && c!='\\')throw std::runtime_error("Unsupported artwork DAT escape");
            }else if(!quoted && (std::isspace(static_cast<unsigned char>(c)) || c=='(' || c==')')){
                if(c=='(' || c==')')input_.unget();
                return text;
            }
            if(c==EOF || c==0 || text.size()>=4096)throw std::runtime_error("Invalid artwork DAT token");
            text+=static_cast<char>(c);
        }
        if(quoted)throw std::runtime_error("Unterminated artwork DAT string");
        return text;
    }
private:
    std::ifstream input_;const ScrapeCancelled& cancelled_;
};
std::string hash(std::string value){
    if(value.size()!=40)return {};
    for(auto& c:value){c=std::tolower(static_cast<unsigned char>(c));if(!std::isxdigit(static_cast<unsigned char>(c)))return {};}
    return value;
}
std::uint64_t number(const std::string& value){
    if(value.empty() || value.size()>20 || value.find_first_not_of("0123456789")!=std::string::npos)return 0;
    try{std::size_t used=0;const auto n=std::stoull(value,&used);return used==value.size()?n:0;}catch(...){return 0;}
}
}

ArtworkNames::ArtworkNames(const std::filesystem::path& dat,const ScrapeCancelled& cancelled)
{
    Reader reader(dat,cancelled);std::size_t records=0;
    for(auto root=reader.token();!root.empty();root=reader.token()){
        if(reader.token()!="(")throw std::runtime_error("Invalid artwork DAT block");
        const bool game=root=="game" || root=="machine";
        std::string title;
        struct Rom {std::string name,sha1;std::uint64_t size=0;};
        std::vector<Rom> roms;
        const auto skipBlock=[&](auto&& self,int depth)->void {
            if(depth>16)throw std::runtime_error("Excessive artwork DAT nesting");
            for(auto token=reader.token();token!=")";token=reader.token()){
                if(token.empty() && reader.ended())throw std::runtime_error("Truncated artwork DAT");
                if(token=="(")self(self,depth+1);
            }
        };
        for(auto key=reader.token();key!=")";key=reader.token()){
            if(key.empty() || key=="(")throw std::runtime_error("Truncated artwork DAT block");
            const auto value=reader.token();
            if(value.empty() && reader.ended())throw std::runtime_error("Missing artwork DAT value");
            if(value==")")throw std::runtime_error("Missing artwork DAT field");
            if(value!="("){
                if(game && key=="name")title=value;
                continue;
            }
            if(!game || key!="rom"){skipBlock(skipBlock,2);continue;}
            Rom rom;
            for(auto field=reader.token();field!=")";field=reader.token()){
                if(field.empty() || field=="(")throw std::runtime_error("Invalid artwork DAT ROM fields");
                const auto item=reader.token();
                if((item.empty() && reader.ended()) || item==")" || item=="(")
                    throw std::runtime_error("Missing artwork DAT ROM value");
                if(field=="name")rom.name=item;
                else if(field=="sha1")rom.sha1=hash(item);
                else if(field=="size")rom.size=number(item);
            }
            if(roms.size()>=64)throw std::runtime_error("Excessive artwork DAT ROM members");
            roms.push_back(std::move(rom));
        }
        if(!game)continue;
        if(++records>200000)throw std::runtime_error("Excessive artwork DAT records");
        for(const auto& rom:roms){
            if(title.empty() || rom.sha1.empty() || !rom.size)continue;
            auto& values=entries_[rom.sha1];
            auto entry=std::find_if(values.begin(),values.end(),[&](const Entry& value){return value.size==rom.size;});
            if(entry==values.end()){
                if(values.size()>=8)throw std::runtime_error("Excessive artwork DAT hash aliases");
                values.push_back({rom.size,title,{},false});entry=std::prev(values.end());
            }
            if(entry->game!=title){entry->ambiguous=true;entry->names.clear();continue;}
            if(entry->ambiguous)continue;
            // Original ROM filename is itself source metadata, not the user's
            // filename; preserve all release/region tags and only drop extension.
            for(const auto& name:{title,std::filesystem::path(rom.name).stem().string()}){
                if(name.empty() || name.find('/')!=std::string::npos || name.find('\\')!=std::string::npos)continue;
                if(std::find(entry->names.begin(),entry->names.end(),name)==entry->names.end() && entry->names.size()<8)
                    entry->names.push_back(name);
            }
        }
    }
}

std::vector<std::string> ArtworkNames::find(const std::string& sha1,std::uint64_t size) const
{
    const auto found=entries_.find(sha1);if(found==entries_.end())return {};
    for(const auto& entry:found->second)if(entry.size==size && !entry.ambiguous)return entry.names;
    return {};
}

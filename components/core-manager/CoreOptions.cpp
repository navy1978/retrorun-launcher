#include "CoreOptions.h"
#include <pugixml.hpp>
#include <sys/stat.h>
#include <set>
#include <algorithm>

CoreOptions loadCoreOptions(const std::filesystem::path& path,const std::filesystem::path& directory){
    CoreOptions result;result.core=path.filename().string();
    const auto file=directory/(result.core+".xml");
    std::error_code error;
    if(!std::filesystem::is_regular_file(file,error) || error || std::filesystem::file_size(file,error)>512*1024 || error)return result;
    struct stat info{};if(stat(path.c_str(),&info)!=0)return result;
#ifdef __APPLE__
    const auto stamp=info.st_mtimespec;
#else
    const auto stamp=info.st_mtim;
#endif
    const auto modified=std::to_string(static_cast<long long>(stamp.tv_sec)*1000000000+stamp.tv_nsec);
    pugi::xml_document doc;if(!doc.load_file(file.c_str()))return result;
    const auto root=doc.child("coreOptions");
    if(result.core!=root.attribute("core").value() || modified!=root.attribute("modified").value() || root.attribute("bytes").as_ullong()!=static_cast<unsigned long long>(info.st_size))return result;
    const std::string identity=root.attribute("identity").value();
    if(identity.size()==16 && identity.find_first_not_of("0123456789abcdef")==std::string::npos)result.identity=identity;
    std::set<std::string> keys;
    for(auto node:root.children("option")){
        CoreOption option;option.key=node.attribute("key").value();option.label=node.attribute("label").value();option.defaultValue=node.attribute("default").value();
        option.category=node.attribute("category").value();if(option.category.size()>4096)return {result.core,{}};
        option.description=node.attribute("description").value();if(option.description.size()>4096)return {result.core,{}};
        if(keys.size()>=512 || option.key.empty() || option.key.size()>256 || option.key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=std::string::npos || option.label.size()>4096 || option.key.rfind("retrorun_",0)==0 || !keys.insert(option.key).second)return {result.core,{}};
        for(auto value:node.children("value")){
            if(option.values.size()>=128 || std::string(value.attribute("id").value()).size()>4096 || std::string(value.attribute("label").value()).size()>4096)return {result.core,{}};
            option.values.push_back({value.attribute("id").value(),value.attribute("label").value()});
        }
        if(option.values.empty())continue;
        if(option.defaultValue.empty())option.defaultValue=option.values.front().value;
        // Some shipped cores register a default absent from their option list.
        // Preserve that real default for inheritance, but do not invent a new
        // selectable value; explicit choices stay within the advertised list.
        if(option.defaultValue.size()>4096)return {result.core,{}};
        if(option.label.empty())option.label=option.key;
        result.definitions.push_back(std::move(option));
    }
    return result;
}

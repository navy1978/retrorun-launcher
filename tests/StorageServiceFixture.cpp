// Minimal protocol entry point exercising the production SD2 handler offline.
#include "Sd2Service.h"
#include <iostream>
int main(int argc,char** argv){
    std::map<std::string,std::string> args;
    for(int i=1;i+1<argc;i+=2)args[argv[i]]=argv[i+1];
    pugi::xml_document doc;auto result=doc.append_child("result");
    try{sd2_service::handle(result,args);}
    catch(const std::exception& error){result.append_attribute("error")=error.what();doc.save(std::cout);return 1;}
    doc.save(std::cout);return 0;
}

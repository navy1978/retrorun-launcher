#pragma once
#include <iostream>
#include <sstream>
#include <pugixml.hpp>
namespace backup_events {
inline void send(pugi::xml_node event){std::ostringstream text;event.print(text,"",pugi::format_raw);std::cout<<"RETRORUN_EVENT "<<text.str()<<'\n'<<std::flush;}
inline void phase(const char* stage,const char* label){pugi::xml_document d;auto e=d.append_child("event");e.append_attribute("stage")=stage;e.append_attribute("label")=label;send(e);}
}

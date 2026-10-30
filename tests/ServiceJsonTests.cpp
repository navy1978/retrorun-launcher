#include "ServiceJson.h"
#include <cassert>
#include <iostream>
int main(){
 ServiceJson empty("{}");assert(empty.get("error").empty());
 ServiceJson data("{\"remotes\":[\"vault\",\"second\"],\"type\":\"alias\",\"finished\":true,\"jobid\":123,\"output\":{\"State\":\"next\"},\"line\":\"escaped\\nstring\"}");
 assert(data.get("type")=="alias" && data.boolean("finished") && data.number("jobid")==123);
 assert(data.object("output").get("State")=="next" && data.array("remotes")[1].get("value")=="second");
 assert(data.get("line")=="escaped\nstring" && ServiceJson::quote("\"a\n")=="\"\\\"a\\u000a\"");
 for(const auto* bad:{"", "{", "{} {}", "[}", "{\"bad\":\"\n\"}"}){bool rejected=false;try{ServiceJson value(bad);value.get("anything");}catch(...){rejected=true;}assert(rejected);}
 std::cout<<"Bounded cloud JSON fields, nested objects, arrays, Unicode-safe strings and malformed input passed\n";
}

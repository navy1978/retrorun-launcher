#pragma once
#include <pugixml.hpp>
#include <map>
#include <string>
#include <functional>
#include <istream>
#include <stdexcept>

namespace achievement_account {
class AuthenticationRequired : public std::runtime_error {public:using std::runtime_error::runtime_error;};
struct Login {std::string username,token;};
Login credentials(const std::string& config);
using Authenticate=std::function<Login(const std::string&,const std::string&)>;
Login parseLogin(const std::string& response);
Login loginResponse(long httpStatus,const std::string& response);
Login authenticate(const std::string& username,const std::string& password);
// On-demand OS backend only. No token/password is returned to the SDL process.
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args,
            std::istream& input,Authenticate login=authenticate);
}

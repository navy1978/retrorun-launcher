#include "NetworkDiagnostics.h"
#include <stdexcept>
#include <iostream>
int main(){
    using network_diagnostics::parsePublicAddress;
    if(parsePublicAddress(" 192.0.2.7\n")!="192.0.2.7" || parsePublicAddress("2001:db8::1")!="2001:db8::1")throw std::runtime_error("Valid IP rejected");
    for(const auto& text:{std::string{},std::string("error"),std::string("999.0.0.1"),std::string("127.0.0.1 extra"),std::string("<html>failure</html>"),std::string(129,'1'),std::string("127.0.0.1\0extra",15)})
        if(!parsePublicAddress(text).empty())throw std::runtime_error("Invalid public IP accepted");
    std::cout<<"Bounded IPv4/IPv6 network diagnostic responses passed\n";
}

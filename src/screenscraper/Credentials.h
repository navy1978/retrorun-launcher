#pragma once
#include <string>

namespace screenscraper {
struct Credentials {
    std::string developer, password, software="RetroRun", user, userPassword;

    bool available() const
    {
        return !developer.empty() && !password.empty() && !software.empty();
    }
};
}

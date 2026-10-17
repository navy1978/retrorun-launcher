#pragma once
#include <string>

struct Game
{
    std::string name;
    std::string path;

    // Optional EmulationStation gamelist.xml metadata.
    std::string description;
    std::string image;
    std::string marquee;
    std::string video;
    std::string developer;
    std::string publisher;
    std::string genre;
    std::string players;
    std::string releaseDate;
    float rating = -1.0f;
    int playCount = 0;
    bool favorite = false;
};

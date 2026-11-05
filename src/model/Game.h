#pragma once
#include <string>

enum class MetadataState { NotAttempted, Success, Partial, Failed };
enum class ArtworkOrigin { Absent, Original, Generated };

struct Game
{
    std::string name;
    std::string path;

    // Optional EmulationStation gamelist.xml metadata.
    std::string description;
    std::string image; // Original/custom only; synthetic PNGs never enter this field.
    std::string systemId, systemTitle, logicalRoot, relativePath;
    MetadataState metadataState = MetadataState::NotAttempted;
    ArtworkOrigin artworkOrigin = ArtworkOrigin::Absent;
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

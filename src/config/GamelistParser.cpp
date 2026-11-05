#include "GamelistParser.h"
#include <pugixml.hpp>
#include <cstdlib>
#include <iostream>

GamelistParser::MetadataMap GamelistParser::parse(
    const std::filesystem::path& gamelistPath) const
{
    MetadataMap metadata;

    if (!std::filesystem::exists(gamelistPath)) {
        return metadata;
    }

    pugi::xml_document document;
    const auto result = document.load_file(gamelistPath.string().c_str());

    if (!result) {
        std::cerr << "Unable to parse gamelist: "
                  << gamelistPath << ": "
                  << result.description() << std::endl;
        return metadata;
    }

    const auto gameList = document.child("gameList");
    if (!gameList) {
        std::cerr << "Invalid gamelist.xml: missing <gameList>: "
                  << gamelistPath << std::endl;
        return metadata;
    }

    const auto romDirectory = gamelistPath.parent_path();

    for (const auto node : gameList.children("game")) {
        const std::string pathValue = node.child_value("path");
        if (pathValue.empty()) {
            continue;
        }

        Game game;
        game.path = normalizeGamePath(pathValue, romDirectory);
        game.name = node.child_value("name");
        game.description = node.child_value("desc");
        auto resolveMediaPath = [&](const char* value) -> std::string {
            if (!value || *value == '\0') return {};
            std::filesystem::path mediaPath(value);
            if (mediaPath.is_relative()) mediaPath = romDirectory / mediaPath;
            return std::filesystem::absolute(mediaPath).lexically_normal().string();
        };

        game.image = resolveMediaPath(node.child_value("image"));
        game.artworkOrigin = game.image.empty() ? ArtworkOrigin::Absent : ArtworkOrigin::Original;
        const auto scrape = node.child("retrorunScrape");
        if(std::string(scrape.attribute("cover").as_string())=="generated")game.artworkOrigin=ArtworkOrigin::Generated;
        const std::string state = scrape.attribute("state").as_string();
        if (state=="success") game.metadataState=MetadataState::Success;
        else if (state=="partial") game.metadataState=MetadataState::Partial;
        else if (state=="failed") game.metadataState=MetadataState::Failed;
        else if (scrape) game.metadataState=game.image.empty()?MetadataState::Partial:MetadataState::Success;
        // Cached generated artwork is deliberately resolved outside gamelist.xml.
        game.marquee = resolveMediaPath(node.child_value("marquee"));
        game.video = resolveMediaPath(node.child_value("video"));
        game.developer = node.child_value("developer");
        game.publisher = node.child_value("publisher");
        game.genre = node.child_value("genre");
        game.players = node.child_value("players");
        game.releaseDate = node.child_value("releasedate");
        game.rating = parseFloat(node.child_value("rating"));
        game.playCount = parseInt(node.child_value("playcount"));
        game.favorite = parseBool(node.child_value("favorite"));

        metadata[game.path] = std::move(game);
    }

    return metadata;
}

std::string GamelistParser::normalizeGamePath(
    const std::filesystem::path& gamePath,
    const std::filesystem::path& romDirectory)
{
    std::filesystem::path path = gamePath;

    if (path.is_relative()) {
        path = romDirectory / path;
    }

    return std::filesystem::absolute(path).lexically_normal().string();
}

bool GamelistParser::parseBool(const char* value)
{
    if (!value) return false;
    const std::string text(value);
    return text == "true" || text == "1";
}

int GamelistParser::parseInt(const char* value)
{
    if (!value || *value == '\0') return 0;
    return std::atoi(value);
}

float GamelistParser::parseFloat(const char* value)
{
    if (!value || *value == '\0') return -1.0f;
    return std::strtof(value, nullptr);
}

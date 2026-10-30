#pragma once
#include <functional>
#include <string>
#include <cstdint>
namespace https_stream {
using Sink=std::function<void(const char*,std::size_t)>;
using Progress=std::function<bool(std::uint64_t,std::uint64_t)>;
// Streaming only: caller owns bounded storage, retry and atomic publication.
void get(const std::string& url,const Sink& sink,long timeout=120,Progress progress={});
}

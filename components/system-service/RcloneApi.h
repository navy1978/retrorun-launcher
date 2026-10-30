#pragma once
#include "ServiceJson.h"
#include <filesystem>
#include <functional>
#include <string>
#include <sys/types.h>
namespace cloud {
struct Error:std::runtime_error{std::string code;Error(std::string kind,std::string message):std::runtime_error(std::move(message)),code(std::move(kind)){} };
void fail(const std::string& raw);
void privateConfig(const std::filesystem::path& path);
std::string executable();
// Lifetime is one worker request. The control API never listens on the network.
class RcloneApi {
 std::filesystem::path temporary_,socket_;pid_t pid_=-1;
public:
 explicit RcloneApi(const std::filesystem::path& config);
 ~RcloneApi();
 RcloneApi(const RcloneApi&)=delete;RcloneApi& operator=(const RcloneApi&)=delete;
 ServiceJson call(const std::string& method,const std::string& payload="{}",bool allowError=false);
 ServiceJson waitJob(std::uint64_t job,const std::function<void()>& tick={});
 void stop();
};
}

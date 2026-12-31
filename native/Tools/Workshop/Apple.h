// MIT. These entry points are shared by the game and the isolated tests.
#pragma once
#include <filesystem>
#include <string>
namespace air_workshop {
std::string checkPaint(const std::filesystem::path& source);
int run(const std::filesystem::path& home,int argc,char** argv);
}

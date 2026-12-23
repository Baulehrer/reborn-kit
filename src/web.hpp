// What a browser does differently: it decides when the next picture comes, shows its own file dialog, and files the
// player should get are downloads.
#pragma once

#ifdef __EMSCRIPTEN__
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reborn::web {

void start();      // before SDL opens the window
void nextPicture();  // lets the browser show what was drawn
void wait(int milliseconds);
void choose(const std::string& kinds, bool folder, std::function<void(std::vector<std::filesystem::path>)> done);
void forget(const std::vector<std::filesystem::path>& files);  // chosen or dropped files are copies in memory
void download(const std::string& file);
void showLicences();

}  // namespace reborn::web
#endif

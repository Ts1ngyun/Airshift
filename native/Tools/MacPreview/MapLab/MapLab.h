// Airshift | native map workshop. Every edit stays in the draft until Apply.
#pragma once
#import <AppKit/AppKit.h>
#include "MapLayout.h"
#include <filesystem>
#include <functional>

namespace air_maplab {
using ApplyCallback=std::function<void(air::MapLayoutPtr)>;
air::MapLayoutPtr load(const std::filesystem::path& home) noexcept;
struct Selection {
    air::MapLayoutPtr map;
    int index=0;
    bool saved=false,failed=false;
};
air::MapLayoutPtr readChecked(const std::filesystem::path&);
air::MapLayoutPtr builtin(const std::filesystem::path& flight,int index,const std::filesystem::path& home={}) noexcept;
// -1 reads the last selection. 0 Frost Bay, 1 Iceland, 2 Space Center, 3 saved deployment, 4 imported ZIP.
Selection choose(const std::filesystem::path& home,const std::filesystem::path& flight,int index=-1) noexcept;
void open(NSWindow* parent,const std::filesystem::path& home,air::MapLayoutPtr active,
          ApplyCallback apply,const std::filesystem::path& flightContent);
}

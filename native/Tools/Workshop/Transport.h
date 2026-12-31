// Native transport for the desktop service. No general-purpose URL entry.
#pragma once
#include "Catalog.h"
namespace air_workshop {
void download(const string& address,const fs::path& output,uint64_t limit,const Progress& progress);
bool permitted(const string& address,bool redirect=false);
}

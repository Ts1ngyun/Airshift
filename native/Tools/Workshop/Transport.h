// Native transport for the desktop service. No general-purpose URL entry.
#pragma once
#include "Catalog.h"
#include <atomic>
namespace air_workshop {
void download(const string& address,const fs::path& output,uint64_t limit,const Progress& progress);
#if defined(__APPLE__)
void downloadCancellable(const string&,const fs::path&,uint64_t,const Progress&,const std::atomic_bool*);
#endif
bool permitted(const string& address,bool redirect=false);
}

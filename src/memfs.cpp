#include "memfs.h"
#include <algorithm>

// Constructor & Destructor
MemFS::MemFS() {}
MemFS::~MemFS() {}

// CREATE
bool MemFS::create(const std::string &name) {
    std::unique_lock<std::shared_mutex> lk(index_lock);
    if (files.count(name)) return false; // already exists
    files[name] = std::make_unique<File>(name);
    return true;
}

// WRITE (not used yet in CLI)
bool MemFS::write(const std::string &name, const std::string &payload) {
    return false;
}

// READ (not used yet in CLI)
std::pair<bool,std::string> MemFS::read(const std::string &name) const {
    return {false, ""};
}

// DELETE (not used yet in CLI)
bool MemFS::remove(const std::string &name) {
    return false;
}

// LS
std::vector<std::string> MemFS::ls(bool) const {
    std::vector<std::string> result;
    for (auto &p : files) result.push_back(p.first);
    std::sort(result.begin(), result.end());
    return result;
}

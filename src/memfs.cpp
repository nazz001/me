#include "memfs.h"
#include <algorithm>

// Constructor & Destructor
MemFS::MemFS() {}
MemFS::~MemFS() {}
// Default constructor and destructor


// CREATE
bool MemFS::create(const std::string &name) {
    std::unique_lock<std::shared_mutex> lk(index_lock);
    // acquire exclusive lock for writing
    if (files.count(name)) return false; // already exists
    files[name] = std::make_unique<File>(name);
    // create new File object and add to map
    // using make_unique for better performance and safety
    return true;
}

// WRITE (not used yet in CLI)
bool MemFS::write(const std::string &name, const std::string &payload) {
    std::shared_lock<std::shared_mutex> lk(index_lock);
    // auquire share lock for reading
    auto it = files.find(name);
    if (it == files.end()) return false; // file not found
// if files map does not contain file with given name
    // then return false
    File *f = it->second.get();
    // get pointer to File object
    // using get() to access raw pointer from unique_ptr
    // this is safe because we hold the lock on index_lock
    // so no other thread can modify files map while we are writing
    // to the file
    std::lock_guard<std::mutex> guard(f->lock);
    // acquire lock on the file itself
    f->data.assign(payload.begin(), payload.end());
    // copy payload to file data vector
    f->size = f->data.size();
    // update file size
    // size is the number of bytes in the file
    return true;
}

// READ (not used yet in CLI)
std::pair<bool,std::string> MemFS::read(const std::string &name) const {
    std::shared_lock<std::shared_mutex> lk(index_lock);
    auto it = files.find(name);
    if (it == files.end()) return {false, ""};

    File *f = it->second.get();
    std::lock_guard<std::mutex> guard(f->lock);
    return {true, std::string(f->data.begin(), f->data.end())};
    // return pair of bool indicating success and string with file content
    // if file does not exist, returns false and empty string
    // if file exists, returns true and content as string
}

// DELETE (not used yet in CLI)

bool MemFS::remove(const std::string &name) {
    std::unique_lock<std::shared_mutex> lk(index_lock);
    auto it = files.find(name);
    if (it == files.end()) return false; // not found
    files.erase(it);
    return true;
}



// LS
std::vector<std::string> MemFS::ls(bool) const {
    std::vector<std::string> result;
    for (auto &p : files) result.push_back(p.first);
    // collect all file names
    std::sort(result.begin(), result.end());
    // sort file names alphabetically
    return result;
}

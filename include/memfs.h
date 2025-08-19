// include/memfs.h
#pragma once
// to include header files only one translation unit
#include <string>
// file name payload
#include <vector>
// stoiring file content
#include <unordered_map>
// to mapping file names to File objects
#include <memory>

#include <mutex>
// for per file locking
#include <shared_mutex>
// read like lock on file index

struct File {
    std::string name;
    // file name
    std::vector<char> data;
    // file content
    size_t size;
    // file size
    // timestamps left for later
    std::mutex lock; // per-file lock (for later)
    File(const std::string& n): name(n), size(0) {}
    // constructor initializes name and size
};

class MemFS {
public:
    MemFS();
    ~MemFS();
    // default constructor and destructor
    bool create(const std::string& name);
    // create a file with given name 
    bool write(const std::string& name, const std::string& payload);
    // write payload to file with given name
    // returns true if file exists and write was successful
    std::pair<bool,std::string> read(const std::string& name) const;
    // read file with given name
    // returns pair of bool indicating success and string with file content
    // if file does not exist, returns false and empty string
    bool remove(const std::string& name);
    // remove file with given name
    // returns true if file existed and was removed
    std::vector<std::string> ls(bool longfmt=false) const;
    bool save(const std::string &path) const;
    bool load(const std::string &path);
    // list files in the filesystem
    // returns vector of file names, optionally with long format
    // if longfmt is true, returns names with sizes
private:
    std::unordered_map<std::string, std::unique_ptr<File>> files;
    // map of file names to File objects
    // using unique_ptr for automatic memory management
    // unique_ptr allows for exclusive ownership of File objects
    // when a File object is removed from the map, it is automatically deleted
    /*
    Exclusive ownership

Only one unique_ptr can own a given object at a time.

You cannot copy a unique_ptr, but you can transfer ownership using std::move.

Automatic memory management

When a unique_ptr goes out of scope, it automatically deletes the object it owns.

This prevents memory leaks since you don’t need to manually call delete.

Lightweight replacement for raw pointers

Wraps a raw pointer with RAII (Resource Acquisition Is Initialization).
    
    
    */
    mutable std::shared_mutex index_lock;
    // shared lock for file index
    // allows multiple readers or one writer at a time
    // used to protect access to files map
};

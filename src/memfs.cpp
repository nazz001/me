#include "memfs.h"
#include <fstream>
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

bool MemFS::save(const std::string &path) const {
    std::ofstream out(path, std::ios::binary);
    // open file for binary writing
    if (!out) return false;
    // check if file opened successfully

    std::shared_lock<std::shared_mutex> lk(index_lock);  //doubt
    // take a shared lock for reading
    // this allows multiple readers or one writer at a time
    // we need to protect access to files map while writing to file
    // so we use shared lock here
    // this allows multiple threads to read files map concurrently
    // but only one thread can write to it at a time

    size_t count = files.size();
    out.write(reinterpret_cast<const char*>(&count), sizeof(count));
// it writes the number of files to the output file
    // we write the count of files first
    // this allows us to read it back later when loading
    // we use reinterpret_cast to convert size_t to char pointer
    // this is safe because size_t is guaranteed to be at least as large as char*
    // so we can safely write it as binary data
    for (auto &p : files) {
        const File *f = p.second.get();
        // get pointer to File object
        // using get() to access raw pointer from unique_ptr
        size_t name_len = f->name.size();
        // get length of file name
        // we need to write file name length and content to the output file
        out.write(reinterpret_cast<const char*>(&name_len), sizeof(name_len));
        // write file name length as binary data
        // we use reinterpret_cast to convert size_t to char pointer
        out.write(f->name.data(), name_len);
// write file name content as binary data
        out.write(reinterpret_cast<const char*>(&f->size), sizeof(f->size));
        // write file size as binary data
        // we use reinterpret_cast to convert size_t to char pointer
        out.write(f->data.data(), f->size);
        // write file content as binary data
        // we use data() to get pointer to vector<char> data
    }
    return true;
}


bool MemFS::load(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;

    std::unique_lock<std::shared_mutex> lk(index_lock);
    files.clear();

    size_t count;
    in.read(reinterpret_cast<char*>(&count), sizeof(count));
// open file for binary reading
    // read the number of files from the input file
    // we read the count of files first
    for (size_t i=0; i<count; i++) {
        size_t name_len;
        // read file name length
        in.read(reinterpret_cast<char*>(&name_len), sizeof(name_len));
        // read file name length as binary data
        std::string name(name_len, '\0');
        // create string with given length
        in.read(&name[0], name_len);
// read file name content as binary data
        // we use &name[0] to get pointer to string data
        size_t size;
        in.read(reinterpret_cast<char*>(&size), sizeof(size));
        // read file size as binary data
        std::vector<char> data(size);
        // create vector with given size
        in.read(data.data(), size);
        // read file content as binary data

        // auto f = std::make_unique<File>();
        // files[name] = std::make_unique<File>(name);
        auto f = std::make_unique<File>(name);

        // create new File object
        // using make_unique for better performance and safety
        f->name = name;
        // set file name
        f->size = size;
        // set file size
        f->data = std::move(data);  
        // important cinfusing so take care
        // move file content to File object
        // this transfers ownership of data vector to File object
        files[name] = std::move(f);
        // add File object to files map
    }
    return true;
}
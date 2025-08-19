#include "memfs.h"
#include <iostream>
#include <sstream>


int main(){
     std::string password;
    std::cout << "Enter your password: ";
    std::cin >> password;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n'); 
    // here i was getting one problem 

  MemFS fs;
  std::string persist_file = "persist/" + password + ".img";
//   std::cout << "Welcome! Loaded filesystem for user: " << password << "\n";
if(fs.load(persist_file))  // load if exists
    std::cout << "Welcome! Loaded filesystem for user: " << password << "\n";
else
    // std::cout << "Welcome! No previous data found, starting fresh for user: " << password << "\n";
        std::cout << "Welcome new user: " << password << " (starting with empty filesystem)\n";
  std::string line;
  std::cout << "memfs> ";
  while(std::getline(std::cin, line)){
    std::istringstream iss(line);
    // split line into words
   
    std::string cmd; iss >> cmd;
    // first word is command
    if (cmd == "CREATE") {
      std::string fn; while(iss >> fn) {
        if (fs.create(fn)) std::cout << "OK created " << fn << "\n";
        else std::cout << "ERR exists " << fn << "\n";
        // create file with given name
      }
    } else if (cmd == "LS") {
      for (auto &e : fs.ls(false)) std::cout << e << "\n";
    //   print list of all files


    }
    else if(cmd=="WRITE")
    {
        std::string fn, payload;
    iss >> fn;
    std::getline(iss, payload); // grab rest of line as data
    if (!payload.empty() && payload[0] == ' ') payload.erase(0,1);
    // remove leading space if exists
    // write payload to file with given name
    if (fs.write(fn, payload))
        std::cout << "OK written to " << fn << "\n";
    else
        std::cout << "ERR no such file " << fn << "\n";
        
    }
    else if(cmd=="READ")
    {
    std::string fn;
    iss >> fn;
    auto [ok, data] = fs.read(fn);
    if (ok)
        std::cout << "OK \"" << data << "\"\n";
    else
        std::cout << "ERR no such file " << fn << "\n";

    }
    else if (cmd == "DELETE") {
    std::string fn;
    iss >> fn;
    if (fs.remove(fn))
        std::cout << "OK deleted " << fn << "\n";
    else
        std::cout << "ERR no such file " << fn << "\n";
}
    // remove file with given name



    else if (cmd == "EXIT") {
    std::string arg;
    iss >> arg;
    if (arg == "--persist") {
        if (fs.save(persist_file))
            std::cout << "OK persisted, bye\n";
        else
            std::cout << "ERR could not persist\n";
    }
    break;
}
else if (cmd == "HELP") {
    std::cout << "Available commands:\n"
              << "  CREATE <file>      - create a new file\n"
              << "  WRITE <file> <txt> - write text to a file\n"
              << "  READ <file>        - read contents of a file\n"
              << "  DELETE <file>      - delete a file\n"
              << "  LS                 - list files\n"
              << "  EXIT               - exit without saving\n"
              << "  EXIT --persist     - save filesystem and exit\n"
              << "  HELP               - show this message\n";
}


    else std::cout << "unknown\n";
    // else print unknown command
    std::cout << "memfs> ";
  }
  return 0;
}

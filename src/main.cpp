#include "memfs.h"
#include <iostream>
#include <sstream>

int main(){
  MemFS fs;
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
     else if (cmd=="EXIT") break;
    //  if break specified break it
    else std::cout << "unknown\n";
    // else print unknown command
    std::cout << "memfs> ";
  }
  return 0;
}

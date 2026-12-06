#pragma once
#include <filesystem>
#include <fstream>
#include <array>
#include <cstdint>
#include <string>
// Stream embedded assets to a versioned local cache. No full archive copy in RAM.
inline bool PrepareStandaloneAssets() {
    namespace fs=std::filesystem;
    try {
        fs::path executable=fs::path(GetApplicationDirectory()) / "Aether.exe";
        std::ifstream input(executable,std::ios::binary);
        if(!input) return true; // unpackaged developer build
        input.seekg(0,std::ios::end); auto length=input.tellg();
        if(length<32) return true;
        input.seekg(-32,std::ios::end);
        char magic[8]; uint64_t offset=0,version=0; uint32_t count=0,reserved=0;
        input.read(magic,8); input.read((char*)&offset,8); input.read((char*)&version,8);
        input.read((char*)&count,4); input.read((char*)&reserved,4);
        if(std::string(magic,8)!="AETHER01") return true;
        if(offset>(uint64_t)length-32 || count>10000) return false;
        fs::path root=fs::temp_directory_path()/"AetherGame"/std::to_string(version);
        fs::create_directories(root);
        if(!fs::exists(root/"complete")) {
            input.seekg(offset);
            std::array<char,65536> buffer;
            for(uint32_t i=0;i<count;++i) {
                uint32_t nameSize=0; uint64_t bytes=0;
                input.read((char*)&nameSize,4); input.read((char*)&bytes,8);
                if(!input || nameSize==0 || nameSize>1024 || bytes>(uint64_t)length) return false;
                std::string name(nameSize,'\0'); input.read(name.data(),nameSize);
                fs::path relative(name);
                if(relative.is_absolute()) return false;
                for(const auto& part:relative) if(part=="..") return false;
                fs::path output=root/relative; fs::create_directories(output.parent_path());
                std::ofstream file(output,std::ios::binary|std::ios::trunc);
                while(bytes) {
                    size_t n=(size_t)std::min<uint64_t>(bytes,buffer.size());
                    if(!input.read(buffer.data(),n) || !file.write(buffer.data(),n)) return false;
                    bytes-=n;
                }
            }
            std::ofstream(root/"complete")<<version;
        }
        fs::current_path(root);
        return true;
    } catch(...) { return false; }
}

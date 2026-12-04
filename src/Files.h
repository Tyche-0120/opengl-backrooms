#pragma once
#include <cstdio>
#include <string>
#include <stdexcept>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/stat.h>
#include <cerrno>
#endif

// Small UTF-8 file helpers keep Chinese paths working even with older MinGW,
// whose std::filesystem Windows implementation is incomplete.
namespace files {
#ifdef _WIN32
inline std::wstring wide(const std::string& s) {
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0);
    std::wstring r(size_t(n),L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),int(s.size()),&r[0],n);return r;
}
inline std::string utf8(const std::wstring& s) {
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string r(size_t(n),'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),int(s.size()),&r[0],n,nullptr,nullptr);return r;
}
#endif
struct Path {
    std::string value;
    Path()=default;
    Path(const char* p):value(p){}
    Path(const std::string& p):value(p){}
    std::string string()const{return value;}
    Path parent_path()const {auto p=value.find_last_of("/\\");return p==std::string::npos?Path("."):Path(value.substr(0,p));}
    Path operator/(const Path& other)const{return value+"/"+other.value;}
};
inline FILE* open(const Path& path,const char* mode) {
#ifdef _WIN32
    return _wfopen(wide(path.value).c_str(),wide(mode).c_str());
#else
    return fopen(path.value.c_str(),mode);
#endif
}
inline bool exists(const Path& p) {
#ifdef _WIN32
    return GetFileAttributesW(wide(p.value).c_str())!=INVALID_FILE_ATTRIBUTES;
#else
    struct stat s;return stat(p.value.c_str(),&s)==0;
#endif
}
inline void create_directories(const Path& p) {
    if(p.value.empty()||p.value=="."||exists(p))return;
    create_directories(p.parent_path());
#ifdef _WIN32
    if(!CreateDirectoryW(wide(p.value).c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)
#else
    if(mkdir(p.value.c_str(),0755)!=0&&errno!=EEXIST)
#endif
        throw std::runtime_error("Cannot create directory: "+p.value);
}
inline Path executable(const char* fallback) {
#ifdef _WIN32
    (void)fallback;std::wstring buf(32768,L'\0');DWORD n=GetModuleFileNameW(nullptr,&buf[0],DWORD(buf.size()));buf.resize(n);return utf8(buf);
#else
    return fallback;
#endif
}
inline std::string read(const Path& p) {
    FILE* f=open(p,"rb");if(!f)throw std::runtime_error("Cannot read: "+p.value);
    std::string result;char buffer[4096];size_t n;
    while((n=fread(buffer,1,sizeof(buffer),f))!=0)result.append(buffer,n);
    fclose(f);return result;
}
inline void write(const Path& p,const std::string& s) {
    FILE* f=open(p,"wb");if(!f)throw std::runtime_error("Cannot write: "+p.value);
    bool ok=fwrite(s.data(),1,s.size(),f)==s.size();int closed=fclose(f);
    if(!ok||closed!=0)throw std::runtime_error("File write failed: "+p.value);
}
}

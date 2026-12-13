#include "catalog.hpp"
#include <iostream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <spawn.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#include <crt_externs.h>
#else
extern char** environ;
#endif
#endif

namespace showcase {
namespace fs=std::filesystem;
int run(const fs::path& directory,bool check);

fs::path binary(const fs::path& directory,const Example& item) {
    auto path=directory/item.program;
#ifdef _WIN32
    path+=L".exe";
#endif
    return path;
}

bool launch(const fs::path& directory,const Example& item) {
    // Only the compiled-in list can start a program. No shell, PATH lookup or user arguments.
    auto file=binary(directory,item);
#ifdef _WIN32
    STARTUPINFOW start{sizeof(STARTUPINFOW)};
    PROCESS_INFORMATION process{};
    std::wstring command=L"\""+file.wstring()+L"\"";
    if (!CreateProcessW(file.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                        nullptr,directory.c_str(),&start,&process)) return false;
    CloseHandle(process.hThread); CloseHandle(process.hProcess);
    return true;
#else
    std::string name=file.string();
    char* args[]={name.data(),nullptr};
    pid_t pid;
#ifdef __APPLE__
    char** env=*_NSGetEnviron();
#else
    char** env=environ;
#endif
    return posix_spawn(&pid,name.c_str(),nullptr,nullptr,args,env)==0;
#endif
}

void reapDemos() {
#ifndef _WIN32
    while (waitpid(-1,nullptr,WNOHANG)>0) {}
#endif
}

fs::path executable() {
#ifdef _WIN32
    std::wstring path(32768,L'\0');
    auto n=GetModuleFileNameW(nullptr,path.data(),DWORD(path.size()));
    if (!n || n>=path.size()) throw std::runtime_error("Cannot locate gallery");
    path.resize(n);
    return path;
#elif defined(__APPLE__)
    std::uint32_t size=0;
    _NSGetExecutablePath(nullptr,&size);
    std::string name(size,'\0');
    if (_NSGetExecutablePath(name.data(),&size)!=0) throw std::runtime_error("Cannot locate gallery");
    return fs::canonical(name.c_str());
#else
    return fs::read_symlink("/proc/self/exe");
#endif
}
} // namespace showcase

#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int) {
    const bool check=std::wstring_view(args)==L"--check";
#else
int main(int argc,char** argv) {
    const bool check=argc==2 && std::string_view(argv[1])=="--check";
#endif
    try {
        return showcase::run(showcase::executable().parent_path(),check);
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
#ifdef _WIN32
        if (!check) MessageBoxA(nullptr,e.what(),"XnShowcase",MB_ICONERROR);
#endif
        return 1;
    }
}

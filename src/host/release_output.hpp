#pragma once
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <string>
namespace cusa100release {
namespace fs=std::filesystem;
inline bool redirect(FILE* stream,const fs::path& path){
#ifdef _WIN32
 return ::_wfreopen(path.c_str(),L"w",stream)!=nullptr;
#else
 return std::freopen(path.c_str(),"w",stream)!=nullptr;
#endif
}
inline fs::path configure(bool diagnostics){
 fs::path out,err,dir;
 if(diagnostics){
  auto stamp=std::chrono::system_clock::now().time_since_epoch().count();
  bool created=false;
  for(unsigned i=0;i<1000&&!created;++i){dir=fs::path("diagnostics-"+std::to_string(stamp)+"-"+std::to_string(i));created=fs::create_directory(dir);}
  if(!created)throw std::runtime_error("Cannot create diagnostic directory");
  out=dir/"game.log";err=dir/"errors.log";
 }else{
#ifdef _WIN32
  out=err=L"NUL";
#else
  out=err="/dev/null";
#endif
 }
 if(!redirect(stdout,out))throw std::runtime_error("Cannot initialize standard output");
 if(!redirect(stderr,err))throw std::runtime_error("Cannot initialize error output");
 return dir;
}
}

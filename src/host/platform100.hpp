#pragma once
// Stage100B1: private platform primitive prototype; not yet wired into game.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include <exception>
#include <system_error>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <ucontext.h>
#endif
namespace cusa100 {
namespace fs=std::filesystem;
inline void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
#ifdef _WIN32
inline void oscheck(bool b,const char* m){if(!b)throw std::system_error(GetLastError(),std::system_category(),m);}
struct File {HANDLE h=INVALID_HANDLE_VALUE; explicit File(HANDLE v):h(v){} ~File(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);} File(const File&)=delete;File& operator=(const File&)=delete; void close(){HANDLE v=h;h=INVALID_HANDLE_VALUE;oscheck(CloseHandle(v)!=0,"close");}};
inline void regular_handle(HANDLE h){BY_HANDLE_FILE_INFORMATION i{};oscheck(GetFileInformationByHandle(h,&i)!=0,"file information");check(!(i.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&GetFileType(h)==FILE_TYPE_DISK,"not a regular non-reparse file");}
inline void parent(const fs::path& p){auto d=p.parent_path();if(d.empty())d=L".";DWORD a=GetFileAttributesW(d.c_str());oscheck(a!=INVALID_FILE_ATTRIBUTES,"parent attributes");check((a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT),"invalid parent directory");}
inline void target(const fs::path& p){DWORD a=GetFileAttributesW(p.c_str());if(a==INVALID_FILE_ATTRIBUTES){oscheck(GetLastError()==ERROR_FILE_NOT_FOUND,"target attributes");return;}check(!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),"invalid destination");}
class Lock { File f_; public:explicit Lock(const fs::path& p):f_((parent(p),CreateFileW(p.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr))){oscheck(f_.h!=INVALID_HANDLE_VALUE,"open lock");regular_handle(f_.h);OVERLAPPED o{};oscheck(LockFileEx(f_.h,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&o)!=0,"exclusive lock");}};
inline std::vector<uint8_t> read_exact(const fs::path& p,size_t size){parent(p);File f(CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));oscheck(f.h!=INVALID_HANDLE_VALUE,"open read");regular_handle(f.h);LARGE_INTEGER n{};oscheck(GetFileSizeEx(f.h,&n)!=0,"size");check(n.QuadPart>=0&&uint64_t(n.QuadPart)==size,"wrong file size");std::vector<uint8_t> out(size);size_t pos=0;while(pos<size){DWORD got=0;oscheck(ReadFile(f.h,out.data()+pos,DWORD((std::min)(size-pos,size_t(1<<20))),&got,nullptr)!=0,"read");check(got>0,"short read");pos+=got;}return out;}
inline void publish(const fs::path& p,const std::vector<uint8_t>& data,bool replace){parent(p);target(p);static std::atomic<unsigned> seq{0};auto tmp=p;tmp+=L".tmp."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(++seq);File f(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));oscheck(f.h!=INVALID_HANDLE_VALUE,"exclusive temporary file");try{size_t pos=0;while(pos<data.size()){DWORD n=0;oscheck(WriteFile(f.h,data.data()+pos,DWORD((std::min)(data.size()-pos,size_t(1<<20))),&n,nullptr)!=0,"write");check(n>0,"short write");pos+=n;}oscheck(FlushFileBuffers(f.h)!=0,"flush file");f.close();target(p);oscheck(MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0))!=0,"publish same-directory file");}catch(...){if(f.h!=INVALID_HANDLE_VALUE){CloseHandle(f.h);f.h=INVALID_HANDLE_VALUE;}DeleteFileW(tmp.c_str());throw;}}
#else
inline void oscheck(bool b,const char* m){if(!b)throw std::system_error(errno,std::generic_category(),m);}
struct File{int fd=-1;explicit File(int v):fd(v){}~File(){if(fd>=0)::close(fd);}File(const File&)=delete;File& operator=(const File&)=delete;void close(){int v=fd;fd=-1;oscheck(::close(v)==0,"close");}};
inline struct stat regular_handle(int fd){struct stat st{};oscheck(::fstat(fd,&st)==0,"fstat");check(S_ISREG(st.st_mode),"not regular file");return st;}
inline void parent(const fs::path& p){auto d=p.parent_path();if(d.empty())d=".";check(fs::is_directory(fs::symlink_status(d)),"invalid parent directory");}
inline void target(const fs::path& p){auto st=fs::symlink_status(p);check(!fs::exists(st)||fs::is_regular_file(st),"invalid destination");}
class Lock{File f_;public:explicit Lock(const fs::path& p):f_((parent(p),::open(p.c_str(),O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK,0600))){oscheck(f_.fd>=0,"open lock");regular_handle(f_.fd);oscheck(::flock(f_.fd,LOCK_EX|LOCK_NB)==0,"exclusive lock");}};
inline std::vector<uint8_t> read_exact(const fs::path& p,size_t size){parent(p);File f(::open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));oscheck(f.fd>=0,"open read");auto st=regular_handle(f.fd);check(st.st_size>=0&&uint64_t(st.st_size)==size,"wrong file size");std::vector<uint8_t> out(size);size_t pos=0;while(pos<size){auto n=::read(f.fd,out.data()+pos,size-pos);if(n<0&&errno==EINTR)continue;oscheck(n>=0,"read");check(n>0,"short read");pos+=size_t(n);}return out;}
inline void publish(const fs::path& p,const std::vector<uint8_t>& data,bool replace){parent(p);target(p);std::string tmp=p.string()+".tmp.XXXXXX";File f(::mkstemp(tmp.data()));oscheck(f.fd>=0,"exclusive temporary file");try{size_t pos=0;while(pos<data.size()){auto n=::write(f.fd,data.data()+pos,data.size()-pos);if(n<0&&errno==EINTR)continue;oscheck(n>=0,"write");check(n>0,"short write");pos+=size_t(n);}oscheck(::fsync(f.fd)==0,"flush file");f.close();target(p);if(replace)oscheck(::rename(tmp.c_str(),p.c_str())==0,"replace");else{oscheck(::link(tmp.c_str(),p.c_str())==0,"publish exclusive");oscheck(::unlink(tmp.c_str())==0,"unlink temp");}auto d=p.parent_path();if(d.empty())d=".";File dir(::open(d.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));oscheck(dir.fd>=0&&::fsync(dir.fd)==0,"flush directory");}catch(...){::unlink(tmp.c_str());throw;}}
#endif
// Same-thread cooperative context switching; no guest execution on a second thread.
class Fiber;
class Root {friend class Fiber;std::thread::id owner_=std::this_thread::get_id();
#ifdef _WIN32
 void* context_=nullptr; bool converted_=false;
#else
 ucontext_t context_{};
#endif
public:Root(){
#ifdef _WIN32
 if(IsThreadAFiber())context_=GetCurrentFiber();else{context_=ConvertThreadToFiberEx(nullptr,FIBER_FLAG_FLOAT_SWITCH);converted_=true;}oscheck(context_!=nullptr,"convert root fiber");
#endif
 }~Root(){
#ifdef _WIN32
 if(converted_)ConvertFiberToThread();
#endif
 }Root(const Root&)=delete;Root& operator=(const Root&)=delete;};
class Fiber{Root& root_;std::function<void(Fiber&)> body_;bool done_=false;std::exception_ptr error_;
#ifdef _WIN32
 void* context_=nullptr;static VOID WINAPI entry(void* p){static_cast<Fiber*>(p)->run();}
#else
 ucontext_t context_{};std::vector<uint8_t> stack_;inline static thread_local Fiber* entering_=nullptr;static void entry(){entering_->run();}
#endif
 void run(){try{body_(*this);}catch(...){error_=std::current_exception();}done_=true;yield();std::terminate();}
public:Fiber(Root& r,std::function<void(Fiber&)> b):root_(r),body_(std::move(b)){
 check(root_.owner_==std::this_thread::get_id(),"wrong root thread");
#ifdef _WIN32
 context_=CreateFiberEx(0,2*1024*1024,FIBER_FLAG_FLOAT_SWITCH,entry,this);oscheck(context_!=nullptr,"create worker fiber");
#else
 stack_.resize(2*1024*1024);oscheck(getcontext(&context_)==0,"getcontext");context_.uc_stack.ss_sp=stack_.data();context_.uc_stack.ss_size=stack_.size();context_.uc_link=&root_.context_;makecontext(&context_,entry,0);
#endif
 }~Fiber(){
#ifdef _WIN32
 if(context_)DeleteFiber(context_);
#endif
 }Fiber(const Fiber&)=delete;Fiber& operator=(const Fiber&)=delete;bool done()const{return done_;}
 void resume(){check(root_.owner_==std::this_thread::get_id()&&!done_,"invalid resume");
#ifdef _WIN32
 SwitchToFiber(context_);
#else
 entering_=this;oscheck(swapcontext(&root_.context_,&context_)==0,"resume");
#endif
 if(error_)std::rethrow_exception(error_);}
 void yield(){check(root_.owner_==std::this_thread::get_id(),"wrong fiber thread");
#ifdef _WIN32
 SwitchToFiber(root_.context_);
#else
 oscheck(swapcontext(&context_,&root_.context_)==0,"yield");
#endif
 }
};
}

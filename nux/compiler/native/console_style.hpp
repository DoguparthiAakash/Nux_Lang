#pragma once
// Console decoration stays on stderr and never changes redirected streams.
static bool decorated(){
  DWORD mode;
  return !_wgetenv(L"NUX_PLAIN") &&
    GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE),&mode) &&
    GetConsoleMode(GetStdHandle(STD_ERROR_HANDLE),&mode);
}
static void accent(const char* message, bool warm=false){
  HANDLE h=GetStdHandle(STD_ERROR_HANDLE);
  CONSOLE_SCREEN_BUFFER_INFO info{};
  bool color=!_wgetenv(L"NO_COLOR")&&GetConsoleScreenBufferInfo(h,&info);
  if(color){
    WORD tone=(info.wAttributes&0x70)?(warm?4:1):(warm?14:11);
    SetConsoleTextAttribute(h,(info.wAttributes&~15)|tone);
  }
  std::cerr<<message;
  if(color)SetConsoleTextAttribute(h,info.wAttributes);
}

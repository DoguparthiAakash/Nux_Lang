#pragma once
#include "console_style.hpp"

// Render a bounded single-line excerpt. The location uses a one-based byte column.
static void showSourceError(const fs::path& path,const std::string& source,
                            const direct::SourceError& error){
  const size_t at=(std::min)(error.token.offset,source.size());
  const size_t newline=at==0 ? std::string::npos : source.rfind('\n',at-1);
  const size_t start=newline==std::string::npos ? 0 : newline+1;
  const size_t first=at-start>16 ? at-16 : start;
  std::string excerpt=first>start ? "..." : "";
  size_t caret=excerpt.size(),pos=first;
  while(pos<source.size() && source[pos]!='\r' && source[pos]!='\n' &&
        excerpt.size()<76){
    if(pos==at)caret=excerpt.size();
    unsigned char c=source[pos++];
    if(c=='\t')excerpt.append(4-excerpt.size()%4,' ');
    else excerpt+=c>=32 && c<=126 ? char(c) : '?';
  }
  if(at>=pos)caret=excerpt.size();
  if(pos<source.size() && source[pos]!='\r' && source[pos]!='\n')excerpt+="...";
  const auto number=std::to_string(error.token.line);
  const std::string indent(number.size()+2,' ');
  accent("  ! error",true);
  std::cerr<<"  "<<error.reason<<"\n";
  accent("    --> "); const auto utf8=path.u8string(); std::cerr<<reinterpret_cast<const char*>(utf8.c_str())<<":"<<number<<":"<<at-start+1<<"\n";
  std::cerr<<indent<<"|\n "<<number<<" | "<<excerpt<<"\n"<<indent<<"| ";
  std::cerr<<std::string(caret,' ');accent("^\n",true);
  if(error.reason=="expected ;")
    std::cerr<<indent<<"= help: end the preceding statement with ';'\n";
}

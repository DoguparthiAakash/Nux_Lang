#include "console_style.hpp"
// Split the board into signal traces and a terminal readout.
static void welcome(const char* command){
  if(!decorated())return;
  accent("\n     o---.     .-----------.     .---o\n");
  accent("  o------#=====| ");accent("N U X",true);accent(" SDK |=====#------o\n");
  accent("     o---'     '-----+-----'     '---o\n");
  accent("                     |\n");
  accent("  .--(");accent("nux@cli",true);accent(")--------'\n");
  accent("  '--> ");accent(command,true);std::cerr<<"\n\n";
}

static void commandStart(const std::wstring& command,bool temporary){
  accent("  .--(");accent("nux@cli",true);accent(")--[");
  std::cerr<<fs::path(command).string();
  accent("]---o\n  '--> ");
  std::cerr<<(temporary?"temporary native executable":"output")<<"\n";
}

static void commandEnd(const std::wstring& command,intptr_t status,ULONGLONG elapsed){
  if(status==0){
    accent("  \'<---o ");accent("finished",true);
    std::cerr<<"  ["<<elapsed<<" ms]\n";
    return;
  }
  accent("  '<---! ",true);
  std::cerr<<"[stopped] exit "<<status<<"\n";
  if(command==L"device" && status==124)
    std::cerr<<"         Check the selected port, baud rate and sample stream.\n";
  else if(command==L"run" && status==124)
    std::cerr<<"         Check the program exit code and any configured time limit.\n";
}

static void guide(){
  welcome("help");
  std::cout<<R"(Nux Preview 26

Start here
  nux play                     Try a program at the prompt
  nux docs                     Open the offline handbook
  nux search <term>            Find a library by topic or function
  nux doctor                   Check your installation

Write and run
  nux check <file.nux>         Check before running
  nux run <file.nux>           Run a temporary native build
  nux run <file.nux> --limited Apply memory, process and time limits
  nux build <file.nux> [out]   Save an executable
  nux inspect <file.nux>       List functions and types

Projects
  nux new <name>               Create a Bonfort project
  nux add <library>            Declare a dependency
  nux check | test | build | run
  nux tree | env | lock | list | fmt --check | fix
  nux env create NAME | list | packages NAME | shell NAME
  nux env exec NAME check|test|build|run
  nux pkg vendor NEW_DIR | nux env import NAME BUNDLE
  nux history status | commit "message" | log | restore ID NEW_DIR

Other targets and tools
  nux data read FILE [SHEET]    Read Office, tensor or media files
  nux data sort CSV COLUMN      Stable numeric sort
  nux data apply CSV COLUMN PROGRAM  Run Nux on an integer column
  nux data tensor FILE NAME      Export SafeTensors values as CSV
  nux data fetch HTTPS_URL NEW_FILE
  nux device list
  nux device stats samples.txt  Validate a recording and report its range
  nux device handler.nux --port COM3 [--baud N] [--count N] [--timeout-ms N]
  nux device handler.nux --replay samples.txt
  nux camera pipeline.nux INDEX new.png
  nux opencv pipeline.nux input.png output.png
  nux targets | boards | verify-frontend | version
  nux object file.nux [app.o] --target unknown [--isa PROFILE]
  nux firmware file.nux app.bin --board NAME
  nux run app.nuxe [--headless]
  nux pack <folder> <new.zip>
  nux builder <source.nux> <folder> <new-output>
  nux serve <source.nux> <port> [history.db]
  nux +preview-N <command>     Select an installed sibling SDK
  nux sdk <command>            Original SDK, if installed
  nux bonfort <command> | nux nuxe <app.nuxe>

Set NUX_PLAIN=1 to hide decorations or NO_COLOR=1 for monochrome.
)";
}

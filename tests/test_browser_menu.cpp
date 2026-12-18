// Browser menus and real FatFs file/folder operations in the assembled OS.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <sys/time.h>
#include <ctime>
#include <unistd.h>
#include <dirent.h>
#include <algorithm>
#include "GearboyCore.h"
#include "Memory.h"
#include "Processor.h"
#include "EverdriveOSMemoryRule.h"
#include "../platforms/shared/dependencies/miniz/miniz.h" // (from -I Gearboy/src: PngPixels)

bool g_mcp_stdio_mode = true;
static std::vector<u16> frame(256 * 224);
static void Check(bool ok, const char* message)
{
    if (!ok) { fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}
static std::vector<u8> Read(const std::string& path)
{
    std::ifstream file(path.c_str(), std::ios::binary);
    return std::vector<u8>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}
static void Write(const std::string& path, const std::vector<u8>& bytes)
{
    std::ofstream file(path.c_str(), std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    Check(file.good(), "write fixture");
}
static std::map<std::string, unsigned> Symbols(const char* path)
{
    std::map<std::string, unsigned> result;
    FILE* file = fopen(path, "r"); if(!file)perror(path); Check(file, "open symbols");
    char line[512], name[256]; unsigned bank, address;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%x:%x %255s", &bank, &address, name) == 3) result[name] = address;
    fclose(file); return result;
}
static void Frames(GearboyCore& core, unsigned count)
{
    s16 audio[AUDIO_BUFFER_SIZE];
    while (count--) { int n = 0; core.RunToVBlank(frame.data(), audio, &n); }
}
static unsigned Call(GearboyCore& core, unsigned address, unsigned argument = 0, u8 a = 0)
{
    auto cpu = core.GetProcessor()->GetState(); auto memory = core.GetMemory();
    cpu->SP->SetValue(0xDFFE); memory->Write(0xDFFE, 0xFF); memory->Write(0xDFFF, 0x7F);
    cpu->DE->SetValue(argument); cpu->AF->SetValue(a << 8); cpu->PC->SetValue(address);
    for (unsigned i = 0; i < 80000000 && cpu->PC->GetValue() != 0x7FFF; ++i)
    {
        unsigned ticks = 0; core.RunCycle(frame.data(), ticks);
        if (i % 3000 == 2999) { s16 audio[AUDIO_BUFFER_SIZE]; int n = 0; core.EndFrame(audio, &n); }
    }
    Check(cpu->PC->GetValue() == 0x7FFF, "OS routine returns");
    return cpu->AF->GetValue() >> 8;
}

static void Text(Memory* memory, unsigned address, const std::string& text) {
    for (unsigned i = 0; i <= text.size(); ++i) memory->Write(address+i, text[i]);
}
static std::string Text(Memory* memory, unsigned address) {
    std::string value;
    while (memory->Read(address)) value += char(memory->Read(address++));
    return value;
}
static void Operations(const char* image, const char* symbols) {
    char folder[]="/tmp/fatpak-files-XXXXXX"; Check(mkdtemp(folder),"temporary SD");
    std::string root(folder);
    mkdir((root+"/Tree").c_str(),0700); mkdir((root+"/Tree/Nested").c_str(),0700);
    mkdir((root+"/Tree/Empty").c_str(),0700); mkdir((root+"/Destination").c_str(),0700);
    std::vector<u8> bytes(1703); for(unsigned i=0;i<bytes.size();++i) bytes[i]=u8(i*37);
    Write(root+"/Tree/Nested/Long file name.txt",bytes);
    Write(root+"/Tree/Zero.txt",{}); Write(root+"/Original.txt",bytes);
    Write(root+"/Mixed.txt",{'a',' ','b','\r','\n','c','\r','d','\n'});
    Write(root+"/Tail.txt",{'a','\t','b'}); Write(root+"/Blank.txt",{'\n','\n'});
    Write(root+"/Binary.txt",{'a',0,'b'});Write(root+"/Large.txt",std::vector<u8>(32769,'a'));
    std::vector<u8> game(512);std::string title="TEST GAME";
    for(unsigned i=0;i<title.size();++i)game[0x134+i]=title[i];
    game[0x143]=0xC0;game[0x146]=3;game[0x147]=0x10;game[0x148]=6;game[0x149]=3;
    game[0x14A]=1;game[0x14C]=2;
    for(unsigned i=0x134;i<=0x14C;++i)game[0x14D]-=game[i]+1;
    Write(root+"/Game.gbc",game);game[0x14D]^=1;Write(root+"/Bad.gb",game);
    Write(root+"/Short.gb",std::vector<u8>(0x140));
    GearboyCore core; core.Init();core.SetEverdriveFolder(folder);Check(core.LoadROM(image,false),"file API OS");
    auto memory=core.GetMemory();auto syms=Symbols(symbols);
    memory->Write(0xBD0A,0xA5);memory->Write(0xBD06,4);memory->Write(0xBD08,4);
    memory->Write(syms.at("loaded_bank"),4);memory->Write(0xFFFF,0);memory->Write(0xFF40,0);
    Check(Call(core,syms.at("_FileMount"))==0,"mount fixture");
    auto operation=[&](const char* routine,const char* from,const char* to) {
        Text(memory,0xDC00,from); Text(memory,0xDD00,to);
        core.GetProcessor()->GetState()->BC->SetValue(0xDD00);
        return Call(core,syms.at(routine),0xDC00);
    };
    auto number=[&](unsigned address){unsigned long n=0;for(unsigned i=0;i<4;++i)n|=(unsigned long)memory->Read(address+i)<<(8*i);return n;};
    auto inspect=[&](const char* path,bool game,unsigned status,unsigned words,unsigned lines){
        Text(memory,0xDC00,path);memory->Write(0xDD00+36,game);
        core.GetProcessor()->GetState()->BC->SetValue(0xDD00);
        Check(Call(core,syms.at("_FileInspect"),0xDC00)==0,"inspect succeeds");
        Check(memory->Read(0xDD00+37)==status,"inspect completion/binary/header status");
        if(!game && status==1)Check(number(0xDD00)==words && number(0xDD04)==lines,"word and CR/LF/CRLF line counts");
    };
    inspect("/Mixed.txt",false,1,4,3);inspect("/Tail.txt",false,1,2,1);
    inspect("/Blank.txt",false,1,0,2);inspect("/Tree/Zero.txt",false,1,0,0);
    inspect("/Binary.txt",false,2,0,0);inspect("/Large.txt",false,0,0,0);
    inspect("/Game.gbc",true,1,0,0);
    Check(memory->Read(0xDD08+15)==0xC0 && memory->Read(0xDD08+19)==0x10,"inspect retains cartridge header fields");
    inspect("/Bad.gb",true,2,0,0);inspect("/Short.gb",true,0,0,0);
    memory->Write(syms.at("_doc_large"),0);
    Text(memory,0xDC00,"/Large.txt");
    Check(Call(core,syms.at("_FileLoadLarge"),0xDC00)==0,"open persistent large document before inspection");
    inspect("/Mixed.txt",false,1,4,3);inspect("/Game.gbc",true,1,0,0);
    Check(number(syms.at("_doc_len"))==32769 && memory->Read(syms.at("_doc_large")),"inspection preserves document state");
    for(unsigned i=0;i<4;++i)memory->Write(syms.at("_win_start")+i,8192UL>>(i*8));
    Check(Call(core,syms.at("_FileLoadWindow"))==0,"inspection preserves persistent file handle for subsequent window reads");
    Check(Call(core,syms.at("_tb_GetChar"),0)=='a',"document data survives inspection");
    Call(core,syms.at("_FileCloseLarge"));
    const char* filenames[]={"test.C","test.H","test.INC","test.s","test.asm","test.MD","test.txt"};
    const unsigned languages[]={2,2,3,3,3,1,0};
    for(unsigned i=0;i<7;++i){Text(memory,0xDC00,filenames[i]);
        Check(Call(core,syms.at("_FileLanguage__far"),0xDC00)==languages[i],"file types share case-insensitive editor language detection");}
    // ABI 22: independent caller-owned stream, exact seeks and byte counts.
    auto store16=[&](unsigned a,unsigned n){memory->Write(a,n);memory->Write(a+1,n>>8);};
    auto stream=[&](unsigned op){return Call(core,syms.at("_ModuleAPIStream__far"),0xDA00,op);};
    Text(memory,0xDC00,"/stream.dat");store16(0xDA40,0xDC00);
    Check(!stream(2),"stream replace opens");
    Text(memory,0xDD00,"abcdef");store16(0xDA40,0xDD00);store16(0xDA42,6);
    Check(!stream(4) && memory->Read(0xDA44)==6,"stream writes exact bytes");Check(!stream(6),"stream write closes");
    Text(memory,0xDC00,"/stream.dat");store16(0xDA40,0xDC00);Check(!stream(0),"stream read opens");
    for(unsigned i=0;i<4;++i)memory->Write(0xDA46+i,i?0:2);
    Check(!stream(5),"stream seeks with a 32-bit offset");store16(0xDA40,0xDD00);store16(0xDA42,9);
    Check(!stream(3) && memory->Read(0xDA44)==4 && Text(memory,0xDD00).substr(0,4)=="cdef","stream read reports EOF bytes");
    Check(!stream(6),"stream read closes");
    // ABI 23 command record: cancellation is consumed before touching browser
    // state, loading a module or starting any filesystem work.
    for(unsigned i=0;i<46;++i)memory->Write(0xDE00+i,0);
    memory->Write(0xDE0E,1);memory->Write(0xDE0F,32); // version, size
    memory->Write(0xDE10,1);memory->Write(0xDE11,1); // build, service pending
    memory->Write(0xDE2B,1); // cancel
    unsigned previous_module=memory->Read(syms.at("_module_id"));
    Call(core,syms.at("_TerminalBuild__far"),0xDE00);
    Check(memory->Read(0xDE11)==2 && memory->Read(0xDE13)==130,"command cancellation completes without running a tool");
    Check(memory->Read(syms.at("_module_id"))==previous_module,"cancelled command never enters the module loader");
    memory->Write(0xDE0E,0);memory->Write(0xDE11,1);
    Call(core,syms.at("_TerminalBuild__far"),0xDE00);
    Check(memory->Read(0xDE11)==1,"host refuses an unknown command context version");
    for(unsigned terminal=0;terminal<2;++terminal){
        memory->Write(syms.at("_panel_state"),terminal?0x10:0);memory->Write(syms.at("_osk_y"),4);
        const unsigned keys[]={2,7,8};const unsigned normal[]={0x89,0x8A,0x8B},console[]={9,0x86,0x87};
        for(unsigned k=0;k<3;++k){memory->Write(syms.at("_osk_x"),keys[k]);
            Check(Call(core,syms.at("_OSKPress__far"))==(terminal?console[k]:normal[k]),"OSK actions follow editor or terminal context");}
    }
    auto join=[&](const std::string& dir,const std::string& name,unsigned capacity){
        Text(memory,0xDC00,dir);Text(memory,0xDD00,name);
        memory->Write(0xDE00+capacity,0xA5);
        auto cpu=core.GetProcessor()->GetState();cpu->SP->SetValue(0xDFF8);
        memory->Write(0xDFF8,0xFF);memory->Write(0xDFF9,0x7F);
        memory->Write(0xDFFA,0);memory->Write(0xDFFB,0xDD);memory->Write(0xDFFC,capacity);
        cpu->DE->SetValue(0xDE00);cpu->BC->SetValue(0xDC00);cpu->PC->SetValue(syms.at("_JoinPath__far"));
        for(unsigned i=0;i<100000 && cpu->PC->GetValue()!=0x7FFF;++i){unsigned ticks=0;core.RunCycle(frame.data(),ticks);}
        Check(cpu->PC->GetValue()==0x7FFF && cpu->SP->GetValue()==0xDFFD,"JoinPath returns and cleans its stack arguments");
        Check(memory->Read(0xDE00+capacity)==0xA5,"JoinPath respects its byte capacity");
        return cpu->AF->GetValue()>>8;
    };
    Check(join("/Tree","Long name",16)==1 && Text(memory,0xDE00)=="/Tree/Long name","JoinPath accepts an exact fit");
    Check(join("/Tree","Long name",15)==0,"JoinPath rejects an undersized destination");
    Check(join("","file",6)==1 && Text(memory,0xDE00)=="/file","JoinPath inserts the root slash");
    Check(join("/abc","",6)==1 && Text(memory,0xDE00)=="/abc/","JoinPath preserves an empty final component");
    const unsigned long sizes[]={0,512,1024,1536,1048576,3145728,0xFFFFFFFFUL};
    const char* formatted[]={"0B","512B","1KB","1.5KB","1MB","3MB","4095.9MB"};
    // PutSize lives in FILEINFO.MOD: install its page by hand and call it there.
    std::string bin=std::string(image).substr(0,std::string(image).find_last_of('/'));
    std::vector<u8> module=Read(bin+"/MODULES/FILEINFO.MOD");Check(module.size()>32,"FILEINFO.MOD built");
    auto modsyms=Symbols((bin+"/../build/modules/FILEINFO/module.sym").c_str());
    unsigned page=memory->Read(0xBD08);std::vector<u8> saved(module.size()-32);
    memory->Write(0xBD08,13);memory->Write(syms.at("loaded_bank"),13);
    for(unsigned i=0;i<saved.size();++i){saved[i]=memory->Read(0xA000+i);memory->Write(0xA000+i,module[32+i]);}
    for(unsigned i=0;i<7;++i){
        for(unsigned b=0;b<4;++b)memory->Write(0xE000+b,sizes[i]>>(8*b));
        Call(core,modsyms.at("_PutSize"),0xDC00);
        memory->Write(core.GetProcessor()->GetState()->BC->GetValue(),0);
        Check(Text(memory,0xDC00)==formatted[i],"compact size formatting including 32-bit maximum");
    }
    for(unsigned i=0;i<saved.size();++i)memory->Write(0xA000+i,saved[i]);
    memory->Write(0xBD08,page);memory->Write(syms.at("loaded_bank"),page);
    Check(operation("_FileCopy","/Original.txt","/Duplicate.txt")==0,"copy file across sectors");
    Check(Read(root+"/Duplicate.txt")==bytes,"file copy preserves all bytes");
    Check(operation("_FileCopy","/Original.txt","/Duplicate.txt")==8,"copy refuses overwrite");
    Check(operation("_FileCopy","/Tree","/Destination/Tree")==0,"copy nested folder");
    Check(Read(root+"/Destination/Tree/Nested/Long file name.txt")==bytes,"nested long-name file preserved");
    struct stat st;
    Check(stat((root+"/Destination/Tree/Empty").c_str(),&st)==0 && S_ISDIR(st.st_mode),"empty subfolder copied");
    Check(stat((root+"/Destination/Tree/Zero.txt").c_str(),&st)==0 && st.st_size==0,"empty file copied");
    Check(operation("_FileCopy","/Tree","/Tree/Loop")==7,"copy rejects own descendant");
    Check(operation("_FileRename","/Tree","/Tree/Loop")==7,"move rejects own descendant");
    Check(operation("_FileRename","/Tree","/Destination/Tree")==8,"move refuses overwrite");
    Text(memory,syms.at("_file_dir"),"/Tree/Nested");
    Text(memory,syms.at("_file_name"),"Long file name.txt");
    Check(operation("_FileRename","/Tree","/Moved")==0,"move folder");
    Check(Text(memory,syms.at("_file_dir"))=="/Moved/Nested","move updates open document directory");
    Check(operation("_FileRenameName","/Moved/Nested/Long file name.txt","Renamed.txt")==0,"rename file");
    Check(Text(memory,syms.at("_file_name"))=="Renamed.txt","rename updates document save target");
    // Folder mode retains the old host-directory mapping after f_rename.
    // Read through FatFs to check the actual on-card path and contents.
    Check(operation("_FileCopy","/Moved/Nested/Renamed.txt","/Verified.txt")==0,"renamed FAT path is readable");
    Check(Read(root+"/Verified.txt")==bytes,"move and rename preserve contents");
    Check(operation("_FileRenameName","/Moved","..")==6,"reject parent name");
    Check(operation("_FileRenameName","/Moved/Nested/Renamed.txt","RENAMED.TXT")==0,"case-only rename");
    Check(Text(memory,syms.at("_file_name"))=="RENAMED.TXT","case-only rename updates save target");
    Check(operation("_FileCopy","/Missing.txt","/MissingCopy.txt")==4,"missing source returns error");
    puts("File/folder copy, cut/move, rename, collisions and document paths passed");
}

static void HelpScroll(GearboyCore& core,const std::map<std::string,unsigned>& syms,bool color) {
    auto memory=core.GetMemory();auto cpu=core.GetProcessor()->GetState();
    Check(memory->Read(syms.at("_bars"))==1 && memory->Read(syms.at("_tb_rows"))==16,"help keeps standard bars and sixteen text rows");
    Check(memory->Read(syms.at("_render_row_lines"))==18 && memory->Read(syms.at("_render_row_lines")+17)==19,"help maps fixed header/footer rows");
    Check(memory->Read(syms.at("tile_buffer")+19*40+32)==0x81,"help footer includes the clock");
    Check(memory->Read(syms.at("tile_buffer")+19*40+1)==22,"help footer uses combined vertical D-pad icon");
    for(unsigned i=0;i<16*40;++i)
        Check(memory->Read(syms.at("tile_buffer")+i)!=0,"help text is space padded without terminator glyphs");
    unsigned ring=memory->Read(syms.at("_ring_top"));
    std::set<unsigned> blocks;
    std::vector<unsigned> positions(1,memory->Read(0xFF42));bool scrolled=false;
    core.KeyPressed(Down_Key);
    for(unsigned i=0;i<400000;++i) {
        unsigned pc=cpu->PC->GetValue();
        if(pc==syms.at("_ScrollRows") && memory->Read(syms.at("loaded_bank"))==5) {
            scrolled=true;core.KeyReleased(Down_Key);
        }
        if(pc==syms.at("RenderEncode")) {
            unsigned block=memory->Read(syms.at("render_block"));
            if(block!=8 && block!=17) blocks.insert(block);
        }
        unsigned ticks=0;core.RunCycle(frame.data(),ticks);
        unsigned y=memory->Read(0xFF42);if(y!=positions.back())positions.push_back(y);
        if(i%3000==2999) { s16 audio[AUDIO_BUFFER_SIZE];int n=0;core.EndFrame(audio,&n); }
    }
    core.KeyReleased(Down_Key);
    Check(scrolled && memory->Read(syms.at("_ring_top"))==((ring+1)&31),"help uses shared one-row scrolling ring");
    // RunCycle can expose one instruction's PC over several timing steps.
    // Count the physical row blocks written, rather than those repeated PCs.
    Check(blocks.size()==1,"scroll redraws only the incoming help row");
    Check(positions.back()==((positions.front()+8)&255),"help scroll advances exactly one row");
    Check(positions.size()==(color?5u:2u),"CGB animates in two-pixel steps; DMG uses one row step");
    for(unsigned i=1;i<positions.size();++i)
        Check(((positions[i]-positions[i-1])&255)==(color?2u:8u),"help reuses editor scroll animation");
}

// Every built module, as make assemble installs them on the card.
static void InstallModules(const std::string& root,const char* data)
{
    std::string bin=std::string(data).substr(0,std::string(data).find_last_of('/'))+"/MODULES/";
    mkdir((root+"/GBCSYS/MODULES").c_str(),0700);
    DIR* dir=opendir(bin.c_str());Check(dir,"bin/MODULES");unsigned count=0;
    while(dirent* entry=readdir(dir)) {
        std::string name=entry->d_name;
        if(name.size()<5 || name.substr(name.size()-4)!=".MOD") continue;
        std::vector<u8> module=Read(bin+name);Check(!module.empty(),"built module");
        Write(root+"/GBCSYS/MODULES/"+name,module);++count;
    }
    closedir(dir);Check(count>=5,"every built module installed");
    std::string lang=bin.substr(0,bin.size()-8)+"LANG/"; // bin/LANG: the languages, like make assemble's card
    mkdir((root+"/GBCSYS/LANG").c_str(),0700);
    for(const char* name:{"EN.DAT","ES.DAT"})Write(root+"/GBCSYS/LANG/"+name,Read(lang+name));
    Write(root+"/GBCSYS/MAPVIEW.INC",Read(bin.substr(0,bin.size()-8)+"MAPVIEW.INC")); // a map's build includes it
    mkdir((root+"/GBCSYS/SYNTAX").c_str(),0700); // bin/SYNTAX: the highlighting definitions
    Write(root+"/GBCSYS/SYNTAX/GITIGNORE.SYN",Read(bin.substr(0,bin.size()-8)+"SYNTAX/GITIGNORE.SYN"));
    mkdir((root+"/GBCSYS/THEMES").c_str(),0700); // data/themes, like make assemble's card
    for(const char* name:{"Light.json","Dark.json"})Write(root+"/GBCSYS/THEMES/"+name,Read(bin.substr(0,bin.size()-12)+"data/themes/"+name));
}

// Single-file terminal copies use the existing host service and its own FILs.
// Terminal commands hand off to the existing OS interfaces, preserving edits.
static void TerminalStorage(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-storage-XXXXXX";Check(mkdtemp(folder),"terminal storage SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);InstallModules(root,data);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));Write(root+"/plain.txt",{'a'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal storage ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* n){return memory->Read(syms.at(n));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,100);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,70);};
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,200);};
    auto command=[&](const std::string& text){const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};for(char ch:text)key(scans[ch-'a']);key(0x5A); // TERMTOOL (history), TERMCMD, then the prompt again
        for(unsigned n=0;n<600 && byte("_module_id")==24;++n)Frames(core,1);
        for(unsigned n=0;n<2400 && !(byte("_module_id")==24 && byte("_module_busy"));++n)Frames(core,1);Frames(core,60);
        Check(byte("_module_id")==24,"storage command resumes terminal");};
    Frames(core,600);key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);Check(byte("_module_id")==24,"storage terminal opens");
    for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    command("first");command("clear");Check(!has(">first"),"clear hides the current output");
    core.KeyPressed(B_Key);pad(Left_Key);core.KeyReleased(B_Key);Frames(core,180);
    Check(has(">first"),"scroll restores cleared output even before one screen fills");
    for(unsigned i=0;i<14;++i)command("pwd");
    Check(!has(">first"),"old output has left the sixteen-row cache");
    core.KeyPressed(B_Key);pad(Left_Key);core.KeyReleased(B_Key);Frames(core,180);
    Check(has(">first"),"B-left retrieves the first result from the session spool");
    core.KeyPressed(B_Key);pad(Right_Key);core.KeyReleased(B_Key);Frames(core,100);
    Check(!has(">first"),"B-right returns to recent output");
    key(0x4D);key(0x1D);pad(Select_Key);Check(byte("_osk_shown"),"show terminal OSK");
    unsigned bottom=byte("_tb_rows")+4, base=syms.at("tile_buffer")+bottom*40;
    Check(memory->Read(base+4)==9 && memory->Read(base+14)==31 && memory->Read(base+16)==30,"terminal keyboard draws tab and scroll arrows");
    std::string before_scroll=row(0);
    memory->Write(syms.at("_osk_y"),4);memory->Write(syms.at("_osk_x"),7);pad(A_Key);
    Check(byte("_osk_shown") && byte("_render_box_top")==255 && row(0)!=before_scroll,"OSK up scrolls without opening a menu or dismissing keyboard");
    memory->Write(syms.at("_osk_x"),8);pad(A_Key);Check(byte("_osk_shown") && row(0)==before_scroll,"OSK down restores output and keeps keyboard shown");
    memory->Write(syms.at("_osk_x"),2);pad(A_Key);Frames(core,240);
    Check(byte("_module_id")==24 && has(">pwd") && byte("_render_box_top")==255,"OSK tab completes the pending command");
    pad(Select_Key);key(0x5A);Frames(core,300);
    key(0x24);key(0x23);key(0x43);key(0x2C);key(0x5A);
    for(unsigned wait=0;wait<1200 && (byte("_module_busy") || !byte("_render_text"));++wait)Frames(core,1);
    Check(!byte("_module_busy") && byte("_render_text"),"edit ends the browser session");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(0x44);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,180);
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);extended(0x75);Frames(core,180);
    Check(has(">edit"),"new terminal recalls the last session command");extended(0x75);Frames(core,180);
    Check(has(">pwd"),"new terminal continues backwards through persisted commands");
    for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"terminal disk services stay within stack");
    auto saved=Read(root+"/GBCSYS/HISTORY.DAT");Check(saved.size()>=10 && saved[6]==18 && saved[7]==0,"every submitted command is saved once");
    fprintf(stderr,"%s terminal storage: full scrollback, OSK actions, persistent recall and stack passed\n",color?"CGB":"DMG");
}

static void TerminalBuild(const char* image,const char* symbols,const char* data,bool color,bool unavailable=false) {
    char folder[]="/tmp/fatpak-terminal-build-XXXXXX";Check(mkdtemp(folder),"terminal tools SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);InstallModules(root,data);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));mkdir((root+"/folder").c_str(),0700);
    const std::vector<u8> plain={'n','e','e','d','l','e','\n','n','e','e','d','l','e','\n'};
    Write(root+"/plain.txt",plain);Write(root+"/other.asm",{'r','e','t','\n'});
    Write(root+"/binary.bin",{0,1,2,3});Write(root+"/folder/needle.txt",{'a'});
    Write(root+"/folder/other.txt",{'b'});Write(root+"/.hidden.txt",{'h'});
    std::vector<u8> game(32768);game[0x100]=0xC3;game[0x101]=0x50;game[0x102]=1;
    const u8 program[]={0xF3,0x3E,0xA7,0xEA,0x00,0xC1,0x18,0xFE};
    std::copy(program,program+sizeof(program),game.begin()+0x150);
    const u8 logo[]={0xCE,0xED,0x66,0x66,0xCC,0x0D,0,0x0B,3,0x73,0,0x83,0,0x0C,0,0x0D,
        0,8,0x11,0x1F,0x88,0x89,0,0x0E,0xDC,0xCC,0x6E,0xE6,0xDD,0xDD,0xD9,0x99,
        0xBB,0xBB,0x67,0x63,0x6E,0x0E,0xEC,0xCC,0xDD,0xDC,0x99,0x9F,0xBB,0xB9,0x33,0x3E};
    std::copy(logo,logo+sizeof(logo),game.begin()+0x104);
    for(unsigned i=0x134;i<=0x14C;++i)game[0x14D]-=game[i]+1;
    Write(root+"/app.gb",game);
    const std::string manifest="main main.asm\noutput game.gb\nrgbfix -t TERMTEST\n";
    const std::string assembly="SECTION \"entry\", ROM0[$100]\n jp Start\nSECTION \"main\", ROM0[$150]\nStart: nop\n jr Start\n";
    auto put=[&](const std::string& path,const std::string& text){Write(root+path,std::vector<u8>(text.begin(),text.end()));};
    put("/out.txt","old output\n");put("/append.txt","prefix\n");
    put("/folder/project.gbp",manifest);put("/folder/main.asm",assembly);
    mkdir((root+"/bad").c_str(),0700);put("/bad/project.gbp",manifest);
    put("/bad/main.asm","SECTION \"bad\", ROM0[$150]\n jp Missing\n");
    mkdir((root+"/missing").c_str(),0700);put("/missing/project.gbp","main missing.asm\n");
    if(unavailable)Check(!unlink((root+"/GBCSYS/MODULES/ASM.MOD").c_str()),"remove assembler fixture");
    mkdir((root+"/cproject").c_str(),0700);
    put("/cproject/project.gbp","main /GBCSYS/CC/crt0.asm\nmain _main.asm\nmain /GBCSYS/CC/crtend.asm\noutput game.gb\n");
    put("/cproject/main.c","int n=3; int main(void) { return n*7; }\n");
    mkdir((root+"/badc").c_str(),0700);
    put("/badc/project.gbp","main /GBCSYS/CC/crt0.asm\nmain _main.asm\nmain /GBCSYS/CC/crtend.asm\noutput game.gb\n");
    put("/badc/main.c","int main(void) { return missing; }\n");
    mkdir((root+"/cancelasm").c_str(),0700);
    put("/cancelasm/project.gbp",manifest);put("/cancelasm/main.asm",assembly);
    mkdir((root+"/cancelc").c_str(),0700);
    put("/cancelc/project.gbp","main /GBCSYS/CC/crt0.asm\nmain _main.asm\nmain /GBCSYS/CC/crtend.asm\noutput game.gb\n");
    put("/cancelc/main.c","int main(void) { return 7; }\n");
    std::string ccbase=std::string(data).substr(0,std::string(data).find_last_of('/'))+"/CC/";
    mkdir((root+"/GBCSYS/CC").c_str(),0700);
    for(const char* name:{"cchead.asm","ccrt.asm","crt0.asm","crtend.asm"})Write(root+"/GBCSYS/CC/"+name,Read(ccbase+name));
    if(!unavailable) {
        char probeFolder[]="/tmp/fatpak-cancel-input-XXXXXX";Check(mkdtemp(probeFolder),"cancellation input SD");
        std::string probeRoot(probeFolder);mkdir((probeRoot+"/GBCSYS").c_str(),0700);
        Write(probeRoot+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(probeRoot,data);
        GearboyCore probe;probe.Init();probe.SetEverdriveFolder(probeFolder);probe.SetPS2KeyboardEnabled(true);
        Check(probe.LoadROM(image,!color),"cancellation input ROM");Frames(probe,600);
        auto pm=probe.GetMemory();auto ps=Symbols(symbols);
        auto output=[&](unsigned result) {
            unsigned previous=pm->Read(ps.at("loaded_bank"));
            pm->Write(ps.at("loaded_bank"),12);pm->Write(0xBD08,12);
            unsigned status=Call(probe,ps.at("_src_editor_build_c_BuildOutput"),0xDE00,result);
            pm->Write(ps.at("loaded_bank"),previous);pm->Write(0xBD08,previous);
            return status;
        };
        for(unsigned length:{0u,1u,254u,255u,256u}) {
            for(unsigned i=0;i<=256;++i)pm->Write(ps.at("_buffer")+i,i<length?'x':0);
            Check(output(1)==1,"diagnostic producer keeps command failure status");
            unsigned expected=length+(length && length<256);
            Check((pm->Read(0xDE24)|(pm->Read(0xDE25)<<8))==expected,"diagnostic producer bounds and newline byte count");
            Check(pm->Read(0xDE20)==0x7F && pm->Read(0xDE21)==0x3A && pm->Read(0xDE23)==1 && pm->Read(0xDE26)==2 && pm->Read(0xDE27)==1,"diagnostic descriptor owns stderr arena");
            for(unsigned i=0;i<length;++i)Check(pm->Read(0xBF00+i)=='x',"diagnostic producer preserves bounded payload");
            if(expected>length)Check(pm->Read(0xBF00+length)==10,"diagnostic producer separates file summary with newline");
        }
        Text(pm,ps.at("_buffer"),"error\n");
        output(1);
        Check(pm->Read(0xDE24)==6,"diagnostic producer retains an existing final newline");
        for(unsigned result:{0u,32u,0x84u}) {
            Check(output(result)==result && !pm->Read(0xDE24) && !pm->Read(0xDE25),"non-tool failures do not publish stale diagnostics");
        }
        auto event=[&](unsigned key,unsigned mods){
            pm->Write(ps.at("kb_event_read"),0);pm->Write(ps.at("kb_event_write"),1);
            pm->Write(ps.at("kb_event_buffer"),key);pm->Write(ps.at("kb_event_buffer")+1,mods);
        };
        pm->Write(ps.at("_build_c"),0);event(27,0);
        Check(!Call(probe,ps.at("_BuildPoll__far")) && !pm->Read(ps.at("kb_event_read")),"menu builds leave keyboard input untouched");
        pm->Write(ps.at("_build_c"),2);
        for(unsigned i=0;i<6;++i) {
            const unsigned keys[]={27,'c','C','c','x','a'},mods[]={0,0x20,0x20,0,0x20,0};
            event(keys[i],mods[i]);
            Check(!!Call(probe,ps.at("_BuildPoll__far"))==(i<3),"Escape and Ctrl+C cancel; ordinary typing does not");
            Check((pm->Read(ps.at("kb_event_read"))==pm->Read(ps.at("kb_event_write")))==(i<3),"checkpoints consume Escape and Ctrl+C, leave other typing (a plain c too) queued");
        }
        probe.KeyPressed(B_Key);
        Check(Call(probe,ps.at("_BuildPoll__far")),"held B cancels at a restored host checkpoint");
    }
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal tools ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto word=[&](const char* name){unsigned a=syms.at(name);return memory->Read(a)|(memory->Read(a+1)<<8);};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
    auto latestResult=[&](){std::string result;for(unsigned r=0;r<16;++r)if(row(r).find("build: ")==0)result=row(r);return result;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto ctrl=[&](u8 code){core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(code);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,180);};
    unsigned cancelStage=0;
    auto command=[&](const std::string& text){
        const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text) {
            if(ch=='>') {core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);key(0x49);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);}
            else key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='\''?0x52:ch=='2'?0x1E:scans[ch-'a']);
        }
        key(0x5A);
        if(cancelStage) {
            for(unsigned wait=0;wait<6000 && (byte("_module_id")!=cancelStage || !byte("_module_busy"));++wait)Frames(core,1);
            Check(byte("_module_id")==cancelStage && byte("_module_busy"),"cancellation reaches the requested build phase");
            core.KeyPressed(B_Key); // held through the phase, sampled after its pages are restored
        }
        Frames(core,300);
        for(unsigned wait=0;wait<200 && byte("_module_id")!=24;++wait) {
            if(!byte("_module_busy") && unavailable)pad(B_Key);
            else Frames(core,60);
        }
        if(cancelStage) { core.KeyReleased(B_Key); cancelStage=0; }
        Frames(core,120);
        if(byte("_module_id")!=24){fprintf(stderr,"command %s: module %u status %u busy %u pc %04x sp %04x page %u scope %04x\n",text.c_str(),byte("_module_id"),byte("_module_status"),byte("_module_busy"),core.GetProcessor()->GetState()->PC->GetValue(),core.GetProcessor()->GetState()->SP->GetValue(),memory->Read(0xBD08),word("_module_dir"));for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
        Check(byte("_module_id")==24,"build returns to terminal");
    };
    auto terminal=[&](){key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    Check(byte("_module_id")==24,"enter terminal");};
    auto browse=[&](){ctrl(0x44);if(byte("_render_box_rows")){pad(Down_Key);pad(A_Key);}Frames(core,180);Check(byte("_module_id")==18,"return to browser");terminal();};
    auto stack=[&](const char* stage){for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,stage);};
    Frames(core,600);
    unsigned selected=0;while(selected<16 && row(selected)!=" plain.txt")++selected;Check(selected<16,"tools document listed");
    for(unsigned i=0;i<selected;++i)pad(Down_Key);pad(A_Key);Frames(core,180);
    key(0x22);Check(word("tb_len")==plain.size()+1 && byte("_modified"),"pending edits before tool handoffs");
    browse();for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    unsigned browse_context=word("_module_context");
    unsigned saved_clip=memory->Read(browse_context+275)|(memory->Read(browse_context+276)<<8);
    std::vector<u8> clipboard_before(193);
    for(unsigned i=0;i<clipboard_before.size();++i){clipboard_before[i]=i==192?0:u8('a'+i%26);memory->Write(saved_clip+i,clipboard_before[i]);}
    command("build folder/project.gbp");
    for(unsigned i=0;i<clipboard_before.size();++i)Check(memory->Read(saved_clip+i)==clipboard_before[i],"build restores the complete browser file clipboard");
    if(unavailable) {
        Check(latestResult()=="build: unavailable","loader failures are separate from tool failures");
        Check(byte("_modified") && word("tb_len")==plain.size()+1 && !word("_module_dir"),"unavailable tool restores document and build root");
        stack("unavailable assembler stack");
        fprintf(stderr,"%s terminal build: unavailable assembler result passed\n",color?"CGB":"DMG");return;
    }
    if(latestResult()!="build: OK"){fprintf(stderr,"build result [%s] scope %u buttons %u module %u status %u\n",latestResult().c_str(),word("_module_dir"),byte("_button_state"),byte("_module_id"),byte("_module_status"));for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
    Check(latestResult()=="build: OK","explicit project build reports success");
    auto rom=Read(root+"/folder/game.gb");
    Check(rom.size()==32768 && rom[0x100]==0xC3 && rom[0x101]==0x50 && rom[0x102]==1 &&
          rom[0x150]==0 && rom[0x151]==0x18 && rom[0x152]==0xFD,"terminal build emits the selected project's program");
    Check(byte("_modified") && word("tb_len")==plain.size()+1 && Text(memory,syms.at("_file_name"))=="plain.txt", "project build preserves unsaved editor document");
    Check(Read(root+"/plain.txt")==plain,"terminal build does not save the pending document");
    stack("terminal project build stack");
    Check(!word("_module_dir"),"build clears its filesystem override");
    command("build folder/project.gbp > out.txt");
    command("cp out.txt verified.txt");
    Check(Read(root+"/verified.txt")==std::vector<u8>({'b','u','i','l','d',':',' ','O','K','\n'}),"redirected stdout replaces existing output through closed temporary files");
    command("build folder/project.gbp >> append.txt");
    Check(Read(root+"/append.txt")==std::vector<u8>({'p','r','e','f','i','x','\n','b','u','i','l','d',':',' ','O','K','\n'}),"append redirection preserves existing bytes");
    command("build folder/project.gbp > 'space out'");command("cp 'space out' quoted.txt");
    Check(Read(root+"/quoted.txt")==Read(root+"/verified.txt"),"quoted redirection destination");
    command("build bad/project.gbp 2> err.txt");command("cp err.txt errors.txt");
    auto errors=Read(root+"/errors.txt");std::string errorText(errors.begin(),errors.end());
    Check(errorText.find("UNKNOWN SYMBOL")!=std::string::npos && errorText.find("build: failed\n")!=std::string::npos,"stderr redirection includes raw diagnostics and final status");
    command("build folder/project.gbp > plain.txt");
    Check(has("Invalid/busy output path") && Read(root+"/plain.txt")==plain,"redirection protects the pending editor document");
    command("build cancelasm/project.gbp > folder");
    Check(Read(root+"/cancelasm/game.gb").empty(),"a failed output preflight prevents the build");
    Check(byte("_modified") && word("tb_len")==plain.size()+1 && !word("_module_dir"),"redirection preserves editor and build scope");
    auto historyBytes=Read(root+"/GBCSYS/HISTORY.DAT");std::string historyText(historyBytes.begin(),historyBytes.end());
    Check(historyText.find("build folder/project.gbp > out.txt")!=std::string::npos,"persistent history keeps original redirection syntax");
    stack("terminal redirection stack");
    command("cd folder");command("build > project.gbp");Check(has("Invalid/busy output path"),"redirection protects its manifest");command("build");Check(latestResult()=="build: OK","build defaults to cwd/project.gbp");
    command("cd /");command("build plain.txt");Check(has("Use project.gbp"),"build refuses non-manifest input");
    command("build bad/project.gbp");Check(latestResult()=="build: failed","assembler errors return a command failure");
    Check(has("main.asm") && has("UNKNOWN SYMBOL"),"assembler diagnostics remain in terminal scrollback");
    Check(byte("_render_box_top")==255,"terminal tool errors do not leave a modal box");
    Check(byte("_modified") && word("tb_len")==plain.size()+1,"failed build preserves editor contents");
    command("build missing/project.gbp");Check(latestResult()=="build: failed","missing project input cannot fall back to another project");
    stack("terminal build failure stack");
    command("build cproject/project.gbp");Check(latestResult()=="build: OK","project build sequences the compiler and assembler");
    Check(Read(root+"/cproject/game.gb").size()==32768,"C project produces a ROM");
    GearboyCore built;built.Init();Check(built.LoadROM((root+"/cproject/game.gb").c_str(),!color),"load terminal-built C ROM");Frames(built,600);
    Check(built.GetMemory()->Read(0xC000)==21 && built.GetMemory()->Read(0xC002)==0xA5,"terminal C build links runtime helpers and initialized data correctly");
    Check(byte("_modified") && word("tb_len")==plain.size()+1 && Read(root+"/plain.txt")==plain,"C project preserves the pending document");
    stack("terminal C project stack");
    command("build badc/project.gbp");
    Check(latestResult()=="build: failed" && has("main.c"),"compiler diagnostics are spooled through the same output channel");
    Check(byte("_modified") && word("tb_len")==plain.size()+1,"compiler errors preserve pending edits");
    stack("terminal C diagnostic stack");
    cancelStage=6;command("build cancelasm/project.gbp");
    Check(latestResult()=="build: cancelled","B cancels after the assembler returns");
    Check(Read(root+"/cancelasm/game.gb").empty(),"cancelled assembly does not commit a ROM");
    Check(Read(root+"/folder/game.gb")==rom,"cancellation preserves existing build outputs");
    cancelStage=13;command("build cancelc/project.gbp");
    Check(latestResult()=="build: cancelled","B cancels between compiler passes");
    Check(Read(root+"/cancelc/_main.asm").empty() && Read(root+"/cancelc/game.gb").empty(),"cancelled compilation stops before generated assembly or ROM writes");
    Check(byte("_modified") && word("tb_len")==plain.size()+1 && !word("_module_dir"),"cancellation restores the pending document and build scope");
    stack("terminal build cancellation stack");
    for(unsigned i=0;i<clipboard_before.size();++i)Check(memory->Read(saved_clip+i)==clipboard_before[i],"diagnostic output does not overwrite the restored browser clipboard");
    fprintf(stderr,"%s terminal build: explicit/default projects, failures, document preservation and stack passed\n",color?"CGB":"DMG");
}

// Standalone assembler uses saved sources and never discovers project.gbp.
static void TerminalAsm(const char* image,const char* symbols,const char* data,bool color,bool unavailable=false) {
    char folder[]="/tmp/fatpak-terminal-asm-XXXXXX";Check(mkdtemp(folder),"standalone assembler SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);InstallModules(root,data);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));mkdir((root+"/folder").c_str(),0700);
    auto put=[&](const std::string& path,const std::string& text){Write(root+path,std::vector<u8>(text.begin(),text.end()));};
    const std::string assembly="SECTION \"entry\", ROM0[$100]\n jp Start\nSECTION \"main\", ROM0[$150]\nStart:\n INCLUDE \"bytes.inc\"\n jr Start\n";
    const std::string small="SECTION \"entry\", ROM0[$100]\n jp Start\nSECTION \"main\", ROM0[$150]\nStart: DB $42\n jr Start\n";
    put("/folder/one.asm",assembly);put("/folder/bytes.inc"," DB $A7\n");put("/bytes.inc"," DB $33\n");
    put("/folder/project.gbp","main missing.asm\n");put("/project.gbp","main missing.asm\n");
    put("/small.asm",small);put("/space name.asm",small);put("/cancel.asm",small);
    put("/bad.asm","SECTION \"bad\", ROM0[$150]\n jp Missing\n");
    put("/plain.txt","pending\n");put("/keep.gb","keep");
    std::string ccbase=std::string(data).substr(0,std::string(data).find_last_of('/'))+"/CC/";
    mkdir((root+"/GBCSYS/CC").c_str(),0700);
    for(const char* name:{"ccrt.asm","crt0.asm","crtend.asm"})Write(root+"/GBCSYS/CC/"+name,Read(ccbase+name));
    put("/folder/value.h","#define VALUE 40\n");put("/folder/prog.c","#include \"value.h\"\nint add(int a, int b) { return a + b; }\nint main(void) { return add(VALUE, 2); }\n");
    put("/broken.c","int main(void) {\n  return missing;\n}\n");
    if(unavailable)Check(!unlink((root+"/GBCSYS/MODULES/ASM.MOD").c_str()),"remove standalone assembler fixture");
    if(!unavailable) {
        char probeFolder[]="/tmp/fatpak-asm-service-XXXXXX";Check(mkdtemp(probeFolder),"assembler service guard SD");
        std::string probeRoot(probeFolder);mkdir((probeRoot+"/GBCSYS").c_str(),0700);InstallModules(probeRoot,data);Write(probeRoot+"/GBCSYS/EDITOR.DAT",Read(data));
        GearboyCore probe;probe.Init();probe.SetEverdriveFolder(probeFolder);Check(probe.LoadROM(image,!color),"assembler service guard ROM");Frames(probe,600);
        auto pm=probe.GetMemory();auto ps=Symbols(symbols);unsigned before=pm->Read(ps.at("_module_id"));
        auto reset=[&](){for(unsigned i=0;i<54;++i)pm->Write(0xDE00+i,0);pm->Write(0xDE0E,1);pm->Write(0xDE0F,32);pm->Write(0xDE10,2);pm->Write(0xDE11,1);pm->Write(0xDE26,4);pm->Write(0xDE27,1);};
        reset();pm->Write(ps.at("_doc_large"),1);Call(probe,ps.at("_src_browser_terminal_c_TerminalService__far"),0xDE00);
        Check(pm->Read(0xDE07)==0xFE && pm->Read(ps.at("_module_id"))==before,"large document blocks assembly before module/context access");
        pm->Write(ps.at("_doc_large"),0);
        for(unsigned field:{14u,15u,16u,17u,38u,39u}) {
            reset();pm->Write(0xDE00+field,field>=38?5:0);Call(probe,ps.at("_src_browser_terminal_c_TerminalService__far"),0xDE00);
            Check(pm->Read(0xDE07)==19 && pm->Read(ps.at("_module_id"))==before,"assembler service rejects unknown versions, modes and phases before context access");
        }
    }
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"standalone assembler ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto word=[&](const char* name){unsigned a=syms.at(name);return memory->Read(a)|(memory->Read(a+1)<<8);};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto latest=[&](const char* word="asm: "){std::string t;for(unsigned r=0;r<16;++r)if(row(r).find(word)==0)t=row(r);return t;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    unsigned cancel=0;
    auto command=[&](const std::string& text){
        Check(text.size()<=40,"standalone command fits input");
        const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text) {
            if(ch=='>'){core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);key(0x49);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);}
            else if(ch>='A'&&ch<='Z'){core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);key(scans[ch-'A']);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);}
            else key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='\''?0x52:ch=='2'?0x1E:scans[ch-'a']);
        }
        key(0x5A);
        if(cancel){for(unsigned n=0;n<6000 && (byte("_module_id")!=cancel || !byte("_module_busy"));++n)Frames(core,1);Check(byte("_module_id")==cancel && byte("_module_busy"),"standalone cancellation enters phase");core.KeyPressed(B_Key);}
        Frames(core,400);
        for(unsigned n=0;n<300 && byte("_module_id")!=24;++n)Frames(core,60);
        if(cancel){core.KeyReleased(B_Key);cancel=0;}
        Frames(core,150);
        if(byte("_module_id")!=24){fprintf(stderr,"asm command %s module %u busy %u status %u\n",text.c_str(),byte("_module_id"),byte("_module_busy"),byte("_module_status"));for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
        Check(byte("_module_id")==24,"standalone command returns to terminal");
    };
    Frames(core,600);unsigned selected=0;while(selected<16 && row(selected)!=" plain.txt")++selected;Check(selected<16,"assembler pending document fixture");
    for(unsigned i=0;i<selected;++i)pad(Down_Key);pad(A_Key);Frames(core,180);key(0x22);
    Check(byte("_modified") && word("tb_len")==9,"pending edits before standalone assembly");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(0x44);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,240);
    // OpenFile asks before browsing an edited document; approve, keeping its edits live.
    pad(Down_Key);pad(A_Key);Frames(core,180);
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);Check(byte("_module_id")==24,"standalone terminal opens");
    unsigned browser=word("_module_context"),clipboard=memory->Read(browser+275)|(memory->Read(browser+276)<<8);
    std::vector<u8> saved(193),find(65);
    for(unsigned i=0;i<193;++i){saved[i]=i==192?0:'a'+i%26;memory->Write(clipboard+i,saved[i]);}
    for(unsigned i=0;i<65;++i)find[i]=memory->Read(browser+193+i);
    for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    auto preserved=[&](){
        Check(byte("_modified") && word("tb_len")==9 && Text(memory,syms.at("_file_name"))=="plain.txt" && Read(root+"/plain.txt")==std::vector<u8>({'p','e','n','d','i','n','g','\n'}),"standalone assembly preserves pending editor document");
        Check(!word("_module_dir") && !byte("_build_c"),"standalone assembly restores host scope");
        for(unsigned i=0;i<193;++i)Check(memory->Read(clipboard+i)==saved[i],"standalone assembly preserves browser clipboard");
        for(unsigned i=0;i<65;++i)Check(memory->Read(browser+193+i)==find[i],"standalone assembly restores browser find buffer");
        for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"standalone assembly stays within stack");
    };
    command("asm folder/one.asm");
    if(unavailable){Check(latest()=="asm: unavailable","standalone missing assembler reports loader result");preserved();fprintf(stderr,"%s standalone asm: unavailable module passed\n",color?"CGB":"DMG");return;}
    if(latest()!="asm: OK"){for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
    Check(latest()=="asm: OK","standalone source ignores nearby broken project");
    auto rom=Read(root+"/folder/one.gb");Check(rom.size()==32768 && rom[0x100]==0xC3 && rom[0x150]==0xA7 && rom[0x151]==0x18 && rom[0x152]==0xFD,"standalone includes resolve from source folder and emit ROM");preserved();
    command("asm folder/one.asm");Check(latest()=="asm: failed" && Read(root+"/folder/one.gb")==rom,"standalone default output never overwrites existing ROM");
    command("asm 'space name.asm' -o 'out file.gb'");auto quoted=Read(root+"/out file.gb");Check(latest()=="asm: OK" && quoted.size()==32768 && quoted[0x150]==0x42,"standalone quoted source and output");preserved();
    command("asm folder/one.asm -o ok.gb > log");command("cp log log.txt");Check(Read(root+"/log.txt")==std::vector<u8>({'a','s','m',':',' ','O','K','\n'}) && Read(root+"/ok.gb")==rom,"standalone stdout redirection");
    command("asm bad.asm 2> errors.txt");command("cp errors.txt report.txt");auto report=Read(root+"/report.txt");std::string errors(report.begin(),report.end());Check(errors.find("UNKNOWN SYMBOL")!=std::string::npos && errors.find("asm: failed\n")!=std::string::npos && Read(root+"/bad.gb").empty(),"standalone linker diagnostics redirect without creating a ROM");preserved();
    command("asm small.asm -o clash.gb >clash.gb");struct stat st;Check(stat((root+"/clash.gb").c_str(),&st)!=0,"standalone ROM cannot alias redirected output");
    command("asm small.asm -o keep.gb");Check(Read(root+"/keep.gb")==std::vector<u8>({'k','e','e','p'}),"standalone explicit output never overwrites existing bytes");
    command("asm /missing/one.asm");Check(latest()=="asm: failed","standalone exact source never falls back to a basename");
    cancel=6;command("asm cancel.asm");Check(latest()=="asm: cancelled" && Read(root+"/cancel.gb").empty(),"standalone cancellation stops before link and publication");preserved();
    cancel=10;command("asm cancel.asm -o other2.gb");Check(latest()=="asm: cancelled" && Read(root+"/other2.gb").empty(),"standalone cancellation after linking preserves output");preserved();
    fprintf(stderr,"%s standalone asm: saved sources, includes, explicit/quoted outputs, streams, failures, cancellation and ownership passed\n",color?"CGB":"DMG");
    // cc: CCA/CCB/CCC from the card, then ASM/LINK; the ROM runs main (its int at $C000, $A5 at $C002 when it returns)
    command("cc folder/prog.c");
    if(latest("cc: ")!="cc: OK"){for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
    Check(latest("cc: ")=="cc: OK","standalone cc builds a ROM");preserved();
    {
        GearboyCore run;run.Init();Check(run.LoadROM((root+"/folder/prog.gb").c_str(),!color),"standalone cc ROM loads");Frames(run,120);
        auto rm=run.GetMemory();Check((rm->Read(0xC000)|(rm->Read(0xC001)<<8))==42 && rm->Read(0xC002)==0xA5,"standalone cc ROM runs main with its include");
    }
    command("cc -S folder/prog.c");auto listing=Read(root+"/folder/prog.asm");std::string text(listing.begin(),listing.end());
    Check(latest("cc: ")=="cc: OK" && text.find("_main")!=std::string::npos && text.find("crt0.asm")!=std::string::npos,"standalone cc -S writes the wrapped assembly");
    command("cc broken.c 2> cerr.txt");command("cp cerr.txt cc.txt");auto cerr=Read(root+"/cc.txt");std::string ctext(cerr.begin(),cerr.end());
    if(ctext.find("broken.c\nLine 2\n")!=0){fprintf(stderr,"cc stderr: %s\n",ctext.c_str());for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
    Check(ctext.find("broken.c\nLine 2\n")==0 && ctext.find("missing")!=std::string::npos && ctext.find("cc: failed\n")!=std::string::npos && Read(root+"/broken.gb").empty(),"standalone cc reports compile errors without a ROM");preserved();
    cancel=14;command("cc folder/prog.c -o stop.gb");Check(latest("cc: ")=="cc: cancelled" && Read(root+"/stop.gb").empty(),"standalone cc cancels between passes");preserved();
    fprintf(stderr,"%s standalone cc: passes from the card, includes, ROM, -S, errors, cancellation and ownership passed\n",color?"CGB":"DMG");
}

// Builtins with redirections, run by TERMTOOL's shell page: raw cat/head
// bytes, ls/stat/hexdump/pwd/modules/history lines, append, stderr, refusals.
// Gearboy mirrors new files but not renames: cp each result to read it.
static void TerminalShell(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-shell-XXXXXX";Check(mkdtemp(folder),"terminal shell SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);InstallModules(root,data);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));mkdir((root+"/d").c_str(),0700);
    auto put=[&](const std::string& path,const std::string& text){Write(root+path,std::vector<u8>(text.begin(),text.end()));};
    auto text=[&](const std::string& path){auto b=Read(root+path);return std::string(b.begin(),b.end());};
    const std::string bytes="hello\r\nworld\tx\n\x01\xff";
    std::string lines;for(unsigned i=0;i<12;++i)lines+="l"+std::to_string(i)+(i==3?"\r\n":"\n");
    put("/a.txt",bytes);put("/lines.txt",lines);put("/app.txt","old;");put("/d/x.txt","x");
    put("/run.sh","# setup\ncd d\npwd > /sa\n\ncat missing || pwd > /sb\r\ncd /\n");put("/nest.sh","source nest.sh\n");put("/two.sh","pwd > /u1\npwd > /u2\n");
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal shell ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    // stop: Escape right behind Enter, queued for the line's first stop check.
    auto command=[&](const std::string& t,bool stop=false){
        Check(t.size()<=40,"shell command fits input");
        const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:t) {
            if(ch=='>'||ch=='&'||ch=='|'||ch=='$'||ch=='?'){core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);key(ch=='>'?0x49:ch=='&'?0x3D:ch=='$'?0x25:ch=='?'?0x4A:0x5D);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);}
            else key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='2'?0x1E:ch=='1'?0x16:ch==';'?0x4C:scans[ch-'a']);
        }
        // A ; && || line passes through TERMINAL between its commands: wait for it to stay.
        if(stop){for(u8 code:{0x5A,0xF0,0x5A,0x76,0xF0,0x76})core.QueuePS2KeyboardScanCode(code);Frames(core,450);}
        else{key(0x5A);Frames(core,400);}
        for(unsigned n=0,still=0;n<20000 && still<240;++n){Frames(core,1);still=byte("_module_id")==24 && byte("_module_busy")?still+1:0;}
        if(byte("_module_id")!=24){fprintf(stderr,"shell command %s module %u\n",t.c_str(),byte("_module_id"));
            for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
        Check(byte("_module_id")==24,"shell command returns to terminal");
    };
    auto result=[&](const std::string& name){command("clear");command("cp "+name+" v"+name);return text("/v"+name);};
    Frames(core,600);
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);
    Check(byte("_module_id")==24,"shell terminal opens");
    for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    command("cat a.txt > out");Check(!has("hello"),"redirected cat leaves the console");
    Check(result("out")==bytes,"cat > copies raw bytes (CRLF, tab, control, high)");
    command("cat a.txt >> app.txt");Check(result("app.txt")=="old;"+bytes,"cat >> appends");
    command("head lines.txt > h");std::string ten;for(unsigned i=0;i<10;++i)ten+="l"+std::to_string(i)+(i==3?"\r\n":"\n");
    Check(result("h")==ten,"head > keeps ten raw lines");
    command("hexdump a.txt > x");Check(result("x").find("00000000  68 65 6C 6C  hell\n00000004  6F 0D 0A 77  o..w\n")==0,"hexdump > writes its rows");
    command("ls d > l");Check(result("l")=="x.txt\n","ls > lists names, one per line");
    command("ls -l d > l2");Check(result("l2").find("- 1 ")==0 && result("l2").find(" x.txt\n")!=std::string::npos,"ls -l > puts metadata and name on one line");
    command("pwd > p");Check(result("p")=="/\n","pwd >");
    command("stat a.txt > s");Check(result("s").find("File\nBytes: 17\nModified: ")==0,"stat > writes metadata, not the info screen");
    command("cat missing 2> e");Check(result("e")=="Cannot open path\n","2> captures errors");
    command("cat missing > m");Check(has("Cannot open path") && result("m").empty(),"stdout redirection leaves errors on the console");
    command("modules > mods");Check(result("mods").find("28 TERMTOOL.MOD\n")!=std::string::npos,"modules >");
    command("history > hist");Check(result("hist").find("pwd > p\n")!=std::string::npos,"history > keeps the original syntax");
    command("clear");command("cd d > z");Check(has("This command can't redirect"),"builtins without text refuse redirection");
    command("cat a.txt > a.txt");Check(has("Invalid/busy output path") && text("/a.txt")==bytes,"input can't be the output");
    // Sequences: && and || on the last result, ; always; the line runs without keys.
    command("cat missing || cd d");command("pwd > /q");command("cd /");Check(result("q")=="/d\n","|| runs after a failure");
    command("cat missing && cd d; pwd > r");Check(result("r")=="/\n","&& skips after a failure; ; runs");
    command("clear");command("pwd > s1 && cat s1 > s2");Check(has(">pwd > s1 && cat s1 > s2") && !has(">pwd > s1"),"a sequence is echoed once");
    Check(result("s2")=="/\n","&& runs redirected commands in order");
    command("clear");command("pwd &&");Check(has("Missing command near ; && ||"),"an empty command refuses the line");
    // Scripts: a file's lines run as typed (comments and blanks skipped), then the line's rest.
    command("clear");command("source run.sh && pwd > sc");
    Check(has(">source run.sh && pwd > sc") && has(">cd d") && has(">cat missing || pwd > /sb") && !has(">pwd > sc"),"a script's lines are echoed as they run");
    Check(result("sa")=="/d\n" && result("sb")=="/d\n" && result("sc")=="/\n","source runs a script's lines, then the line's rest");
    command("clear");command("source nest.sh");Check(has("A script can't run source"),"scripts don't nest");
    // echo and $?: words to a file, the previous command's result, the line as typed.
    command("echo hello   there > eh");Check(result("eh")=="hello there\n","echo writes its words");
    command("cd nope ; echo $? > ec");Check(has(">cd nope ; echo $? > ec"),"$? is echoed as typed");
    Check(result("ec")=="1\n","$? is the previous command's result");
    command("clear");command("echo $?");Check(has(">echo $?") && has("0"),"echo prints to the console");
    // Escape (or held B, Ctrl+C) stops a line or a script before its next command.
    command("clear");command("pwd > t1 ; pwd > t2",true);
    Check(has("Stopped") && result("t1")=="/\n" && access((root+"/t2").c_str(),F_OK),"Escape stops a sequence");
    command("clear");command("source two.sh",true);Check(has("Stopped") && access((root+"/u1").c_str(),F_OK),"Escape stops a script");
    command("clear");command("help");Check(has("Left/Right: move cursor") && has("rm [--] file: permanent delete") && [&](){for(unsigned r=0;r<16;++r)if(row(r).find("> file, >> append, 2>")==0)return true;return false;}(),"help prints localized rows");
    command("clear");command("ls d");Check(has("x.txt") && byte("_module_id")==24,"plain ls still runs TERMREAD");
    for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"shell builtins stay within the host stack");
    fprintf(stderr,"%s terminal builtin redirection passed\n",color?"CGB":"DMG");
}

// GIT.MOD on a real FAT32 image (GEARBOY_SD_IMAGE: the folder mirror doesn't rename or
// delete): git init, git config set and get, then desktop Git reads the repository back.
static void TerminalGit(const char* image,const char* symbols,const char* data,bool color) {
    const char* symbols_path=symbols;
    char folder[]="/tmp/fatpak-terminal-git-XXXXXX";Check(mkdtemp(folder),"git SD");
    std::string root(folder),card=root+"/card",img=root+"/sd.img";
    mkdir(card.c_str(),0700);mkdir((card+"/GBCSYS").c_str(),0700);InstallModules(card,data);
    Write(card+"/GBCSYS/EDITOR.DAT",Read(data));
    auto shell=[&](const std::string& command){Check(!system(command.c_str()),command.c_str());};
    auto capture=[&](const std::string& command){std::string out;FILE* p=popen(command.c_str(),"r");Check(p,"popen");
        char chunk[256];size_t n;while((n=fread(chunk,1,sizeof(chunk),p))>0)out.append(chunk,n);Check(!pclose(p),command.c_str());
        while(!out.empty()&&out.back()=='\n')out.pop_back();return out;};
    // A repository desktop Git made (compressed objects) for cat-file, and a file to hash.
    shell("cd '"+card+"' && seq 1 1000 > t.txt && git init -q dr && cd dr && cp ../t.txt . && git add t.txt && "
        "git -c user.name=T -c user.email=t@x commit -qm first");
    std::string dr="GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null git -C '"+card+"/dr' ";
    std::string blob=capture(dr+"rev-parse HEAD:t.txt"),commit=capture(dr+"rev-parse HEAD");
    // A working tree for add, status and commit.
    shell("cd '"+card+"' && mkdir -p w/src/lib && seq 1 30 > w/a.txt && seq 100 300 > w/src/main.asm && echo 'DEF X EQU 1' > w/src/lib/x.inc && "
        "printf '*.o\\nbuild/\\n' > w/.gitignore && echo obj > w/x.o && mkdir w/build && echo bin > w/build/y.bin");
    shell("mkfs.vfat -F 32 -s 1 -C '"+img+"' 131072 >/dev/null && mcopy -s -i '"+img+"' '"+card+"'/* ::/");
    setenv("GEARBOY_SD_IMAGE",img.c_str(),1);
    {
        GearboyCore core;core.Init();core.SetPS2KeyboardEnabled(true);
        Check(core.LoadROM(image,!color),"git ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto byte=[&](const char* name){return memory->Read(syms.at(name));};
        auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
        auto screen=[&](){std::string t;for(unsigned r=0;r<16;++r)t+=row(r);return t;};
        auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
        auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
        auto shifted=[&](u8 code){core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);key(code);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x12);Frames(core,4);};
        unsigned last_frames=0;
        auto command=[&](const std::string& t){
            Check(t.size()<=120,"git command fits input");
            const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
            const u8 digits[]={0x45,0x16,0x1E,0x26,0x25,0x2E,0x36,0x3D,0x3E,0x46};
            for(char ch:t) {
                if(ch=='@')shifted(0x1E);
                else if(ch=='>')shifted(0x49);
                else if(ch=='"')shifted(0x52);
                else key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch>='0'&&ch<='9'?digits[ch-'0']:scans[ch-'a']);
            }
            // Enter, then GIT.MOD's frames (it's running while module 29 is loaded).
            core.QueuePS2KeyboardScanCode(0x5A);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x5A);
            unsigned running=0;
            for(unsigned n=0,still=0;n<200000 && still<240;++n){Frames(core,1);running+=byte("_module_id")==29;still=n>400 && byte("_module_id")==24 && byte("_module_busy")?still+1:0;}
            last_frames=running;
            if(byte("_module_id")!=24){fprintf(stderr,"git command %s module %u\n",t.c_str(),byte("_module_id"));
                {unsigned sp=memory->Read(syms.at("crash_sp"))|memory->Read(syms.at("crash_sp")+1)<<8;
                 fprintf(stderr,"fail %02x %02x sp %04x stack:",memory->Read(syms.at("_module_fail")),memory->Read(syms.at("_module_fail")+1),sp);
                 for(unsigned i=0;i<24;i+=2)fprintf(stderr," %04x",memory->Read(sp+i)|memory->Read(sp+i+1)<<8);fprintf(stderr,"\n");}
                auto cpu=core.GetProcessor()->GetState();std::vector<u16> frame(160*144);
                for(unsigned k=0;k<40;++k){for(unsigned j=0;j<997;++j){unsigned ticks=0;core.RunCycle(frame.data(),ticks);}
                    fprintf(stderr,"pc %04x rom %u page %u sp %04x\n",cpu->PC->GetValue(),memory->GetCurrentRule()->GetCurrentRomBank1Index(),memory->Read(0xBD08),cpu->SP->GetValue());}
                for(unsigned r=0;r<20;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());}
            Check(byte("_module_id")==24,"git command returns to terminal");
        };
        Frames(core,600);
        key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);
        Check(byte("_module_id")==24,"git terminal opens");
        for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
        command("mkdir repo");command("cd repo");command("git init");
        Check(screen().find("Initialized empty repository in /repo/.git/")!=std::string::npos,"git init reports its .git");
        command("git init");Check(screen().find("Reinitialized repository in /repo/.git/")!=std::string::npos,"git init again keeps it");
        command("mkdir sub");command("cd sub");
        command("git config user.name ada");command("git config user.email ada@example.com");
        command("git config user.name grace");
        command("clear");command("git config user.name");Check(has("grace"),"git config prints a value");
        command("clear");command("git config core.bare");Check(has("false"),"git init wrote the config");
        command("clear");command("cd /");command("git config user.name");Check(has("Not a git repository"),"no repository above the root");
        // Objects: desktop Git's compressed ones read back, a file hashed and written; timed.
        auto joined=[&](){std::string t;for(unsigned r=0;r<16;++r)t+=row(r);return t;};
        command("cd /dr");command("clear");command("git cat-file -s "+blob.substr(0,7));
        Check(has("3893"),"cat-file -s inflates desktop Git's blob");unsigned inflate=last_frames;
        command("clear");command("git cat-file -p "+commit.substr(0,7));Check(has("first"),"cat-file -p shows a commit");
        command("clear");command("git cat-file -t "+commit.substr(0,7));Check(has("commit"),"cat-file -t");
        command("clear");command("git hash-object /t.txt");unsigned hash_only=last_frames;
        if(getenv("GIT_PROFILE")) { // cycles by function while GIT.MOD hashes t.txt (OS: bank/page + PC)
            auto symbols=[&](const std::string& path){std::map<unsigned,std::string> m;FILE* f=fopen(path.c_str(),"r");char l[256];
                while(f && fgets(l,sizeof(l),f)){unsigned b,a;char n[200];if(sscanf(l,"%x:%x %199s",&b,&a,n)==3 && !strchr(n,'.'))m[(b<<16)|a]=n;}if(f)fclose(f);return m;};
            std::string bin=std::string(symbols_path);auto os=symbols(bin);
            auto mod=symbols(bin.substr(0,bin.find("bin/GBCOS.sym"))+"build/modules/GIT/module.sym");
            const std::string t="git hash-object /t.txt";
            const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
            command("clear");
            for(char ch:t)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:scans[ch-'a']);
            core.QueuePS2KeyboardScanCode(0x5A);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x5A);
            auto cpu=core.GetProcessor()->GetState();std::map<std::string,unsigned long> cost;unsigned long total=0;
            std::vector<u16> frame(160*144);bool seen=false;
            for(unsigned long n=0;n<400000000UL;++n){
                unsigned ticks=0;core.RunCycle(frame.data(),ticks);
                bool running=byte("_module_id")==29;if(running)seen=true;else if(seen)break;
                if(!running)continue;
                unsigned pc=cpu->PC->GetValue(),page=memory->Read(0xBD08),key;
                std::map<unsigned,std::string>* table=&os;
                if(pc<0x4000)key=pc;
                else if(pc<0x8000)key=(memory->GetCurrentRule()->GetCurrentRomBank1Index()<<16)|pc;
                else if(pc>=0xA000 && pc<0xBD00){key=(page<<16)|pc;if(page==13||page==12||page==5)table=&mod;}
                else key=pc;
                auto it=table->upper_bound(key);std::string name="?";
                if(it!=table->begin()){--it;if((it->first>>16)==(key>>16))name=it->second;}
                cost[name]+=ticks;total+=ticks;
            }
            std::vector<std::pair<unsigned long,std::string>> top;for(auto& c:cost)top.push_back({c.second,c.first});
            std::sort(top.rbegin(),top.rend());
            fprintf(stderr,"%s profile: %lu ticks\n",color?"CGB":"DMG",total);
            for(unsigned i=0;i<top.size() && i<30;++i)fprintf(stderr,"  %5.1f%% %s\n",100.0*top[i].first/total,top[i].second.c_str());
            for(unsigned n=0,still=0;n<20000 && still<240;++n){Frames(core,1);still=byte("_module_id")==24 && byte("_module_busy")?still+1:0;}
        }
        command("clear");command("git hash-object -w /t.txt");unsigned hash=last_frames;
        Check(joined().find(blob)!=std::string::npos,"hash-object prints desktop Git's ID");
        command("cd /repo");command("clear");command("git hash-object -w /t.txt");
        Check(joined().find(blob)!=std::string::npos,"hash-object -w writes a new object");
        fprintf(stderr,"%s git timing: inflate 3893 B in %u frames, hash 3893 B in %u frames, hash and write in %u frames\n",color?"CGB":"DMG",inflate,hash_only,hash);
        // add (lowercase keys only: --all), status, commit in a tree the card already had; a change; a second commit.
        command("cd /w");command("git init");
        command("git config user.name ada");command("git config user.email ada@example.com");
        command("clear");command("git status");unsigned status_new=last_frames;
        Check(has("## No commits yet on master") && has("?? a.txt") && has("?? src/") && has("?? .gitignore") && !has("?? x.o") && !has("?? build/"),"status before anything is added");
        command("clear");command("git add --all");unsigned add=last_frames;Check(!has("Can't write .git/index") && !has("Path matches no files"),"add --all");
        command("clear");command("git status");unsigned status_added=last_frames;
        Check(has("## No commits yet on master") && has("A  a.txt") && has("A  src/lib/x.inc") && has("A  src/main.asm") && has("A  .gitignore") && screen().find("x.o")==std::string::npos,"status after add --all");
        command("clear");command("git add x.o");Check(screen().find("Path is ignored")!=std::string::npos,"add refuses an ignored file");
        command("clear");command("git commit -m first");unsigned commit=last_frames;
        if(screen().find("] first")==std::string::npos)for(unsigned r=0;r<16;++r)fprintf(stderr,"%u|%s\n",r,row(r).c_str());
        Check(screen().find("[master (root-commit) ")!=std::string::npos && screen().find("] first")!=std::string::npos,"commit reports the root commit");
        command("clear");command("git status");unsigned status_clean=last_frames;Check(has("## master") && !has("A  a.txt"),"status after the commit: clean");
        command("echo more > a.txt");
        command("clear");command("git status");Check(has(" M a.txt"),"status sees the changed file");
        command("git add a.txt");command("clear");command("git commit -m second");
        Check(screen().find("] second")!=std::string::npos,"a second commit");
        command("clear");command("git ls-files");Check(has("a.txt") && has("src/lib/x.inc") && has("src/main.asm"),"ls-files");
        command("echo third > a.txt");command("git add a.txt");command("echo from a file  > /m.txt");
        command("clear");command("git commit --file /m.txt");Check(screen().find("] from a file")!=std::string::npos,"commit --file");
        // A line past the old 40 characters: a 59-character message.
        command("echo fourth > a.txt");command("git add a.txt");
        command("clear");command("git commit -m \"the fourth commit has a message well past forty characters\"");
        Check(screen().find("] the fourth")!=std::string::npos,"a commit typed on a long line");
        fprintf(stderr,"%s git timing: status %u (untracked) %u (added) %u (clean), add -A %u, commit %u frames\n",color?"CGB":"DMG",status_new,status_added,status_clean,add,commit);
        command("clear");command("git frob");Check(has("git: unknown command"),"unknown git commands");
        for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"git stays within the host stack");
    }
    unsetenv("GEARBOY_SD_IMAGE");
    // The card on a desktop: Git takes the repository and its settings.
    std::string out=root+"/out",git="GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null git -C '"+out+"/repo' ";
    mkdir(out.c_str(),0700);shell("mcopy -s -n -i '"+img+"' ::/repo '"+out+"/'");
    Check(capture(git+"config --get-all user.name")=="grace","desktop Git reads user.name");
    Check(capture(git+"config user.email")=="ada@example.com","desktop Git reads user.email");
    Check(capture(git+"symbolic-ref HEAD")=="refs/heads/master","HEAD names master");
    Check(capture(git+"cat-file -p "+blob)==capture("cat '"+card+"/t.txt'"),"desktop Git reads the stored object");
    Check(capture(git+"config core.ignorecase")=="true","FAT's settings");
    Check(capture("mdir -b -i '"+img+"' ::/repo/.git").find("config.lock")==std::string::npos,"the lock file was renamed");
    shell(git+"fsck --strict >/dev/null 2>&1");
    shell("rm -rf '"+out+"/dr' && mcopy -s -n -i '"+img+"' ::/dr '"+out+"/'");
    // The commits made on the device.
    shell("mcopy -s -n -i '"+img+"' ::/w '"+out+"/'");
    std::string w="GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null git -C '"+out+"/w' ";
    shell(w+"fsck --strict >/dev/null 2>&1");
    Check(capture(w+"log --format='%s %an <%ae>' | tr '\\n' ' '")=="the fourth commit has a message well past forty characters ada <ada@example.com> from a file ada <ada@example.com> second ada <ada@example.com> first ada <ada@example.com> ","desktop Git reads the device's commits");
    Check(capture(w+"status --porcelain")=="","desktop Git finds the tree clean");
    Check(capture(w+"ls-files | tr '\\n' ' '")==".gitignore a.txt src/lib/x.inc src/main.asm ","the ignored files stayed out");
    Check(capture(w+"show HEAD~2:a.txt | tail -1")=="more","the second commit has the change");
    Check(capture(w+"show HEAD~:a.txt")=="third" && capture(w+"log -1 --format=%B HEAD~")=="from a file","the third commit, its message from a file");
    Check(capture(w+"show HEAD:a.txt")=="fourth" && capture(w+"log -1 --format=%B")=="the fourth commit has a message well past forty characters","the fourth commit, its long message");
    Check(capture(w+"reflog --format=%gs | tr '\\n' ' '")=="commit: the fourth commit has a message well past forty characters commit: from a file commit: second commit (initial): first ","the logs");
    shell("GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null git -C '"+out+"/dr' fsck --strict >/dev/null 2>&1");
    Check(capture("mdir -b -i '"+img+"' ::/dr/.git/objects").find("tmp_obj")==std::string::npos,"no temporary object left");
    shell("rm -rf '"+root+"'");
    fprintf(stderr,"%s terminal git passed\n",color?"CGB":"DMG");
}

static void TerminalTools(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-tools-XXXXXX";Check(mkdtemp(folder),"terminal tools SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);InstallModules(root,data);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));mkdir((root+"/folder").c_str(),0700);
    const std::vector<u8> plain={'n','e','e','d','l','e','\n','n','e','e','d','l','e','\n'};
    Write(root+"/plain.txt",plain);Write(root+"/other.asm",{'r','e','t','\n'});
    Write(root+"/binary.bin",{0,1,2,3});Write(root+"/folder/needle.txt",{'a'});
    Write(root+"/folder/other.txt",{'b'});Write(root+"/.hidden.txt",{'h'});
    std::vector<u8> game(32768);game[0x100]=0xC3;game[0x101]=0x50;game[0x102]=1;
    const u8 program[]={0xF3,0x3E,0xA7,0xEA,0x00,0xC1,0x18,0xFE};
    std::copy(program,program+sizeof(program),game.begin()+0x150);
    const u8 logo[]={0xCE,0xED,0x66,0x66,0xCC,0x0D,0,0x0B,3,0x73,0,0x83,0,0x0C,0,0x0D,
        0,8,0x11,0x1F,0x88,0x89,0,0x0E,0xDC,0xCC,0x6E,0xE6,0xDD,0xDD,0xD9,0x99,
        0xBB,0xBB,0x67,0x63,0x6E,0x0E,0xEC,0xCC,0xDD,0xDC,0x99,0x9F,0xBB,0xB9,0x33,0x3E};
    std::copy(logo,logo+sizeof(logo),game.begin()+0x104);
    for(unsigned i=0x134;i<=0x14C;++i)game[0x14D]-=game[i]+1;
    Write(root+"/app.gb",game);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal tools ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto word=[&](const char* name){unsigned a=syms.at(name);return memory->Read(a)|(memory->Read(a+1)<<8);};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto ctrl=[&](u8 code){core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(code);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,180);};
    auto command=[&](const std::string& text){
        const u8 scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='\''?0x52:scans[ch-'a']);
        key(0x5A);Frames(core,600);
        // TERMTOOL/TERMCMD may still be loading; back at the prompt, wait for it to stay.
        for(unsigned n=0;n<6000 && (byte("_module_id")==27 || byte("_module_id")==28);++n)Frames(core,1);
        if(byte("_module_id")==24)for(unsigned n=0,still=0;n<6000 && still<120;++n){Frames(core,1);still=byte("_module_id")==24 && byte("_module_busy")?still+1:0;}
    };
    auto terminal=[&](){key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    Check(byte("_module_id")==24,"enter terminal");};
    auto browse=[&](){ctrl(0x44);if(byte("_render_box_rows")){pad(Down_Key);pad(A_Key);}Frames(core,180);Check(byte("_module_id")==18,"return to browser");terminal();};
    auto stack=[&](const char* stage){for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,stage);};
    auto cancelPanel=[&](){pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,180);};
    Frames(core,600);
    unsigned selected=0;while(selected<16 && row(selected)!=" plain.txt")++selected;Check(selected<16,"tools document listed");
    for(unsigned i=0;i<selected;++i)pad(Down_Key);pad(A_Key);Frames(core,180);
    key(0x22);Check(word("tb_len")==plain.size()+1 && byte("_modified"),"pending edits before tool handoffs");
    browse();for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    command("stat plain.txt");Check(byte("_module_id")==3 && has(" Type: Plain Text") && has(" Size: 14B"),"stat opens full file info");
    stack("file info stack");
    Check(has(" Words: 2") && has(" Lines: 2"),"stat reuses text inspection");pad(B_Key);Frames(core,180);Check(byte("_module_id")==24,"info closes back to terminal");
    stack("file info return stack");
    command("stat /");Check(byte("_module_id")==3 && has(" Type: Folder"),"stat root opens folder info");pad(B_Key);Frames(core,180);
    stack("folder info stack");
    command("open binary.bin");Check(byte("_module_id")==7 && row(18)==" binary.bin","open chooses the normal binary viewer");pad(Start_Key);for(unsigned w=0;w<3000 && !(byte("_module_id")==18 && byte("_module_busy")==2);++w)Frames(core,1);pad(Up_Key);pad(A_Key);Frames(core,180);Check(byte("_module_id")==24,"viewer closes back to terminal"); // the menu is BROWSER.MOD's: wait for it
    stack("viewer and menu stack");
    command("edit /other.asm");Check(byte("_render_box_rows") && byte("_modified"),"edit checks unsaved changes at replacement time");pad(B_Key);Frames(core,180);
    stack("discard dialog stack");
    Check(byte("_module_id")==24 && Text(memory,syms.at("_file_name"))=="plain.txt" && byte("_modified"),"cancelled edit restores terminal and pending document");
    command("run plain.txt");Check(byte("_module_id")==24 && has("Use a .gb or .gbc application"),"run refuses a non-application");
    stack("invalid application stack");
    command("open missing.txt");Check(byte("_module_id")==24 && has("Cannot open path"),"missing files do not open a sibling");
    stack("missing file stack");
    command("grep needle");Check(byte("_module_id")==17 && byte("_render_text") && byte("_modified"),"grep opens editor Find with unsaved text live");
    stack("editor Find stack");
    key(0x5A);Check(byte("_selecting") && abs(int(word("_cursor"))-int(word("_anchor")))==6,"grep selects a match in the current document");cancelPanel();
    stack("editor Find return stack");
    Check(byte("_module_busy")==0 && byte("_modified") && word("tb_len")==plain.size()+1,"grep returns to editor without discarding edits");
    browse();command("cd folder");command("find needle");
    for(unsigned n=0;n<2400 && !(byte("_module_id")==20 && has(" needle.txt"));++n)Frames(core,1);
    Check(byte("_module_id")==20,"find opens browser search in the terminal cwd");
    stack("browser search stack");
    Check(has(" needle.txt") && !has(" other.txt"),"find prefills and filters the browser search");key(0x5A);Frames(core,180);
    stack("browser search return stack");
    Check(byte("_module_id")==18 && row(18)==" /folder","find keeps results in the browser");
    terminal();command("open /");Check(byte("_module_id")==18 && row(18)==" /","open folder enters the browser");
    stack("folder navigation stack");
    terminal();command("edit /other.asm");pad(Down_Key);pad(A_Key);Frames(core,180);
    stack("document load stack");
    Check(byte("_render_text") && !byte("_modified") && Text(memory,syms.at("_file_name"))=="other.asm" && byte("_tb_lang")==3,"edit opens the requested file in the normal editor");
    for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"terminal tools stay within the host stack");
    browse();command("run /app.gb");Frames(core,600);Check(memory->Read(0xC100)==0xA7,"run launches the application through the normal loader");
    fprintf(stderr,"%s terminal tools: editor, auto-open, application launch, info, searches, discard and stack passed\n",color?"CGB":"DMG");
}

static void TerminalFiles(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-files-XXXXXX";Check(mkdtemp(folder),"terminal files SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/folder").c_str(),0700);
    const std::vector<u8> plain={'h','i','\n'}, original={'k','e','e','p'};
    Write(root+"/plain.txt",plain);Write(root+"/space name.txt",plain);
    Write(root+"/existing.bin",original);Write(root+"/.secret",original);Write(root+"/empty.bin",{});
    std::vector<u8> binary(65539);for(size_t i=0;i<binary.size();++i)binary[i]=u8(i*17+(i>>8));
    Write(root+"/big.bin",binary);
    timeval oldtime[2]={{946684800,0},{946684800,0}};
    Check(!utimes((root+"/existing.bin").c_str(),oldtime),"old touch fixture timestamp");
    Write(root+"/folder/child.txt",plain);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal files ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    std::vector<std::string> infoRows;
    auto has=[&](const std::string& text){for(unsigned r=0;r<16;++r)if(row(r)==text)return true;return false;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto command=[&](const std::string& text){
        infoRows.clear();
        const unsigned char scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='\''?0x52:scans[ch-'a']);
        key(0x5A);Frames(core,240);
        for(unsigned i=0;i<300 && byte("_module_id")!=24;++i) {
            if(byte("_module_id")==3){ // FILEINFO is current while it loads: wait for its screen
                for(unsigned n=0;n<1200 && row(0).find(">")==0;++n)Frames(core,1);Frames(core,20);
                for(unsigned r=0;r<16;++r)infoRows.push_back(row(r));key(0x66);}
            else Frames(core,60);
        }
        Check(byte("_module_id")==24,"file command returns to terminal");Frames(core,120);
    };
    auto exists=[&](const std::string& path){struct stat st;return stat((root+path).c_str(),&st)==0;};
    Frames(core,600);
    unsigned selected=0;while(selected<16 && row(selected)!=" plain.txt")++selected;Check(selected<16,"file mutation document fixture listed");
    for(unsigned i=0;i<selected;++i)pad(Down_Key);pad(A_Key);Frames(core,180);
    key(0x22);Check(byte("tb_len")==4 && byte("_modified"),"unsaved document before file mutations");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(0x44);
    core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,240);
    // OpenFile asks before browsing an edited document. Approve entering the
    // chooser; no new file is loaded, so its buffer and dirty flag stay live.
    pad(Down_Key);pad(A_Key);Frames(core,180);
    Check(byte("_modified") && byte("tb_len")==4,"browsing keeps pending document edits live");
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    Check(row(0)==">","file mutation terminal prompt");
    for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    command("touch new.txt");Check(exists("/new.txt") && Read(root+"/new.txt").empty(),"touch creates an empty file");
    command("clear");command("stat existing.bin");
    std::string before=infoRows.size()>5 ? infoRows[5] : "";
    Check(!before.empty(),"touch fixture has a timestamp");
    command("touch existing.bin");Check(Read(root+"/existing.bin")==original,"touch keeps existing contents");
    command("clear");command("stat existing.bin");
    std::string after=infoRows.size()>5 ? infoRows[5] : "";
    Check(!after.empty() && after!=before,"touch updates the FAT modification timestamp");
    command("touch existing.bin");Check(Read(root+"/existing.bin")==original,"repeated touch never truncates");
    command("touch big.bin");Check(Read(root+"/big.bin")==binary,"touch preserves binary contents past 64 KB");
    command("mv big.bin moved.bin");Check(Read(root+"/moved.bin")==binary,"mv preserves binary contents past 64 KB");
    command("touch folder");Check(has("touch accepts files only"),"touch refuses directories");
    command("touch /missing/new.txt");Check(!exists("/missing"),"touch requires existing parents");
    command("touch -- -new");Check(exists("/-new"),"touch supports dash names after --");
    command("touch 'new space'");Check(exists("/new space"),"touch supports quoted paths");
    command("mv 'space name.txt' 'moved name'");Check(Read(root+"/moved name")==plain,"mv supports quoted source and destination");
    command("stat 'space name.txt'");Check(has("Cannot open path"),"mv removes the original directory entry");
    command("mv empty.bin existing.bin");Check(Read(root+"/existing.bin")==original && has("Name already exists"),"mv never overwrites an existing file");
    command("mv folder renamed");command("cat renamed/child.txt");Check(has("hi"),"mv preserves directory children");
    command("stat folder");Check(has("Cannot open path"),"directory move removes its old entry");
    command("mv renamed renamed/inside");Check(has("Cannot move into itself"),"mv refuses descendant destinations");
    command("mv renamed renamed");Check(has("Cannot move into itself"),"mv refuses its own destination");
    command("cd renamed");command("mv /renamed /other");Check(has("File or directory is in use"),"mv protects the active directory");command("cd /");
    command("rm renamed");Check(has("rm accepts files only"),"rm refuses directory recursion");
    // VirtualFat mirrors new writes but not host deletions; stat verifies FAT entries.
    command("rm .secret");command("stat .secret");Check(has("Cannot open path"),"rm sees hidden files independently of browser filtering");
    command("rm new.txt");command("stat new.txt");Check(has("Cannot open path"),"rm permanently removes one file");
    command("rm renamed/child.txt");command("stat renamed/child.txt");Check(has("Cannot open path"),"rm resolves a nested file");
    command("rmdir renamed");command("stat renamed");Check(has("Cannot open path"),"rmdir removes the emptied moved folder");
    command("touch plain.txt");Check(has("File or directory is in use"),"touch protects the open edited document");
    command("rm plain.txt");Check(has("File or directory is in use"),"rm protects the open edited document");
    command("mv plain.txt other.txt");Check(has("File or directory is in use") && !exists("/other.txt"),"mv protects the open edited document");
    Check(Read(root+"/plain.txt")==plain && byte("tb_len")==4 && byte("_modified") && Text(memory,syms.at("_file_name"))=="plain.txt","file mutations preserve unsaved edits and disk contents");
    for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"file mutations stay within the host stack");
    fprintf(stderr,"%s terminal mv/rm/touch: contents, timestamps, directories, guards and stack passed\n",color?"CGB":"DMG");
}

static void TerminalCopy(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-copy-XXXXXX";Check(mkdtemp(folder),"terminal copy SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/folder").c_str(),0700);
    const std::vector<u8> plain={'h','i','\n'}, original={'k','e','e','p'};
    Write(root+"/plain.txt",plain);Write(root+"/space name.txt",plain);
    Write(root+"/existing.bin",original);Write(root+"/.secret",original);Write(root+"/empty.bin",{});
    std::vector<u8> binary(65539);for(size_t i=0;i<binary.size();++i)binary[i]=u8(i*17+(i>>8));
    Write(root+"/big.bin",binary);
    mkdir((root+"/folder/sub").c_str(),0700);mkdir((root+"/folder/none").c_str(),0700);
    Write(root+"/folder/a.txt",plain);Write(root+"/folder/sub/b.bin",binary);Write(root+"/folder/.hid",original);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal copy ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& text){for(unsigned r=0;r<16;++r)if(row(r)==text)return true;return false;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto command=[&](const std::string& text){
        const unsigned char scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:ch=='\''?0x52:scans[ch-'a']);
        key(0x5A);Frames(core,240);
        for(unsigned i=0;i<300 && byte("_module_id")!=24;++i)Frames(core,60);
        Check(byte("_module_id")==24,"copy command returns to terminal");Frames(core,120);
    };
    auto exists=[&](const std::string& path){struct stat st;return stat((root+path).c_str(),&st)==0;};
    Frames(core,600);
    unsigned selected=0;while(selected<16 && row(selected)!=" plain.txt")++selected;Check(selected<16,"copy document fixture listed");
    for(unsigned i=0;i<selected;++i)pad(Down_Key);pad(A_Key);Frames(core,180);
    key(0x22);Check(byte("tb_len")==4 && byte("_modified"),"unsaved document before copying");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(0x44);
    core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,240);
    // OpenFile asks before browsing an edited document. Approve entering the
    // chooser; no new file is loaded, so its buffer and dirty flag stay live.
    pad(Down_Key);pad(A_Key);Frames(core,180);
    Check(byte("_modified") && byte("tb_len")==4,"browsing keeps pending document edits live");
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    Check(row(0)==">","copy terminal prompt");
    for(unsigned i=0;i<32;++i)memory->Write(syms.at("stack_top")+i,0xA5);
    command("cp plain.txt copy.txt");Check(Read(root+"/copy.txt")==plain,"cp copies disk bytes without saving unsaved edits");
    command("cp big.bin copied.bin");Check(Read(root+"/copied.bin")==binary,"cp preserves every binary byte past 64 KB");
    command("cp empty.bin blank.bin");Check(exists("/blank.bin") && Read(root+"/blank.bin").empty(),"cp creates an empty destination");
    command("cp 'space name.txt' 'space copy.txt'");Check(Read(root+"/space copy.txt")==plain,"cp accepts two quoted paths");
    command("cp .secret secret.bin");Check(Read(root+"/secret.bin")==original,"cp sees hidden source entries independently of browser visibility");
    command("cp plain.txt existing.bin");Check(Read(root+"/existing.bin")==original && has("Name already exists"),"cp refuses existing destinations");
    command("cp plain.txt plain.txt");Check(Read(root+"/plain.txt")==plain && has("Name already exists"),"cp refuses its own source");
    command("cp plain.txt folder");Check(!exists("/folder/plain.txt") && has("Name already exists"),"cp requires an exact destination rather than implicit directory insertion");
    command("cp folder newfolder");Check(!exists("/newfolder") && has("Use cp -r for a folder"),"cp refuses directory sources without -r");
    command("cp missing.txt missing.bin");Check(!exists("/missing.bin"),"missing source creates no output");
    command("cp plain.txt /missing/new.bin");Check(!exists("/missing"),"cp does not create missing parents");
    command("cp -f plain.txt forced");Check(!exists("/forced") && has("Syntax: command [word]"),"unsupported flags fail before copying");
    // cp -r: the whole tree (hidden files, nested and empty folders), never over an existing one.
    command("cp -r folder tree");
    Check(Read(root+"/tree/a.txt")==plain && Read(root+"/tree/sub/b.bin")==binary && Read(root+"/tree/.hid")==original && exists("/tree/none"),"cp -r copies a folder's tree");
    command("cp -r folder tree");Check(has("Name already exists") && !exists("/tree/folder"),"cp -r refuses an existing destination");
    command("cp -r folder folder/sub/in");Check(has("Cannot copy into itself") && !exists("/folder/sub/in"),"cp -r refuses a destination inside its source");
    command("cp -r plain.txt single.txt");Check(Read(root+"/single.txt")==plain,"cp -r copies a file too");
    command("cp plain.txt existing.bin.");Check(Read(root+"/existing.bin")==original,"FAT spelling variants never replace existing output");
    pad(Select_Key);Check(byte("_osk_shown"),"copy test opens the OSK");
    command("cp plain.txt osk.txt");Check(Read(root+"/osk.txt")==plain,"copy destination survives the inline panel and OSK transition");
    Check(byte("tb_len")==4 && byte("_modified") && Text(memory,syms.at("_file_name"))=="plain.txt","copies preserve pending document edits and identity");
    for(unsigned i=0;i<32;++i)Check(memory->Read(syms.at("stack_top")+i)==0xA5,"copy dispatcher and FatFs stay within the host stack");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,240);Check(row(18)==" /","copy returns to the original browser directory");
    Check(byte("tb_len")==4 && byte("_modified"),"closing terminal preserves unsaved document");
    fprintf(stderr,"%s terminal copies: quoted/hidden/empty/binary files, no overwrite, document ownership and stack passed\n",color?"CGB":"DMG");
}

// Read-only terminal services and paging, with real files and module handoffs.
static void TerminalRead(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-read-XXXXXX";Check(mkdtemp(folder),"terminal read SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/inspect").c_str(),0700);mkdir((root+"/inspect/.git").c_str(),0700);
    mkdir((root+"/inspect/-dash").c_str(),0700);
    Write(root+"/inspect/visible.txt",{'a','b','c'});Write(root+"/inspect/.hidden",{'s','e','c','r','e','t'});
    mkdir((root+"/badnames").c_str(),0700);Write(root+"/badnames/"+std::string(65,'x'),{'x'});
    Write(root+"/plain.txt",{'h','i','\n'});
    Write(root+"/control.txt",{'a','\t','b','\r','\n','c',1,'d','\r','e','\n'});
    std::string longtext;for(unsigned i=0;i<40;++i)longtext+="line"+std::to_string(i)+"\n";
    Write(root+"/long.txt",std::vector<u8>(longtext.begin(),longtext.end()));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"terminal read ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    std::vector<std::string> infoRows;
    auto has=[&](const std::string& text){for(unsigned r=0;r<16;++r)if(row(r)==text)return true;return false;};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto command=[&](const std::string& text){
        infoRows.clear();
        const unsigned char scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:ch=='-'?0x4E:scans[ch-'a']);
        key(0x5A);Frames(core,240);
        for(unsigned i=0;i<300 && byte("_module_id")!=24;++i) {
            if(byte("_module_id")==3){ // FILEINFO is current while it loads: wait for its screen
                for(unsigned n=0;n<1200 && row(0).find(">")==0;++n)Frames(core,1);Frames(core,20);
                for(unsigned r=0;r<16;++r)infoRows.push_back(row(r));key(0x66);}
            else Frames(core,60);
        }
        for(unsigned n=0;n<2400 && !byte("_module_busy");++n)Frames(core,1);Frames(core,60);
    };
    Frames(core,600);
    unsigned plain=0;while(plain<16 && row(plain)!=" plain.txt")++plain;Check(plain<16,"plain fixture listed");
    for(unsigned i=0;i<plain;++i)pad(Down_Key);pad(A_Key);Frames(core,180);
    Check(byte("_render_text")==1 && byte("tb_len")==3,"open document before terminal reads");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(0x44); // Ctrl+O: browser over the open document
    core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,240);
    Check(byte("_render_text")==0,"browser retains the existing document");
    unsigned length=byte("tb_len");
    std::string browser_header=row(18), browser_first=row(0), browser_second=row(1);
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    Check(row(0)==">","keyboard opens read-only command session");
    command("cat plain.txt");Check(has("hi") && byte("_module_id")==24,"cat streams the exact file and restores the console");
    command("stat plain.txt");Check(infoRows.size()>8 && infoRows[1]==" Size: 3B" && infoRows[8]==" Lines: 1","stat reports full file info");
    command("stat /");Check(!infoRows.empty() && infoRows[0]==" Type: Folder","stat handles the mounted root");
    // Directory writes run in the host between TERMCMD invocations. Fixtures
    // remain disposable, and the open document must survive every operation.
    auto exists=[&](const std::string& path){struct stat st;return stat((root+path).c_str(),&st)==0;};
    command("mkdir fresh");Check(exists("/fresh") && byte("_module_id")==24,"mkdir creates a directory and restores the prompt");
    command("mkdir fresh");Check(has("Name already exists"),"mkdir never overwrites an existing directory");
    command("mkdir fresh/child");Check(exists("/fresh/child"),"mkdir resolves parent paths");
    command("rmdir fresh");Check(exists("/fresh/child") && has("Directory operation failed"),"rmdir refuses nonempty directories");
    command("rmdir plain.txt");Check(exists("/plain.txt") && has("Not a directory"),"rmdir refuses files");
    command("cd fresh/child");command("rmdir /fresh");Check(exists("/fresh/child") && has("Directory is in use"),"rmdir protects cwd ancestors");
    command("rmdir .");Check(exists("/fresh/child"),"rmdir protects cwd itself");command("cd /");
    command("rmdir fresh.");Check(exists("/fresh/child") && has("Use exact directory entry name"),"trailing-dot aliases cannot bypass path checks");
    // Gearboy mirrors creations but not deletions to the host directory.
    // Query the card through FatFs rather than checking stale host folders.
    auto removed=[&](const std::string& path){command("clear");command("stat -- "+path);return has("Cannot open path");};
    command("rmdir fresh/child");Check(removed("fresh/child"),"rmdir removes an empty child from FAT");
    command("rmdir fresh");Check(removed("fresh"),"rmdir removes an empty directory from FAT");
    command("mkdir -- -new");Check(exists("/-new"),"mkdir accepts a dash name after end of options");
    command("rmdir -- -new");Check(removed("-new"),"rmdir accepts a dash name after end of options");
    command("mkdir -p");Check(!exists("/-p") && has("Syntax: command [word]"),"unsupported mkdir flags never create paths");
    command("rmdir /");Check(has("Directory is in use"),"rmdir refuses root");
    command("mkdir docdir");
    const char* docdir="/docdir";for(unsigned i=0;i<=strlen(docdir);++i)memory->Write(syms.at("_file_dir")+i,docdir[i]);
    command("rmdir docdir");Check(exists("/docdir") && has("Directory is in use"),"rmdir protects the editor folder even without a saved file");
    memory->Write(syms.at("_file_dir"),0);command("rmdir docdir");Check(removed("docdir"),"released editor directory can be removed");
    Check(byte("tb_len")==length && Text(memory,syms.at("_file_name"))=="plain.txt","directory writes preserve document bytes and identity");
    command("hexdump plain.txt");bool hex=false;for(unsigned r=0;r<16;++r)hex|=row(r).find("68 69 0A")!=std::string::npos;
    Check(hex,"hexdump shows raw bytes including newline");
    command("cat /missing/plain.txt");Check(has("Cannot open path"),"missing exact paths never fall back to a basename");
    command("clear");command("cat control.txt");
    Check(has("a   b") && has("c?d") && has("e"),"cat expands tabs, CRLF and CR; file control bytes remain visible");
    command("clear");command("head long.txt");Check(has("line9") && !has("line10") && byte("_module_id")==24,"head stops at ten logical lines");
    command("clear");command("more long.txt");
    Check(row(15)=="-- more --" && has("line0") && has("line14") && !byte("_osk_shown"),"long output pauses before losing its first page");
    pad(A_Key);Check(row(15)=="-- more --" && has("line15") && has("line29"),"A advances exactly one page");
    pad(B_Key);Frames(core,240);Check(byte("_module_id")==24 && !has("line39"),"B cancels output and returns to the prompt");
    if(byte("_osk_shown"))pad(Select_Key);
    command("clear");command("cat long.txt");pad(Start_Key);Frames(core,240);
    Check(byte("_render_box_rows")==6 && byte("_render_box_sel")==1,"Start cancels paging and opens the terminal menu on Edit");
    pad(B_Key);if(byte("_osk_shown"))pad(Select_Key);
    command("clear");command("ls /gbcsys/modules");Check(row(15)=="-- more --","ls pages every module entry without a twelve-entry cutoff");
    pad(B_Key);Frames(core,240);
    if(byte("_osk_shown"))pad(Select_Key);
    command("clear");command("ls /inspect");
    Check(has("visible.txt") && has("-dash/") && !has(".hidden") && !has(".git/"),"raw ls defaults hide dot files and directories");
    unsigned hidden=byte("_show_hidden");memory->Write(syms.at("_show_hidden"),1);
    command("clear");command("ls /inspect");Check(!has(".hidden") && !has(".git/"),"ls ignores browser hidden-file settings");
    memory->Write(syms.at("_show_hidden"),hidden);
    command("clear");command("ls -a /inspect");Check(has(".hidden") && has(".git/") && has("visible.txt"),"ls -a includes dot names without browser filtering");
    command("clear");command("ls -al /inspect");bool metadata=false;
    for(unsigned r=0;r<16;++r)metadata|=row(r)=="- 3" || row(r).find("- 3 ")==0;
    Check(metadata && has("visible.txt") && has(".hidden"),"ls -al emits metadata and full names");
    Check(memory->Read(syms.at("_dir"))==0 && memory->Read(syms.at("_dir")+1)==0,"raw directory closes before restoring terminal");
    command("clear");command("ls -z /inspect");Check(has("Syntax: command [word]") && !has("visible.txt"),"unsupported options do not list a directory");
    command("clear");command("ls -a /badnames");Check(has("Cannot read entry"),"raw iteration refuses names beyond the component limit instead of using aliases");
    Check(byte("tb_len")==length,"file commands preserve the document buffer");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,240);
    if(row(18)!=browser_header || row(0)!=browser_first || row(1)!=browser_second)fprintf(stderr,"Browser restored: header [%s]/[%s], rows [%s]/[%s], [%s]/[%s]\n",row(18).c_str(),browser_header.c_str(),row(0).c_str(),browser_first.c_str(),row(1).c_str(),browser_second.c_str());
    Check(row(18)==browser_header && row(0)==browser_first && row(1)==browser_second,"commands preserve browser folder and selection");
    Check(byte("tb_len")==length && Text(memory,syms.at("_file_name"))=="plain.txt","file commands preserve the existing document identity");
    fprintf(stderr,"%s terminal stat, streaming text/hex, head, paging, strict paths and cancellation passed\n",color?"CGB":"DMG");
}

static void TerminalComplete(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-terminal-complete-XXXXXX";Check(mkdtemp(folder),"completion SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    Write(root+"/space name.txt",{'o','k','\n'});mkdir((root+"/subfolder").c_str(),0700);
    Write(root+"/GBCSYS/MODULES/ROGUE.MOD",{'x'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"completion ROM");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* n){return memory->Read(syms.at(n));};
    auto row=[&](unsigned n){std::string t;for(unsigned i=0;i<40;++i){unsigned ch=memory->Read(syms.at("tile_buffer")+n*40+i);if(!ch)break;t+=char(ch);}while(!t.empty()&&t.back()==' ')t.pop_back();return t;};
    auto has=[&](const std::string& t){for(unsigned r=0;r<16;++r)if(row(r)==t)return true;return false;};
    auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto ctrl=[&](u8 code){core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(code);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,20);};
    auto pad=[&](Gameboy_Keys k){core.KeyPressed(k);Frames(core,4);core.KeyReleased(k);Frames(core,90);};
    auto type=[&](const std::string& text){const unsigned char scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};for(char ch:text)key(ch==' '?0x29:ch==';'?0x4C:scans[ch-'a']);};
    auto enter=[&](){key(0x5A);Frames(core,600);};
    Frames(core,600);key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
    
    type("pw");key(0x0D);Frames(core,240);Check(row(0)==">pwd","Tab completes a command without executing it");
    enter();Check(has("/"),"completed command executes");
    type("cat spa");key(0x0D);Frames(core,240);Check(has(">cat space\\ name.txt"),"Tab escapes a filename containing spaces");
    enter();Check(has("ok"),"escaped completion opens exact file");
    type("pwd;cat spa");key(0x0D);Frames(core,240);Check(has(">pwd;cat space\\ name.txt"),"Tab completes a sequence's last command");
    ctrl(0x21);Frames(core,60);
    type("cd sub");pad(Start_Key);pad(A_Key);pad(Up_Key);pad(A_Key);Frames(core,240);
    Check(has(">cd subfolder/"),"Edit Complete works with gamepad and appends directory slash");
    ctrl(0x21);Check(has(">cd subfolder/^C"),"Ctrl+C cancels pending input");
    if(byte("_osk_shown"))pad(Select_Key);
    type("modules");enter();Check(row(15)=="-- more --","registered modules use the output pager");
    ctrl(0x21);Frames(core,240);Check(byte("_module_id")==24 && !has("-- more --"),"Ctrl+C cancels the pager");
    type("clear");enter();type("modules");enter();Frames(core,240);
    {bool found=false,rogue=false; // (its page depends on the card's directory order: every page)
     for(int page=0;page<8&&!found;++page){found=has("26 TERMEDIT.MOD");rogue=rogue||has("ROGUE.MOD");if(!found){pad(A_Key);Frames(core,240);}}
     Check(found && !rogue,"module discovery includes installed registered completion helper");}
    fprintf(stderr,"%s terminal completion, gamepad menu, registered modules and Ctrl+C passed\n",color?"CGB":"DMG");
}

static void UI(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-browser-XXXXXX";Check(mkdtemp(folder),"temporary browser SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));
    InstallModules(root,data);Write(root+"/Document.txt",{'h','i','\n'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"browser UI OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);};
    auto key=[&](u8 code){Check(core.QueuePS2KeyboardScanCode(code),"key down");Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
    auto ctrl=[&](u8 code){core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);key(code);
        core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,20);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i) {
        unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);
        } while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    unsigned menus=0;
    // back in the list after a request: BROWSER.MOD loads again (about a second on DMG) before it reads keys
    auto settle=[&](){Frames(core,90);};
    auto menu=[&](){settle();pad(Start_Key);++menus;if(byte("_render_box_rows")!=7){fprintf(stderr,"menu() %u color%u: box rows %u top %u busy %u\n",menus,color,byte("_render_box_rows"),byte("_render_box_top"),byte("_module_busy"));for(unsigned r=0;r<20;++r)fprintf(stderr,"%2u|%s\n",r,row(r).c_str());}
        Check(byte("_render_box_rows")==7,"untitled five-item browser menu");
        Check(Text(memory,syms.at("tile_buffer")+20*40)==" FILE","first menu entry without title");};
    Frames(core,600);
    for(unsigned i=0;i<32;++i) memory->Write(syms.at("stack_top")+i,0xA5);
    pad(Down_Key); // select Document.txt
    Check(row(19).find(" \001Open \003Shell \004Menu")==0,"browser footer shows button shortcuts");
    pad(Select_Key);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);
    Check(row(0)==">" && row(1).empty(),"terminal launches with an empty sprite-cursor prompt");
    Check(byte("_osk_shown") && byte("_tb_rows")==11 && !(byte("_panel_state")&3),"pad entry opens OSK without a field row");
    Check(byte("_field_caret")==2 && memory->Read(syms.at("_field_caret")+1)>0,"sprite caret belongs to prompt");
    Check(row(19).find(" \003Keyboard \004Menu")==0,"terminal pad footer uses localized shortcuts");
    for(unsigned i=0;i<14;++i)Check(memory->GetVRAMBank0()[i]==0,"underline sprite has no vertical stroke");
    Check(memory->GetVRAMBank0()[14]==0xF0 && memory->GetVRAMBank0()[15]==0xF0,"underline sprite is below the glyph");
    Check(memory->Read(0xFE00)==25 && memory->Read(0xFE01)==8+memory->Read(syms.at("_field_caret")+1),"prompt caret aligns with character baseline and x");
    auto closeTerminal=[&](){pad(Start_Key);Check(byte("_render_box_rows")==6,"terminal has four menu categories");
        Check(Text(memory,syms.at("tile_buffer")+20*40)==" EDIT" && Text(memory,syms.at("tile_buffer")+20*40+20)==" SETTINGS" &&
              Text(memory,syms.at("tile_buffer")+20*40+40)==" HELP" && Text(memory,syms.at("tile_buffer")+20*40+60)==" CLOSE","terminal menu omits File");
        pad(Up_Key);pad(A_Key);Frames(core,180);};
    key(0x4D);key(0x1D); // unfinished pw
    Check(row(0)==">pw" && byte("_field_caret")==2,"input uses a sprite, with no underscore text");
    pad(Select_Key);Check(!byte("_osk_shown") && byte("_tb_rows")==16,"Select hides OSK");
    pad(B_Key);Check(row(0)==">pw","B leaves hidden-OSK input intact");
    core.KeyPressed(A_Key);Frames(core,4);pad(Left_Key);core.KeyReleased(A_Key);Frames(core,10);
    Check(memory->Read(syms.at("_render_sel")+2)==2 && memory->Read(syms.at("_render_sel")+3)==3,"pad A+Left selects one input range");
    Check(byte("cursor_white")==1,"sprite cursor contrasts with selected text");
    pad(Select_Key);
    for(unsigned r=12;r<17;++r)Check(memory->Read(syms.at("_render_sel")+2*r)==0 && memory->Read(syms.at("_render_sel")+2*r+1)==0,"OSK rows discard old input selection");
    pad(Select_Key);
    ctrl(0x1C);ctrl(0x21);ctrl(0x22);Check(row(0)==">","Ctrl+X cuts selected input");
    ctrl(0x2A);Check(row(0)==">pw","Ctrl+V pastes the shared text clipboard");
    ctrl(0x23);Check(byte("_carets")==0 && row(0)==">pw","Ctrl+D cannot create multiple carets");
    { // past the old 40 characters: 50 copied, pasted twice (100), then back to pw
        for(unsigned i=0;i<48;++i)key(0x1D);
        std::string fifty="pw"+std::string(48,'w');
        auto input=[&]{std::string all;for(unsigned r=0;r<5;++r)all+=row(r);while(!all.empty() && all.back()==' ')all.pop_back();return all;};
        Check(input()==">"+fifty,"a 50-character line");
        ctrl(0x1C);ctrl(0x21);ctrl(0x2A);ctrl(0x2A);Check(input()==">"+fifty+fifty,"Ctrl+C and Ctrl+V past 40 characters");
        ctrl(0x1C);key(0x4D);key(0x1D);Check(row(0)==">pw" && row(1).find_first_not_of(' ')==std::string::npos,"typing replaces the selected long line");
    }
    // Edit menu uses the same selection/clipboard operations.
    pad(Start_Key);pad(A_Key);pad(Up_Key);pad(Up_Key);pad(A_Key); // EDIT > SELECT ALL (before COMPLETE)
    pad(Start_Key);pad(A_Key);pad(Down_Key);pad(A_Key); // COPY
    pad(Start_Key);pad(A_Key);pad(A_Key);Check(row(0)==">","EDIT > CUT");
    pad(Start_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Check(row(0)==">pw","EDIT > PASTE");
    // Help is terminal-specific and keeps the pending input.
    pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(row(18)==" HELP" && row(0).find("help pwd")!=std::string::npos && !byte("_field_caret"),"terminal Help opens with the sprite hidden");
    pad(B_Key);Check(row(0)==">pw" && byte("_field_caret")==2,"Help returns to pending input");
    pad(Start_Key);pad(Down_Key);pad(A_Key);Frames(core,180);
    Check(Text(memory,syms.at("tile_buffer")+20*40)==" FULL SCREEN","terminal opens shared Settings");
    Check(!byte("_osk_shown"),"Settings handoff dismisses the keyboard cleanly");
    pad(B_Key);Frames(core,180);Check(byte("_render_box_rows")==6 && byte("_render_box_sel")==2,"Settings B returns to terminal menu on Settings");
    pad(B_Key);Check(row(0)==">pw","Settings handoff preserves input");
    // Toggle full screen with the keyboard shown, then restore it.
    pad(Start_Key);pad(Down_Key);pad(A_Key);Frames(core,180);pad(A_Key);Frames(core,180);
    Check(!byte("_bars") && byte("_tb_rows")==13 && byte("_field_caret")==1,"terminal full screen uses the top row and reserves only OSK rows");
    Check(row(0)==">pw" && memory->Read(0xFE00)==17,"fullscreen prompt and sprite start at screen row zero");
    pad(Select_Key);Check(byte("_tb_rows")==18 && row(0)==">pw","fullscreen hides OSK without losing prompt");
    pad(Start_Key);pad(Down_Key);pad(A_Key);Frames(core,180);pad(A_Key);Frames(core,180);
    Check(byte("_bars") && byte("_tb_rows")==11,"terminal returns from fullscreen with OSK");
    pad(Select_Key); // Settings return used the pad and opened the OSK; hide it again.
    closeTerminal();settle();
    Check(row(19).find(" \001Open \003Shell \004Menu")==0,"Menu > Close returns to browser");
    for(unsigned i=0;i<16;++i)Check(memory->GetVRAMBank0()[i]==0x80,"closing terminal restores the editor cursor tile");
    key(0x0D);for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20); // TERMINAL, history, TERMINAL's prompt
     // keyboard Tab opens terminal
    Check(row(0)==">pw" && !byte("_osk_shown") && byte("_tb_rows")==16,"keyboard entry preserves input and leaves OSK hidden");
    key(0x23);key(0x5A); // pwd, Enter: TERMTOOL (history), TERMCMD, then the prompt again
    for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(2)==">");++wait)Frames(core,1);Frames(core,20);
    Check(row(0)==">pwd" && row(1)=="/" && row(2)==">","sprite prompt follows command output");
    auto command=[&](const std::string& text){
        const unsigned char scans[]={0x1C,0x32,0x21,0x23,0x24,0x2B,0x34,0x33,0x43,0x3B,0x42,0x4B,0x3A,
            0x31,0x44,0x4D,0x15,0x2D,0x1B,0x2C,0x3C,0x2A,0x1D,0x22,0x35,0x1A};
        for(char ch:text)key(ch==' '?0x29:ch=='/'?0x4A:ch=='.'?0x49:scans[ch-'a']);
        key(0x5A); // Enter: the prompt yields to TERMTOOL/TERMCMD, then returns
        for(unsigned wait=0;wait<600 && byte("_module_id")==24;++wait)Frames(core,1);
        auto prompt=[&](){for(unsigned r=0;r<18;++r)if(row(r)==">")return true;return false;}; // the cleared input, redrawn
        for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && prompt());++wait)Frames(core,1);
        Frames(core,20);
    };
    command("cd gbcsys");Check(row(18)==" /gbcsys","terminal has its own cwd");
    command("cd /..");Check(row(18)==" /gbcsys","failed root traversal retains cwd");
    command("ls");Frames(core,240);
    if(row(15)=="-- more --"){pad(B_Key);Frames(core,240);if(byte("_osk_shown"))pad(Select_Key);}
    for(unsigned i=0;i<9;++i)command("pwd");
    key(0x4D);key(0x1D); // pending pw below a full screen of output
    std::string latest=row(0);
    core.KeyPressed(B_Key);pad(Up_Key);core.KeyReleased(B_Key);Frames(core,10);
    Check(row(0)!=latest && row(15)==">pw","B+Up scrolls previous results without editing input");
    core.KeyPressed(B_Key);pad(Down_Key);core.KeyReleased(B_Key);Frames(core,10);
    Check(row(0)==latest && row(15)==">pw","B+Down returns to recent results");
    ctrl(0x1C);
    Check(memory->Read(syms.at("_render_sel")+33)>0,"selection reaches the bottom row with OSK hidden");
    pad(Select_Key);
    for(unsigned r=12;r<17;++r)Check(memory->Read(syms.at("_render_sel")+2*r)==0 && memory->Read(syms.at("_render_sel")+2*r+1)==0,"reopened keyboard clears selection from rows it covers");
    pad(Start_Key);pad(Down_Key);pad(A_Key);Frames(core,180);
    Check(!byte("_osk_shown") && row(11).find("1 2 3 4")==std::string::npos,"Settings repaints released keyboard rows");
    pad(B_Key);Frames(core,180);pad(B_Key);pad(Select_Key);ctrl(0x22);
    command("clear");Check(row(0)==">" && row(1).empty(),"clear leaves only the sprite prompt");
    command("pwd");Check(row(1)=="/gbcsys","pwd uses terminal cwd");
    closeTerminal();settle();
    Check(row(18)==" /" && row(1)==" Document.txt","browser folder and entries survive terminal navigation");
    pad(Select_Key);Frames(core,180);
    Check(row(18)==" /gbcsys" && row(1)=="/gbcsys","cwd and output survive switching");

    closeTerminal();settle();
    auto info=[&](){menu();pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,180);};
    info();
    Check(row(18).find("Document.txt")!=std::string::npos,"File > Info opens selected file details");
    Check(row(19).find(" \001Open \002Exit \004Menu")==0,"info footer: A, B and Start");
    pad(B_Key);settle();Check(row(0)!=" Type: Plain Text" && row(19).find(" \001Open \003Shell \004Menu")==0,"B leaves the info page");
    info();
    pad(Start_Key);Check(byte("_render_box_rows")==7 && Text(memory,syms.at("tile_buffer")+20*40)==" FILE",
        "the info page's Start: the standard menu");
    pad(Up_Key);Check(Text(memory,syms.at("tile_buffer")+20*40+80)==" CLOSE" && byte("_render_box_sel")==5,"the viewer menu's CLOSE");
    pad(A_Key);Frames(core,60);
    menu();pad(A_Key);Check(byte("_render_box_rows")==7,"file submenu");
    Check(Text(memory,syms.at("tile_buffer")+20*40)==" OPEN" && Text(memory,syms.at("tile_buffer")+20*40+20)==" OPEN AS" &&
          Text(memory,syms.at("tile_buffer")+20*40+80)==" DELETE","file menu: OPEN, OPEN AS, INFO, RENAME, DELETE");
    pad(Down_Key);pad(A_Key);Check(byte("_render_box_rows")==6 && Text(memory,syms.at("tile_buffer")+20*40+40)==" TILES" && Text(memory,syms.at("tile_buffer")+20*40+60)==" SHEET","OPEN AS: TEXT, HEX, TILES, SHEET");
    pad(B_Key);Check(byte("_render_box_rows")==7 && byte("_render_box_sel")==2,"B goes back to FILE on OPEN AS");
    pad(Up_Key);
    pad(B_Key);Check(byte("_render_box_rows")==7,"B returns to main menu");
    pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(byte("_render_box_top")==255 && byte("_bars")==1 && byte("_tb_rows")==16,"file info is a full page with bars");
    Check(row(18).find("Document.txt")!=std::string::npos,"info header displays filename");
    Check(row(0)==" Type: Plain Text" && row(1)==" Size: 3B","info type and byte size");
    Check(row(7)==" Words: 1" && row(8)==" Lines: 1","info counts text without trailing empty line");
    Check(row(3).find(" Created: ")==0 && row(4).find(" Accessed: ")==0 && row(5).find(" Modified: ")==0,"info displays all FAT timestamps");
    Check(row(19).find("\001Open \002Exit \004Menu")!=std::string::npos && memory->Read(syms.at("tile_buffer")+19*40+32)==0x81,"info footer includes open and menu hints and clock");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,60);
    Check(byte("_render_text")==0 && byte("_render_box_top")==255 && row(0)!=" Type: Plain Text","the info page's menu: CLOSE leaves it");
    menu();pad(A_Key);for(unsigned i=0;i<3;++i)pad(Down_Key);pad(A_Key); // rename prompt
    Check(byte("_osk_shown")==1,"rename automatically opens on-screen keyboard");
    // (the list above the keyboard: BROWSER.MOD again, then NAME.MOD)
    for(unsigned n=0;n<900 && row(1).find("Document.txt_")==std::string::npos;++n) Frames(core,1);
    Frames(core,10);
    if(row(1).find("Document.txt_")==std::string::npos){for(unsigned r=0;r<20;++r)fprintf(stderr,"%2u|%s\n",r,row(r).c_str());fprintf(stderr,"name_row %u busy %u tb_rows %u\n",byte("_name_row"),byte("_module_busy"),byte("_tb_rows"));}
    Check(row(1).find("Document.txt_")!=std::string::npos,"rename edits selected row in place");
    Check(row(18).find("Rename")==std::string::npos,"rename leaves path header intact");
    key(0x1C);ctrl(0x1A);Check(row(1).find("Document.txt_")!=std::string::npos,"keyboard undo restores filename");
    ctrl(0x35);Check(row(1).find("Document.txta_")!=std::string::npos,"keyboard redo restores filename edit");
    // The OSK undo and redo keys must edit this field, not the document.
    memory->Write(syms.at("_osk_y"),4);memory->Write(syms.at("_osk_x"),7);
    pad(A_Key);Check(row(1).find("Document.txt_")!=std::string::npos,"OSK undo edits filename");
    memory->Write(syms.at("_osk_x"),8);pad(A_Key);
    Check(row(1).find("Document.txta_")!=std::string::npos,"OSK redo edits filename");
    ctrl(0x1A);
    for(unsigned i=0;i<12;++i) key(0x66); // erase Document.txt
    key(0x1C);key(0x5A); // a, enter
    struct stat st;Check(stat((root+"/a").c_str(),&st)==0,"browser rename action");
    menu();pad(Down_Key);pad(A_Key);pad(Down_Key);pad(A_Key); // Edit > Copy
    settle();pad(Up_Key);pad(A_Key); // enter GBCSYS
    menu();pad(Down_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // Paste
    Check(Read(root+"/GBCSYS/a")==std::vector<u8>({'h','i','\n'}),"browser clipboard pastes in another directory");
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(byte("_render_box_rows")==10,"browser has eight settings");
    Check(Text(memory,syms.at("tile_buffer")+20*40+100)==" FONT","font is a browser setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40)==" FULL SCREEN","full screen is a browser setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+20)==" THEME","theme is a browser setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+40)==" LANGUAGE","language is a browser setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+60)==" CLOCK","clock is a browser setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+80)==" DRIVERS","drivers is a browser setting");
    pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,120); // clock settings
    Check(row(19).find("\025 Edit \001Set \002Back")!=std::string::npos,"clock footer uses direction and action icons");
    auto field=[&](unsigned line){return Text(memory,syms.at("tile_buffer")+20*40+line*20);};
    Check(field(0).find(" Year 20")==0 && field(5).find(" Second ")==0 && byte("_render_box_rows")==8,"clock module lists six fields in a box");
    Check(byte("_render_box_sel")==1,"clock starts on the year");
    std::string month=field(1);pad(Down_Key);Check(byte("_render_box_sel")==2,"down selects the month");
    pad(Right_Key);Check(field(1)!=month && field(1).find(" Month ")==0,"right adjusts the selected field");
    pad(B_Key);settle();Check(byte("_render_box_top")==255,"B exits clock settings as advertised");
    // SETTINGS > LANGUAGE: Spanish from /GBCSYS/LANG/ES.DAT, then English again
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(Text(memory,syms.at("tile_buffer")+20*40)=="\x1D ENGLISH" && Text(memory,syms.at("tile_buffer")+20*40+20)=="  ESPA\xD1OL","LANGUAGE lists each language in its own, the current one marked");
    pad(Down_Key);pad(A_Key);Frames(core,120);
    Check(byte("_language")==1 && row(19).find("Abrir")!=std::string::npos,"Spanish browser footer");
    pad(Start_Key);Check(Text(memory,syms.at("tile_buffer")+20*40)==" ARCHIVO" && Text(memory,syms.at("tile_buffer")+20*40+80)==" REINICIAR","Spanish browser menu");
    pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(Text(memory,syms.at("tile_buffer")+20*40+40)==" IDIOMA","Spanish settings");
    pad(Down_Key);pad(Down_Key);pad(A_Key);Check(byte("_render_box_sel")==2,"LANGUAGE starts on the current one");
    pad(Up_Key);pad(A_Key);Frames(core,120);
    Check(byte("_language")==0 && row(19).find("Open")!=std::string::npos,"back to English");
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(Text(memory,syms.at("tile_buffer")+20*40+80)==" DRIVERS","SETTINGS names the keyboard, mouse and gamepad drivers DRIVERS");
    pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // DRIVERS
    Check(byte("_render_box_rows")==7 && Text(memory,syms.at("tile_buffer")+20*40+40)=="  iGKBv1" &&
          Text(memory,syms.at("tile_buffer")+20*40+60)=="  iGKBv2" && Text(memory,syms.at("tile_buffer")+20*40+80)=="  TEST","DRIVERS: iGKBv1, iGKBv2 and TEST");
    pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,180);Check(row(0)=="KEYBOARD TEST","DRIVERS launches test");pad(B_Key);
    Check(byte("_render_text")==0 && byte("_tb_rows")==16 && byte("_bars")==1,"settings restore browser layout");
    menu();pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // HELP.MOD: wait for its page
    for(unsigned waited=0;row(18).find("FILE BROWSER")==std::string::npos && waited<300;++waited)Frames(core,1);
    Frames(core,150);
    Check(row(18).find("FILE BROWSER")!=std::string::npos,"help directly opens browser help with header");
    HelpScroll(core,syms,color);
    pad(A_Key);Check(byte("_tb_rows")==16,"A does not dismiss help");pad(B_Key);
    Check(byte("_render_text")==0 && byte("_tb_rows")==16,"help returns to browser");
    settle();pad(B_Key); // root
    Check(row(18)==" /","B goes up to root");
    pad(B_Key);key(0x66);pad(Left_Key);
    Check(byte("_render_text")==0 && row(18)==" /","B, Backspace and Left stay in browser at root");
    key(0x76); // Escape: the same as Start, the browser's menu
    Check(byte("_render_box_top")!=255 && Text(memory,syms.at("tile_buffer")+20*40)==" FILE","Escape opens the browser menu like Start");
    key(0x76);settle();Check(byte("_render_box_top")==255 && byte("_render_text")==0,"and closes it, staying in the browser");
    for(unsigned i=0;i<4;++i)pad(Up_Key);
    pad(Down_Key);pad(A_Key); // a: the editor
    for(unsigned waited=0;!byte("_render_text") && waited<300;++waited)Frames(core,1);
    Check(byte("_render_text")==1,"opening a file goes to the editor");
    const unsigned len0=memory->Read(syms.at("tb_len"));
    ctrl(0x2A);Check(memory->Read(syms.at("tb_len"))==len0+2,"terminal clipboard pastes into the editor");
    ctrl(0x1A);Check(memory->Read(syms.at("tb_len"))==len0,"editor undo restores document after clipboard test");
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);
    Check(byte("_render_box_rows")==11,"editor has nine settings");
    Check(Text(memory,syms.at("tile_buffer")+20*40)==" LINE WRAP","line wrap is an editor setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+20)==" FULL SCREEN","full screen is an editor setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+40)==" THEME","theme is an editor setting");
    Check(Text(memory,syms.at("tile_buffer")+20*40+60)==" LANGUAGE","language is an editor setting");
    // SETTINGS > FONT > 8X8 TILES: the document in the mono font, a character an 8 pixel cell
    for(unsigned i=0;i<6;++i)pad(Down_Key);
    Check(Text(memory,syms.at("tile_buffer")+20*40+120)==" FONT","font is an editor setting");
    pad(A_Key);Check(Text(memory,syms.at("tile_buffer")+20*40)=="\x1D STANDARD" && Text(memory,syms.at("tile_buffer")+20*40+20)=="  8X8 TILES","FONT: STANDARD (marked), 8X8 TILES");
    pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(byte("_font_tiles")==1 && byte("_font")==0 && memory->Read(syms.at("_font_widths")+'a')==8,"8X8 TILES: the mono font, 8 pixels a character");
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);for(unsigned i=0;i<6;++i)pad(Down_Key);pad(A_Key);
    Check(byte("_render_box_sel")==2,"FONT starts on the current one");
    pad(Up_Key);pad(A_Key);Frames(core,60);
    Check(byte("_font_tiles")==0 && byte("_font")!=0,"STANDARD: the document's font again");
    menu();pad(Down_Key);pad(Down_Key);pad(A_Key);
    pad(B_Key);pad(Down_Key);pad(A_Key); // HELP.MOD: wait for its page
    for(unsigned waited=0;row(18).find("TEXT EDITOR")==std::string::npos && waited<300;++waited)Frames(core,1);
    Frames(core,150);
    Check(row(18).find("TEXT EDITOR")!=std::string::npos,"editor help opens directly with editor header");
    HelpScroll(core,syms,color);
    pad(B_Key);Check(byte("_render_text")==1,"B returns from help to editor");
    key(0x1C);pad(Select_Key);
    memory->Write(syms.at("_osk_y"),4);memory->Write(syms.at("_osk_x"),7);pad(A_Key);
    Check(memory->Read(syms.at("tb_len"))==len0,"editor OSK undo still edits the document");
    memory->Write(syms.at("_osk_x"),8);pad(A_Key);
    Check(memory->Read(syms.at("tb_len"))==len0+1,"editor OSK redo still edits the document");
    pad(Select_Key);ctrl(0x1A);
    ctrl(0x44);Check(byte("_render_text")==0,"reopen browser");
    for(unsigned i=0;i<32;++i) Check(memory->Read(syms.at("stack_top")+i)==0xA5,"menu and transfers stay within stack");
    menu();for(unsigned i=0;i<4;++i) pad(Down_Key);
    core.KeyPressed(A_Key);
    bool reset=false;
    for(unsigned i=0;i<1000000 && !reset;++i) {
        reset=static_cast<EverdriveOSMemoryRule*>(memory->GetCurrentRule())->PeekSwitch()==2;
        if(reset) break;
        unsigned ticks=0;core.RunCycle(frame.data(),ticks);
        if(i%3000==2999) { s16 audio[AUDIO_BUFFER_SIZE];int n=0;core.EndFrame(audio,&n); }
    }
    Check(reset,"Restart requests full cartridge reset rather than a warm jump");
    core.KeyReleased(A_Key);
    Check(memory->Read(0xBD06)==0x10,"restart selects cartridge reset configuration");
    Check(!*core.GetProcessor()->GetState()->IME,"restart disables interrupts while waiting for reset");
    // Gearboy consumes OS reset requests only after a game has been launched.
    // Verify the hardware request here, then clear it for the font API checks.
    static_cast<EverdriveOSMemoryRule*>(memory->GetCurrentRule())->TakeSwitch();
    auto asset=Read(data);
    for(unsigned base : {0u,0x800u}) for(unsigned glyph : {0u,95u,97u,233u,255u}) {
        memory->Write(0xBD03,1);memory->Write(0xBD02,0x79);
        core.GetProcessor()->GetState()->BC->SetValue(base+glyph*8);
        Call(core,syms.at("RenderFixedGlyph"));
        for(unsigned row=0;row<8;++row)
            Check(memory->Read(syms.at("render_glyph")+row)==asset[(base?73:65)*512+glyph*8+row],"fixed/monospaced glyph matches EDITOR.DAT");
        Check(memory->Read(0xBD02)==0x79 && memory->Read(0xBD03)==1,"glyph fetch restores text window");
    }
    Call(core,syms.at("_SetFont"),0,2);
    for(unsigned i=0;i<256;++i) Check(memory->Read(syms.at("_font_widths")+i)==4,"fixed font widths");
    Call(core,syms.at("_SetFont"),0,0);
    for(unsigned i=0;i<256;++i) Check(memory->Read(syms.at("_font_widths")+i)==8,"monospaced font widths");
    for(unsigned level=1;level<=4;++level) for(unsigned glyph : {32u,65u,233u})
        Check(Call(core,syms.at("_HeadingCharWidth"),glyph,level)==9-level,"constant heading widths preserve glyph layout");
    printf("%s browser menus, info, rename, copy/paste, settings, help, restart and fonts passed\n",color?"CGB":"DMG");
}

static void GameProperties(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-info-XXXXXX";Check(mkdtemp(folder),"properties SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));
    InstallModules(root,data);
    std::vector<u8> game(1536);std::string title="CRYSTAL";
    for(unsigned i=0;i<title.size();++i)game[0x134+i]=title[i];
    game[0x143]=0xC0;game[0x146]=3;game[0x147]=0x10;game[0x148]=6;game[0x149]=3;
    game[0x14A]=1;game[0x14C]=2;
    for(unsigned i=0x134;i<=0x14C;++i)game[0x14D]-=game[i]+1;
    Write(root+"/Crystal.gbc",game);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"properties OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto info=[&](){pad(Start_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,180);};
    auto close=[&](){pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,60);}; // the viewer menu's CLOSE
    Frames(core,600);info();
    Check(row(0)==" Type: Folder" && row(1)==" Size: --","folder properties avoid misleading total size");
    close();pad(A_Key); // enter GBCSYS, select its parent row
    pad(Select_Key);for(unsigned wait=0;wait<2400 && !(memory->Read(syms.at("_module_id"))==24 && memory->Read(syms.at("_module_busy")) && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);
    Check(row(18).find("GBCSYS")!=std::string::npos && row(0).find(">")!=std::string::npos,"Select opens terminal on parent navigation row");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,180);
    pad(B_Key);pad(Down_Key);info();
    Check(row(18)==" Crystal.gbc" && row(0)==" Type: Game Boy ROM" && row(1)==" Size: 1.5KB","game properties filename, type and scaled size");
    Check(row(7)==" Title: CRYSTAL" && row(8)==" Platform: Color only" && row(9)==" Super GB: Yes","cartridge title and platform fields");
    Check(row(10)==" Mapper: MBC3" && row(11)==" ROM: 2MB" && row(12)==" RAM: 32KB","mapper and declared cartridge sizes");
    Check(row(13)==" Region: Overseas" && row(14)==" Revision: 2" && row(15)==" Header checksum: OK","cartridge region, version and checksum");
    Check(memory->Read(syms.at("_render_row_lines"))==18 && memory->Read(syms.at("_render_row_lines")+17)==19,"game info keeps header and footer");
    // Esc is Start: the menu, then its CLOSE
    core.QueuePS2KeyboardScanCode(0x76);Frames(core,4);
    core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x76);Frames(core,70);
    pad(Up_Key);pad(A_Key);Frames(core,60);
    Check(row(18).find("Crystal.gbc")==std::string::npos,"Esc's menu closes to the file browser");
    // The module formats whatever header the host read: rewrite the ROM in place.
    auto reopen=[&](){info();}; // (from the browser: CLOSE after each)
    for(unsigned flag : {0u,0x80u}) {
        game[0x143]=flag;game[0x14D]=0;for(unsigned i=0x134;i<=0x14C;++i)game[0x14D]-=game[i]+1;
        Write(root+"/Crystal.gbc",game);reopen();
        Check(row(8)==(flag?" Platform: GB / Color":" Platform: Game Boy"),"DMG and dual-platform cartridge flags");
        close();
    }
    game[0x147]=5;game[0x149]=0;game[0x14D]^=1;Write(root+"/Crystal.gbc",game);reopen();
    Check(row(10)==" Mapper: MBC2" && row(12)==" RAM: 512 x 4 bits" && row(15)==" Header checksum: Bad","MBC2 RAM and invalid header checksum");
    close();
    printf("%s full-screen folder and cartridge properties passed\n",color?"CGB":"DMG");
}

static void RenameEdges(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-rename-XXXXXX";Check(mkdtemp(folder),"rename edge SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);mkdir((root+"/Folder").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));
    InstallModules(root,data);
    for(unsigned i=0;i<19;++i) { char file[32];snprintf(file,sizeof(file),"/Z%02u.txt",i);Write(root+file,{'x'}); }
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"rename edge OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);};
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,70);};
    // (the list again above the keyboard: BROWSER.MOD runs again before AskName; then its reloads, about a second)
    auto rename=[&](){Frames(core,90);pad(Start_Key);pad(A_Key);for(unsigned i=0;i<3;++i)pad(Down_Key);pad(A_Key);
        // (until NAME.MOD draws the name with its caret, on name_row)
        for(unsigned n=0;n<900 && Text(memory,syms.at("tile_buffer")+memory->Read(syms.at("_name_row"))*40).substr(0,40).find('_')==std::string::npos;++n) Frames(core,1);
        Frames(core,10);};
    Frames(core,600);extended(0x69);rename(); // final entry, initially at screen bottom
    Check(memory->Read(syms.at("_name_row"))==10,"bottom entry moves above keyboard");
    Check(Text(memory,syms.at("tile_buffer")+10*40).find("Z18.txt_")!=std::string::npos,"bottom rename stays visible");
    pad(Start_Key); // cancel
    Frames(core,90);extended(0x6C);
    if(Text(memory,syms.at("tile_buffer")).substr(0,40).find("Folder/")==std::string::npos) pad(Down_Key);
    rename(); // Folder
    unsigned field=memory->Read(syms.at("_name_row"));
    Check(Text(memory,syms.at("tile_buffer")+field*40).find("Folder_")!=std::string::npos,"folder name edited in place");
    for(unsigned i=0;i<6;++i)pad(B_Key);
    pad(A_Key); // default keyboard selection types 1
    for(unsigned i=0;i<4;++i)pad(Down_Key);pad(Left_Key);pad(A_Key); // return key
    Frames(core,150); // (the list again: BROWSER.MOD)
    Check(Text(memory,syms.at("tile_buffer")).find("1/")!=std::string::npos,"folder rename accepts joypad keyboard input");
    Check(memory->Read(syms.at("tb_len"))==0,"rename history preserves document text");
    printf("%s bottom-row and folder rename with joypad keyboard passed\n",color?"CGB":"DMG");
}
// The OSK's shift key in the editor and in the rename prompt, which only draws
// when a key is typed: the screen (each block's drawn row, by its hash) must follow every layer change.
static void OSKShift(const char* image,const char* symbols,const char* data,bool color) {
    for(bool rename : {false,true}) {
        char folder[]="/tmp/fatpak-shift-XXXXXX";Check(mkdtemp(folder),"shift SD");
        std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
        Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);Write(root+"/Document.txt",{'h','i','\n'});
        GearboyCore core;core.Init();core.SetEverdriveFolder(folder);
        Check(core.LoadROM(image,!color),"shift OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto byte=[&](const char* name){return memory->Read(syms.at(name));};
        auto tap=[&](Gameboy_Keys key,unsigned wait){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,wait);};
        auto pad=[&](Gameboy_Keys key){tap(key,70);};
        auto drawn=[&](unsigned block){ // the row a block shows, if its hash says it was drawn (render.asm)
            unsigned line=255;
            for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_row_blocks")+r)==block)line=memory->Read(syms.at("_render_row_lines")+r);
            Check(line!=255,"the keyboard row is on screen");
            unsigned at=syms.at("tile_buffer")+line*40,d=0,e=0;
            for(unsigned i=0;i<40;++i){unsigned c=memory->Read(at+i);unsigned carry=(e>>7)&1;e=(e<<1)&255;d=((d<<1)|carry)&511;
                if(d&256){d&=255;e|=1;}e^=c;d=(d+c)&255;}
            Check(memory->Read(syms.at("block_hashes")+block*2)==e && memory->Read(syms.at("block_hashes")+block*2+1)==d,"the block shows its row");
            return Text(memory,at);};
        auto shown=[&](unsigned osk_row){ // what the screen shows for a keyboard row
            return drawn(memory->Read(syms.at("_osk_blocks")+osk_row)).substr(0,19);};
        auto at=[&](unsigned x,unsigned y){memory->Write(syms.at("_osk_x"),x);memory->Write(syms.at("_osk_y"),y);};
        Frames(core,600);pad(Down_Key); // Document.txt
        if(rename){pad(Start_Key);pad(A_Key);for(unsigned i=0;i<3;++i)pad(Down_Key);pad(A_Key);
            for(unsigned n=0;n<900 && Text(memory,syms.at("tile_buffer")+byte("_name_row")*40).substr(0,40).find('_')==std::string::npos;++n) Frames(core,1);} else {pad(A_Key);pad(Select_Key);}
        Check(byte("_osk_shown")==1,"keyboard open");
        auto typed=[&](){return rename?Text(memory,syms.at("tile_buffer")+byte("_name_row")*40):Text(memory,syms.at("tile_buffer"));};
        Check(shown(1)=="q w e r t y u i o p","lower case keys");
        at(0,4);pad(A_Key);
        Check(byte("_osk_layer")==1 && shown(1)=="Q W E R T Y U I O P","one shift tap shows capitals on screen");
        at(0,1);pad(A_Key);
        Check(typed().find("Q")!=std::string::npos,"shift types a capital");
        Check(byte("_osk_layer")==0 && shown(1)=="q w e r t y u i o p","shift is one shot, screen follows");
        at(0,4);tap(A_Key,8);tap(A_Key,70); // double tap
        Check(byte("_osk_layer")==3 && shown(1)=="Q W E R T Y U I O P","double tap locks capitals");
        Check((u8)drawn(memory->Read(syms.at("_osk_blocks")+4))[0]==15,"caps lock shows its glyph on the shift key");
        at(1,1);pad(A_Key);at(2,1);pad(A_Key);
        Check(typed().find("QWE")!=std::string::npos && byte("_osk_layer")==3,"caps lock stays on while typing");
        at(0,4);pad(A_Key);
        Check(byte("_osk_layer")==0 && shown(1)=="q w e r t y u i o p","a tap releases caps lock");
        pad(A_Key);Frames(core,40);pad(A_Key);
        Check(byte("_osk_layer")==0,"a slow second tap only turns shift off");
    }
    printf("%s OSK shift, one-shot and caps lock in editor and rename passed\n",color?"CGB":"DMG");
}

// SETTINGS > THEME: dark mode applies at once, survives a power cycle through the swap
// file, and an old SET2 settings record (no theme byte) still loads, as light.
// SETTINGS > THEME: the theme editor (THEME.MOD). Its entries are drawn in their looks; < > on the
// theme's row loads /GBCSYS/THEMES' others (Dark.json: the dark palettes); a look's box changes its
// palette at once; a palette's box its colours (the hardware's at once); FILE > SAVE AS writes
// <name>.json, which reads back the same; the theme in use comes back after a power cycle (the swap
// file), and SET2 settings still load.
static void Theme(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-theme-XXXXXX";Check(mkdtemp(folder),"theme SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    const u16 light_paper=27<<10|29<<5|29, dark_paper=4<<10|3<<5|3; // data/themes
    auto boot=[&](GearboyCore& core){core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
        Check(core.LoadROM(image,!color),"theme OS");Frames(core,600);};
    auto bg=[&](GearboyCore& core,unsigned p,unsigned c){return (*core.GetVideo()->GetCGBBackgroundPalettes())[p][c][0];};
    auto dark=[&](GearboyCore& core){auto m=core.GetMemory();
        return color ? bg(core,0,0)==dark_paper && (*core.GetVideo()->GetCGBSpritePalettes())[0][3][0]!=0
                     : m->Read(0xFF47)==0x1B && m->Read(0xFF48)==0x1B;};
    auto light=[&](GearboyCore& core){auto m=core.GetMemory();
        return color ? bg(core,0,0)==light_paper : m->Read(0xFF47)==0xE4 && m->Read(0xFF48)==0xE4;};
    const unsigned keyword_look=8+1*16; // LOOK_ACCENT, palette 1
    {
        GearboyCore core;boot(core);auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto byte=[&](const char* name){return memory->Read(syms.at(name));};
        auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);};
        auto key=[&](u8 code){Check(core.QueuePS2KeyboardScanCode(code),"key down");Frames(core,4);
            core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,50);};
        auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
            while(!s.empty() && s.back()==' ')s.pop_back();return s;};
        auto line=[&](unsigned n){return Text(memory,syms.at("tile_buffer")+20*40+n*20);};
        auto style=[&](unsigned r,unsigned c){return memory->Read(syms.at("tile_attrs")+r*40+c)>>4;};
        auto look=[&](unsigned s){return memory->Read(syms.at("_style_looks")+s);};
        Check(light(core) && look(9)==keyword_look,"the built-in light theme at first");
        pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);
        Check(line(0)==" FULL SCREEN" && byte("_render_box_rows")==10,"full screen is the browser's first setting");
        pad(Down_Key);pad(A_Key);
        for(unsigned w=0;row(0)!=" Theme: < Light >" && w<300;++w)Frames(core,1);Frames(core,30);
        Check(row(0)==" Theme: < Light >" && row(18).find("Theme: Light")!=std::string::npos,"THEME opens the editor on the theme in use");
        Check(row(1)==" Header and footer" && row(11)==" keywords" && row(13)==" \"strings\"","the entries, one a row");
        Check(style(11,1)==9 && style(13,2)==11 && style(10,1)==8 && style(1,1)==15,"each entry is drawn in its look (style)");
        pad(Right_Key);Frames(core,60);
        Check(row(0)==" Theme: < Dark >" && row(18).find("Theme: Dark")!=std::string::npos && dark(core),"> loads Dark.json at once");
        if(color)Check(bg(core,1,1)==(31<<10|19<<5|13),"Dark.json's palette 1");
        pad(Down_Key);pad(A_Key);Check(line(0)==" PALETTE 0" && byte("_render_box_rows")==5,"the header and footer's box: PALETTE, INK, BOLD");
        pad(Right_Key);pad(Right_Key);pad(B_Key);Frames(core,30);
        Check(look(15)==2*16,"PALETTE 2 for the header and footer");
        if(color){const u8* attrs=memory->GetVRAMBank1()+0x1C00;unsigned n=0; // the window's map: the header's row
            for(unsigned i=0;i<20;++i)n+=(attrs[i]&7)==2;
            Check(n==20,"every header tile in its palette (paper and highlight, not only the text)");}
        for(unsigned i=0;i<10;++i)pad(Down_Key);
        pad(A_Key);Check(line(0)==" PALETTE 1" && line(1)==" INK: COLOR 1" && byte("_render_box_rows")==7,"a look's box: PALETTE, INK, BOLD, ITALIC, FONT");
        pad(Right_Key);
        Check(look(9)==8+2*16 && line(0)==" PALETTE 2" && row(18).find("Theme: Dark*")!=std::string::npos,"PALETTE changes the keywords' look at once, the theme edited");
        pad(Down_Key);pad(Down_Key);pad(A_Key);
        Check(look(9)==(8+2*16|1) && line(2)==" BOLD: On ","BOLD");
        pad(B_Key);Frames(core,30);Check(byte("_render_box_top")==255 && row(11)==" keywords","B closes the box");
        for(unsigned i=0;i<8;++i)pad(Down_Key); // Palette 2
        Check(row(13)==" Palette 2","palettes after the looks, the list scrolled");
        pad(A_Key);Check(line(0)==" 0 >R03  G03  B04" && line(1)==" 1  R31  G13  B12","a palette's box: its colours' red, green, blue");
        pad(Down_Key);pad(Left_Key);pad(A_Key);pad(Right_Key);
        Check(line(1)==" 1  R30 >G14  B12","left and right change the channel A picks");
        if(color)Check(bg(core,2,1)==(12<<10|14<<5|30),"the hardware's palette at once");
        pad(B_Key);pad(Start_Key);pad(A_Key);pad(Down_Key);pad(A_Key); // FILE > SAVE AS
        for(unsigned w=0;row(18).find("Save as")==std::string::npos && w<300;++w)Frames(core,1);
        Check(row(18).find("Save as Dark")!=std::string::npos,"SAVE AS asks for a name, the theme's first");
        for(unsigned i=0;i<4;++i)key(0x66);
        for(u8 c:{0x3A,0x43,0x31,0x24})key(c); // mine
        key(0x5A);
        for(unsigned w=0;row(18).find("Theme: mine")==std::string::npos && w<600;++w)Frames(core,1);Frames(core,30);
        Check(row(18)==" Theme: mine" && row(13)==" Palette 2","the editor again on the saved theme, where it was");
        std::string json;for(u8 c:Read(root+"/GBCSYS/THEMES/mine.json"))json+=char(c);
        Check(json.find("\"keywords\": {\"palette\": 2, \"ink\": 1, \"bold\": true")!=std::string::npos,"mine.json has the keywords' look");
        Check(json.find("[[3, 3, 4], [30, 14, 12], [13, 15, 13], [27, 27, 25]]")!=std::string::npos,"and palette 2's colours");
        pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,60); // CLOSE
        Check(byte("_render_text")==0 && dark(core) && look(9)==(8+2*16|1),"CLOSE keeps the theme");
    }
    if(color){ // a cold start shows the swap file's theme from its first lit frame, not the built-in one
        GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
        Check(core.LoadROM(image,false),"theme OS");
        unsigned lit=0;
        for(unsigned f=0;f<600 && !lit;++f){Frames(core,1);if(f && core.GetMemory()->Read(0xFF40)&0x80)lit=f;}
        Check(lit && dark(core),"the saved theme before the screen turns on");
    }
    {
        GearboyCore core;boot(core);auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);};
        auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
            while(!s.empty() && s.back()==' ')s.pop_back();return s;};
        Check(dark(core) && memory->Read(syms.at("_style_looks")+9)==(8+2*16|1),"the theme comes back after a power cycle");
        if(color)Check(bg(core,2,1)==(12<<10|14<<5|30),"its palettes too");
        pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);pad(Down_Key);pad(A_Key);
        for(unsigned w=0;row(18).find("Theme: mine")==std::string::npos && w<300;++w)Frames(core,1);Frames(core,30);
        Check(row(13)==" Palette 2","the editor opens on the entry it closed on");
        for(unsigned i=0;i<30 && row(0).find("Theme")==std::string::npos;++i)pad(Up_Key); // to the theme's row
        for(unsigned i=0;i<3 && row(0)!=" Theme: < Light >";++i)pad(Left_Key);
        Check(row(0)==" Theme: < Light >" && light(core) && memory->Read(syms.at("_style_looks")+9)==keyword_look,"< back to Light.json");
        pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,60);
    }
    auto swap=Read(root+"/GBCSYS/EDITOR.SWP");
    { // on/off settings out of range (a card's swap file had bars_on and show_hidden 65): 1, not 65
        auto bad=swap;bad[0x25]=65;bad[0xEE]=65;bad[0xEC]=9; // bars_on, show_hidden, resolution
        Write(root+"/GBCSYS/EDITOR.SWP",bad);
        GearboyCore core;boot(core);auto memory=core.GetMemory();auto syms=Symbols(symbols);
        Check(memory->Read(syms.at("_bars_on"))==1 && memory->Read(syms.at("_show_hidden"))==1 &&
              memory->Read(syms.at("_resolution"))==0 && memory->Read(syms.at("_tb_rows"))<=18,
              "on/off settings load as 0 or 1, a bad resolution as the default");
    }
    swap[0x23]='2';swap[0x25]=0; // SET2, bars off
    Write(root+"/GBCSYS/EDITOR.SWP",swap);
    {
        GearboyCore core;boot(core);auto memory=core.GetMemory();auto syms=Symbols(symbols);
        Check(light(core),"SET2 settings load with the theme the swap file kept");
        Check(memory->Read(syms.at("_bars_on"))==0,"SET2 settings keep their other values");
    }
    printf("%s theme editor, its files and persistence passed\n",color?"CGB":"DMG");
}

// A .csv opens CSVVIEW.MOD: a frozen header row (column letters and record 1), three 11-character cells
// and the record numbers at the right; quotes, commas, "" and a quoted newline (a dim /), Latin-1
// from UTF-8 and a dim ? for the rest, a cut cell's '>'. The D-pad moves a cell, A held makes a range, B held
// pages, Ctrl+End goes to the last cell; the menu keeps the place. FATPAK_SCREENSHOT=dir saves it.
static void CsvView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-csv-XXXXXX";Check(mkdtemp(folder),"csv SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    std::string csv="Name,Kind,Note,Count,E,F\r\n\"Smith, J\",pitcher,\"says \"\"hi\"\" loudly\",3,,x\r\n"
        "A\xC3\xB1os,catcher,\xE6\x97\xA5\xE6\x9C\xAC,12\r\n\"two\r\nlines\",a,b,c,d,e";
    for(unsigned r=5;r<=26;++r){std::string n=std::to_string(r);csv+="\r\nR"+n+",b"+n+",c"+n+",d"+n+",e"+n+",f"+n;}
    Write(root+"/Table.CSV",std::vector<u8>(csv.begin(),csv.end()));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"csv OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto held=[&](Gameboy_Keys hold,Gameboy_Keys key){core.KeyPressed(hold);Frames(core,4);pad(key);core.KeyReleased(hold);Frames(core,60);}; // (a page draws every row: ~35 frames on DMG)
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,60);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto record=[&](const char* a,const char* b,const char* c,unsigned n,char sep='|'){
        std::string s=a;s.resize(11,' ');s+=sep;std::string t=b;t.resize(11,' ');s+=t+'|';t=c;t.resize(11,' ');s+=t+"|";
        std::string num=std::to_string(n);s+=std::string(4-num.size(),' ')+num;return s;}; // (the gutter: 4 characters, like the bars)
    auto sel=[&](unsigned text_row){unsigned at=syms.at("_render_sel")+(text_row+1)*2;return std::make_pair((unsigned)memory->Read(at),(unsigned)memory->Read(at+1));};
    auto footer=[&](const char* want,const char* message){if(row(19).find(want)!=0)fprintf(stderr,"footer '%s'\n",row(19).c_str());Check(row(19).find(want)==0,message);};
    Frames(core,600);
    while(row(1).find("Table.CSV")==std::string::npos && row(0).find("Table.CSV")==std::string::npos)pad(Down_Key);
    if(row(1).find("Table.CSV")!=std::string::npos)pad(Down_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    for(unsigned waited=0;row(19).find(" A1")!=0 && waited<600;++waited)Frames(core,1);
    Frames(core,30);
    Check(row(18)==" Table.CSV","csv view header shows the file name");
    Check(byte("_render_text")==1 && byte("_tb_rows")==15 && byte("_grid_pin")==1 && byte("_grid_gutter")==2,
        "styled text rows between the bars and the cell's row; the header row put, a 2-tile gutter");
    Check(row(15)==" Name" && sel(0)==std::make_pair(0u,255u),"the cell's row: its text; the header row drawn like the bars");
    if(row(0)!="A Name     |B Kind     |C Note     |   #")fprintf(stderr,"row 0 '%s'\n",row(0).c_str());
    Check(row(0)=="A Name     |B Kind     |C Note     |   #","the header row: letters and record 1, the gutter's #");
    Check(row(1)==record("Name","Kind","Note",1),"record 1 is row 1 too");
    unsigned attrs0=syms.at("tile_attrs");
    if(row(2)!=record("Smith, J","pitcher","says \"hi\" l",2).replace(35,1,">"))fprintf(stderr,"row 2 '%s'\n",row(2).c_str());
    Check(row(2)==record("Smith, J","pitcher","says \"hi\" l",2).replace(35,1,">"),"quotes, a comma, \"\" and a cut cell's >");
    Check(row(3)==record("A\xF1os","catcher","??",3),"UTF-8: Latin-1, a dim ? for each other character");
    Check(row(4)==record("two/lines","a","b",4) && memory->Read(attrs0+40*4+3)==0x44,"a quoted newline is a dim /");
    Check(row(14)==record("R14","b14","c14",14),"the last row on screen");
    unsigned attrs=syms.at("tile_attrs");
    Check(memory->Read(attrs+40*0)==0x94 && memory->Read(attrs+40*0+2)==0x14 && memory->Read(attrs+40*2+11)==0x44,"letters, bold header text, dim separators");
    Check(memory->Read(attrs+40*3+24)==0x44 && memory->Read(attrs+40*2+35)==0x44 && memory->Read(attrs+40*1+39)==0x04,"the dim ?, >, the row number plain (the gutter's look is the bars')");
    footer(" A1","the footer: the active cell");
    Check(sel(1)==std::make_pair(0u,11u) && sel(2)==std::make_pair(0u,0u),"the active cell highlighted");
    if(const char* dir=getenv("FATPAK_SCREENSHOT")){
        Frames(core,90);
        std::string path=std::string(dir)+(color?"/csv_cgb.ppm":"/csv_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}
    {auto t=[&](Gameboy_Keys key,const char* want){Frames(core,300);core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);unsigned n=4;
        unsigned sel0=memory->Read(syms.at("_render_sel")+4+1),selat=0;
        for(;row(19).find(want)!=0 && n<600;++n){Frames(core,1);if(!selat && memory->Read(syms.at("_render_sel")+4+1)!=sel0)selat=n;}
        if(n>8)printf("%s csv: %s after %u frames (selection changed at %u)\n",color?"CGB":"DMG",want,n,selat);Check(n<=8,"a move in view is quick");};
     t(Right_Key," B1");t(Left_Key," A1");}
    pad(Right_Key);pad(Down_Key);footer(" B2","right and down: a cell each");
    Check(sel(2)==std::make_pair(12u,23u) && row(15)==" pitcher","B2 highlighted, its text in the cell's row");
    core.KeyPressed(A_Key);Frames(core,4);pad(Right_Key);pad(Down_Key);core.KeyReleased(A_Key);Frames(core,10);
    footer(" B2:C3","A held with the D-pad: a range from the anchor");
    Check(sel(2)==std::make_pair(12u,35u) && sel(3)==std::make_pair(12u,35u) && sel(4)==std::make_pair(0u,0u),"the range's rows highlighted");
    pad(Down_Key);footer(" C4","a plain move collapses it");
    held(B_Key,Down_Key);footer(" C18","B held: a page of rows");
    Check(row(1)==record("R5","b5","c5",5) && row(14)==record("R18","b18","c18",18),"the page's rows");
    unsigned ring=byte("_ring_top");
    core.KeyPressed(Down_Key);Frames(core,4);core.KeyReleased(Down_Key);unsigned scroll=4;
    for(;row(19).find(" C19")!=0 && scroll<600;++scroll)Frames(core,1);Frames(core,10);
    printf("%s csv: a row's scroll %u frames\n",color?"CGB":"DMG",scroll);
    footer(" C19","down past the last row");
    Check(byte("_ring_top")==((ring+1)&31),"scrolls one row through the ring");
    Check(row(0)=="A Name     |B Kind     |C Note     |   #" && row(1)==record("R6","b6","c6",6) && row(14)==record("R19","b19","c19",19),
        "the header stays, the rows move");
    Check(sel(0)==std::make_pair(0u,255u) && byte("_grid_pin")==1,"the header row still drawn like the bars, put");
    auto timed=[&](Gameboy_Keys key,const char* want){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);unsigned n=4;
        for(;row(19).find(want)!=0 && n<600;++n)Frames(core,1);Frames(core,10);return n;};
    Frames(core,300);unsigned frames=timed(Right_Key," D19");Frames(core,300);frames+=timed(Right_Key," E19");Frames(core,300);frames+=timed(Right_Key," F19");
    printf("%s csv: a column past the edge (every row drawn again) %u frames\n",color?"CGB":"DMG",frames/3);
    footer(" F19","right past the last column");
    if(row(0)!="D Count    |E E        |F F        |   #" || row(1)!=record("d6","e6","f6",6))fprintf(stderr,"row 0 '%s'\nrow 1 '%s'\n",row(0).c_str(),row(1).c_str());
    Check(row(0)=="D Count    |E E        |F F        |   #" && row(1)==record("d6","e6","f6",6),"the columns move, the header with them");
    Check(row(14)==record("d19","e19","f19",19) && row(15)==" f19","columns D to F, the cell's text");
    extended(0x69);footer(" F19","End: the row's last column (it is already)");
    core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);extended(0x69);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);Frames(core,30);
    footer(" F26","Ctrl+End: the last cell");
    Check(row(14)==record("d26","e26","f26",26),"the last record at the bottom");
    extended(0x6C);footer(" A26","Home: the row's first column");
    Check(row(0)=="A Name     |B Kind     |C Note     |   #","the first columns again");
    pad(Start_Key);
    Check(byte("_render_box_rows")==7,"Start: the viewer's menu");
    pad(B_Key);Frames(core,120);
    footer(" A26","closing the menu goes on where the view was");
    Check(row(14)==record("R26","b26","c26",26) && row(15)==" R26","the rows as they were, the cell's row back");
    printf("%s csv view passed\n",color?"CGB":"DMG");
}

// A .gbms opens ANIMVIEW.MOD: a list of the library's animations (a broken record listed, not drawn), then the
// selected one composed into raw tile rows, 4x here, over a checkerboard: part 0 on top, colour 0 clear, X flip,
// OBP1's greys. A pauses, Right/Left step a frame (the last wraps to the first), B goes back to the list, the
// menu keeps the frame. The tiles come from img/maps/<name>_sprites.tiles one folder up. FATPAK_SCREENSHOT=dir
static void AnimView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-anim-XXXXXX";Check(mkdtemp(folder),"anim SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Game").c_str(),0700);mkdir((root+"/Game/maps").c_str(),0700);
    mkdir((root+"/Game/img").c_str(),0700);mkdir((root+"/Game/img/maps").c_str(),0700);
    std::vector<u8> tiles(4*16,0);
    for(unsigned i=0;i<16;++i)tiles[16+i]=0xFF; // tile 1: colour 3
    for(unsigned i=0;i<16;i+=2){tiles[32+i]=0xFF;tiles[48+i+1]=0xF0;} // tile 2: colour 1; tile 3: the left half colour 2
    Write(root+"/Game/img/maps/test_sprites.tiles",tiles);
    std::string gbms="TestMetaSprites:: ;3 records\r\nGBMetaSpriteTestStill:;9 bytes\r\n  DB 1;width\r\n  DB 1;height\r\n"
        "  DB 1;frame count\r\n  DB 1;sprite count\r\n.pose\r\n  DB 0, 0, 2, 0;Dot\r\n\r\n"
        "GBMetaSpriteTestMove:\r\n  DB 2, 2, 3, 2\r\n.frame0\r\n  DB -4, -8, 1, 0;Block\r\n  DB 0, 0, 3, $20;Half, flipped\r\n"
        ".frame1\r\n  DB 1;change count\r\n  DB 1, 8;Block X\r\n.frame2\r\n  DB 2\r\n  DB 0, -12;Block Y\r\n  DB 7, $30;Half props: OBP1, still flipped\r\n\r\n"
        "GBMetaSpriteBroken:\r\n  DB 1, 1, 2, 1\r\n  DB 0, 0, 1, 0\r\n  DB 1, 9, 0;past the parts\r\n";
    Write(root+"/Game/maps/TestMetaSprites.gbms",std::vector<u8>(gbms.begin(),gbms.end()));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"anim OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto footer=[&](const char* want,const char* message){if(row(19).find(want)!=0)fprintf(stderr,"footer '%s'\n",row(19).c_str());Check(row(19).find(want)==0,message);};
    auto step=[&](Gameboy_Keys key){std::string was=row(19);core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);
        for(unsigned n=0;row(19)==was && n<300;++n)Frames(core,1);Frames(core,10);}; // (a step draws its rows: ~3 frames each on DMG)
    auto pixel=[&](unsigned x,unsigned y){return frame[y*160+x];};
    auto uniform=[&](unsigned x,unsigned y,unsigned w,unsigned h){u16 p=pixel(x,y);
        for(unsigned j=0;j<h;++j)for(unsigned i=0;i<w;++i)if(pixel(x+i,y+j)!=p)return false;return true;};
    auto shot=[&](const char* name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){Frames(core,30);
        std::string path=std::string(dir)+"/anim_"+name+(color?"_cgb.ppm":"_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    Frames(core,600);
    while(row(1).find("Game")==std::string::npos && row(0).find("Game")==std::string::npos)pad(Down_Key);
    if(row(1).find("Game")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    for(unsigned i=0;i<4 && row(0).find("maps")==std::string::npos && row(1).find("maps")==std::string::npos;++i)pad(Down_Key);
    if(row(1).find("maps")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    for(unsigned i=0;i<4 && row(0).find("TestMetaSprites")==std::string::npos;++i)pad(Down_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    for(unsigned waited=0;row(19).find(" 1 frames")!=0 && waited<600;++waited)Frames(core,1);
    Frames(core,30);
    Check(row(18)==" TestMetaSprites.gbms","the list's header: the file's name");
    if(row(0)!=" TestStill" || row(1)!=" TestMove" || row(2)!=" Broken")fprintf(stderr,"rows '%s' '%s' '%s'\n",row(0).c_str(),row(1).c_str(),row(2).c_str());
    Check(row(0)==" TestStill" && row(1)==" TestMove" && row(2)==" Broken" && row(3)=="","a row each, GBMetaSprite dropped, not the library's label");
    footer(" 1 frames  1 parts","the selected one's frames and parts");
    pad(Down_Key);footer(" 3 frames  2 parts","Down: the next");
    pad(Down_Key);footer(" Can't read this one","an offset past the parts: listed, not drawn");
    pad(Up_Key);pad(A_Key);
    Check(row(18)==" TestMove","the view's header: the animation's name");
    {pad(A_Key);Frames(core,120);std::string f0=row(19);core.KeyPressed(Right_Key);Frames(core,4);core.KeyReleased(Right_Key);unsigned n=4;
     for(;row(19)==f0 && n<600;++n)Frames(core,1);printf("%s anim: a step %u frames\n",color?"CGB":"DMG",n);pad(A_Key);}
    unsigned a=0,b=0;for(unsigned i=0;i<60;++i){Frames(core,1);a|=row(19).find(" Frame 2/3")==0;b|=row(19).find(" Frame 3/3")==0;}
    Check(a && b,"it plays");
    pad(A_Key);std::string paused=row(19);Frames(core,30);
    Check(paused==row(19),"A pauses");
    for(unsigned i=0;i<3 && row(19).find(" Frame 1/3")!=0;++i)step(Right_Key);
    footer(" Frame 1/3","Right steps to the first frame (from the last)");
    Frames(core,10);shot("frame1");
    // 4x: the box is x -8..16, y -12..8: the view's source origin -16, -18; text row 0 is screen y 8
    u16 ink=pixel(32+16,64+16);
    Check(uniform(32,64,32,32),"part 0 (colour 3) at -8, -4: 32x32 pixels");
    Check(uniform(80,80,16,32) && pixel(80,80)!=ink,"part 1 flipped: its colour 2 half on the right");
    Check(!uniform(64,80,16,32),"its colour 0 half clear: the checkerboard shows");
    Check(!uniform(96,64,32,32),"nothing at frame 2's place yet");
    step(Right_Key);footer(" Frame 2/3","Right: the next frame");
    Check(uniform(96,64,32,32) && pixel(96,64)==ink,"part 0 moved to x 8");
    Check(!uniform(32,64,32,32),"its old place cleared");
    u16 dark=pixel(80,80);
    step(Right_Key);footer(" Frame 3/3","the last frame");
    Check(uniform(96,32,32,32) && !uniform(96,64,32,16),"part 0 up to y -12");
    Check(uniform(80,80,16,32) && pixel(80,80)!=dark,"part 1 in OBP1's greys");
    step(Left_Key);footer(" Frame 2/3","Left: the previous frame");
    Check(uniform(96,64,32,32) && pixel(80,80)==dark,"frame 2 as it was");
    pad(Start_Key);Check(byte("_render_box_rows")==7,"Start: the viewer's menu");
    pad(B_Key);for(unsigned n=0;row(18)!=" TestMove" && n<600;++n)Frames(core,1);Frames(core,90); // (every row drawn again)
    footer(" Frame 2/3","the menu keeps the frame");
    Check(row(18)==" TestMove" && uniform(96,64,32,32),"and the view");
    pad(B_Key);Frames(core,30);
    Check(row(18)==" TestMetaSprites.gbms" && row(1)==" TestMove","B: back to the list");
    footer(" 3 frames  2 parts","the list's footer");
    printf("%s anim view passed\n",color?"CGB":"DMG");
}

// A .tilemap opens TMAPVIEW.MOD with what its .asm says: the size, the tiles' file and (GBC) the colours
// and a palette a cell, the map in the BG map at its tile numbers, centred; a _2x image's quarters doubled;
// a folder's set's <folder>.asm (away_ dropped); a bigger map scrolls; an .asm without a size is reported.
static void TilemapView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-tmap-XXXXXX";Check(mkdtemp(folder),"tilemap SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Img").c_str(),0700);mkdir((root+"/Img/away_set").c_str(),0700);
    auto text=[&](const std::string& path,const std::string& t){Write(root+path,std::vector<u8>(t.begin(),t.end()));};
    auto bytes=[&](const std::string& path,std::vector<u8> b){Write(root+path,b);};
    std::vector<u8> t3(48,0);for(unsigned i=0;i<16;i+=2){t3[i]=0xFF;t3[16+i+1]=0xFF;t3[32+i]=0xFF;t3[32+i+1]=0xFF;} // colours 1, 2, 3
    text("/Img/pic.asm","IF !DEF(_PIC_TILE_COUNT)\r\nDEF _PIC_TILE_COUNT EQU 3\r\nDEF _PIC_ROWS EQU 2\r\nDEF _PIC_COLUMNS EQU 3\r\n"
        "DEF _PIC_PALETTE_COUNT EQU 2\r\n_PicColors:\r\n  RGB 31,  0,  0\r\n  RGB  0, 31,  0\r\n  RGB  0,  0, 31\r\n  RGB 31, 31,  0\r\n"
        "_PicPaletteMap:\r\n  DB 0,1,0\r\n  DB 1,0,1\r\n_PicTiles: INCBIN \"img/pic.tiles\"\r\n_PicTileMap: INCBIN \"img/pic.tilemap\"\r\nENDC\r\n");
    bytes("/Img/pic.tiles",t3);bytes("/Img/pic.tilemap",{0,1,2,2,1,0});
    std::vector<u8> half(16,0);for(unsigned i=0;i<8;i+=1)half[i]=0xF0;for(unsigned i=8;i<16;i+=2)half[i]=0xFF; // top: the left half colour 3; bottom: colour 1
    text("/Img/big_2x.asm","DEF _BIG_2X_ROWS EQU 2\nDEF _BIG_2X_COLUMNS EQU 2\n_Big2xTiles: INCBIN \"img/big_2x.tiles\"\n_Big2xTileMap: INCBIN \"img/big_2x.tilemap\"\n");
    bytes("/Img/big_2x.tiles",half);bytes("/Img/big_2x.tilemap",{0,1,2,3});
    text("/Img/away_set/set.asm","_SetTiles: INCBIN \"img/away_set/set.tiles\"\nDEF _ONE_ROWS EQU 1\nDEF _ONE_COLUMNS EQU 2\n_OneTileMap: INCBIN \"img/away_set/one.tilemap\"\n");
    bytes("/Img/away_set/set.tiles",t3);bytes("/Img/away_set/one.tilemap",{2,0});
    text("/Img/wide.asm","DEF _WIDE_ROWS EQU 20\nDEF _WIDE_COLUMNS EQU 32\n_WideTiles: INCBIN \"img/wide.tiles\"\n");
    bytes("/Img/wide.tiles",t3);std::vector<u8> wide(640);for(unsigned i=0;i<640;++i)wide[i]=(i%32+i/32)%3;bytes("/Img/wide.tilemap",wide);
    text("/Img/border.asm","BorderTiles: INCBIN \"img/border.tiles\"\n");bytes("/Img/border.tilemap",std::vector<u8>(64,0));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"tilemap OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto footer=[&](const char* want,const char* message){if(row(19).find(want)!=0)fprintf(stderr,"footer '%s'\n",row(19).c_str());Check(row(19).find(want)==0,message);};
    auto bg=[&](unsigned p,unsigned c){return (unsigned)(*core.GetVideo()->GetCGBBackgroundPalettes())[p][c][0];};
    auto cell=[&](unsigned x,unsigned y){return (unsigned)memory->GetVRAMBank0()[0x1800+y*32+x];};
    auto attr=[&](unsigned x,unsigned y){return (unsigned)memory->GetVRAMBank1()[0x1800+y*32+x];};
    auto shot=[&](const char* name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){
        std::string path=std::string(dir)+"/tmap_"+name+(color?"_cgb.ppm":"_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    auto selected=[&](){for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_sel")+(r+1)*2+1))return r;return 99u;};
    auto pick=[&](const std::string& name){ // the list's row with name selected
        unsigned at=18;
        for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=" "+name;++at);}
        if(at==18)for(unsigned r=0;r<20;++r)fprintf(stderr,"row %u '%s'\n",r,row(r).c_str());
        Check(at<18,"the file in the list");
        for(unsigned n=0;n<20 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
        Check(selected()==at,"selected");};
    auto open=[&](const char* name,const char* want){ // from the folder's list: name's row, then until the footer says want
        pick(name);
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        for(unsigned n=0;row(19).find(want)!=0 && n<900;++n)Frames(core,1);Frames(core,30);};
    auto close=[&](){pad(Start_Key);Frames(core,90);pad(Up_Key);pad(A_Key);Frames(core,120);}; // (the menu over a map takes a while)
    Frames(core,600);
    while(row(1).find("Img")==std::string::npos && row(0).find("Img")==std::string::npos)pad(Down_Key);
    if(row(1).find("Img")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    open("pic.tilemap"," 3x2");
    Check(row(18)==" pic.tilemap","the header: the file's name");
    footer(" 3x2 3 tiles 2 palettes","the footer: its size, tiles and palettes");
    Check(cell(0,0)==0 && cell(1,0)==1 && cell(2,0)==2 && cell(0,1)==2 && cell(2,1)==0,"the map at its tile numbers, from the BG map's top left");
    Check(cell(3,0)==255 && cell(0,2)==255,"the backdrop around it");
    Check(memory->Read(0xFF43)==(unsigned)((256-68)&255) && memory->Read(0xFF42)==(unsigned)((256-56-8)&255),"centred under the header");
    if(color){
        Check(attr(0,0)==8 && attr(1,0)==9 && attr(0,1)==9 && attr(1,1)==8,"a palette a cell, tiles 0-127 from VRAM bank 1");
        Check(bg(0,1)==31 && bg(0,2)==(31u<<5) && bg(1,1)==(31u<<10) && bg(1,2)==(31u|31u<<5),"the colours: the asm's two middle ones a palette");
        Check(bg(0,0)==(29u|29u<<5|27u<<10) && bg(0,3)==0,"white and black around them");}
    shot("pic");
    close();
    open("big_2x.tilemap"," 2x2");
    const u8* vram=color?memory->GetVRAMBank1():memory->GetVRAMBank0(); // (GBC: tiles 0-127 in bank 1)
    Check(vram[0x1000]==0xFF && vram[0x1001]==0xFF && vram[0x100E]==0xFF,"_2x: quarter 0 (top left) doubled: colour 3");
    Check(vram[0x1010]==0 && vram[0x1011]==0,"quarter 1 (top right): colour 0");
    Check(vram[0x1020]==0xFF && vram[0x1021]==0,"quarter 2 (bottom left): colour 1");
    close();
    open("wide.tilemap"," 32x20");
    Check(memory->Read(0xFF43)==0 && memory->Read(0xFF42)==248,"bigger than the view: from its top left");
    for(unsigned i=0;i<15;++i)pad(Right_Key);
    unsigned scx=memory->Read(0xFF43);Check(scx==15*8+4-80,"the view glides after the cursor, keeping it centred");
    Check(memory->Read(0xC100+39*4+1)==15*8-scx+8,"the cursor sprite on its cell");
    core.KeyPressed(B_Key);Frames(core,8);for(unsigned i=0;i<5;++i)pad(Down_Key);core.KeyReleased(B_Key);Frames(core,30);
    Check(memory->Read(0xFF42)==(unsigned)((160-128-8)&255),"B held: four cells a press, to the map's bottom");
    pad(Start_Key);Frames(core,90);Check(byte("_render_box_rows")==7,"Start: the viewer's menu");
    pad(B_Key);Frames(core,240);
    if(memory->Read(0xFF43)!=scx)fprintf(stderr,"scx %u (was %u) scy %u footer '%s' box %u\n",memory->Read(0xFF43),scx,memory->Read(0xFF42),row(19).c_str(),byte("_render_box_top"));
    Check(memory->Read(0xFF43)==scx && memory->Read(0xFF42)==(unsigned)((160-128-8)&255),"the menu keeps the place");
    close();
    open("border.tilemap","");
    for(unsigned n=0;n<300 && byte("_render_box_top")==255;++n)Frames(core,1);
    Check(byte("_render_box_top")!=255,"an .asm without a size: a box");
    pad(A_Key);Frames(core,60);
    Check(row(18)==" /Img","a key goes back to the folder");
    pick("away_set/");
    pad(A_Key);Frames(core,60);
    open("one.tilemap"," 2x1");
    Check(cell(0,0)==2 && cell(1,0)==0,"a folder's set: <folder>.asm, away_ dropped");
    footer(" 2x1 3 tiles","no palettes");
    printf("%s tilemap view passed\n",color?"CGB":"DMG");
}

// The tilemap editor (TMAPVIEW.MOD with TMAPTOOL.MOD, modules/lib/tmap.h) on a 3x2 image of 3 tiles: the cursor
// sprite, Select's panel in the $9C00 map's rows under the view (ModBackground mode 5), a tile picked, the pencil,
// undo and redo from the panel, the fill, FILE > SAVE, then CLOSE with edits: DISCARD EDITS.
static void TilemapEdit(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-tmedit-XXXXXX";Check(mkdtemp(folder),"tilemap edit SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    std::vector<u8> t3(48,0);for(unsigned i=0;i<16;i+=2){t3[i]=0xFF;t3[16+i+1]=0xFF;t3[32+i]=0xFF;t3[32+i+1]=0xFF;} // colours 1, 2, 3
    std::string asmtext="DEF _PIC_ROWS EQU 2\nDEF _PIC_COLUMNS EQU 3\n_PicColors:\n  RGB 31,  0,  0\n  RGB  0, 31,  0\n  RGB  0,  0, 31\n  RGB 31, 31,  0\n"
        "_PicPaletteMap:\n  DB 0,1,0\n  DB 1,0,1\n_PicTiles: INCBIN \"img/pic.tiles\"\n";
    Write(root+"/pic.asm",std::vector<u8>(asmtext.begin(),asmtext.end()));
    Write(root+"/pic.tiles",t3);Write(root+"/pic.tilemap",std::vector<u8>{0,1,2,2,1,0});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"tilemap edit OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && byte("_render_box_top")==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && byte("_render_box_top")==255;++n)Frames(core,1);};
    auto until=[&](const char* footer){for(unsigned n=0;row(19).find(footer)!=0 && n<900;++n)Frames(core,1);Frames(core,30);
        if(row(19).find(footer)!=0)fprintf(stderr,"footer '%s', wanted '%s'\n",row(19).c_str(),footer);return row(19).find(footer)==0;};
    auto cell=[&](unsigned x,unsigned y){return (unsigned)memory->GetVRAMBank0()[0x1800+y*32+x];};
    auto sprite=[&](unsigned i){return (unsigned)memory->Read(0xC100+39*4+i);};
    auto shot=[&](const char* name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){
        std::string path=std::string(dir)+"/tmap_"+name+(color?"_cgb.ppm":"_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    Frames(core,600);
    auto selected=[&](){for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_sel")+(r+1)*2+1))return r;return 99u;};
    unsigned at=18;for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=" pic.tilemap";++at);}
    Check(at<18,"the tilemap in the list");
    for(unsigned n=0;n<20 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    Check(until(" 3x2 3 tiles"),"the editor opens");
    Check(sprite(0)==8+56+16 && sprite(1)==68+8 && sprite(2)==127,"the cursor sprite on cell 0, 0 of the centred map");
    pad(Select_Key);
    Check(until(" Tile 0"),"Select: the tool panel, its first button (a tile) named in the footer");
    const u8* bank=color?memory->GetVRAMBank1():memory->GetVRAMBank0();
    Check(memory->Read(0xFF43)==192 && memory->Read(0xFF42)==(unsigned)((-56-8)&255),"the view snapped to whole cells");
    Check(memory->GetVRAMBank0()[0x1C00+4*32+24]==122 && memory->GetVRAMBank0()[0x1C00+5*32+24]==42 && memory->GetVRAMBank0()[0x1C00+8*32+(24+19)%32]==42+79,
        "the panel's cells in the $9C00 map's rows from the view's line 96");
    Check(bank[0x7A0]==0xFF && bank[0x7A1]==0xFF,"the separator's tile: its top line");
    Check(sprite(0)==0,"the cursor hidden under the panel");
    shot("panel");
    pad(Right_Key);pad(Right_Key);Check(until(" Tile 2"),"right: the next tile");
    pad(A_Key);Check(until(" 3x2 3 tiles"),"a tile closes the panel");
    Check(memory->Read(0xFF43)==(unsigned)((256-68)&255),"the view glides back to the map's centred place");
    pad(A_Key);Frames(core,10);
    Check(cell(0,0)==2 && cell(1,0)==1,"A: the pencil puts the tile in the cursor's cell");
    pad(Select_Key);Check(until(" Tile 2"),"the panel again, where it was");
    for(unsigned i=0;i<6;++i)pad(Right_Key);
    Check(until(" Undo"),"right past A's tools: undo");
    pad(A_Key);Frames(core,10);Check(cell(0,0)==0,"undo, shown with the panel up");
    pad(Down_Key);Check(until(" Redo"),"down: redo");
    pad(A_Key);Frames(core,10);Check(cell(0,0)==2,"redo");
    pad(Up_Key);pad(Left_Key);pad(Left_Key);Check(until(" Fill"),"the fill");
    pad(A_Key);Check(until(" 3x2 3 tiles"),"a tool closes the panel");
    pad(Right_Key);pad(A_Key);Frames(core,10);
    Check(cell(1,0)==2 && cell(1,1)==2 && cell(2,1)==0 && cell(0,1)==2,"the fill: the cell's tile, and those of it joined to it");
    pad(Start_Key);Frames(core,90);pad(A_Key);Frames(core,60);pad(Down_Key);pad(Down_Key);pad(A_Key); // FILE: OPEN AS, INFO, SAVE (the menu over a map takes a while)
    Check(until(" SAVED"),"FILE > SAVE: SAVED in the footer");
    std::vector<u8> want{2,2,2,2,2,0};
    Check(Read(root+"/pic.tilemap")==want,"the file as edited, byte for byte");
    Frames(core,60);
    pad(Left_Key);pad(Down_Key);
    pad(Select_Key);Check(until(" Fill"),"the panel");
    for(unsigned i=0;i<5;++i)pad(Left_Key); // (the pencil, then past the gap: tiles 4 to 1)
    Check(until(" Tile 1"),"left: back to the tiles");
    pad(A_Key);Check(until(" 3x2 3 tiles"),"tile 1 picked");
    pad(A_Key);Frames(core,10);
    Check(cell(0,1)==1 && cell(0,0)==1 && cell(2,1)==0,"another edit: the fill again, with tile 1");
    pad(Start_Key);Frames(core,90);pad(Up_Key);pad(A_Key); // CLOSE
    Check(until(" Unsaved edits") && byte("_render_box_top")!=255,"CLOSE with edits asks first");
    pad(Down_Key);pad(A_Key); // DISCARD EDITS
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Frames(core,60);
    Check(byte("_render_text")==0 && row(18)==" /","DISCARD EDITS: back to the browser");
    Check(Read(root+"/pic.tilemap")==want,"the file as saved");
    printf("%s tilemap editor passed\n",color?"CGB":"DMG");
}

// A PNG for PngEdit: 8-bit indexed (plte) or RGBA (no plte: 4 bytes a pixel), its rows' filter bytes 0, the
// data in stored deflate blocks
static std::vector<u8> PngFile(unsigned w,unsigned h,const std::vector<u8>& pixels,const std::vector<u8>& plte) {
    unsigned bpp=plte.empty()?4:1;
    auto crc=[](const std::vector<u8>& d,size_t from){u32 c=0xFFFFFFFF;for(size_t i=from;i<d.size();++i){c^=d[i];for(int k=0;k<8;++k)c=c&1?(c>>1)^0xEDB88320:c>>1;}return ~c;};
    std::vector<u8> out{137,'P','N','G',13,10,26,10};
    auto chunk=[&](const char* type,const std::vector<u8>& data){
        u32 n=data.size();for(int k=24;k>=0;k-=8)out.push_back(u8(n>>k));
        size_t at=out.size();out.insert(out.end(),type,type+4);out.insert(out.end(),data.begin(),data.end());
        u32 c=crc(out,at);for(int k=24;k>=0;k-=8)out.push_back(u8(c>>k));};
    chunk("IHDR",{0,0,u8(w>>8),u8(w),0,0,u8(h>>8),u8(h),8,u8(bpp==4?6:3),0,0,0});
    if(!plte.empty())chunk("PLTE",plte);
    std::vector<u8> raw;for(unsigned y=0;y<h;++y){raw.push_back(0);raw.insert(raw.end(),pixels.begin()+y*w*bpp,pixels.begin()+(y+1)*w*bpp);}
    std::vector<u8> z{0x78,0x01};u32 a=1,b=0;for(u8 v:raw){a=(a+v)%65521;b=(b+a)%65521;}
    z.push_back(1);u16 n=raw.size();z.push_back(u8(n));z.push_back(u8(n>>8));z.push_back(u8(~n));z.push_back(u8(~n>>8)); // (one block: under 64 KiB)
    z.insert(z.end(),raw.begin(),raw.end());u32 ad=b<<16|a;for(int k=24;k>=0;k-=8)z.push_back(u8(ad>>k));
    chunk("IDAT",z);chunk("IEND",{});
    return out;
}

// The pixels of a PNG PNGSAVE.MOD wrote (its rows' filters 0): w x h x bytes a pixel, empty if it can't
static std::vector<u8> PngPixels(const std::vector<u8>& file) {
    std::vector<u8> z,out;unsigned w=0,h=0,bpp=0;
    for(size_t at=8;at+12<=file.size();){
        u32 n=u32(file[at])<<24|u32(file[at+1])<<16|u32(file[at+2])<<8|file[at+3];std::string type(file.begin()+at+4,file.begin()+at+8);
        const u8* d=file.data()+at+8;
        if(type=="IHDR"){w=d[2]<<8|d[3];h=d[6]<<8|d[7];bpp=d[9]==6?4:d[9]==2?3:d[9]==4?2:1;}
        if(type=="IDAT")z.insert(z.end(),d,d+n);
        at+=12+n;}
    std::vector<u8> raw(h*(1+w*bpp));mz_ulong size=raw.size();
    if(!w || mz_uncompress(raw.data(),&size,z.data(),z.size())!=MZ_OK || size!=raw.size())return out;
    for(unsigned y=0;y<h;++y){if(raw[y*(1+w*bpp)])return {};out.insert(out.end(),raw.begin()+y*(1+w*bpp)+1,raw.begin()+(y+1)*(1+w*bpp));}
    return out;
}

// A GIF89a of 24x16 frames of 2-bit indices (pixels: a frame after another), its global palette 4 greys (black first),
// each frame with disposal 2: LZW codes 3 bits wide, a clear code before every 2 (the table never reaches 8 codes)
static std::vector<u8> GifFile(const std::vector<u8>& pixels,unsigned frames) {
    std::vector<u8> f{'G','I','F','8','9','a',24,0,16,0,0x81,0,0, 0,0,0, 85,85,85, 170,170,170, 255,255,255};
    for(unsigned k=0;k<frames;++k){
        const u8 gce[8]={0x21,0xF9,4,8,10,0,0,0},image[10]={0x2C,0,0,0,0,24,0,16,0,0};
        f.insert(f.end(),gce,gce+8);f.insert(f.end(),image,image+10);f.push_back(2);
        std::vector<u8> codes;unsigned bits=0,n=0;
        auto put=[&](unsigned code){for(unsigned i=0;i<3;++i,++n){if(!(n&7))codes.push_back(0);codes.back()|=((code>>i)&1)<<(n&7);}};
        for(unsigned i=0;i<24*16;++i){if(!(i%2))put(4);put(pixels[k*24*16+i]);}
        put(5);(void)bits;
        for(unsigned at=0;at<codes.size();at+=255){unsigned c=std::min<size_t>(255,codes.size()-at);f.push_back(c);f.insert(f.end(),codes.begin()+at,codes.begin()+at+c);}
        f.push_back(0);}
    f.push_back(0x3B);return f;
}

// The PNG editor on a 2-frame GIF: frame 1's cells A B A / B A C (A white, B black, C light grey), frame 2's
// C A B / A A A; the footer says the frame; the panel's last button (Play) plays them (GIFPLAY.MOD), A pauses, right
// steps to frame 2, Select the panel on it, its tiles made again;
// the picker copies C, the pencil stamps it on A; FILE > SAVE; opened again, frame 1 as it was, frame 2 C C B / A A A
static void GifEdit(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-gifedit-XXXXXX";Check(mkdtemp(folder),"GIF edit SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    const u8 kinds[2][6]={{3,0,3,0,3,2},{2,3,0,3,3,3}};std::vector<u8> pixels(2*24*16);
    for(unsigned k=0;k<2;++k)for(unsigned y=0;y<16;++y)for(unsigned x=0;x<24;++x)pixels[k*384+y*24+x]=kinds[k][(y>>3)*3+(x>>3)];
    std::vector<u8> original=GifFile(pixels,2);Write(root+"/pic.gif",original);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"GIF edit OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && byte("_render_box_top")==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);for(unsigned n=0;menu && n<150 && byte("_render_box_top")==255;++n)Frames(core,1);};
    auto until=[&](const char* footer){for(unsigned n=0;row(19).find(footer)==std::string::npos && n<1800;++n)Frames(core,1);Frames(core,30);
        if(row(19).find(footer)==std::string::npos)fprintf(stderr,"footer '%s', wanted '%s'\n",row(19).c_str(),footer);return row(19).find(footer)!=std::string::npos;};
    auto boxText=[&](){std::string box;for(unsigned l=0;l<8;++l)box+=Text(memory,syms.at("tile_buffer")+20*40+l*20)+"|";return box;};
    auto boxSays=[&](const char* what){for(unsigned n=0;boxText().find(what)==std::string::npos && n<1800;++n)Frames(core,1);
        if(boxText().find(what)==std::string::npos){fprintf(stderr,"box: %s\n",boxText().c_str());return false;}return true;};
    auto cell=[&](unsigned x,unsigned y){return (unsigned)memory->GetVRAMBank0()[0x1800+y*32+x];};
    auto selected=[&](){for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_sel")+(r+1)*2+1))return r;return 99u;};
    auto open=[&](){unsigned at=18;for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=" pic.gif";++at);}
        Check(at<18,"the GIF in the list");
        for(unsigned n=0;n<20 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);};
    auto first=[&](){return cell(0,0)==cell(2,0) && cell(0,0)==cell(1,1) && cell(1,0)==cell(0,1) && cell(0,0)!=cell(1,0) && cell(2,1)!=cell(0,0) && cell(2,1)!=cell(1,0);};
    auto press=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,10);};
    // the panel's PLAY: the player (GIFPLAY.MOD), the frames in turn; A pauses, right to frame 2, Select: the panel on it
    auto play=[&](bool check){pad(Select_Key);Frames(core,60);pad(Down_Key); // (the panel's second row)
        for(unsigned n=0;n<24 && row(19).find("Play")==std::string::npos;++n)pad(Right_Key);
        Check(until("Play"),"the panel's last button: Play");pad(A_Key);
        for(unsigned n=0;row(19).find("Playing")==std::string::npos && n<3600;++n)Frames(core,1);
        Check(byte("_module_id")==48 && row(19).find("Playing")!=std::string::npos,"PLAY: the player");
        if(check){ // (10 cs a frame: 6 Game Boy frames)
            unsigned seen=0,t1=0,t2=0;
            for(unsigned n=0;n<240 && seen!=3;++n){Frames(core,1);
                if(row(19).find("Playing 1/2")!=std::string::npos && first()){seen|=1;t1=cell(0,0);}
                if(row(19).find("Playing 2/2")!=std::string::npos && cell(1,0)==cell(0,1) && cell(1,0)==cell(2,1) && cell(2,0)!=cell(0,0)){seen|=2;t2=cell(0,0);}}
            Check(seen==3 && t1!=t2,"playing: frame 1 then frame 2, again and again, in their delay");}
        press(A_Key);for(unsigned n=0;row(19).find("Paused")==std::string::npos && n<120;++n)Frames(core,1);
        Check(row(19).find("Paused")!=std::string::npos,"A: paused");
        for(unsigned n=0;n<3 && row(19).find("Paused 2/2")==std::string::npos;++n){press(Right_Key);Frames(core,20);}
        Check(row(19).find("Paused 2/2")!=std::string::npos,"right: the next frame");
        press(Select_Key);
        for(unsigned n=0;byte("_module_id")!=41 && n<3600;++n)Frames(core,1);
        Frames(core,60);Check(byte("_module_id")==41,"Select: the panel again, over frame 2");};
    Frames(core,600);
    open();
    Check(until("24x16 3 tiles 1/2"),"the GIF opens: its size, tiles and frame in the footer");
    Check(first(),"frame 1: A B A / B A C");
    play(true);
    pad(B_Key);
    Check(until("24x16 3 tiles 2/2"),"frame 2 in the footer");
    unsigned c=cell(0,0);
    Check(cell(1,0)==cell(0,1) && cell(1,0)==cell(2,1) && cell(2,0)!=c && cell(1,0)!=c && cell(2,0)!=cell(1,0),"frame 2: C A B / A A A");
    pad(Select_Key);Frames(core,60);pad(Up_Key);for(unsigned n=0;n<12;++n)pad(Left_Key); // (the first row's start)
    for(unsigned n=0;n<24 && row(19).find("Copy a cell")==std::string::npos;++n)pad(Right_Key);
    Check(until("Copy a cell"),"the picker");
    pad(A_Key);Check(until("2/2"),"a tool closes the panel");
    pad(A_Key);Check(until("Copy a cell"),"A: the picker copies C");
    pad(Right_Key);pad(A_Key);Frames(core,30);
    Check(cell(1,0)==c && until("*"),"right, A: the pencil stamps C on A; unsaved");
    pad(Start_Key);pad(A_Key);for(unsigned i=0;i<3;++i)pad(Down_Key);pad(A_Key); // FILE > SAVE
    Check(boxSays("SAVED"),"FILE > SAVE: SAVED");
    pad(A_Key);
    std::vector<u8> saved=Read(root+"/pic.gif");
    Check(saved.size()>13 && std::equal(original.begin(),original.begin()+13+12,saved.begin()) && saved!=original,"the GIF saved, changed");
    Check(Read(root+"/pic.tmp").empty() && Read(root+"/pic.bak").empty(),"no .tmp or .bak left");
    for(unsigned n=0;row(19).find('*')!=std::string::npos && n<1800;++n)Frames(core,1);
    pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Check(row(18)==" /","CLOSE: back to the browser");
    open();
    Check(until("24x16 3 tiles 1/2") && first(),"opened again: frame 1 as it was");
    play(false);pad(B_Key);
    Check(until("2/2") && cell(1,0)==cell(0,0) && cell(0,1)==cell(1,1) && cell(2,0)!=cell(0,0) && cell(0,1)!=cell(0,0),"frame 2 as saved: C C B / A A A");
    pad(Start_Key);pad(Up_Key);pad(A_Key);
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Check(row(18)==" /","CLOSE");
    printf("%s GIF editor passed\n",color?"CGB":"DMG");
}

// The PNG editor (PNGVIEW.MOD and its modules, modules/lib/pngdoc.h) on a 3x2-cell indexed PNG, cells A B A / B A C
// (A: index 3, white; B: 0, black; C: 5, palette 1's light grey): the cells' tiles once each on the BG map, the
// cursor sprite; the panel's picker (Select) copies A, the pencil stamps it on B; EDIT > UNDO, REDO; FILE > SAVE;
// CLOSE, then the PNG opened again shows the stamp (A A A / B A C). A with nothing copied opens the pixel view (PNGEDIT.MOD).
// rgba: the same as an RGBA PNG (A white, B a see-through green with red 0, C a dark red), its colours kept: the
// saved file is the original but the stamped cell (the PNG_COLOURS table, lib/pngcell.c's asm)
static void PngEdit(const char* image,const char* symbols,const char* data,bool color,bool rgba=false) {
    char folder[]="/tmp/fatpak-pngedit-XXXXXX";Check(mkdtemp(folder),"PNG edit SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    const u8 kinds[6]={3,0,3,0,3,5};std::vector<u8> pixels(24*16);
    for(unsigned y=0;y<16;++y)for(unsigned x=0;x<24;++x)pixels[y*24+x]=kinds[(y>>3)*3+(x>>3)];
    std::vector<u8> plte{0,0,0,85,85,85,170,170,170,255,255,255,0,0,64,0,0,128,0,0,192,0,0,255};
    if(rgba){ // (C: red 160, shade 2, as index 5's)
        std::vector<u8> colours;const u8 rgb[6][4]={{255,255,255,255},{0,200,40,128},{},{},{},{160,10,20,255}};
        for(u8 k:pixels)colours.insert(colours.end(),rgb[k==3?0:k==0?1:5],rgb[k==3?0:k==0?1:5]+4);
        pixels=colours;plte.clear();}
    std::vector<u8> original=PngFile(24,16,pixels,plte);Write(root+"/pic.png",original);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"PNG edit OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && byte("_render_box_top")==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);for(unsigned n=0;menu && n<150 && byte("_render_box_top")==255;++n)Frames(core,1);};
    auto until=[&](const char* footer){for(unsigned n=0;row(19).find(footer)==std::string::npos && n<1800;++n)Frames(core,1);Frames(core,30);
        if(row(19).find(footer)==std::string::npos)fprintf(stderr,"footer '%s', wanted '%s'\n",row(19).c_str(),footer);return row(19).find(footer)!=std::string::npos;};
    auto boxText=[&](){std::string box;for(unsigned l=0;l<8;++l)box+=Text(memory,syms.at("tile_buffer")+20*40+l*20)+"|";return box;};
    auto boxSays=[&](const char* what){for(unsigned n=0;boxText().find(what)==std::string::npos && n<1800;++n)Frames(core,1);
        if(boxText().find(what)==std::string::npos){fprintf(stderr,"box: %s\n",boxText().c_str());return false;}return true;};
    auto cell=[&](unsigned x,unsigned y){return (unsigned)memory->GetVRAMBank0()[0x1800+y*32+x];};
    auto sprite=[&](unsigned i){return (unsigned)memory->Read(0xC100+39*4+i);};
    auto cellIs=[&](unsigned x,unsigned y,unsigned t){for(unsigned n=0;cell(x,y)!=t && n<1800;++n)Frames(core,1);Frames(core,60);return cell(x,y)==t;};
    auto selected=[&](){for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_sel")+(r+1)*2+1))return r;return 99u;};
    auto open=[&](){unsigned at=18;for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=" pic.png";++at);}
        Check(at<18,"the PNG in the list");
        for(unsigned n=0;n<20 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);};
    Frames(core,600);
    open();
    Check(until("24x16 3 tiles"),"the PNG editor opens: its size and tiles in the footer");
    Check(cell(0,0)==cell(2,0) && cell(0,0)==cell(1,1) && cell(1,0)==cell(0,1) && cell(0,0)!=cell(1,0) && cell(2,1)!=cell(0,0) && cell(2,1)!=cell(1,0),
        "each different cell's tile once, on the BG map at the image's place");
    Check(sprite(2)==127 && sprite(0)!=0,"the cursor sprite");
    unsigned a=cell(0,0),b=cell(1,0);
    pad(Select_Key);Frames(core,60);
    for(unsigned n=0;n<12 && row(19).find("Copy a cell")==std::string::npos;++n)pad(Right_Key);
    Check(until("Copy a cell"),"Select: the panel, its buttons named; right to the picker");
    pad(A_Key);Check(until("24x16 3 tiles"),"a tool closes the panel");
    pad(A_Key);Check(until("Copy a cell"),"A: the picker copies the cursor's cell");
    pad(Right_Key);pad(A_Key);Frames(core,30);
    Check(cell(1,0)==a && until("*"),"right, A: the pencil stamps the copy; unsaved");
    pad(Start_Key);pad(Down_Key);pad(A_Key);Check(boxText().find(" UNDO| REDO| DELETE|")==0,"EDIT: UNDO, REDO, DELETE");pad(A_Key); // EDIT > UNDO
    Check(cellIs(1,0,b),"EDIT > UNDO");
    pad(Start_Key);pad(Down_Key);pad(A_Key);pad(Down_Key);pad(A_Key); // EDIT > REDO
    Check(cellIs(1,0,a) && until("24x16 3 tiles"),"EDIT > REDO");
    pad(Start_Key);pad(A_Key);for(unsigned i=0;i<3;++i)pad(Down_Key);pad(A_Key); // FILE: REBUILD, OPEN AS, INFO, SAVE
    Check(boxSays("SAVED"),"FILE > SAVE: SAVED");
    pad(A_Key);
    std::vector<u8> saved=Read(root+"/pic.png");
    Check(saved.size()>8 && std::equal(original.begin(),original.begin()+8,saved.begin()) && saved!=original,"the PNG saved, changed");
    Check(Read(root+"/pic.tmp").empty() && Read(root+"/pic.bak").empty(),"no .tmp or .bak left");
    if(rgba){
        std::vector<u8> got=PngPixels(saved),want=pixels;
        for(unsigned y=0;y<8;++y)for(unsigned x=8;x<16;++x)for(unsigned k=0;k<4;++k)want[(y*24+x)*4+k]=255;
        Check(!got.empty() && got==want,"RGBA saved: the stamp white, every other pixel's colour and alpha as it was");}
    for(unsigned n=0;row(19).find('*')!=std::string::npos && n<1800;++n)Frames(core,1);
    Check(until("24x16 3 tiles") && row(19).find('*')==std::string::npos,"saved: no * in the footer");
    pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE (saved: no question)
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Check(row(18)==" /","CLOSE: back to the browser");
    open();
    Check(until("24x16 3 tiles"),"opened again");
    Check(cell(1,0)==cell(0,0) && cell(0,1)!=cell(0,0) && cell(2,1)!=cell(0,0),"the stamp as saved: A A A / B A C");
    pad(A_Key); // (nothing copied: the pencil opens the pixel view)
    for(unsigned n=0;byte("_module_id")!=40 && n<900;++n)Frames(core,1);
    Check(byte("_module_id")==40,"A with nothing copied: the pixel view (PNGEDIT.MOD)");
    Frames(core,120);
    pad(Start_Key);pad(Up_Key);pad(A_Key);
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Check(row(18)==" /","CLOSE from the pixel view");
    printf("%s PNG editor%s passed\n",color?"CGB":"DMG",rgba?" (RGBA)":"");
}

// Beisbol's images (~/Projects/beisbol/beisbolgb/img, BEISBOL_GB; skipped without them): each viewed with its
// .asm's size (an SGB border's has none: reported). FATPAK_SCREENSHOT=dir saves each one.
static void TilemapCorpus(const char* image,const char* symbols,const char* data,bool color) {
    const char* home=getenv("HOME");
    std::string game=getenv("BEISBOL_GB")?getenv("BEISBOL_GB"):std::string(home?home:"")+"/Projects/beisbol/beisbolgb";
    if(Read(game+"/img/field.tilemap").empty()){printf("tilemap corpus skipped: no %s\n",game.c_str());return;}
    char folder[]="/tmp/fatpak-tmapc-XXXXXX";Check(mkdtemp(folder),"tilemap corpus SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Img").c_str(),0700);
    struct Pic{const char* dir;const char* name;const char* want;};
    const Pic pics[]={{"","field"," 32x32"},{"","town_map"," 20x18"},{"coaches/","calvin"," 7x7"},{"coaches/","calvin_back_2x"," 8x8"},
        {"away_version/","away_version_sgb_border",""},{"version_sprites/","intro_stance0"," 8x6"}};
    mkdir((root+"/Img/version_sprites").c_str(),0700);
    for(const Pic& p:pics)for(const char* ext:{".asm",".tiles",".tilemap"}){ // (a folder's set in its folder, as the game has it)
        std::string dir=p.dir;bool set=dir=="version_sprites/";
        auto b=Read(game+"/img/"+(set?"away_version/":"")+dir+p.name+ext);if(!b.empty())Write(root+"/Img/"+(set?dir:"")+p.name+ext,b);}
    for(const char* ext:{".asm",".tiles"})
        Write(root+"/Img/version_sprites/version_sprites"+ext,Read(game+"/img/away_version/version_sprites/version_sprites"+ext));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"tilemap corpus OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto selected=[&](){for(unsigned r=0;r<18;++r)if(memory->Read(syms.at("_render_sel")+(r+1)*2+1))return r;return 99u;};
    auto shot=[&](std::string name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){
        std::string path=std::string(dir)+"/tmapc_"+name+(color?"_cgb.ppm":"_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    Frames(core,600);
    while(row(1).find("Img")==std::string::npos && row(0).find("Img")==std::string::npos)pad(Down_Key);
    if(row(1).find("Img")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    for(const Pic& p:pics){
        if(std::string(p.dir)=="version_sprites/"){ // into its folder
            unsigned at=18;for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=" version_sprites/";++at);}
            for(unsigned n=0;n<30 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
            pad(A_Key);Frames(core,60);}
        std::string name=std::string(" ")+p.name+".tilemap";unsigned at=18;
        for(unsigned n=0;n<300 && at==18;++n){Frames(core,1);for(at=0;at<18 && row(at)!=name;++at);}
        Check(at<18,"the image in the list");
        for(unsigned n=0;n<30 && selected()!=at;++n)pad(selected()<at?Down_Key:Up_Key);
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        if(!*p.want){ // an SGB border: reported
            for(unsigned n=0;n<600 && byte("_render_box_top")==255;++n)Frames(core,1);
            Check(byte("_render_box_top")!=255,"an SGB border's .asm has no size: a box");shot(p.name);
            pad(A_Key);Frames(core,60);printf("  %s: reported\n",p.name);continue;}
        for(unsigned n=0;row(19).find(p.want)!=0 && n<900;++n)Frames(core,1);Frames(core,60);
        printf("  %s:%s\n",p.name,row(19).substr(0,row(19).find("  ")).c_str());
        Check(row(19).find(p.want)==0,"its size from its .asm");
        shot(p.name);
        pad(Start_Key);Frames(core,90);pad(Up_Key);pad(A_Key);Frames(core,120);
    }
    printf("%s tilemap corpus passed\n",color?"CGB":"DMG");
}

// Beisbol's metasprite libraries (~/Projects/beisbol/beisbolgb, BEISBOL_GB; skipped without them) with their
// tiles: every animation readable and drawn. FATPAK_SCREENSHOT=dir saves each one's first frame.
static void AnimCorpus(const char* image,const char* symbols,const char* data,bool color) {
    const char* home=getenv("HOME");
    std::string game=getenv("BEISBOL_GB")?getenv("BEISBOL_GB"):std::string(home?home:"")+"/Projects/beisbol/beisbolgb";
    if(Read(game+"/maps/BaseballMetaSprites.gbms").empty()){printf("anim corpus skipped: no %s\n",game.c_str());return;}
    char folder[]="/tmp/fatpak-animc-XXXXXX";Check(mkdtemp(folder),"anim corpus SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    for(const char* d:{"/Game","/Game/maps","/Game/img","/Game/img/maps"})mkdir((root+d).c_str(),0700);
    for(const char* f:{"maps/BaseballMetaSprites.gbms","maps/WorldMetaSprites.gbms","img/baseball_fx.tiles","img/maps/world_sprites.tiles"})
        Write(root+"/Game/"+f,Read(game+"/"+f));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"anim corpus OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto pad=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto shot=[&](std::string name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){
        std::string path=std::string(dir)+"/animc_"+name+(color?"_cgb.ppm":"_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    Frames(core,600);
    while(row(1).find("Game")==std::string::npos && row(0).find("Game")==std::string::npos)pad(Down_Key);
    if(row(1).find("Game")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    for(unsigned i=0;i<4 && row(0).find("maps")==std::string::npos && row(1).find("maps")==std::string::npos;++i)pad(Down_Key);
    if(row(1).find("maps")!=std::string::npos)pad(Down_Key);
    pad(A_Key);Frames(core,60);
    for(const char* lib:{"BaseballMetaSprites.gbms","WorldMetaSprites.gbms"}){
        pad(Down_Key); // (from .., then from the one before)
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        for(unsigned n=0;row(19).find(" frames")==std::string::npos && row(19).find(" Can't")!=0 && n<900;++n)Frames(core,1);Frames(core,30);
        unsigned count=0;while(count<16 && !row(count).empty())++count;
        printf("%s %s: %u animations\n",color?"CGB":"DMG",lib,count);
        Check(count>0,"its animations listed");
        for(unsigned i=0;i<count;++i){
            Check(row(19).find(" Can't")!=0,"each one readable");
            std::string name=row(i).substr(1);
            pad(A_Key);for(unsigned n=0;row(18)!=" "+name && n<300;++n)Frames(core,1);
            pad(A_Key);Frames(core,120); // paused, every row drawn
            printf("  %s: %s\n",name.c_str(),row(19).substr(0,row(19).find("  ")).c_str());
            shot(name);
            pad(B_Key);Frames(core,30);pad(Down_Key);}
        pad(Start_Key);Frames(core,30);pad(Up_Key);pad(A_Key);Frames(core,120); // CLOSE
    }
    printf("%s anim corpus passed\n",color?"CGB":"DMG");
}

// Beisbol's CSVs (~/Projects/beisbol/beisbolgb/data, BEISBOL_DATA; skipped without them), each opened in
// CSVVIEW.MOD: Ctrl+End reaches the last record's last column, and its last three cells and the header row show
// what a CSV parser reads there (Latin-1 or a ?, cut to 11 characters with a >). The scan's time is printed.
static void CsvCorpus(const char* image,const char* symbols,const char* data,bool color) {
    const char* home=getenv("HOME");
    std::string source=getenv("BEISBOL_DATA")?getenv("BEISBOL_DATA"):std::string(home?home:"")+"/Projects/beisbol/beisbolgb/data";
    std::vector<std::string> names;
    for(const char* dir:{"",  "/strings"}){DIR* d=opendir((source+dir).c_str());if(!d)continue;
        while(dirent* e=readdir(d)){std::string n=e->d_name;if(n.size()>4 && n.substr(n.size()-4)==".csv")names.push_back(std::string(dir+(*dir?1:0))+(*dir?"/":"")+n);}
        closedir(d);}
    if(names.empty()){printf("%s csv corpus skipped (no %s)\n",color?"CGB":"DMG",source.c_str());return;}
    std::sort(names.begin(),names.end());
    char folder[]="/tmp/fatpak-corpus-XXXXXX";Check(mkdtemp(folder),"corpus SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    for(auto& n:names){std::string flat=n;for(char& ch:flat)if(ch=='/')ch='_';Write(root+"/"+flat,Read(source+"/"+n));n=flat;}
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"corpus OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,60);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));return s;};
    auto letters=[](unsigned c){std::string s;while(1){s.insert(s.begin(),char('A'+c%26));if(c<26)break;c=c/26-1;}return s;};
    auto shown=[](const std::string& field,unsigned width){ // the cell's text as CSVVIEW draws it, and whether it's cut
        std::string out;bool cut=false;
        for(size_t i=0;i<field.size();++i){unsigned char c=field[i];std::string ch;
            if(c=='\r')continue;
            if(c=='\n')ch="/";else if(c<0x80)ch=std::string(1,char(c));
            else if((c==0xC2||c==0xC3) && i+1<field.size()){ch=std::string(1,char((c<<6)|(field[++i]&0x3F)));}
            else if(c>=0xC0)ch="?";else continue;
            if(out.size()<width)out+=ch;else cut=true;}
        return std::make_pair(out,cut);};
    auto parse=[](const std::vector<u8>& b){ // records of fields (quotes, "", newlines in quotes)
        std::vector<std::vector<std::string>> rows(1,std::vector<std::string>(1));bool q=false;
        for(size_t i=0;i<b.size();++i){char c=char(b[i]);
            if(q){if(c=='"'){if(i+1<b.size() && b[i+1]=='"'){rows.back().back()+='"';++i;}else q=false;}else rows.back().back()+=c;continue;}
            if(c=='"' && rows.back().back().empty())q=true;
            else if(c==','){rows.back().emplace_back();}
            else if(c=='\n'){rows.emplace_back(1);}
            else if(c!='\r')rows.back().back()+=c;}
        if(rows.size()>1 && rows.back().size()==1 && rows.back()[0].empty())rows.pop_back();
        return rows;};
    Frames(core,600);
    for(const auto& name:names){
        auto rows=parse(Read(root+"/"+name));unsigned cols=0;for(auto& r:rows)cols=std::max<unsigned>(cols,r.size());
        std::string key=name.substr(0,std::min<size_t>(name.size(),18)); // (a long name is cut on its row)
        for(unsigned tries=0;tries<60;++tries){ // down to its row
            auto has=[&](unsigned r){size_t f=row(r).find(key);return f!=std::string::npos && (f==0 || !isalnum((unsigned char)row(r)[f-1]) && row(r)[f-1]!='_');};
            unsigned at=0;while(at<16 && !has(at))++at;
            if(at<16 && memory->Read(syms.at("_render_sel")+(at+1)*2+1)==0xFF)break;
            pad(Down_Key);}
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        unsigned frames=4;for(;row(19).find(" A1 ")!=0 && frames<3000;++frames)Frames(core,1);
        Frames(core,60);
        if(getenv("FATPAK_CSV_TIMES")){printf("%s opened in %u frames\n",name.c_str(),frames);pad(Start_Key);pad(Up_Key);pad(A_Key);
            for(unsigned waited=0;(byte("_render_text") || byte("_render_box_top")!=255) && waited<600;++waited)Frames(core,1);Frames(core,180);continue;}
        if(row(19).find(" A1 ")!=0){fprintf(stderr,"%s: footer '%s'\n",name.c_str(),row(19).c_str());for(unsigned r=0;r<19;++r)fprintf(stderr,"%2u '%s'\n",r,row(r).c_str());}
        Check(row(19).find(" A1 ")==0,"the csv opens in the viewer");
        core.QueuePS2KeyboardScanCode(0x14);Frames(core,4);extended(0x69);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x14);
        Frames(core,120);
        std::string want=" "+letters(cols-1)+std::to_string(rows.size())+" ";
        if(row(19).find(want)!=0)fprintf(stderr,"%s: footer '%s', want '%s'\n",name.c_str(),row(19).c_str(),want.c_str());
        Check(row(19).find(want)==0,"Ctrl+End: the last record's last column");
        unsigned digits=std::to_string(rows.size()).size(),gutter=(digits+2)&~1u,cells=(40-gutter)/12,left=cols-cells;
        const auto& last=rows.back();
        for(unsigned k=0;k<cells;++k){
            for(unsigned header=0;header<2;++header){
                const auto& rec=header?rows[0]:last;unsigned y=header?0:std::min<unsigned>(14,rows.size());
                std::string expect=header?letters(left+k)+" ":"";
                auto cell=left+k<rec.size()?shown(rec[left+k],11-expect.size()):std::make_pair(std::string(),false);
                expect+=cell.first;expect.resize(11,' ');expect+=cell.second?'>':'|';
                std::string got=row(y).substr(k*12,12);
                if(got!=expect)fprintf(stderr,"%s: row %u cell %u '%s', want '%s'\n",name.c_str(),y,k,got.c_str(),expect.c_str());
                Check(got==expect,"the cells show what a csv parser reads");}}
        printf("%s %s: %zu x %u, open in %u frames\n",color?"CGB":"DMG",name.c_str(),rows.size(),cols,frames);
        core.KeyPressed(Start_Key);Frames(core,4);core.KeyReleased(Start_Key);unsigned menu_at=4;
        for(;byte("_render_box_top")==255 && menu_at<900;++menu_at)Frames(core,1);
        Frames(core,60);
        pad(Up_Key);
        if(byte("_render_box_sel")!=5)printf("%s: menu after %u frames, rows %u, selected %u\n",name.c_str(),menu_at,byte("_render_box_rows"),byte("_render_box_sel"));
        pad(A_Key); // CLOSE
        for(unsigned waited=0;(byte("_render_text") || byte("_render_box_top")!=255) && waited<600;++waited)Frames(core,1);
        Frames(core,180);
    }
    printf("%s csv corpus passed\n",color?"CGB":"DMG");
}

// A binary file (a NUL in its first sector) opens HEXVIEW.MOD: 8 bytes a row in hex and as
// characters (non-printing ones a dim period), the selected byte highlighted and in the footer.
// FATPAK_SCREENSHOT=dir saves the page as a PPM.
static void HexView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-hex-XXXXXX";Check(mkdtemp(folder),"hex SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    std::vector<u8> bytes={0xD9,'F','a','t','P','a','k',0};
    while(bytes.size()<300) bytes.push_back(u8(bytes.size()*37));
    Write(root+"/Data.bin",bytes);Write(root+"/Text.txt",{'h','i','\n'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"hex OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,60);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto expected=[&](unsigned offset){ // the row starting at offset
        std::string hex="  ",chars;char pair[4];
        for(unsigned i=0;i<8 && offset+i<bytes.size();++i){
            u8 c=bytes[offset+i];snprintf(pair,sizeof(pair),"%02X ",c);hex+=pair;
            chars+=c>=' ' && c<='~'?char(c):'.';}
        if(chars.empty())return std::string();
        hex.resize(29,' ');return hex+chars;};
    auto footer=[&](unsigned offset){
        u8 c=bytes[offset];char text[40];snprintf(text,sizeof(text)," $%06X  %%",offset);std::string s=text;
        for(unsigned bit=0x80;bit;bit>>=1)s+=c&bit?'1':'0';return s+"  "+std::to_string(c);};
    auto selected=[&](unsigned text_row,unsigned first){
        for(unsigned r=0;r<16;++r){unsigned at=syms.at("_render_sel")+(r+1)*2;
            if(memory->Read(at)!=(r==text_row?first:0) || memory->Read(at+1)!=(r==text_row?first+2:0))return false;}
        return true;};
    Frames(core,600);
    if(row(1).find("Data.bin")==std::string::npos)pad(Down_Key);
    pad(Down_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    for(unsigned waited=0;row(19).find(" $000000")!=0 && waited<400;++waited)Frames(core,1);
    Frames(core,30);
    Check(row(18)==" Data.bin","hex view header shows the file name");
    Check(byte("_render_text")==1 && byte("_tb_rows")==16 && byte("_bars")==1,"hex view uses styled text rows between the bars");
    Check(row(0)=="  D9 46 61 74 50 61 6B 00    .FatPak.","first row: 8 hex bytes, 4 spaces, the characters");
    for(unsigned r=0;r<16;++r)Check(row(r)==expected(r*8),"every row matches the file");
    unsigned attrs=syms.at("tile_attrs");
    Check(memory->Read(attrs+29)==0x44 && memory->Read(attrs+30)==0x04 && memory->Read(attrs+36)==0x44,"non-printing bytes are dim periods, the rest plain");
    Check(memory->Read(attrs+2)==0x04,"hex digits are plain 4 px cells");
    Check(row(19).find(footer(0))==0 && memory->Read(syms.at("tile_buffer")+19*40+32)==0x81,"footer: address, binary, decimal and the clock");
    Check(selected(0,2),"the first byte's hex digits are highlighted");
    if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // 160x144 RGB565, once DMG has drawn every row
        Frames(core,90);
        std::string path=std::string(dir)+(color?"/hex_cgb.ppm":"/hex_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}
    pad(Right_Key);Check(row(19).find(footer(1))==0 && selected(0,5),"right moves a byte");
    pad(Down_Key);Check(row(19).find(footer(9))==0 && selected(1,5),"down moves a row");
    pad(Left_Key);pad(Up_Key);Check(row(19).find(footer(0))==0 && selected(0,2),"left and up move back");
    pad(Up_Key);pad(Left_Key);Check(row(19).find(footer(0))==0,"the cursor stops at the start");
    unsigned ring=byte("_ring_top");
    for(unsigned i=0;i<16;++i)pad(Down_Key);
    Check(row(19).find(footer(128))==0 && selected(15,2),"down past the last row");
    Check(byte("_ring_top")==((ring+1)&31),"scrolls one row through the ring");
    for(unsigned r=0;r<16;++r)Check(row(r)==expected(8+r*8),"rows after scrolling");
    Check(memory->Read(attrs+15*40+29)==(bytes[128]>=' ' && bytes[128]<='~'?0x04:0x44),"the incoming row has its own styles");
    extended(0x69); // End
    Check(row(19).find(footer(299))==0 && selected(15,11),"End selects the last byte");
    Check(row(15)==expected(296) && row(14)==expected(288),"the last, partial row at the bottom");
    pad(Down_Key);Check(row(19).find(footer(299))==0,"the cursor stops at the end");
    extended(0x6C); // Home
    Check(row(19).find(footer(0))==0 && row(0)==expected(0),"Home goes back to the start");
    extended(0x7A); // Page down
    Check(row(19).find(footer(128))==0 && row(15)==expected(128),"Page down moves 16 rows");
    pad(B_Key);Check(row(19).find(footer(128))==0,"B stays in the viewer");
    pad(Start_Key);
    Check(byte("_render_box_rows")==7,"Start: the viewer's menu");
    pad(B_Key);Frames(core,120);
    Check(row(19).find(footer(128))==0 && row(15)==expected(128),"closing the menu goes on where the view was");
    pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE: the browser lists the folder again
    for(unsigned waited=0;byte("_render_box_top")!=255 && waited<300;++waited)Frames(core,1);
    Frames(core,120); // (BROWSER.MOD loads again, then lists)
    for(unsigned waited=0;byte("_render_box_top")!=255 && waited<300;++waited)Frames(core,1);
    Check(byte("_render_text")==0 && row(18)==" /" && (row(0)+row(1)+row(2)).find("Data.bin")!=std::string::npos,"B returns to the browser");
    unsigned text_row=row(1).find("Text.txt")!=std::string::npos?1:2;
    while(memory->Read(syms.at("_render_sel")+(text_row+1)*2+1)!=0xFF)pad(Down_Key);
    pad(A_Key);Frames(core,120);
    Check(byte("_render_text")==1 && Text(memory,syms.at("_file_name"))=="Text.txt" && row(0)=="hi","a text file still opens in the editor");
    printf("%s hex view of binary files passed\n",color?"CGB":"DMG");
}

// A .tiles file opens TILEVIEW.MOD: the selected tile 8x (each pixel a tile), 2x and 1x beside it,
// a sheet of the tiles below with the selected one inverted; B held and the arrows move a tile. Checked on the screen: every copy shows
// the file's pixel values, 0 as the blank background and 3 as the frame. FATPAK_SCREENSHOT=dir saves it.
static void TileView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-tiles-XXXXXX";Check(mkdtemp(folder),"tiles SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    std::string repo=std::string(image).substr(0,std::string(image).find_last_of('/'))+"/..";
    std::vector<u8> tiles=Read(repo+"/img/ui_font.tiles");Check(tiles.size()==4096,"ui_font.tiles fixture");
    Write(root+"/Font.TILES",tiles);
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"tiles OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto extended=[&](u8 code){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(code);Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,90);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto pixel=[&](unsigned x,unsigned y){return frame[y*160+x];};
    auto value=[&](unsigned t,unsigned x,unsigned y){u8 lo=tiles[t*16+y*2],hi=tiles[t*16+y*2+1];
        return unsigned((lo>>(7-x))&1)|unsigned(((hi>>(7-x))&1)<<1);};
    // screen rows: header, then text rows from 1; zoom at column 2, text rows 1-8; 2x at column 13,
    // rows 4-5; 1x at column 16, row 5; the sheet from column 2, text row 10
    auto check=[&](unsigned t,unsigned first){
        u16 shade[4];bool seen[4]={true,false,false,true};
        shade[0]=pixel(156,130);shade[3]=pixel(19,15); // blank, the frame above the zoom
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){unsigned v=value(t,x,y);
            if(!seen[v]){seen[v]=true;shade[v]=pixel(16+x*8+3,16+y*8+3);}}
        for(unsigned a=0;a<4;++a)for(unsigned b=a+1;b<4;++b)Check(!seen[a]||!seen[b]||shade[a]!=shade[b],"four distinct shades");
        unsigned sx=16+(t-first)%16*8,sy=88+(t-first)/16*8;
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){unsigned v=value(t,x,y);
            for(unsigned dy=0;dy<8;dy+=7)for(unsigned dx=0;dx<8;dx+=7)
                Check(pixel(16+x*8+dx,16+y*8+dy)==shade[v] || (!x && !y),"each pixel 8x, a whole tile (the cursor's framed)");
            Check(pixel(128+x,48+y)==shade[v],"1x copy");
            Check(pixel(104+x*2,40+y*2)==shade[v] && pixel(105+x*2,41+y*2)==shade[v],"2x copy");
            if(seen[3-v])Check(pixel(sx+x,sy+y)==shade[3-v],"the selected tile is inverted in the sheet");} // (a shade the tile lacks wasn't measured)
        if(t+1<256 && (t+1-first)%16){unsigned n=t+1;
            for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)
                if(value(n,x,y)==0||value(n,x,y)==3)Check(pixel(sx+8+x,sy+y)==shade[value(n,x,y)],"the next tile in the sheet as it is");}
    };
    Frames(core,600);
    pad(Down_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    for(unsigned waited=0;row(19).find(" Tile 0/256  $0000")!=0 && waited<400;++waited)Frames(core,1);
    Frames(core,90);
    Check(row(18)==" Font.TILES","tile view header shows the file name");
    Check(row(19).find(" Tile 0/256  $0000")==0 && memory->Read(syms.at("tile_buffer")+19*40+32)==0x81,"footer: tile, count, offset and the clock");
    auto fast=[&](Gameboy_Keys key){core.KeyPressed(B_Key);Frames(core,8);pad(key);core.KeyReleased(B_Key);Frames(core,30);};
    fast(Right_Key);
    Check(row(19).find(" Tile 1/256  $0010")==0,"B held and right select the next tile");
    check(1,0);
    if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // 160x144 RGB565
        std::string path=std::string(dir)+(color?"/tiles_cgb.ppm":"/tiles_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}
    fast(Down_Key);
    Check(row(19).find(" Tile 17/256  $0110")==0,"B held and down move a sheet row");
    check(17,0);
    extended(0x69); // End: the sheet scrolls to show the last row
    Check(row(19).find(" Tile 255/256  $0FF0")==0,"End selects the last tile");
    check(255,160);
    pad(Start_Key);pad(B_Key);Frames(core,120);
    Check(row(19).find(" Tile 255/256  $0FF0")==0,"after the menu, the same tile");
    pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE: the browser lists the folder again
    for(unsigned waited=0;byte("_render_box_top")!=255 && waited<300;++waited)Frames(core,1);
    Frames(core,90);
    Check(byte("_render_text")==0 && row(18)==" /" && (row(0)+row(1)).find("Font.TILES")!=std::string::npos,"B returns to the browser");
    Check(pixel(16+3,48+3)==pixel(156,130) && pixel(156,130)!=pixel(0,0),"blank browser rows replace the tiles, in the theme's paper");
    printf("%s tile view of .tiles files passed\n",color?"CGB":"DMG");
}

// The tile editor (TILEVIEW.MOD and TILETOOL.MOD, modules/tiles.h) on a file of 20 blank tiles: the cursor
// moves a pixel and on into the next tile, A paints (black), the footer marks the edit, B held moves a tile;
// Select opens the tool panel (TILETOOL) under the 8x tile, whose flip shows at once and whose colour closes
// it; FILE > SAVE writes the file (checked byte for byte); an edit then CLOSE asks, and DISCARD EDITS leaves
// the file as saved.
static void TileEdit(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-tedit-XXXXXX";Check(mkdtemp(folder),"tile edit SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    Write(root+"/Edit.tiles",std::vector<u8>(20*16,0));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"tile edit OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && byte("_render_box_top")==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,30);for(unsigned n=0;menu && n<150 && byte("_render_box_top")==255;++n)Frames(core,1);};
    auto until=[&](const char* footer){for(unsigned n=0;row(19).find(footer)!=0 && n<900;++n)Frames(core,1);Frames(core,30);return row(19).find(footer)==0;};
    auto pixel=[&](unsigned x,unsigned y){return frame[y*160+x];};
    auto zoom=[&](unsigned x,unsigned y){return pixel(16+x*8+3,16+y*8+3);}; // a pixel of the 8x tile, inside the cursor's frame
    Frames(core,600);
    pad(Down_Key);
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    Check(until(" Tile 0/20  $0000"),"the editor opens on tile 0");
    u16 white=zoom(1,0),black=pixel(19,15); // a blank pixel, the frame above the 8x tile
    Check(white!=black,"blank and frame shades differ");
    pad(Right_Key);pad(A_Key);
    Check(until(" Tile 0/20  $0000 *"),"A paints: the footer marks the edit");
    Check(zoom(1,0)==black && zoom(2,0)==white,"the pencil's pixel black, the next one blank");
    for(unsigned i=0;i<7;++i)pad(Right_Key);
    Check(until(" Tile 1/20  $0010 *"),"right past the tile's edge: the next tile");
    core.KeyPressed(B_Key);Frames(core,8);pad(Left_Key);core.KeyReleased(B_Key);
    Check(until(" Tile 0/20  $0000 *"),"B held: a tile back");
    pad(Select_Key);
    Check(until(" White"),"Select: the tool panel, its first button named in the footer");
    Check(pixel(40,96)==black,"the panel's separator above its buttons, where the OSK goes");
    if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // 160x144 RGB565: the panel
        std::string path=std::string(dir)+(color?"/tile_panel_cgb.ppm":"/tile_panel_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}
    pad(Down_Key);Check(until(" Flip horizontally"),"down: the second row of buttons");
    pad(A_Key);Frames(core,60);
    Check(zoom(6,0)==black && zoom(1,0)==white,"the flip shows at once");
    pad(Up_Key);Check(until(" White"),"up: the colours again");
    pad(Right_Key);pad(Right_Key);pad(Right_Key);Check(until(" Black"),"right: the next buttons");
    pad(A_Key);
    Check(until(" Tile 0/20  $0000 *"),"a colour closes the panel");
    pad(Start_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // FILE: OPEN AS, INFO, SAVE
    Check(until(" SAVED"),"FILE > SAVE: SAVED in the footer");
    std::vector<u8> saved=Read(root+"/Edit.tiles"),want(20*16,0);want[0]=want[1]=0x02; // tile 0's pixel 6, 0: black
    Check(saved==want,"the file as edited, byte for byte");
    Frames(core,60);Check(row(19).find(" SAVED")==0 || row(19).find(" Tile 0/20  $0000")==0,"no edit mark after saving");
    for(unsigned i=0;i<5;++i)pad(Right_Key);
    pad(A_Key);Check(until(" Tile 0/20  $0000 *"),"another edit");
    pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE
    Check(until(" Unsaved edits") && byte("_render_box_top")!=255,"CLOSE with edits asks first");
    pad(Down_Key);pad(A_Key); // DISCARD EDITS
    for(unsigned n=0;row(18)!=" /" && n<600;++n)Frames(core,1);
    Frames(core,60);
    Check(byte("_render_text")==0 && row(18)==" /","DISCARD EDITS: back to the browser");
    Check(Read(root+"/Edit.tiles")==want,"the file as saved");
    printf("%s tile editor passed\n",color?"CGB":"DMG");
}

// A .gbmap opens MAPVIEW.MOD. The first time, ASM.MOD and LINK.MOD build it into
// /GBCSYS/CACHE/Test.gbmap.cache: the module's wrapper INCLUDEs project.gbp's -P file (constants
// and an RGB macro here) after its -D (the map FAILs without it), then the map and
// map_stamps.gbstamp beside it; names nothing defines (_TestTiles) are 0. It loads
// img/ui_font.tiles and the tiles _TestTiles names (img/maps/test.tiles) and shows chunk 0 from its
// top left on the BG map (ModBackground). Tiles 128 and 129 are solid colours 1 and 2. Checked
// against each other on the screen: the chunk's tile, a tile fill, a tile with a script's extra
// byte, a stamp, a stamp fill, scrolling a tile and running into the east chunk, Start's menu and
// back, the bars over the map (the name, and where the view is in the footer), Full screen without them, Close back to the list in the theme's colours, and the second
// view from the cache. GBC: each object's palette.
// FATPAK_SCREENSHOT=dir saves the first view.
static void MapView(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-map-XXXXXX";Check(mkdtemp(folder),"map SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/img").c_str(),0700);mkdir((root+"/img/maps").c_str(),0700);mkdir((root+"/src").c_str(),0700);
    auto text=[](const std::string& s){return std::vector<u8>(s.begin(),s.end());};
    Write(root+"/project.gbp",text("; the game's build: maps don't take its options (MAPVIEW defines what they need)\n"
        "main   src/main.asm\noutput test.gb\nrgbasm -D TEST -E -P src/beisbol.inc ; like Beisbol's\n"));
    Write(root+"/src/beisbol.inc",text("FAIL \"a map's build doesn't read project.gbp's -P file\"\n"));
    Write(root+"/map_stamps.gbstamp",text("GBStamps:: ;7 bytes\nGBStampBox: ;7 bytes\n  DB 2;width\n  DB 2;height\n"
        ".tiles\n  DB 128, 129\n  DB 129, 128\n.palette\n  DB 130\n"));
    Write(root+"/img/ui_font.tiles",std::vector<u8>(2048,0));
    std::vector<u8> tiles(2048,0);
    for(unsigned y=0;y<8;++y){tiles[y*2]=0xFF;tiles[16+y*2+1]=0xFF;} // 128: colour 1, 129: colour 2
    Write(root+"/img/maps/test.tiles",tiles);
    Write(root+"/Test.gbmap",text(
        "IF DEF(TEST)\n  FAIL \"a map's build doesn't take project.gbp's -D\"\nENDC\n"
        "MapTest:: ;the header, as gbmapeditor writes it\n  DB 0\n  DW MapTestPalettes\n  DW 0\n  DW 0\n"
        "  DW MapTestChunks\n  DW 0\n  DW 0\n  DW 0\n  DW 0\n  DB BANK(_TestTiles)\n  DW _TestTiles\n"
        "  DB BANK(_WorldSpritesTiles)\n  DW _WorldSpritesTiles\n\nMapTestPalettes:\n.background\n"
        "  RGB 31, 31, 31\n  RGB 31, 0, 0\n  RGB 0, 31, 0\n\n  RGB 0, 0, 31\n  RGB 31, 31, 0\n  RGB 0, 31, 31\n\n"
        "  RGB 31, 0, 31\n  RGB 24, 12, 0\n  RGB 0, 12, 24\n\n"
        "  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n"
        "  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n"
        "  RGB 1, 2, 3\n  RGB 1, 2, 3\n  RGB 1, 2, 3\n\n"
        "DEF MAP_TEST_CHUNK_A EQU 0\nDEF MAP_TEST_CHUNK_B EQU 1\n\nMapTestChunks: ;4 bytes\n"
        "  DW MapTestChunkA\n  DW MapTestChunkB\n\n"
        "MapTestChunkA:\n.tile:    DB 0\n.palette: DB 0\n.area:    DB 0\n.north:   DB MAP_TEST_CHUNK_A\n"
        ".east:    DB MAP_TEST_CHUNK_B\n.south:   DB MAP_TEST_CHUNK_A\n.west:    DB MAP_TEST_CHUNK_B\n"
        "  DB MAP_OBJ_TILE_FILL | MAP_COLLISION_NONE ;Floor, 7 bytes\n  DB 2;x1\n  DB 2;y1\n  DB 128;tile\n"
        "  DB 1;palette\n  DB 6;x2\n  DB 4;y2\n"
        "  DB MAP_OBJ_TILE | MAP_COLLISION_SCRIPT ;Sign\n  DB 8\n  DB 1\n  DB 129\n  DB 1\n  DB 0;script\n"
        "  DB MAP_OBJ_STAMP | MAP_COLLISION_NONE\n  DB 10;x\n  DB 5;y\n  DW GBStampBox\n"
        "  DB MAP_OBJ_STAMP_FILL | MAP_COLLISION_NONE\n  DB 2;x1\n  DB 8;y1\n  DW GBStampBox\n  DB 6;x2\n  DB 10;y2\n"
        "  DB 0;terminator\n  DB 0;sprites\nIF 1 != 1\n  WARN \"not read\"\nENDC\n\n"
        "MapTestChunkB:\n.tile:    DB 129\n.palette: DB 2\n.area:    DB 0\n.north:   DB MAP_TEST_CHUNK_B\n"
        ".east:    DB MAP_TEST_CHUNK_A\n.south:   DB MAP_TEST_CHUNK_B\n.west:    DB MAP_TEST_CHUNK_A\n"
        "  DB 0\n  DB 0\n"));
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"map OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto hold=[&](Gameboy_Keys key,unsigned frames){core.KeyPressed(key);Frames(core,frames);core.KeyReleased(key);Frames(core,10);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto cell=[&](unsigned x,unsigned y){return frame[(y*8+3)*160+x*8+3];}; // SCX, SCY 0: the BG map's cells
    auto viewing=[&](unsigned limit){ // the module's view on the BG map, after its boxes: the frames it took
        unsigned waited=0;
        while(!(byte("_module_busy") && byte("_render_background")) && waited<limit){Frames(core,1);++waited;}
        Frames(core,120);return waited;}; // ModBackground(1) comes before the tiles and cells are drawn
    std::string cache=root+"/GBCSYS/CACHE/Test.gbmap.cache";
    Frames(core,600);
    u16 paper=frame[130*160+156];
    for(unsigned i=0;i<5;++i)pad(Down_Key); // GBCSYS, img, src, map_stamps.gbstamp, project.gbp, Test.gbmap
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
    if(viewing(6000)>=6000){ // what's on the screen instead
        for(unsigned r=0;r<20;++r)fprintf(stderr,"row %u: %s\n",r,row(r).c_str());
        for(unsigned l=0;l<8;++l)fprintf(stderr,"box %u: %s\n",l,Text(memory,syms.at("tile_buffer")+20*40+l*20).c_str());
        fprintf(stderr,"busy %u box %u status %u\n",byte("_module_busy"),byte("_render_box_top"),byte("_module_status"));}
    Check(byte("_render_background"),"the map is built and shown");
    if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // 160x144 RGB565
        std::string path=std::string(dir)+(color?"/map_cgb.ppm":"/map_dmg.ppm");
        FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}
    auto inked=[&](unsigned y0){unsigned n=0;for(unsigned y=y0;y<y0+8;++y)for(unsigned x=8;x<80;++x)n+=frame[y*160+x]!=frame[y0*160+159];return n;}; // text in a bar
    auto barsShown=[&](){return byte("render_event_count")==2 && inked(0)>20 && inked(136)>20;};
Check(barsShown() && row(18)==" Test.gbmap" && row(19).find(" chunk 0  10,9 ")==0 && row(19).find("Select")==std::string::npos,"the bars over the map: its name, the cursor's tile (a v1 map: no tool)");
    struct stat built;Check(!stat(cache.c_str(),&built) && built.st_size==32768,"the image is cached in /GBCSYS/CACHE");
    u16 base=cell(0,1),fill=cell(2,2),sign=cell(8,1),stamp1=cell(10,5),stamp2=cell(11,5);
    auto drawn=[&](unsigned dx){ // chunk A's objects dx tiles left of where they are
        Check(base!=fill && base!=sign && fill!=sign,"the chunk's tile, a tile fill and a tile differ");
        for(unsigned y=2;y<4;++y)for(unsigned x=2;x<6;++x)Check(cell(x-dx,y)==fill,"the tile fill covers [2,6) x [2,4)");
        Check(cell(6-dx,2)==base && cell(2-dx,4)==base && cell(9-dx,1)==base,"and nothing past it");
        Check(cell(10-dx,6)==stamp2 && cell(11-dx,6)==stamp1 && stamp1!=stamp2 && cell(12-dx,5)==base && cell(10-dx,7)==base,"a 2x2 stamp");
        for(unsigned y=8;y<10;++y)for(unsigned x=2;x<6;++x)Check(cell(x-dx,y)==((x+y)&1?stamp2:stamp1),"a stamp fill repeats it over [2,6) x [8,10)");
        Check(cell(6-dx,8)==base && cell(2-dx,10)==base,"the fill stops at its end");};
    drawn(0);
    if(color)Check(stamp1!=fill && stamp2!=sign,"GBC: the stamp's palette, not the fill's");
    else Check(stamp1==fill && stamp2==sign,"DMG: colours 1 and 2 are the same greys everywhere");
    auto scx=[&](){return unsigned(memory->Read(0xFF43));};
    auto mapcell=[&](unsigned x,unsigned y){return frame[(y*8+3)*160+x*8+3-scx()];}; // map tile x (0-63: 32 on are chunk B), y; SCY 0
    for(unsigned i=0;i<9;++i)pad(Right_Key); // the cursor a tile a press (milestone 5's canvas), the view following
    Check(row(19).find(" chunk 0  19,9 ")==0,"right moves the cursor a tile a press: the footer says where");
    Check(scx()==16 && mapcell(2,2)==fill && mapcell(6,2)==base && mapcell(1,2)==base,"the view follows, the cursor two tiles from its side");
    core.KeyPressed(B_Key);Frames(core,4);for(unsigned i=0;i<8;++i)pad(Right_Key);core.KeyReleased(B_Key);Frames(core,10);
    Check(row(19).find(" chunk 1  3,9 ")==0,"B held runs: two tiles a press, into the east chunk");
    Check(scx()==144 && mapcell(32,1)==stamp2 && mapcell(32,16)==stamp2 && mapcell(31,1)==base,"the east chunk from column 32: its tile, 129, in its palette, 2");
    unsigned ran=scx();
    std::vector<u16> seen(frame.begin(),frame.end());
    auto same=[&](unsigned y0,unsigned y1){for(unsigned i=y0*160;i<y1*160;++i)if(frame[i]!=seen[i])return false;return true;};
    // the host's menu over the map: its scroll snapped to the tiles (k pixels back: the map k to the right)
    auto shifted=[&](unsigned y0,unsigned y1,unsigned k){for(unsigned y=y0;y<y1;++y)for(unsigned x=k;x<160;++x)
        if(frame[y*160+x]!=seen[y*160+x-k])return false;return true;};
    auto menuShown=[&](){ // GBC: the host's box over the map (rows 5-11); DMG: over the text, the map has every tile
        unsigned k=ran&7;
        auto corner=[&](){unsigned x0=byte("_render_box_x"),y0=byte("_render_box_top")*8;bool ink=false; // the top left cell: the border, not the map
            for(unsigned y=y0;y<y0+8;++y)for(unsigned x=x0;x<x0+4;++x)ink|=frame[y*160+x]!=seen[y*160+x-k];return ink;};
        return byte("_render_box_top")!=255 && (color ? byte("_render_background") && scx()==ran-k && shifted(8,40,k) && shifted(96,136,k) &&
            !shifted(60,84,k) && corner() : !byte("_render_background"));};
    auto boxText=[&](){std::string box;for(unsigned l=0;l<8;++l)box+=Text(memory,syms.at("tile_buffer")+20*40+l*20)+"|";return box;};
    pad(Start_Key);
    Check(menuShown(),color?"Start: the host's menu over the map":"Start: the host's menu over its text");
    Check(byte("_bars")==1 && row(18)==" Test.gbmap" && row(19).find(" chunk 1  3,9 ")==0,"with the bars: the name in the header, the cursor's tile in the footer");
    Check(boxText().find(" FILE| EDIT| SETTINGS| HELP| CLOSE|")==0,"the menu: FILE, EDIT, SETTINGS, HELP, CLOSE");
    pad(A_Key);Check(boxText().find(" REBUILD| OPEN AS| INFO|")==0 && (!color || byte("_render_background")),"FILE: REBUILD, OPEN AS, INFO, over the map");
    pad(B_Key);pad(Down_Key);pad(A_Key);Check(boxText().find(" UNDO| REDO| DELETE|")==0,"EDIT: UNDO, REDO, DELETE (a v1 map: they do nothing)");
    pad(B_Key);pad(B_Key);viewing(3000); // B back to the menu, B again closes it
    Check(byte("_render_background") && scx()==ran && same(8,136),"and back to the map where it was, as it was");
    pad(Start_Key);pad(Start_Key);viewing(3000);
    Check(byte("_render_background") && scx()==ran && barsShown(),"Start closes it too, the bars still over the map");
    auto fullScreen=[&](){pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // SETTINGS
        Check(Text(memory,syms.at("tile_buffer")+20*40)==" FULL SCREEN","SETTINGS starts with FULL SCREEN");
        pad(A_Key);Frames(core,60);};
    fullScreen();
    Check(byte("_render_background") && scx()==ran && !byte("render_event_count") && cell(0,0)==cell(0,1) && cell(0,17)==cell(0,1),"Full screen: the map without the bars");
    Check(byte("_bars_on")==0,"saved as the FULL SCREEN setting");
    fullScreen();
    Check(scx()==ran && barsShown() && byte("_bars_on")==1,"Full screen again: the bars back");
    const unsigned STATUS_ROW=19;
    for(unsigned i=0;i<24;++i){ // the clock's minute ticking while the view scrolls: the footer redrawn just after VBlank
        core.KeyPressed(i&1?Left_Key:Right_Key); // (WaitFrame's FooterTick), by HBlank DMA on GBC, while columns are drawn
        for(unsigned f=0;f<4+i%5;++f){ // a changed footer at the tick, as a new minute is
            memory->Write(syms.at("tile_buffer")+STATUS_ROW*40+1,f&1?'C':'c');memory->Write(syms.at("_footer_ready"),0);Frames(core,1);}
        core.KeyReleased(i&1?Left_Key:Right_Key);Frames(core,2);}
    Frames(core,30);
    {const u8* bank0=memory->GetVRAMBank0();const u8* font=color?memory->GetVRAMBank1():bank0;
     Check(!memcmp(bank0+0x800,tiles.data(),2048),"the map's tiles are untouched by the bars' rows ($8800, bank 0)");
     bool blank=true;for(unsigned i=0;i<2048;++i)blank&=font[0x1000+i]==0;
     Check(blank,"and so are the font's ($9000, bank 1 on GBC)");}
    ran=scx(); // where the steps left it
    pad(B_Key);Frames(core,30);
    Check(byte("_module_busy") && byte("_render_background") && scx()==ran,"B alone stays on the map");
    auto esc=[&](){core.QueuePS2KeyboardScanCode(0x76);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x76);Frames(core,60);};
    seen.assign(frame.begin(),frame.end());
    esc();Check(menuShown(),"Escape opens the menu, like Start");
    auto kbd=[&](const char* w){fprintf(stderr,"%s: ints %u errs %u bufw %u bufr %u evw %u evr %u box %u busy %u\n",w,byte("kb_interrupt_count"),byte("kb_error_count"),byte("kb_buffer_write"),byte("kb_buffer_read"),byte("kb_event_write"),byte("kb_event_read"),byte("_render_box_top"),byte("_module_busy"));};
    esc();viewing(3000); // DMG: the map drawn again
    Check(byte("_render_background") && scx()==ran && barsShown(),"and closes it");
    auto close=[&](){pad(Start_Key);pad(Up_Key);pad(A_Key);}; // CLOSE
    close();
    for(unsigned waited=0;(byte("_module_busy") || byte("_render_box_top")!=255) && waited<300;++waited)Frames(core,1);
    Frames(core,90);
    Check(byte("_bars")==1 && row(18)==" /" && row(5)==" Test.gbmap","Close returns to the browser");
    Check(frame[130*160+156]==paper && memory->Read(0xFF43)==0,"in the theme's paper again, unscrolled");
    core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key); // again: from the cache
    viewing(3000);
    struct stat again;Check(!stat(cache.c_str(),&again) && again.st_mtime==built.st_mtime,"the second view reads the cache, not a build");
    Check(cell(0,1)==base && cell(2,2)==fill && cell(11,5)==stamp2,"the same map");
    pad(Start_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // FILE > SAVE: a v1 map can't
    for(unsigned waited=0;boxText().find("Old map format:")==std::string::npos && waited<600;++waited)Frames(core,1);
    Check(boxText().find("Old map format:")!=std::string::npos && boxText().find("can't save it")!=std::string::npos,"SAVE on a v1 map: it's the old format");
    pad(A_Key);viewing(3000);
    Check(byte("_render_background") && cell(0,1)==base && cell(2,2)==fill,"and the map again");
    close();Frames(core,90);
    printf("%s map view of .gbmap files passed\n",color?"CGB":"DMG");
}

// Milestone 1's device timing (notes/MAP_EDITOR.md), not in the suite: FATPAK_ONLY=maptiming BEISBOL=../beisbol/beisbolgb.
// Frames from opening Beisbol's maps until they're shown: v1 (beisbolgb's git HEAD~ copy, if BEISBOL_V1 names
// its folder) and v2 through ASM.MOD (the v2 map behind 4 KiB of comments: MAPVIEW.MOD doesn't see MAP_BEGIN
// and builds it as a v1 map), and v2 through MAPLOAD.MOD.
static void MapTiming(const char* image,const char* symbols,const char* data,bool color) {
    const char* beisbol=getenv("BEISBOL");Check(beisbol,"BEISBOL names beisbolgb");
    const char* v1=getenv("BEISBOL_V1");
    const char* only=getenv("MAP_TIMING_MAP");
    std::string name=only?only:"Overworld.gbmap";
    auto text=[](const std::string& s){return std::vector<u8>(s.begin(),s.end());};
    auto run=[&](const std::string& what,const std::vector<u8>& map){
        char folder[]="/tmp/fatpak-maptime-XXXXXX";Check(mkdtemp(folder),"map timing SD");
        std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
        Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
        mkdir((root+"/src").c_str(),0700);mkdir((root+"/maps").c_str(),0700);
        for(const char* inc:{"map_format.inc","map_loader.inc"})Write(root+"/src/"+inc,Read(std::string(beisbol)+"/src/"+inc));
        Write(root+"/maps/map_stamps.gbstamp",Read(std::string(beisbol)+"/maps/map_stamps.gbstamp"));
        Write(root+"/maps/"+name,map);
        GearboyCore core;core.Init();core.SetEverdriveFolder(folder);
        Check(core.LoadROM(image,!color),"map timing OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto byte=[&](const char* n){return memory->Read(syms.at(n));};
        auto press=[&](Gameboy_Keys key){core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);};
        Frames(core,600);
        press(Down_Key);press(Down_Key);press(A_Key); // GBCSYS, maps, src: into maps
        Frames(core,120);press(Down_Key); // map_stamps.gbstamp, the map (.. first? the list from the top)
        unsigned waited=0;
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        while(!(byte("_module_busy") && byte("_render_background") && byte("_render_box_top")==255) && waited<400000){Frames(core,1);++waited;}
        fprintf(stderr,"%s %s %s: %u frames (%.1f s)%s\n",color?"CGB":"DMG",name.c_str(),what.c_str(),waited+4,(waited+4)/59.73,waited>=400000?" (gave up)":"");
    };
    std::vector<u8> map=Read(std::string(beisbol)+"/maps/"+name);
    std::string padded;for(unsigned i=0;i<80;++i)padded+="; (padding: MAPVIEW.MOD looks for MAP_BEGIN in the first 4 KiB) .......\n";
    std::vector<u8> hidden=text(padded);hidden.insert(hidden.end(),map.begin(),map.end());
    run("v2, MAPLOAD.MOD",map);
    run("v2, ASM.MOD",hidden);
    if(v1)run("v1, ASM.MOD",Read(std::string(v1)+"/"+name));
}

// A v2 .gbmap (beisbolgb's src/map_format.inc) in the map editor, on a FAT32 image (GEARBOY_SD_IMAGE: the
// folder mirror doesn't rename or delete): MAPVIEW.MOD sees MAP_BEGIN and MAPLOAD.MOD reads it into its
// document and builds the image from the records (no ASM.MOD: no cache, no project.gbp), which MAPVIEW.MOD
// shows as it would the v1 map of MapView. FILE: REBUILD, OPEN AS, INFO, SAVE, SAVE AS, REVERT. SAVE writes
// it through Test.gbmap.tmp, the old one Test.gbmap.bak, MAP_REVISION raised; SAVE again (the card's entry
// the one the first save left, so not "changed on card"); REVERT reads it again; SAVE AS Test2.gbmap, which
// is the map from then on. Then the card on the PC: each file as saved, no .tmp.
static void MapEdit(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-mapedit-XXXXXX";Check(mkdtemp(folder),"map edit SD");
    std::string root(folder),card=root+"/card",img=root+"/sd.img",out=root+"/out";
    mkdir(card.c_str(),0700);mkdir((card+"/GBCSYS").c_str(),0700);InstallModules(card,data);
    Write(card+"/GBCSYS/EDITOR.DAT",Read(data));
    mkdir((card+"/img").c_str(),0700);mkdir((card+"/img/maps").c_str(),0700);
    auto text=[](const std::string& s){return std::vector<u8>(s.begin(),s.end());};
    Write(card+"/map_stamps.gbstamp",text("GBStamps:: ;7 bytes\nGBStampBox: ;7 bytes\n  DB 2;width\n  DB 2;height\n"
        ".tiles\n  DB 128, 129\n  DB 129, 128\n.palette\n  DB 130\n"));
    {std::string repo=std::string(image).substr(0,std::string(image).find_last_of('/'))+"/.."; // FatPak's font: the overlay's letters
     std::vector<u8> font=Read(repo+"/img/ui_font.tiles");font.resize(2048);Write(card+"/img/ui_font.tiles",font);}
    std::vector<u8> tiles(2048,0);
    for(unsigned y=0;y<8;++y){tiles[y*2]=0xFF;tiles[16+y*2+1]=0xFF;} // 128: colour 1, 129: colour 2
    Write(card+"/img/maps/test.tiles",tiles);
    const std::string map=
        "INCLUDE \"src/map_format.inc\"\n"
        "\n"
        "  MAP_BEGIN Test, _TestTiles, _WorldSpritesTiles\n"
        "  MAP_REVISION 1\n"
        "\n"
        "  BG_PALETTE     31,31,31, 31,0,0, 0,31,0\n"
        "  BG_PALETTE     0,0,31, 31,31,0, 0,31,31\n"
        "  BG_PALETTE     31,0,31, 24,12,0, 0,12,24\n"
        "  BG_PALETTE     1,2,3, 1,2,3, 1,2,3\n"
        "  BG_PALETTE     1,2,3, 1,2,3, 1,2,3\n"
        "  BG_PALETTE     1,2,3, 1,2,3, 1,2,3\n"
        "  BG_PALETTE     1,2,3, 1,2,3, 1,2,3\n"
        "  BG_PALETTE     1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "  SPRITE_PALETTE 1,2,3, 1,2,3, 1,2,3\n"
        "\n"
        "  TEXTS\n"
        "  TEXT HI, \"Hi\"\n"
        "\n"
        "  DOORS\n"
        "\n"
        "  CHUNKS 2\n"
        "\n"
        "  CHUNK A, 0, 0, 0, A, B, A, B\n"
        "  TILE_FILL  NONE, 2, 2, 6, 4, 128, 1 ;Floor\n"
        "  TILE       SCRIPT, 8, 1, 129, 1, 0 ;Sign\n"
        "  STAMP      NONE, 10, 5, GBStampBox\n"
        "  STAMP_FILL NONE, 2, 8, 6, 10, GBStampBox\n"
        "  SPRITES\n"
        "  CHUNK_END\n"
        "\n"
        "  CHUNK B, 129, 2, 0, B, A, B, A\n"
        "  SPRITES\n"
        "  CHUNK_END\n"
        "\n"
        "  SCRIPTS\n"
        "\n"
        "  ITEMS\n"
        "\n"
        "  AREAS 0\n"
        "\n"
        "  TILE_ANIMS\n"
        "\n"
        "  MAP_END\n"
        ;
    auto revision=[&](unsigned n){std::string s=map;size_t at=s.find("MAP_REVISION 1");return s.replace(at,14,"MAP_REVISION "+std::to_string(n));};
    Write(card+"/Test.gbmap",text(map));
    Write(card+"/New.gbmap",{}); // (empty: a new map's template)
    auto shell=[&](const std::string& command){Check(!system(command.c_str()),command.c_str());};
    shell("mkfs.vfat -F 32 -s 1 -C '"+img+"' 131072 >/dev/null"); // (the list in directory order: copied in this one)
    for(const char* name:{"GBCSYS","img","map_stamps.gbstamp","Test.gbmap","New.gbmap"})shell("mcopy -s -i '"+img+"' '"+card+"/"+name+"' ::/");
    setenv("GEARBOY_SD_IMAGE",img.c_str(),1);
    {
        GearboyCore core;core.Init();core.SetPS2KeyboardEnabled(true);
        Check(core.LoadROM(image,!color),"map edit OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
        auto byte=[&](const char* name){return memory->Read(syms.at(name));};
        auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,60);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
        auto key=[&](u8 code){core.QueuePS2KeyboardScanCode(code);Frames(core,4);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,30);};
        auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i)s+=char(memory->Read(syms.at("tile_buffer")+n*40+i));
            while(!s.empty() && s.back()==' ')s.pop_back();return s;};
        auto cell=[&](unsigned x,unsigned y){return frame[(y*8+3)*160+x*8+3];};
        auto boxText=[&](){std::string box;for(unsigned l=0;l<8;++l)box+=Text(memory,syms.at("tile_buffer")+20*40+l*20)+"|";return box;};
        auto viewing=[&](unsigned limit){
            unsigned waited=0;
            while(!(byte("_module_busy") && byte("_render_background") && byte("_render_box_top")==255) && waited<limit){Frames(core,1);++waited;}
            Frames(core,120);return waited;};
        auto boxSays=[&](const char* what,unsigned limit){ // frames until a box says what (limit: it didn't)
            unsigned waited=0;
            while(boxText().find(what)==std::string::npos && waited<limit){Frames(core,1);++waited;}
            if(waited>=limit)fprintf(stderr,"box: %s\n",boxText().c_str());
            return waited;};
        auto drawn=[&](){u16 base=cell(0,1),fill=cell(2,2),sign=cell(8,1),stamp1=cell(10,5),stamp2=cell(11,5);
            bool ok=base!=fill && base!=sign && fill!=sign && stamp1!=stamp2 && cell(6,2)==base && cell(5,3)==fill &&
                cell(10,6)==stamp2 && cell(11,6)==stamp1 && cell(12,5)==base && cell(2,8)==stamp1 && cell(3,8)==stamp2 && cell(6,8)==base;
            return ok && (!color || stamp1!=fill);};
        auto shot=[&](const char* name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){
            std::string path=std::string(dir)+"/edit_"+name+(color?"_cgb.ppm":"_dmg.ppm");
            FILE* f=fopen(path.c_str(),"wb");fprintf(f,"P6 160 144 255\n");
            for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
            fclose(f);}};
        auto file=[&](unsigned item){pad(Start_Key);pad(A_Key);for(unsigned i=0;i<item;++i)pad(Down_Key);pad(A_Key);};
        Frames(core,600);
        for(unsigned i=0;i<3;++i)pad(Down_Key); // GBCSYS, img, map_stamps.gbstamp, Test.gbmap
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        unsigned took=viewing(6000);
        if(took>=6000){fprintf(stderr,"busy %u box %u status %u: %s\n",byte("_module_busy"),byte("_render_box_top"),byte("_module_status"),boxText().c_str());
            for(unsigned r=0;r<20;++r)fprintf(stderr,"row %u: %s\n",r,row(r).c_str());}
        Check(byte("_render_background") && drawn(),"a v2 map: read, its image built from the records, shown as a v1 map's");
        fprintf(stderr,"%s v2 map: viewed after %u frames\n",color?"CGB":"DMG",took);
        Check(row(18)==" Test.gbmap" && row(19).find(" chunk 0  10,9  Select")==0,"the bars: its name, the cursor's tile, the tool");
        pad(Start_Key);pad(A_Key);
        Check(boxText().find(" REBUILD| OPEN AS| INFO| SAVE| SAVE AS| REVERT|")==0,"FILE: REBUILD, OPEN AS, INFO, SAVE, SAVE AS, REVERT");
        pad(B_Key);pad(B_Key);viewing(3000);
        file(3);took=boxSays("SAVED",3000);
        Check(took<3000,"FILE > SAVE: SAVED");
        fprintf(stderr,"%s v2 map: saved after %u frames\n",color?"CGB":"DMG",took);
        pad(A_Key);viewing(3000);Check(drawn(),"and the map again");
        file(3);Check(boxSays("SAVED",3000)<3000,"SAVE again: the card's entry is the one it saved");
        pad(A_Key);viewing(3000);
        file(5);took=viewing(3000);
        if(!drawn())shot("revert");
        Check(drawn(),"REVERT: read again and shown");
        file(4);Frames(core,120);
        for(unsigned i=0;i<6;++i)key(0x66); // NAME.MOD: Test.gbmap less .gbmap
        for(u8 code:{0x1E,0x49,0x34,0x32,0x3A,0x1C,0x4D})key(code); // 2.gbmap
        key(0x5A);
        Check(boxSays("SAVED",3000)<3000,"SAVE AS Test2.gbmap: SAVED");
        pad(A_Key);viewing(3000);Check(drawn(),"the map again");
        file(3);Check(boxSays("SAVED",3000)<3000,"SAVE: now Test2.gbmap");
        pad(A_Key);viewing(3000);
        // the editor (milestones 5 and 6): the cursor sprite, picking, EDIT's DELETE and UNDO, the panel, a tile placed
        auto sprite=[&](unsigned n,unsigned what){return memory->Read(0xC100+n*4+what);}; // OAM_BUFFER: y, x, tile
        Check(sprite(39,0)==9*8+16 && sprite(39,1)==10*8+8 && sprite(39,2)==127,"the cursor mid view");
        pad(Left_Key);pad(Left_Key);for(unsigned i=0;i<8;++i)pad(Up_Key);
        Check(row(19).find(" chunk 0  8,1")==0 && row(19).find("Select")!=std::string::npos,"the d-pad moves it: the footer says where, and the tool");
        Check(sprite(39,0)==1*8+16 && sprite(39,1)==8*8+8,"the view stays: chunk A links north to itself");
        pad(A_Key);Frames(core,30);
        Check(sprite(34,0)==1*8+16 && sprite(34,1)==8*8+8 && sprite(34,2)==125,"A picks the sign: its corners");
        auto edit=[&](unsigned item){pad(Start_Key);pad(Down_Key);pad(A_Key);
            Check(boxText().find(" UNDO| REDO| DELETE|")==0,"EDIT: UNDO, REDO, DELETE");
            for(unsigned i=0;i<item;++i)pad(Down_Key);pad(A_Key);viewing(3000);};
        u16 sign=cell(8,1);
        edit(2);
        Check(cell(8,1)==cell(0,1) && cell(2,2)!=cell(0,1) && row(18)==" *Test2.gbmap","EDIT > DELETE: the sign's gone, the rest drawn, edits not saved (*)");
        edit(0);
        Check(cell(8,1)==sign && row(18)==" Test2.gbmap","EDIT > UNDO: it's back, nothing to save");
        pad(Select_Key);Frames(core,60);
        Check(row(19).find(" Select ")==0,"Select: the panel, its highlight on A's tool");
        pad(Up_Key);Check(row(19).find(" Tile 128 ")==0,"the tile tool's button: its tile");
        pad(A_Key);viewing(600);
        for(unsigned i=0;i<4;++i)pad(Right_Key);
        Check(row(19).find(" chunk 0  12,1  Tile")==0,"the tile tool, the cursor moved");
        pad(A_Key);viewing(3000);
        Check(cell(12,1)!=cell(0,1) && row(18)==" *Test2.gbmap","A: a tile placed");
        file(3);Check(boxSays("SAVED",3000)<3000,"SAVE the edit");
        pad(A_Key);viewing(3000);Check(row(18)==" Test2.gbmap","saved: no *");
        pad(Right_Key);pad(A_Key);viewing(3000);Check(cell(13,1)!=cell(0,1),"another tile");
        // milestone 7: the panel's second page, the collision tool, the overlay
        u16 floor=cell(2,2),placed=cell(12,1); // (collision NONE)
        pad(Select_Key);Frames(core,60);pad(Down_Key);
        for(unsigned i=0;i<8;++i)pad(Right_Key);
        Check(row(19).find(" More tools ")==0,"the panel's PAGE button");
        pad(A_Key);Frames(core,30);pad(Up_Key); // (Chunk, above PAGE)
        for(unsigned i=0;i<8;++i)pad(Left_Key);
        Check(row(19).find(" Collision solid ")==0,"page 2: the collision tool, its collision");
        pad(Right_Key);pad(Right_Key);
        for(unsigned i=0;i<3;++i){pad(A_Key);Frames(core,10);} // solid, water, door, text
        Check(row(19).find(" Collision text ")==0,"the next collision: text");
        for(unsigned i=0;i<3;++i)pad(Right_Key);
        Check(row(19).find(" Number 0 HI ")==0,"a text's number: its TEXT's name");
        pad(A_Key);Frames(core,10);
        Check(row(19).find(" Number 0 HI ")==0,"the next number: round the map's one TEXT");
        for(unsigned i=0;i<5;++i)pad(Left_Key);
        pad(A_Key);viewing(600);
        Check(row(19).find(" chunk 0  13,1  Collision")==0,"the collision tool");
        pad(A_Key);pad(A_Key);viewing(3000); // its corners: one cell
        pad(Select_Key);Frames(core,60);pad(Down_Key);
        for(unsigned i=0;i<7;++i)pad(Right_Key);
        Check(row(19).find(" Collision overlay ")==0,"the overlay's button");
        pad(A_Key);viewing(3000);
        pad(Down_Key);pad(Down_Key);Frames(core,10); // (the cursor off 13,1)
        if(cell(8,1)==sign || cell(13,1)==placed || getenv("FATPAK_SHOT_ALL"))shot("overlay");
        Check(cell(8,1)!=sign && cell(2,2)==floor && cell(12,1)==placed && cell(13,1)!=placed,
            "the overlay: the sign's SCRIPT and the new TEXT cell lettered, the rest as drawn"); // (13,1: the selection's corners over it)
        // the chunk box (MAPCHUNK.MOD): a new chunk north of A, linked back
        auto chunkBox=[&](){pad(Select_Key);Frames(core,60);for(unsigned i=0;i<8;++i)pad(Right_Key); // (from the collision tool)
            Check(row(19).find(" Chunk")==0,"the panel's chunk button");pad(A_Key);return boxSays("New chunk",600)<600;};
        Check(chunkBox() && boxText().find(" A| Tile 0| Palette 0| N A| E B| S A| W B| New chunk|")==0,"the chunk box: chunk A's values");
        for(unsigned i=0;i<6;++i)pad(Down_Key);
        pad(A_Key);
        Check(boxText().find("| New chunk: CHUNK_2|")!=std::string::npos,"New chunk: its name");
        for(unsigned i=0;i<4;++i)pad(Up_Key);
        pad(Left_Key);
        Check(boxText().find("| N CHUNK_2|")!=std::string::npos,"north: the new chunk");
        pad(A_Key);
        Check(boxSays("LINK BACK",600)<600 && boxText().find("LINK BACK|ONE WAY|")==0,"link back offered");
        pad(A_Key);viewing(3000);
        Check(chunkBox() && boxText().find("| N CHUNK_2|")!=std::string::npos,"the box again: the link set");
        // its Doors line (MAPDOOR.MOD): a new door to CHUNK_2, the collision tool's door then
        pad(Up_Key);pad(Up_Key);pad(A_Key);
        Check(boxSays("Facing",600)<600 && boxText().find(" New door| Map Test| Chunk A| X 16| Y 16| Facing down|")==0,"Doors: a new door's box");
        pad(Down_Key);pad(Down_Key);pad(Right_Key);pad(Right_Key);
        Check(boxText().find("| Chunk CHUNK_2|")!=std::string::npos,"the door's chunk: CHUNK_2");
        pad(A_Key);viewing(3000);
        Check(chunkBox(),"the chunk box again");
        pad(Up_Key);pad(Up_Key);pad(A_Key);
        Check(boxSays("Facing",600)<600 && boxText().find(" Door 0 CHUNK_2| Map Test| Chunk CHUNK_2|")==0,"the door set, the panel's door");
        pad(B_Key);viewing(3000);
        // the name's line: to CHUNK_2 (only a link or a door leads there)
        Check(chunkBox(),"the chunk box: to go to another chunk");
        pad(Up_Key);pad(Right_Key);pad(Right_Key);
        Check(boxText().find(" CHUNK_2|")==0,"the name's line: CHUNK_2");
        pad(A_Key);viewing(3000);
        Check(row(19).find(" chunk 2  10,9")==0,"A on it: the view at CHUNK_2");
        pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE
        Check(boxSays("KEEP EDITING",600)<600 && boxText().find("SAVE|DISCARD EDITS|KEEP EDITING|")==0,"CLOSE with edits: SAVE, DISCARD EDITS, KEEP EDITING"); // (its last line: drawn)
        pad(Down_Key);pad(A_Key);
        for(unsigned waited=0;(byte("_module_busy") || byte("_render_box_top")!=255) && waited<300;++waited)Frames(core,1);
        Frames(core,90);
        Check(row(18)==" /","DISCARD EDITS: the browser");
        // an empty map: the template (MAPCHUNK.MOD's), not saved till SAVE
        for(unsigned i=0;i<8;++i)pad(Up_Key);
        for(unsigned i=0;i<4;++i)pad(Down_Key); // (the fifth in directory order)
        core.KeyPressed(A_Key);Frames(core,4);core.KeyReleased(A_Key);
        took=viewing(6000);
        if(!(took<6000 && row(18)==" *New.gbmap"))fprintf(stderr,"template: took %u [%s] [%s] box %s\n",took,row(18).c_str(),row(19).c_str(),boxText().c_str());
        Check(took<6000 && row(18)==" *New.gbmap" && row(19).find(" chunk 0  10,9  Select")==0,"an empty map: the template, unsaved");
        pad(Start_Key);pad(Up_Key);pad(A_Key); // CLOSE
        Check(boxSays("KEEP EDITING",600)<600,"the template: CLOSE asks");
        pad(Down_Key);pad(A_Key);
        for(unsigned waited=0;(byte("_module_busy") || byte("_render_box_top")!=255) && waited<300;++waited)Frames(core,1);
        Frames(core,90);
    }
    unsetenv("GEARBOY_SD_IMAGE");
    mkdir(out.c_str(),0700);shell("mcopy -s -n -i '"+img+"' ::/ '"+out+"/'");
    auto read=[&](const std::string& name){std::vector<u8> v=Read(out+"/"+name);return std::string(v.begin(),v.end());};
    Check(read("Test.gbmap")==revision(3) && read("Test.gbmap.bak")==revision(2),"Test.gbmap: two saves, MAP_REVISION 3, the first's its .bak");
    std::string edited=revision(6);edited.insert(edited.find("  SPRITES\n"),"  TILE       NONE, 12, 1, 128, 0\n");
    Check(read("Test2.gbmap")==edited && read("Test2.gbmap.bak")==revision(5),"Test2.gbmap: SAVE AS (4), SAVE (5), the tile placed and saved (6)");
    Check(read("New.gbmap").empty(),"New.gbmap: discarded, still empty");
    struct stat st;Check(stat((out+"/Test.gbmap.tmp").c_str(),&st) && stat((out+"/Test2.gbmap.tmp").c_str(),&st),"no .tmp left");
    printf("%s map editor passed\n",color?"CGB":"DMG");
}

// FILE > OPEN AS forces a view, DELETE asks first and removes files and empty folders only, and A
// on the info page opens the file. Deletions are checked in the OS's own listing: Gearboy's
// VirtualFat copies new and changed files to the host folder but doesn't remove deleted ones.
static void FileMenu(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-filemenu-XXXXXX";Check(mkdtemp(folder),"file menu SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Empty").c_str(),0700);mkdir((root+"/Full").c_str(),0700);Write(root+"/Full/In.txt",{'x'});
    Write(root+"/Text.txt",{'h','i','\n'});Write(root+"/Gone.txt",{'b','y','e'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);
    Check(core.LoadROM(image,!color),"file menu OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto listed=[&](const std::string& name){for(unsigned r=0;r<16;++r)if(row(r)==" "+name)return int(r);return -1;};
    auto select=[&](const std::string& name){ // from the top of the list
        int r=listed(name);Check(r>=0,"entry listed");
        for(unsigned i=0;i<16;++i)pad(Up_Key);
        for(int i=0;i<r;++i)pad(Down_Key);};
    auto line=[&](unsigned n){return Text(memory,syms.at("tile_buffer")+20*40+n*20);};
    auto file=[&](unsigned item){pad(Start_Key);pad(A_Key);for(unsigned i=0;i<item;++i)pad(Down_Key);pad(A_Key);};
    auto wait=[&](const char* text,unsigned footer){for(unsigned w=0;row(footer?19:0).find(text)==std::string::npos && w<400;++w)Frames(core,1);Frames(core,30);};
    Frames(core,600);
    select("Text.txt");file(1);pad(Down_Key);pad(A_Key); // OPEN AS > HEX
    wait(" $000000",1);
    Check(row(0).find("  68 69 0A")==0 && byte("_tb_rows")==16,"OPEN AS HEX shows a text file in hex");
    pad(B_Key);Frames(core,60);Check(row(0).find("  68 69 0A")==0,"B stays in the viewer");
    pad(Start_Key);pad(A_Key);Check(line(0)==" OPEN AS" && line(1)==" INFO" && byte("_render_box_rows")==4,"a viewer's FILE: OPEN AS, INFO");
    pad(A_Key);pad(Down_Key);pad(Down_Key);pad(A_Key); // OPEN AS > TILES, from the viewer
    wait(" Tile 0/1",1);
    Check(row(19).find(" Tile 0/1")==0,"the viewer's OPEN AS opens it again in another viewer");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,60); // CLOSE
    Check(byte("_render_text")==0 && listed("Text.txt")>=0,"CLOSE returns to the list");
    select("Gone.txt");file(4); // DELETE asks, NO first
    Check(line(0)=="DELETE Gone.txt?" && line(1)==" NO" && line(2)==" YES" && byte("_render_box_rows")==5,"DELETE asks with the name");
    pad(A_Key);Frames(core,60);Check(listed("Gone.txt")>=0,"NO keeps the file");
    select("Gone.txt");file(4);pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(listed("Gone.txt")<0,"YES deletes the file and lists the folder again"); // VirtualFat doesn't remove host files
    select("Full/");file(4);pad(Down_Key);pad(A_Key);Frames(core,30);
    Check(row(19).find("Folder isn't empty")!=std::string::npos && listed("Full/")>=0,"a folder with files stays");
    pad(A_Key);
    select("Empty/");file(4);pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(listed("Empty/")<0,"an empty folder is deleted");
    select("Text.txt");file(2);wait(" Type: Plain Text",0);
    pad(A_Key);Frames(core,120);
    Check(byte("_render_text")==1 && Text(memory,syms.at("_file_name"))=="Text.txt" && row(0)=="hi","A on the info page opens the file");
    printf("%s file menu OPEN AS, DELETE and info A passed\n",color?"CGB":"DMG");
}

// SETTINGS > HIDDEN FILES: HIDE (the default) leaves dotfiles out of the list, SHOW lists them and is
// saved, and a shown .gitignore opens with its definition (its key: the text after the dot)
static void HiddenFiles(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-hidden-XXXXXX";Check(mkdtemp(folder),"hidden files SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    Write(root+"/.gitignore",{'b','i','n','/','\n'});Write(root+"/Visible.txt",{'x'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);
    Check(core.LoadROM(image,!color),"hidden files OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto listed=[&](const std::string& name){for(unsigned r=0;r<16;++r)if(row(r)==" "+name)return int(r);return -1;};
    auto line=[&](unsigned n){return Text(memory,syms.at("tile_buffer")+20*40+n*20);};
    auto hidden=[&](){pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);for(unsigned i=0;i<6;++i)pad(Down_Key);
        Check(line(6)==" HIDDEN FILES","HIDDEN FILES follows FONT in the browser's SETTINGS");pad(A_Key);
        unsigned on=byte("_show_hidden");
        Check(line(0).substr(2)=="HIDE" && line(1).substr(2)=="SHOW" && line(on)[0]=='\x1D' && line(1-on)[0]==' ' &&
            byte("_render_box_rows")==4,"HIDDEN FILES: HIDE, SHOW, the current one marked");};
    Frames(core,600);
    Check(byte("_show_hidden")==0 && listed("Visible.txt")>=0 && listed(".gitignore")<0,"dotfiles are hidden by default");
    hidden();Check(byte("_render_box_sel")==1,"HIDDEN FILES starts on HIDE");
    pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(byte("_show_hidden")==1 && byte("_render_box_top")==255 && listed(".gitignore")>=0 && listed("Visible.txt")>=0,
        "SHOW lists dotfiles once the menu closes");
    hidden();Check(byte("_render_box_sel")==2,"HIDDEN FILES starts on SHOW");pad(B_Key);pad(B_Key);pad(B_Key);Frames(core,60);
    for(unsigned i=0;i<16;++i)pad(Up_Key);
    for(int i=0;i<listed(".gitignore");++i)pad(Down_Key);
    pad(A_Key);for(unsigned w=0;!byte("_render_text") && w<300;++w)Frames(core,1);Frames(core,30);
    Check(byte("_render_text")==1 && Text(memory,syms.at("_file_name"))==".gitignore" && row(0)=="bin/","a shown dotfile opens");
    Check(byte("_tb_lang")==5,".gitignore opens with GITIGNORE.SYN (LANG_CODE)");
    printf("%s hidden files passed\n",color?"CGB":"DMG");
}

// SETTINGS > SORT: NONE (the folder's order), NAME, TYPE, CREATED, ACCESSED, MODIFIED, folders always first; the one in
// use chosen again reverses it, marked ▲ or ▼ (NONE ▶); saved. Coming back out of a folder selects it in the order
static void SortOrder(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-sort-XXXXXX";Check(mkdtemp(folder),"sort SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Adir").c_str(),0700);mkdir((root+"/Zdir").c_str(),0700);
    Write(root+"/a.txt",{'a'});Write(root+"/b.txt",{'b'});Write(root+"/c.txt",{'c'});
    Write(root+"/d.c",{'d'});Write(root+"/e",{'e'}); // TYPE: no extension first, then .c, then .txt
    const time_t day=86400,t0=time(nullptr)-30*day; // VirtualFat dates every entry with its modification time
    auto age=[&](const char* name,time_t t){struct timeval tv[2]={{t,0},{t,0}};Check(!utimes((root+"/"+name).c_str(),tv),"set a time");};
    age("Zdir",t0);age("c.txt",t0+day);age("Adir",t0+2*day);age("b.txt",t0+3*day);age("a.txt",t0+5*day);
    age("d.c",t0+6*day);age("e",t0+7*day); // GBCSYS: now
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);
    Check(core.LoadROM(image,!color),"sort OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto line=[&](unsigned n){return Text(memory,syms.at("tile_buffer")+20*40+n*20);};
    auto list=[&](){std::string s;for(unsigned r=0;r<8;++r)s+=row(r).substr(1)+"|";return s;};
    const char* names[]={"NONE","NAME","TYPE","CREATED","ACCESSED","MODIFIED"};
    auto sort=[&](unsigned item){ // SETTINGS > SORT, the current one's mark checked, then item chosen
        pad(Start_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);for(unsigned i=0;i<7;++i)pad(Down_Key);
        Check(line(7)==" SORT" && line(6)==" HIDDEN FILES","SORT follows HIDDEN FILES in the browser's SETTINGS");pad(A_Key);
        unsigned mode=byte("_sort_mode"),cur=mode&7;
        Check(byte("_render_box_rows")==8 && byte("_render_box_sel")==cur+1,"SORT: six, on the one in use");
        for(unsigned i=0;i<6;++i)Check(line(i).substr(2)==names[i] && line(i)[0]==(i!=cur?' ':!cur?'\x1D':mode&0x80?'\x1E':'\x1F'),
            "SORT: NONE, NAME, TYPE, CREATED, ACCESSED, MODIFIED, the one in use marked (NONE ▶, ▲ ascending, ▼ descending)");
        if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // the menu, 160x144 RGB565: sort_<color>_<mode>.ppm
            char name[64];snprintf(name,sizeof name,"/sort_%s_%02x.ppm",color?"cgb":"dmg",mode);
            FILE* f=fopen((std::string(dir)+name).c_str(),"wb");fprintf(f,"P6 160 144 255\n");
            for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
            fclose(f);}
        for(unsigned i=cur;i!=item;i=(i+1)%6)pad(Down_Key);
        pad(A_Key);Frames(core,60);Check(byte("_render_box_top")==255,"the menu closes");};
    Frames(core,600);
    const std::string none="Adir/|GBCSYS/|Zdir/|a.txt|b.txt|c.txt|d.c|e|";
    Check(byte("_sort_mode")==0 && list()==none,"NONE by default: the folder's order");
    sort(1);Check(byte("_sort_mode")==1 && list()==none,"NAME ascending");
    sort(1);Check(byte("_sort_mode")==0x81 && list()=="Zdir/|GBCSYS/|Adir/|e|d.c|c.txt|b.txt|a.txt|","NAME again: descending, folders first");
    sort(2);Check(byte("_sort_mode")==2 && list()=="Adir/|GBCSYS/|Zdir/|e|d.c|a.txt|b.txt|c.txt|","TYPE: no extension, .c, .txt, by name within one");
    sort(2);Check(byte("_sort_mode")==0x82 && list()=="Zdir/|GBCSYS/|Adir/|c.txt|b.txt|a.txt|d.c|e|","TYPE again: descending");
    sort(5);Check(byte("_sort_mode")==5 && list()=="Zdir/|Adir/|GBCSYS/|c.txt|b.txt|a.txt|d.c|e|","MODIFIED: oldest first");
    sort(5);Check(byte("_sort_mode")==0x85 && list()=="GBCSYS/|Adir/|Zdir/|e|d.c|a.txt|b.txt|c.txt|","MODIFIED again: newest first");
    pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,60);Check(row(18)==" /Zdir","Zdir opens");
    pad(B_Key);Frames(core,60);Check(list()=="GBCSYS/|Adir/|Zdir/|e|d.c|a.txt|b.txt|c.txt|","back out: the same order");
    pad(A_Key);Frames(core,60);Check(row(18)==" /Zdir","back out of Zdir, Zdir selected");pad(B_Key);Frames(core,60);
    sort(0);Check(byte("_sort_mode")==0 && list()==none,"NONE again");
    sort(0);Check(byte("_sort_mode")==0,"NONE twice stays NONE");
    printf("%s sort passed\n",color?"CGB":"DMG");
}

// EDIT > FIND, or a character typed in the list: SEARCH.MOD's bar under the list, which it filters as the text is
// typed to the names with it in them (any case; folders first, the sort kept). Enter or the menu's DIRECTORY keeps it (shown in
// the status bar), B then lists the whole folder; Start or Menu opens the menu, whose CANCEL drops it, as Escape does. Without a keyboard, or
// opened with the pad, EDIT > FIND shows the OSK under the bar; Select hides and shows it. The hints' icons follow the last
// input (the pad's buttons, the keyboard's keys); Tab opens INFO, B leaves it
static void FileSearch(const char* image,const char* symbols,const char* data,bool color) {
    char folder[]="/tmp/fatpak-search-XXXXXX";Check(mkdtemp(folder),"search SD");
    std::string root(folder);mkdir((root+"/GBCSYS").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(data));InstallModules(root,data);
    mkdir((root+"/Adir").c_str(),0700);mkdir((root+"/Bigdir").c_str(),0700);
    for(const char* name:{"apple.txt","banana.gb","Cherry.GB","grape.txt"})Write(root+"/"+name,{'x'});
    mkdir((root+"/Bigdir/Deep").c_str(),0700);Write(root+"/Bigdir/Deep/gold.txt",{'a','u','\n'});
    GearboyCore core;core.Init();core.SetEverdriveFolder(folder);core.SetPS2KeyboardEnabled(true);
    Check(core.LoadROM(image,!color),"search OS");auto memory=core.GetMemory();auto syms=Symbols(symbols);
    auto byte=[&](const char* name){return memory->Read(syms.at(name));};
    auto pad=[&](Gameboy_Keys key){bool menu=key==Start_Key && memory->Read(syms.at("_render_box_top"))==255;core.KeyPressed(key);Frames(core,4);core.KeyReleased(key);Frames(core,70);for(unsigned n=0;menu && n<150 && memory->Read(syms.at("_render_box_top"))==255;++n)Frames(core,1);};
    auto key=[&](u8 code){Check(core.QueuePS2KeyboardScanCode(code),"key down");Frames(core,4);
        core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(code);Frames(core,60);};
    auto menu=[&](){core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0x2F);Frames(core,4); // the Menu key
        core.QueuePS2KeyboardScanCode(0xE0);core.QueuePS2KeyboardScanCode(0xF0);core.QueuePS2KeyboardScanCode(0x2F);Frames(core,60);};
    auto row=[&](unsigned n){std::string s;for(unsigned i=0;i<40;++i){unsigned c=memory->Read(syms.at("tile_buffer")+n*40+i);if(!c)break;s+=char(c);}
        while(!s.empty() && s.back()==' ')s.pop_back();return s;};
    auto list=[&](){std::string s;for(unsigned r=0;r<9;++r)if(row(r).size()>1)s+=row(r).substr(1)+"|";return s;};
    auto dump=[&](const char* what){fprintf(stderr,"%s: rows %u osk %u\n",what,byte("_tb_rows"),byte("_osk_shown"));
        for(unsigned r=0;r<20;++r)fprintf(stderr,"%2u|%s\n",r,row(r).c_str());};
    auto expect=[&](const std::string& want,const char* message){if(list()!=want){dump(message);fprintf(stderr,"want %s\n",want.c_str());}Check(list()==want,message);};
    auto shot=[&](const char* name){if(const char* dir=getenv("FATPAK_SCREENSHOT")){ // 160x144 RGB565: search_<color>_<name>.ppm
        char path[256];snprintf(path,sizeof path,"%s/search_%s_%s.ppm",dir,color?"cgb":"dmg",name);
        FILE* f=fopen(path,"wb");fprintf(f,"P6 160 144 255\n");
        for(unsigned i=0;i<160*144;++i){u16 p=frame[i];u8 rgb[3]={u8((p>>11)<<3),u8(((p>>5)&63)<<2),u8((p&31)<<3)};fwrite(rgb,1,3,f);}
        fclose(f);}};
    Frames(core,600);
    const std::string all="Adir/|Bigdir/|GBCSYS/|apple.txt|banana.gb|Cherry.GB|grape.txt|";
    expect(all,"the whole folder");
    unsigned rows=byte("_tb_rows");
    auto footer=[&](const char* want,const char* message){if(row(19).find(want)==std::string::npos){dump(message);for(char ch:row(19))fprintf(stderr,"%02x ",(unsigned char)ch);fprintf(stderr,"keys %u\n",byte("input_keys"));}Check(row(19).find(want)!=std::string::npos,message);};
    footer("\x01Open \x03Shell \x04Menu","the browser's hints: the pad's buttons");
    for(unsigned i=0;i<4;++i)pad(Down_Key);key(0x0D); // Tab: the shell, after TERMTOOL loads its history
    for(unsigned wait=0;wait<2400 && !(byte("_module_id")==24 && byte("_module_busy") && row(0).find(">")==0);++wait)Frames(core,1);Frames(core,20);
    footer("\x0DRun \x90Menu","Tab: the shell, its hints in the keyboard's keys");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,180); // its menu's CLOSE
    footer("\x01Open \x03Shell \x04Menu","CLOSE leaves the shell; the pad's hints again");
    for(unsigned i=0;i<4;++i)pad(Up_Key);
    key(0x34);Frames(core,120);shot("g"); // g
    Check(byte("_tb_rows")==rows-1,"typing opens the bar under the list (a keyboard: no OSK)");
    footer("\x1B" "Exit \x0D" "Find \x90Menu","the bar's hints in the status bar");
    expect("Bigdir/|GBCSYS/|banana.gb|Cherry.GB|grape.txt|","g: the names with a g, any case, folders first");
    key(0x32); // b
    expect("GBCSYS/|banana.gb|Cherry.GB|","gb");
    key(0x66); // Backspace
    expect("Bigdir/|GBCSYS/|banana.gb|Cherry.GB|grape.txt|","Backspace: g again");
    key(0x5A); // Enter
    Frames(core,60);shot("kept");Check(byte("_tb_rows")==rows,"Enter closes the bar (the status bar shows the filter: shot)");
    expect("Bigdir/|GBCSYS/|banana.gb|Cherry.GB|grape.txt|","Enter keeps the filter");
    for(unsigned i=0;i<4;++i)pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(byte("_render_text")==1 && Text(memory,syms.at("_file_name"))=="grape.txt","a filtered entry opens");
    pad(Start_Key);pad(A_Key);pad(A_Key);Frames(core,120); // FILE > OPEN: the browser again
    expect(all,"FILE > OPEN: a new browser, no filter");
    key(0x34);pad(Start_Key);
    Check(byte("_render_box_rows")==6 && byte("_render_box_sel")==1,"Start: DIRECTORY, RECURSIVE, ALL FILES, CANCEL, on DIRECTORY");
    pad(A_Key);Frames(core,120);expect("Bigdir/|GBCSYS/|banana.gb|Cherry.GB|grape.txt|","DIRECTORY keeps g");pad(B_Key);expect(all,"B: the whole folder again");
    key(0x1C);menu();Check(byte("_render_box_rows")==6,"Menu: the menu");
    pad(B_Key);Check(byte("_render_box_top")==255 && byte("_tb_rows")==rows-1,"B: back to the bar");
    key(0x76);Frames(core,120); // Escape: CANCEL (then BROWSER.MOD loads again)
    Check(byte("_tb_rows")==rows,"Escape closes the bar");expect(all,"Escape drops the filter");
    pad(Start_Key);pad(Down_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,60);
    Check(byte("_tb_rows")==rows-1-5 && byte("_osk_shown")==1,"EDIT > FIND with the pad: the bar and the OSK (a keyboard too)");
    pad(Select_Key);Frames(core,60);
    if((unsigned char)row(rows-1)[0]!=0x05)dump("Select");
    Check(byte("_tb_rows")==rows-1 && byte("_osk_shown")==0 && (unsigned char)row(rows-1)[0]==0x05,"Select hides the OSK: the bar drawn in its row again");
    pad(Select_Key);Frames(core,60);
    Check(byte("_tb_rows")==rows-6 && (unsigned char)row(rows-6)[0]==0x05 && byte("_osk_shown")==1,"Select shows it: the bar above it again");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,120);Check(byte("_tb_rows")==rows && !byte("_osk_shown"),"CANCEL closes them");expect(all,"nothing typed: the whole folder");
    memory->Write(syms.at("_kb_type"),0); // no keyboard: the pad and the OSK
    pad(Start_Key);pad(Down_Key);pad(A_Key);pad(Down_Key);pad(Down_Key);pad(Down_Key);pad(A_Key);Frames(core,60);shot("osk");
    Check(byte("_osk_shown")==1 && byte("_tb_rows")==rows-1-5,"EDIT > FIND without a keyboard: the bar, the OSK under it");
    pad(A_Key);Frames(core,30); // the OSK's first key
    Check(list()!=all || row(rows-1).size()>3,"A types the OSK's key in the bar");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,120);
    Check(byte("_osk_shown")==0 && byte("_tb_rows")==rows,"CANCEL closes them");expect(all,"CANCEL drops the filter");
    memory->Write(syms.at("_kb_type"),1);
    // RECURSIVE (1) or ALL FILES (2) for gold: one match, Bigdir/Deep/gold.txt, listed with its path from where it started
    auto gold=[&](unsigned item,const char* want,const char* message){
        key(0x34);key(0x44);key(0x4B);key(0x23);pad(Start_Key);for(unsigned i=0;i<item;++i)pad(Down_Key);pad(A_Key);
        for(unsigned n=0;n<900 && row(19).find("found")==std::string::npos;++n)Frames(core,1);
        Frames(core,30);if(row(0)!=want || row(19).find("1 found")==std::string::npos)dump(message);
        Check(byte("_tb_rows")==rows && row(0)==want && row(1).empty() && row(19).find("1 found")!=std::string::npos,message);};
    gold(1," Bigdir/Deep/gold.txt","RECURSIVE from the root: the match in Bigdir/Deep, its path, the count");shot("recursive");
    pad(A_Key);Frames(core,150);
    if(row(18)!=" /Bigdir/Deep")dump("to it");
    Check(row(18)==" /Bigdir/Deep","A takes the browser to its folder");
    pad(A_Key);Frames(core,60);
    Check(byte("_render_text")==1 && Text(memory,syms.at("_file_name"))=="gold.txt","it's selected there: A opens it");
    pad(Start_Key);pad(A_Key);pad(A_Key);Frames(core,120); // FILE > OPEN: the browser again, in Deep
    pad(B_Key);Frames(core,120);pad(B_Key);Frames(core,120);pad(Up_Key);pad(A_Key);Frames(core,120); // up to the root, into Adir
    Check(row(18)==" /Adir","Adir");
    gold(2," Bigdir/Deep/gold.txt","ALL FILES from Adir: from the root");
    pad(B_Key);Frames(core,60);if(byte("_tb_rows")!=rows-6)dump("B");
    Check(byte("_tb_rows")==rows-6 && byte("_osk_shown") && (unsigned char)row(rows-6)[0]==0x05,"B: back to the bar (the pad's B: the OSK too)");
    pad(Start_Key);pad(Up_Key);pad(A_Key);Frames(core,120);Check(row(18)==" /Adir" && byte("_tb_rows")==rows,"CANCEL: Adir as it was");
    printf("%s file search passed\n",color?"CGB":"DMG");
}

int main(int argc,char** argv) {
    Check(argc==4,"usage: test GBCOS.BIN GBCOS.sym EDITOR.DAT");
    if(const char* only=getenv("FATPAK_ONLY")){ // one test, both models (FATPAK_ONLY=csv)
        if(!strcmp(only,"terminal_asm")){for(bool color:{false,true}){TerminalAsm(argv[1],argv[2],argv[3],color);TerminalAsm(argv[1],argv[2],argv[3],color,true);}}
        if(!strcmp(only,"terminal_build")){for(bool color:{false,true}){TerminalBuild(argv[1],argv[2],argv[3],color);TerminalBuild(argv[1],argv[2],argv[3],color,true);}}
        if(!strcmp(only,"terminal_storage")){TerminalStorage(argv[1],argv[2],argv[3],false);TerminalStorage(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_tools")){TerminalTools(argv[1],argv[2],argv[3],false);TerminalTools(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"file_api")){Operations(argv[1],argv[2]);}
        else if(!strcmp(only,"terminal_complete")){TerminalComplete(argv[1],argv[2],argv[3],false);TerminalComplete(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_files")){TerminalFiles(argv[1],argv[2],argv[3],false);TerminalFiles(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_copy")){TerminalCopy(argv[1],argv[2],argv[3],false);TerminalCopy(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_shell")){TerminalShell(argv[1],argv[2],argv[3],false);TerminalShell(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_git")){TerminalGit(argv[1],argv[2],argv[3],false);TerminalGit(argv[1],argv[2],argv[3],true);}
        else if(!strcmp(only,"terminal_read")){TerminalRead(argv[1],argv[2],argv[3],false);TerminalRead(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"terminal")){UI(argv[1],argv[2],argv[3],false);UI(argv[1],argv[2],argv[3],true);GameProperties(argv[1],argv[2],argv[3],false);GameProperties(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"map")){MapView(argv[1],argv[2],argv[3],false);MapView(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"maptiming")){MapTiming(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"mapedit")){MapEdit(argv[1],argv[2],argv[3],false);MapEdit(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"csv")){CsvView(argv[1],argv[2],argv[3],false);CsvView(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"corpus")){CsvCorpus(argv[1],argv[2],argv[3],false);}
        if(!strcmp(only,"anim")){AnimView(argv[1],argv[2],argv[3],false);AnimView(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"tiles")){for(bool color:{false,true}){TileView(argv[1],argv[2],argv[3],color);TileEdit(argv[1],argv[2],argv[3],color);}}
        if(!strcmp(only,"tilemap")){TilemapView(argv[1],argv[2],argv[3],false);TilemapView(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"pngedit")){PngEdit(argv[1],argv[2],argv[3],false);PngEdit(argv[1],argv[2],argv[3],true);PngEdit(argv[1],argv[2],argv[3],false,true);PngEdit(argv[1],argv[2],argv[3],true,true);}
        if(!strcmp(only,"files"))for(bool color:{false,true}){FileMenu(argv[1],argv[2],argv[3],color);HiddenFiles(argv[1],argv[2],argv[3],color);SortOrder(argv[1],argv[2],argv[3],color);FileSearch(argv[1],argv[2],argv[3],color);}
        if(!strcmp(only,"gifedit")){GifEdit(argv[1],argv[2],argv[3],false);GifEdit(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"tmapedit")){TilemapEdit(argv[1],argv[2],argv[3],false);TilemapEdit(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"tmapcorpus")){TilemapCorpus(argv[1],argv[2],argv[3],false);TilemapCorpus(argv[1],argv[2],argv[3],true);}
        if(!strcmp(only,"animcorpus")){AnimCorpus(argv[1],argv[2],argv[3],false);AnimCorpus(argv[1],argv[2],argv[3],true);}
        return 0;}
    TerminalBuild(argv[1],argv[2],argv[3],false);TerminalBuild(argv[1],argv[2],argv[3],true);
    TerminalAsm(argv[1],argv[2],argv[3],false);TerminalAsm(argv[1],argv[2],argv[3],true);
    TerminalStorage(argv[1],argv[2],argv[3],false);TerminalStorage(argv[1],argv[2],argv[3],true);
    TerminalTools(argv[1],argv[2],argv[3],false);TerminalTools(argv[1],argv[2],argv[3],true);
    TerminalComplete(argv[1],argv[2],argv[3],false);TerminalComplete(argv[1],argv[2],argv[3],true);
    TerminalFiles(argv[1],argv[2],argv[3],false);TerminalFiles(argv[1],argv[2],argv[3],true);
    TerminalCopy(argv[1],argv[2],argv[3],false);TerminalCopy(argv[1],argv[2],argv[3],true);
    TerminalRead(argv[1],argv[2],argv[3],false);TerminalRead(argv[1],argv[2],argv[3],true);
    TerminalShell(argv[1],argv[2],argv[3],false);TerminalShell(argv[1],argv[2],argv[3],true);
    TerminalGit(argv[1],argv[2],argv[3],false);TerminalGit(argv[1],argv[2],argv[3],true);
    Operations(argv[1],argv[2]);UI(argv[1],argv[2],argv[3],false);UI(argv[1],argv[2],argv[3],true);
    GameProperties(argv[1],argv[2],argv[3],false);GameProperties(argv[1],argv[2],argv[3],true);
    RenameEdges(argv[1],argv[2],argv[3],false);RenameEdges(argv[1],argv[2],argv[3],true);
    OSKShift(argv[1],argv[2],argv[3],false);OSKShift(argv[1],argv[2],argv[3],true);
    Theme(argv[1],argv[2],argv[3],false);Theme(argv[1],argv[2],argv[3],true);
    HexView(argv[1],argv[2],argv[3],false);HexView(argv[1],argv[2],argv[3],true);
    CsvView(argv[1],argv[2],argv[3],false);CsvView(argv[1],argv[2],argv[3],true);
    CsvCorpus(argv[1],argv[2],argv[3],false);
    AnimView(argv[1],argv[2],argv[3],false);AnimView(argv[1],argv[2],argv[3],true);
    AnimCorpus(argv[1],argv[2],argv[3],true);
    TilemapView(argv[1],argv[2],argv[3],false);TilemapView(argv[1],argv[2],argv[3],true);
    TilemapEdit(argv[1],argv[2],argv[3],false);TilemapEdit(argv[1],argv[2],argv[3],true);
    TilemapCorpus(argv[1],argv[2],argv[3],true);
    PngEdit(argv[1],argv[2],argv[3],false);PngEdit(argv[1],argv[2],argv[3],true);PngEdit(argv[1],argv[2],argv[3],false,true);PngEdit(argv[1],argv[2],argv[3],true,true);
    GifEdit(argv[1],argv[2],argv[3],false);GifEdit(argv[1],argv[2],argv[3],true);
    TileView(argv[1],argv[2],argv[3],false);TileView(argv[1],argv[2],argv[3],true);
    TileEdit(argv[1],argv[2],argv[3],false);TileEdit(argv[1],argv[2],argv[3],true);
    MapView(argv[1],argv[2],argv[3],false);MapView(argv[1],argv[2],argv[3],true);
    MapEdit(argv[1],argv[2],argv[3],false);MapEdit(argv[1],argv[2],argv[3],true);
    FileMenu(argv[1],argv[2],argv[3],false);FileMenu(argv[1],argv[2],argv[3],true);
    HiddenFiles(argv[1],argv[2],argv[3],false);HiddenFiles(argv[1],argv[2],argv[3],true);
    SortOrder(argv[1],argv[2],argv[3],false);SortOrder(argv[1],argv[2],argv[3],true);
    FileSearch(argv[1],argv[2],argv[3],false);FileSearch(argv[1],argv[2],argv[3],true);
}

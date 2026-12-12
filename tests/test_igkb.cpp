// Driver selection through real menus, serial input, mouse hit testing and cold boot.
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "gearboy.h"
#include "SGB.h"
#include "Input.h"

bool g_mcp_stdio_mode = true;
static std::vector<u16> frame(256 * 224);
static void Check(bool ok, const char* message) {
    if (!ok) { fflush(stdout); fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}
static std::vector<u8> Read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return std::vector<u8>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}
static void Write(const std::string& path, const std::vector<u8>& bytes) {
    std::ofstream file(path, std::ios::binary);
    file.write((const char*)bytes.data(), bytes.size());
    Check(file.good(), "write card file");
}
static std::map<std::string, unsigned> Symbols(const char* path) {
    std::map<std::string, unsigned> result;
    FILE* file = fopen(path, "r"); Check(file, "symbol file");
    char line[512], name[256]; unsigned bank, address;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%x:%x %255s", &bank, &address, name) == 3) result[name] = address;
    fclose(file); return result;
}
static unsigned Bank(const char* path, const char* symbol) {
    FILE* file = fopen(path, "r"); Check(file, "symbol file");
    char line[512], name[256]; unsigned bank = 0, address, found = 0;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%x:%x %255s", &bank, &address, name) == 3 && !strcmp(name, symbol)) { found = bank; break; }
    fclose(file); return found;
}
static void Frames(GearboyCore& core, unsigned count) {
    s16 audio[AUDIO_BUFFER_SIZE];
    while (count--) { int n = 0; core.RunToVBlank(frame.data(), audio, &n); }
}
static std::vector<u8> Page(Memory* m, unsigned page) {
    unsigned old = m->Read(0xBD08); m->Write(0xBD08, page);
    std::vector<u8> bytes(0x1D00);
    for (unsigned i = 0; i < bytes.size(); ++i) bytes[i] = m->Read(0xA000 + i);
    m->Write(0xBD08, old); return bytes;
}
static void InstallModules(const std::string& root, const char* data) {
    std::string bin = std::string(data).substr(0, std::string(data).find_last_of('/')) + "/MODULES/";
    mkdir((root + "/GBCSYS/MODULES").c_str(), 0700);
    DIR* dir = opendir(bin.c_str()); Check(dir, "bin/MODULES"); unsigned count = 0;
    while (dirent* entry = readdir(dir)) {
        std::string name = entry->d_name;
        if (name.size() < 5 || name.substr(name.size() - 4) != ".MOD") continue;
        Write(root + "/GBCSYS/MODULES/" + name, Read(bin + name)); ++count;
    }
    closedir(dir); Check(count >= 6, "every built module installed");
}

struct Session {
    std::string root;
    GearboyCore core;
    Memory* memory;
    std::map<std::string, unsigned> syms;
    unsigned tiles;
    // one source file on a fresh card, opened in the editor; includes go in a "lib" folder
    // (listed after GBCSYS, before the file)
    Session(const char* image, const char* symbols, const char* data, bool color, const char* name, const std::string& source,
            const std::map<std::string, std::string>& includes = {}, const std::map<std::string, std::string>& beside = {}, unsigned bad_driver = 0, bool snes = false) {
        char folder[] = "/tmp/fatpak-build-XXXXXX"; Check(mkdtemp(folder), "build SD");
        root = folder; mkdir((root + "/GBCSYS").c_str(), 0700);
        Write(root + "/GBCSYS/EDITOR.DAT", Read(data)); InstallModules(root, data);
        Write(root + "/" + name, std::vector<u8>(source.begin(), source.end()));
        if (!includes.empty()) mkdir((root + "/lib").c_str(), 0700);
        for (auto& file : includes) Write(root + "/lib/" + file.first, std::vector<u8>(file.second.begin(), file.second.end()));
        for (auto& file : beside) Write(root + "/" + file.first, std::vector<u8>(file.second.begin(), file.second.end()));
        mkdir((root + "/GBCSYS/DRIVERS").c_str(), 0700);
        std::string driver_bin = std::string(data).substr(0, std::string(data).find_last_of('/')) + "/DRIVERS/";
        for (const char* driver : {"PS2.DRV", "IGKB.DRV", "SGBMOUSE.DRV", "SGBIGKB.DRV", "IGKB2.DRV", "SGBIGKB2.DRV"}) {
            auto payload = Read(driver_bin + driver);
            if (!strcmp(driver,"IGKB.DRV") && bad_driver) payload[bad_driver == 1 ? 532 : 14] ^= 1;
            Write(root + "/GBCSYS/DRIVERS/" + driver, payload);
        }
        core.Init(); core.SetEverdriveFolder(folder); core.SetForceSGB(snes);
        Check(core.LoadROM(image, !color && !snes), "build OS"); Frames(core, 600);
        memory = core.GetMemory(); syms = Symbols(symbols); tiles = syms.at("tile_buffer");
        // an SGB at 160x144: its driver (PS/2 and the SNES mouse) uploads the BIOS bridge at boot, the picture frozen
        for (unsigned n=0;snes && n<4000 && (memory->Read(syms.at("_kb_type"))!=4 || core.GetSGB()->GetMaskMode()!=SGB::MaskDisabled ||
             memory->Read(syms.at("_module_busy")));++n) Frames(core,1);
        Check(!snes || memory->Read(syms.at("_kb_type"))==4,"an SGB boots with its driver (PS/2 and the SNES mouse)");
        if (snes) Frames(core, 300); // (then the browser)
        if (snes) { // Gearboy has no SNES CPU: the bridge's four-controller mode by hand (run_snes_mouse.sh tests the real one)
            u8 packet[16]={0x89,3};
            SGB* sgb=core.GetSGB(); sgb->WriteJOYP(0); sgb->WriteJOYP(0x30);
            for (u8 b:packet) for(unsigned bit=0;bit<8;++bit) { sgb->WriteJOYP((b&(1<<bit)) ? 0x10 : 0x20); sgb->WriteJOYP(0x30); }
            sgb->WriteJOYP(0x20); sgb->WriteJOYP(0x30);
            Check(sgb->GetPlayerCount()==4,"test mailbox enabled");
        }
        pad(Down_Key); if (!includes.empty()) pad(Down_Key);
        pad(A_Key); Frames(core, 60); // GBCSYS, lib, then the file
        if (row(18).find(name) == std::string::npos) for (unsigned r = 0; r < 20; ++r) fprintf(stderr, "%2u|%s\n", r, row(r).c_str());
        Check(row(18).find(name) != std::string::npos, "source opens in the editor");
    }
    void pad(Gameboy_Keys key) { core.KeyPressed(key); Frames(core, 4); core.KeyReleased(key); Frames(core, 70); }
    std::string row(unsigned n) {
        std::string s;
        for (unsigned i = 0; i < 40; ++i) { unsigned c = memory->Read(tiles + n * 40 + i); s += c ? char(c) : ' '; } // the footer tick may leave a 0 mid-row
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }
    unsigned word(const char* symbol) { unsigned a = syms.at(symbol); return memory->Read(a) | (memory->Read(a + 1) << 8); }
    std::string box() {
        unsigned at = syms.at("_render_box_text"); at = memory->Read(at) | (memory->Read(at + 1) << 8);
        std::string text; while (memory->Read(at)) text += char(memory->Read(at++));
        return memory->Read(syms.at("_render_box_top")) == 255 ? "" : text;
    }
    // the box's lines joined by '|' (BOX_STRIDE chars apart, half rows above and below), "" if it's hidden
    std::string lines() {
        if (box().empty()) return "";
        unsigned at = syms.at("_render_box_text"); at = memory->Read(at) | (memory->Read(at + 1) << 8);
        unsigned count = memory->Read(syms.at("_render_box_rows")) - 2;
        std::string text;
        for (unsigned i = 0; i < count; ++i, at += 20) {
            if (i) text += '|';
            for (unsigned c = at; memory->Read(c); ++c) text += char(memory->Read(c));
        }
        return text;
    }
    // FILE > BUILD (item 4) or RUN (5); returns the frames until the status row or the box shows text,
    // writing: those spent in the "Writing..." box, progress: the box's redraws meanwhile (ModProgress;
    // its text can't be read here, the module's BSS is on it while it runs)
    unsigned writing, progress;
    unsigned command(unsigned item, const char* until, unsigned limit = 4000) {
        pad(Start_Key); pad(A_Key);
        for (unsigned i = 0; i < item; ++i) pad(Down_Key);
        core.KeyPressed(A_Key); Frames(core, 4); core.KeyReleased(A_Key);
        unsigned waited = 0; writing = progress = 0;
        unsigned generation = memory->Read(syms.at("_render_box_gen"));
        while (waited < limit && row(19).find(until) == std::string::npos && lines().find(until) == std::string::npos) {
            Frames(core, 1); ++waited;
            if (box() == "Writing...") ++writing;
            if (memory->Read(syms.at("_render_box_gen")) != generation) { ++progress; generation = memory->Read(syms.at("_render_box_gen")); }
        }
        if (waited < limit) Frames(core, 10); // the rest of the row (DMG draws it over more than a frame)
        if (waited == limit) {
            unsigned box = syms.at("_render_box_text"); box = memory->Read(box) | (memory->Read(box + 1) << 8);
            std::string text; while (memory->Read(box)) text += char(memory->Read(box++));
            fprintf(stderr, "timeout: box '%s' top %u status %u busy %u pc %04x page %u\n", text.c_str(),
                    memory->Read(syms.at("_render_box_top")), memory->Read(syms.at("_module_status")),
                    memory->Read(syms.at("_module_busy")), core.GetProcessor()->GetState()->PC->GetValue(), memory->Read(0xBD08));
            for (unsigned i = 0; i < 20; ++i) fprintf(stderr, "%2u|%s\n", i, row(i).c_str());
        }
        return waited;
    }
};


static void SelectMenu(Session& s, unsigned type) {
    s.pad(Start_Key); s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key);
    for (unsigned i=0;i<5;++i) s.pad(Down_Key);
    s.pad(A_Key); Frames(s.core,30);
    unsigned count = 5; // NONE, PS/2 (on an SGB the SGB's driver, type 4: PS/2 and the SNES mouse), iGKBv1, iGKBv2, TEST
    if (s.memory->Read(s.syms.at("_render_box_rows"))!=count+2) fprintf(stderr,"box rows %u: %s\n",s.memory->Read(s.syms.at("_render_box_rows")),s.lines().c_str());
    Check(s.memory->Read(s.syms.at("_render_box_rows"))==count+2,"DRIVERS has the drivers and TEST");
    unsigned selected=s.memory->Read(s.syms.at("_kb_driver"));
    const unsigned choice[]={0,1,2,2,1,0,2,3,3}; // the menu's line of each type (an SGB's: the SNES mouse with it)
    selected=choice[selected]; unsigned target=choice[type];
    for (unsigned i=0;i<((target+count-selected)%count);++i) s.pad(Down_Key);
    if(type>=4 && type!=7) { // the SNES mouse's: the BIOS bridge's upload
        s.core.KeyPressed(A_Key); Frames(s.core,4); s.core.KeyReleased(A_Key);
        unsigned frozen=0, ticks=0;
        for(unsigned n=0;n<700;++n) {
            bool freeze=s.core.GetSGB()->GetMaskMode()==SGB::MaskFreeze;
            unsigned before=s.word("_render_frames");
            Frames(s.core,1);
            if(freeze && s.core.GetSGB()->GetMaskMode()==SGB::MaskFreeze) {
                ++frozen;
                ticks += (s.word("_render_frames")-before)&65535;
            }
        }
        Check(frozen>100,"SGB picture is frozen throughout the bulk mouse upload");
        Check(ticks+3>=frozen,"LCD raster interrupts continue during the frozen upload");
        Check(s.core.GetSGB()->GetMaskMode()==SGB::MaskDisabled,"mouse upload unfreezes the SGB picture");
    } else { s.pad(A_Key); Frames(s.core,240); }

 }
static void Select(Session& s,unsigned type) {
    SelectMenu(s,type);
    if(s.memory->Read(s.syms.at("_kb_type"))!=type) fprintf(stderr,"driver wanted%u actual%u box%s busy%u\n",type,s.memory->Read(s.syms.at("_kb_type")),s.lines().c_str(),s.memory->Read(s.syms.at("_module_busy")));
    Check(s.memory->Read(s.syms.at("_kb_type"))==type,"menu activates selected driver");
    Check(s.memory->Read(s.syms.at("_kb_driver"))==type,"selected driver is saved");
    Check(!s.memory->Read(s.syms.at("_module_busy")),"setup module returns");
}
static unsigned Byte(Session& s, const char* name) { return s.memory->Read(s.syms.at(name)); }
static void Mouse(Session& s, unsigned x, unsigned y, unsigned buttons, unsigned frames=8) {
    if (Byte(s,"_kb_type")>=4 && Byte(s,"_kb_type")!=7) { // the SNES mouse's mailbox (iGKBv2, 7, is the adapter's mouse)
        unsigned flags=((Byte(s,"igkb_packet")+8)&0x78)|(buttons<<1)|1;
        const unsigned bytes[]={flags,x,y};
        for (unsigned p=1;p<4;++p) {
            s.core.GetInput()->KeyReleased((Gameboy_Keys)255,p);
            s.core.GetInput()->KeyPressed((Gameboy_Keys)(255 ^ bytes[p-1]),p);
        }
        // Model the SNES FIFO: a report stays published until the GB consumes
        // it, including a short click while browser navigation is drawing.
        for (unsigned wait=0;Byte(s,"igkb_packet")!=flags && wait<200;++wait) Frames(s.core,1);
        Check(Byte(s,"igkb_packet")==flags,"GB consumes queued SNES report");
        Frames(s.core,frames);
        return;
    }
    Check(s.core.QueueIGKBMouse(int(x)-int(Byte(s,"_mouse_x")), int(y)-int(Byte(s,"_mouse_y")), buttons),"queue mouse report");
    Frames(s.core,frames);
}
static void Click(Session& s, unsigned x, unsigned y, unsigned buttons=1) {
    Mouse(s,x,y,buttons,4); Mouse(s,x,y,0,4);
}
// Exercise the existing experimental mouse UI independently of the hardware
// protocol investigation. Type 3 remains an internal legacy mode, not a menu item.
static void LegacyMouse(Session& s) {
    s.memory->Write(s.syms.at("_kb_type"),3); Frames(s.core,4);
}
// v2: iGKBv2's driver (the adapter's relative mouse; on an SGB SGBIGKB2.DRV, type 8, with the SNES mouse's)
static void MouseUI(const char* image, const char* symbols, const char* data, bool color, bool snes = false, bool v2 = false) {
    std::map<std::string,std::string> extra;
    for(unsigned n=1;n<=15;++n) { char name[16]; snprintf(name,sizeof(name),"Z%02u.txt",n); extra[name]="far row\n"; }
    Session s(image,symbols,data,color,"Mouse.txt","abc\ndef\n",{},extra,0,snes);
    if (v2) { s.core.SetIGKBMode(3); Select(s,snes ? 8 : 7); }
    else if (snes) {
        Select(s,4);
    } else { s.core.SetIGKBMode(1); Select(s,2); LegacyMouse(s); }
    unsigned oam=s.syms.at("oam_buffer")+8;
    Check(!s.memory->Read(oam),"pointer stays hidden before the first mouse report");
    Mouse(s,6,8,0);
    Check(s.memory->Read(oam)==24 && s.memory->Read(oam+1)==14 && s.memory->Read(oam+2)==122,"first mouse input shows a separate pointer sprite");
    std::string bin=std::string(data).substr(0,std::string(data).find_last_of('/'));
    auto font=Read(bin+"/../img/ui_font.tiles");
    for(unsigned n=0;n<16;++n) Check(s.memory->Read(0x8000+122*16+n)==font[16*16+n],"pointer pixels come from UI font tile 16");
    Frames(s.core,125); Check(!s.memory->Read(oam),"inactive pointer times out");
    Click(s,6,8);
    unsigned anchor=s.word("_cursor");
    Check(!Byte(s,"_selecting"),"editor click positions the cursor without a selection");
    Mouse(s,6,8,1); Mouse(s,24,8,1);
    Check(Byte(s,"_selecting") && s.word("_cursor")!=anchor && s.word("_anchor")==anchor,"drag keeps its click anchor and selects text");
    Mouse(s,24,8,0);
    s.memory->Write(s.syms.at("kb_modifiers"),0x50); // Alt and Shift held: a column (src/editor/column.asm)
    Mouse(s,6,8,1); Mouse(s,24,16,1);
    if(Byte(s,"_column")!=0x10) fprintf(stderr,"alt drag column%u sel%u anchor%u cursor%u\n",Byte(s,"_column"),Byte(s,"_selecting"),s.word("_anchor"),s.word("_cursor"));
    Check(Byte(s,"_column")==0x10 && Byte(s,"_selecting") && s.word("_anchor")<4 && s.word("_cursor")>4,"Alt + Shift + a drag selects a column over two lines");
    Mouse(s,24,16,0);
    s.memory->Write(s.syms.at("kb_modifiers"),0);
    Click(s,6,8);
    Check(!Byte(s,"_column"),"a click without Alt leaves it");
    unsigned first=s.word("_cursor");
    s.memory->Write(s.syms.at("kb_modifiers"),0x10); // Alt held: a caret added (src/editor/carets.asm)
    Mouse(s,24,16,1,20); Mouse(s,24,16,0,20);
    unsigned second=s.word("_cursor");
    Check(Byte(s,"_carets")==1 && Byte(s,"_selecting") && second>4 && s.word("_anchor")==second,"Alt + a click keeps the cursor and adds a caret");
    Mouse(s,6,8,1,20);
    Mouse(s,6,8,0,20);
    Check(Byte(s,"_carets")==1 && s.word("_cursor")==first,"Alt + a click on a kept caret takes it out");
    Mouse(s,24,8,1,20); unsigned third=s.word("_cursor"); Mouse(s,12,8,1,20); Mouse(s,12,8,0,20);
    Check(Byte(s,"_carets")==2 && s.word("_anchor")==third && s.word("_cursor")<third && s.word("_cursor")>first,"Alt + a drag adds a selection");
    s.memory->Write(s.syms.at("kb_modifiers"),0);
    Mouse(s,6,8,1,20); Mouse(s,6,8,0,20);
    Check(!Byte(s,"_carets") && !Byte(s,"_selecting"),"a click without Alt drops them");
    { // the find bar's close button (FIND.MOD): a click on it is Escape
        unsigned w=Byte(s,"kb_event_write"),at=s.syms.at("kb_event_buffer")+w*2;
        s.memory->Write(at,'f'); s.memory->Write(at+1,0x20); s.memory->Write(s.syms.at("kb_event_write"),(w+1)&15);
        Frames(s.core,60);
        Check(Byte(s,"_panel_state")&0x80,"Ctrl+F opens the find bar");
        unsigned row=Byte(s,"_render_text_top")+Byte(s,"_tb_rows"); // (the click is KEY_CLOSE: CANCEL, not the menu)
        Click(s,40,row*8+2); Frames(s.core,20);
        Check(Byte(s,"_panel_state")&0x80,"a click on the find bar's text leaves it open");
        Click(s,154,row*8+2); Frames(s.core,60);
        Check(!Byte(s,"_panel_state") && !Byte(s,"_module_busy"),"a click on its close button closes it");
        Mouse(s,24,8,0,60); // (the editor back before the next click)
    }
    Click(s,24,8,2);
    for(unsigned n=0;n<60 && s.lines().empty();++n) Frames(s.core,1); // (after the redraw the click above started)
    Check(!s.lines().empty(),"editor right click opens the menu");
    unsigned x=Byte(s,"_render_box_x")+5, top=Byte(s,"_render_box_top");
    Mouse(s,x,(top+3)*8+2,0,100);
    if(Byte(s,"_render_box_sel")!=3) fprintf(stderr,"hover sel%u first%u x%u y%u top%u nowtop%u target%u nav%u action%u box%u busy%u lines%s\n",Byte(s,"_render_box_sel"),Byte(s,"_render_box_first"),Byte(s,"_mouse_x"),Byte(s,"_mouse_y"),top,Byte(s,"_render_box_top"),Byte(s,"igkb_target"),Byte(s,"igkb_nav"),Byte(s,"igkb_action"),Byte(s,"igkb_box"),Byte(s,"_module_busy"),s.lines().c_str());
    Check(Byte(s,"_render_box_sel")==3,"menu hover highlights its item");
    Click(s,x,(top+3)*8+2); Frames(s.core,20);
    Check(s.lines().find("LINE WRAP")!=std::string::npos,"clicking the hovered Settings item performs the action");
    Click(s,0,0); Frames(s.core,20);
    Check(Byte(s,"_render_box_top")==255,"clicking outside closes the menu");
    s.pad(Start_Key); s.pad(A_Key); s.pad(A_Key); Frames(s.core,80);
    Check(!Byte(s,"_render_text") && Byte(s,"_render_box_top")==255,"open the browser for mouse row tests");
    auto selected=[&](){for(unsigned r=1;r<=16;++r) if(s.memory->Read(s.syms.at("_render_sel")+r*2+1)==255)return r;return 0u;};
    unsigned initial=selected();
    Mouse(s,12,8+2,0,20);
    Check(selected()==initial,"browser hover does not change the selected row");
    Click(s,12,8+2); Frames(s.core,8);
    Check(selected()==1 && s.row(18)==" /","single click selects a folder without opening it");
    Click(s,12,8+2); Frames(s.core,80);
    Check(s.row(18).find("GBCSYS")!=std::string::npos,"double click opens the selected folder");
    s.pad(B_Key); Frames(s.core,40);
    Click(s,12,16+2,2); Frames(s.core,30);
    Check(!s.lines().empty(),"browser right click opens its menu");
    Click(s,0,0); Frames(s.core,150); // (BROWSER.MOD again after the menu)
    Check(selected()==2 && s.row(18)==" /","right click selects the row before opening the menu");
    // Let the earlier click window expire; the first press still must not open.
    Frames(s.core,30); Click(s,12,16+2); Frames(s.core,8);
    Check(!Byte(s,"_render_text"),"single file click selects without opening");
    Click(s,12,16+2); Frames(s.core,100);
    Check(Byte(s,"_render_text") && s.row(18).find("Mouse.txt")!=std::string::npos,"double click opens a file in the editor");
    s.pad(Start_Key); s.pad(A_Key); s.pad(A_Key); Frames(s.core,80);
    Click(s,12,8+2); Frames(s.core,80); // start on row 1
    unsigned row_before=selected();
    // Watch every displayed selection while the click is delivered. A row jump
    // must never highlight any intermediate entry, even if drawing takes time.
    auto jump=[&](unsigned buttons) {
        if(snes) {
            unsigned flags=((Byte(s,"igkb_packet")+8)&0x78)|(buttons<<1)|1;
            const unsigned bytes[]={flags,12,130};
            for(unsigned p=1;p<4;++p) {
                s.core.GetInput()->KeyReleased((Gameboy_Keys)255,p);
                s.core.GetInput()->KeyPressed((Gameboy_Keys)(255^bytes[p-1]),p);
            }
        } else Check(s.core.QueueIGKBMouse(12-int(Byte(s,"_mouse_x")),130-int(Byte(s,"_mouse_y")),buttons),"queue far-row click");
        for(unsigned n=0;n<12;++n) {
            Frames(s.core,1);
            Check(selected()==0 || selected()==row_before || selected()==16,"browser jumps directly to the clicked row without intermediate highlights");
        }
    };
    jump(1); jump(0);
    Check(selected()==16 && !Byte(s,"_render_text"),"single far-row click selects directly without opening");
    Frames(s.core,30); // begin a fresh double-click window
    Click(s,12,130); Click(s,12,130); Frames(s.core,100);
    Check(Byte(s,"_render_text") && s.row(18).find("Z14.txt")!=std::string::npos,"double click opens the directly selected target");
    s.pad(Select_Key); s.pad(A_Key); s.pad(Select_Key);
    Check(Byte(s,"_modified"),"make a real edit before testing a titled confirmation");
    s.pad(Start_Key); s.pad(A_Key);
    s.pad(Down_Key); s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key);
    Check(s.lines().find("DISCARD CHANGES?")!=std::string::npos && Byte(s,"_render_box_first")>1,"confirmation exposes its first selectable row");
    top=Byte(s,"_render_box_top"); x=Byte(s,"_render_box_x")+5;
    unsigned selected_before=Byte(s,"_render_box_sel");
    Mouse(s,x,(top+1)*8+2,0,80); Click(s,x,(top+1)*8+2); Frames(s.core,40);
    Check(Byte(s,"_render_box_sel")==selected_before && Byte(s,"_render_box_top")!=255,"hovering or clicking a menu title does not select an action");
    Click(s,x,(top+Byte(s,"_render_box_first"))*8+2); Frames(s.core,80);
    Check(Byte(s,"_render_box_top")==255 && Byte(s,"_modified"),"clicking No closes the confirmation and keeps the edited document");
    if(snes) {
        GearboyCore cold; cold.Init(); cold.SetForceSGB(true); cold.SetEverdriveFolder(s.root.c_str());
        Check(cold.LoadROM(image,false),"cold SGB OS"); Frames(cold,1400);
        { unsigned saved=v2?8:4; // (SGBIGKB2.DRV: iGKBv2 and the SNES mouse)
        Check(cold.GetMemory()->Read(s.syms.at("_kb_type"))==saved && cold.GetMemory()->Read(s.syms.at("_kb_driver"))==saved,"cold SGB boot restores the saved SNES driver"); }
        Select(s,5);
        Check(Byte(s,"_kb_type")==5,"KEYBOARD > NONE on an SGB keeps the SNES mouse (type 5)");
        s.core.QueuePS2KeyboardScanCode(0x1C); Frames(s.core,60);
        Check(Byte(s,"kb_event_write")==Byte(s,"kb_event_read"),"no PS/2 keys without a keyboard");
        Mouse(s,40,40,0,40);
        Check(Byte(s,"_mouse_x")==40 && Byte(s,"_mouse_y")==40,"the SNES mouse works with KEYBOARD > NONE");
        s.core.SetIGKBMode(1); Select(s,6);
        Mouse(s,60,48,0,40);
        Check(Byte(s,"_mouse_x")==60 && Byte(s,"_mouse_y")==48,"the SNES mouse works with the iGKB (SGBIGKB.DRV, type 6)");
        unsigned before=Byte(s,"_kb_interrupt_count");
        s.core.QueueIGKBKey(4,false); Frames(s.core,80);
        Check(Byte(s,"_kb_interrupt_count")!=before,"SGBIGKB.DRV reads the iGKB's bytes");
    }
    printf("%s%s pointer tile/timeout, editor click/drag, menu hover/actions/dismissal and browser clicks passed\n",snes?"SGB mailbox":color?"CGB":"DMG",v2?" iGKBv2":""); fflush(stdout);
}
// The scroll bar (src/ui/scrollbar.asm): shown while the pointer is, the window at the track on the text rows
// only, its thumb dragged and the view moved when it's let go: in the editor, the browser and HEXVIEW
static void ScrollBarUI(const char* image, const char* symbols, const char* data, bool color, bool snes = false) {
    std::map<std::string,std::string> extra;
    for(unsigned n=1;n<=15;++n) { char name[16]; snprintf(name,sizeof(name),"Z%02u.txt",n); extra[name]="z\n"; }
    std::string binary(4096,'\0'); for(unsigned i=1;i<binary.size();++i) binary[i]=char(i*7+(i>>8));
    extra["ZZ.bin"]=binary; // after Long.txt, which the session opens; 18 entries for 16 rows
    std::string text; for(unsigned n=0;n<100;++n) { char line[16]; snprintf(line,sizeof(line),"line %02u\n",n); text+=line; }
    Session s(image,symbols,data,color,"Long.txt",text,{},extra,0,snes);
    if (snes) Select(s,4); else { s.core.SetIGKBMode(1); Select(s,2); LegacyMouse(s); }
    const char* model=snes?"SGB mailbox":color?"CGB":"DMG";
    unsigned thumb=s.syms.at("oam_buffer")+12;
    auto shown=[&](){return Byte(s,"scroll_shown");};
    auto win=[&](unsigned row){return s.memory->Read(0x9C00+row*32);}; // the window map's column 0 (VBK 0)
    auto px=[&](unsigned x,unsigned y){return frame[y*160+x];};
    Frames(s.core,130); // any earlier pointer timed out
    Check(!shown() && !s.memory->Read(thumb),"no scroll bar before the mouse moves");
    std::vector<u16> before(frame);
    unsigned footer=win(1); // packed: the header in window row 0, the footer in row 1
    Mouse(s,80,70,0,12);
    Check(shown() && s.memory->Read(thumb)==8+16 && s.memory->Read(thumb+1)==162 && s.memory->Read(thumb+2)==123,"moving the mouse shows the scroll bar, its thumb at the top");
    Check(win(17)==footer && win(1)==127 && win(16)==127 && s.memory->Read(0xFF4A)==0,"the window's rows are the screen's: the footer at its row, the track on the text rows");
    std::string bin=std::string(data).substr(0,std::string(data).find_last_of('/'));
    auto font=Read(bin+"/../img/ui_font.tiles");
    for(unsigned n=0;n<16;++n) Check(s.memory->Read(0x8000+123*16+n)==font[10*16+n],"the thumb is the UI font's tile 10");
    for(unsigned n=0;n<16;n+=2) Check(s.memory->Read(0x87F0+n)==0x60 && s.memory->Read(0x97F0+n)==0x60,"the track's tile in both tile data modes");
    if (!snes) {
        for(unsigned y=24;y<136;y+=7) Check(px(156,y)==px(100,y) && px(157,y)!=px(156,y) && px(158,y)==px(157,y) && px(159,y)==px(156,y),"text rows show the track in their right 4 pixels");
        for(unsigned y=0;y<8;++y) for(unsigned x=0;x<100;++x) Check(px(x,y)==before[y*160+x],"the header stays at the screen's left");
        for(unsigned y=136;y<144;++y) for(unsigned x=0;x<60;++x) Check(px(x,y)==before[y*160+x],"the footer stays at the screen's left");
    }
    unsigned cursor=s.word("_cursor");
    Mouse(s,157,10,1);
    Check(Byte(s,"scroll_drag")==1 && s.word("_cursor")==cursor && !Byte(s,"_selecting"),"pressing the thumb grabs it, the text's cursor stays");
    Mouse(s,157,140,1);
    Check(s.memory->Read(thumb)==131+16 && !s.word("_top"),"the thumb follows the pointer to the track's bottom, the text waits");
    Mouse(s,157,140,0,60);
    if(s.word("_top")!=680 || s.word("_cursor")!=800 || Byte(s,"_tb_end_row")!=15) fprintf(stderr,"top%u cursor%u target%u end%u\n",s.word("_top"),s.word("_cursor"),Byte(s,"scroll_target"),Byte(s,"_tb_end_row"));
    Check(s.word("_top")==680 && s.word("_cursor")==800 && Byte(s,"_tb_end_row")==15,"letting go at the bottom goes to the text's end, on the last row");
    Check(s.memory->Read(thumb)==131+16,"the thumb stays at the bottom");
    Mouse(s,157,133,1); Mouse(s,157,72,1); Mouse(s,157,72,0,60);
    if(s.word("_top")!=336) fprintf(stderr,"middle top%u target%u\n",s.word("_top"),Byte(s,"scroll_target"));
    Check(s.word("_top")==336 && s.word("_cursor")==336,"letting go halfway shows the text from halfway, the cursor on its first row");
    unsigned at=s.memory->Read(thumb)-16+2;
    Mouse(s,157,at,1); Mouse(s,157,0,1); Mouse(s,157,0,0,60);
    Check(!s.word("_top") && !s.word("_cursor") && s.memory->Read(thumb)==8+16,"letting go at the top shows the start");
    Mouse(s,157,100,1); Mouse(s,157,100,0,60);
    // the thumb's top 90 lines down the track (its middle at the click): (90 * 256 + 123) / 124 = 186, 672 * 186 / 255 = 490, line 61
    if(s.word("_top")!=488) fprintf(stderr,"track click top%u target%u\n",s.word("_top"),Byte(s,"scroll_target"));
    Check(s.word("_top")==488 && s.word("_cursor")==488,"a click on the track jumps the thumb's middle there");
    Mouse(s,80,70,0); Frames(s.core,130);
    Check(!shown() && !s.memory->Read(thumb) && win(1)==footer,"the bar goes with the pointer, the window's rows packed again");
    if (!snes) Check(px(157,60)==px(156,60),"text rows' right pixels are the text's again");
    printf("%s editor scroll bar: window rows, thumb drag, jumps on release, timeout passed\n",model); fflush(stdout);

    s.pad(Start_Key); s.pad(A_Key); s.pad(A_Key); Frames(s.core,80);
    Check(!Byte(s,"_render_text") && Byte(s,"_render_box_top")==255,"open the browser for its scroll bar");
    Mouse(s,80,70,0,12);
    Check(shown() && s.memory->Read(thumb)==8+16,"the browser's 18 entries show a scroll bar");
    // (BROWSER.MOD keeps the list's state: the highlighted row and the rows shown say where it is)
    auto highlighted=[&](){for(unsigned r=1;r<=16;++r) if(s.memory->Read(s.syms.at("_render_sel")+r*2+1)==255)return r;return 0u;};
    unsigned row=highlighted();
    Mouse(s,157,10,1); Mouse(s,157,140,1); Mouse(s,157,140,0,80);
    if(s.row(0).find("Z01.txt")==std::string::npos) fprintf(stderr,"browser row0 %s highlighted %u\n",s.row(0).c_str(),highlighted());
    Check(s.row(0).find("Z01.txt")!=std::string::npos,"letting go at the bottom shows the list's end (from its third entry)");
    Check(row && highlighted()==row,"the selection stays on its screen row");
    Click(s,12,130); Click(s,12,130); Frames(s.core,150);
    Check(Byte(s,"_module_busy") && s.row(18).find("ZZ.bin")!=std::string::npos,"double click opens the binary in HEXVIEW");
    Mouse(s,80,70,0,12);
    Check(shown(),"HEXVIEW claims the scroll bar");
    Mouse(s,157,10,1);
    Mouse(s,157,140,1);
    Mouse(s,157,140,0,80);
    if(s.row(19).find("$000F80")==std::string::npos) fprintf(stderr,"hex footer %s\n",s.row(19).c_str());
    Check(s.row(19).find("$000F80")!=std::string::npos,"HEXVIEW lets go at its last page");
    Mouse(s,157,135,1); Mouse(s,157,0,1); Mouse(s,157,0,0,80);
    Check(s.row(19).find("$000000")!=std::string::npos,"and at its first");
    printf("%s browser and HEXVIEW scroll bars passed\n",model); fflush(stdout);
}
// EDIT > FIND and REPLACE (FIND.MOD, src/editor/find.c), keys put straight in the OS's event queue: the matches
// in turn without regard to case, wrapping, X of Y; F3 again; REPLACE's Enter and the Menu key's menu (CANCEL, REPLACE
// ALL), one undo step a replacement, the file as saved; a search that finds nothing
static void FindUI(const char* image, const char* symbols, const char* data, bool color) {
    const char* text="apple Banana\napple cherry\nAPPLE pie\n";
    Session s(image,symbols,data,color,"Fruit.txt",text);
    const char* model=color?"CGB":"DMG";
    auto key=[&](unsigned code,unsigned mods=0,unsigned frames=20){
        unsigned w=Byte(s,"kb_event_write"),at=s.syms.at("kb_event_buffer")+w*2;
        s.memory->Write(at,code); s.memory->Write(at+1,mods); s.memory->Write(s.syms.at("kb_event_write"),(w+1)&15);
        Frames(s.core,frames);};
    auto type=[&](const char* t){for(;*t;++t) key((unsigned char)*t);};
    auto screen=[&](){std::string all;for(unsigned r=0;r<20;++r) all+=s.row(r)+"|";return all;};
    auto wait=[&](const char* what,unsigned limit=600){unsigned n=0;while(n<limit && screen().find(what)==std::string::npos){Frames(s.core,1);++n;}return n<limit;};
    auto idle=[&](){for(unsigned n=0;n<900 && Byte(s,"_module_busy");++n) Frames(s.core,1);return !Byte(s,"_module_busy");};
    auto selected=[&](unsigned from,unsigned to){return Byte(s,"_selecting") && s.word("_anchor")==from && s.word("_cursor")==to;};
    auto saved=[&](){key('s',0x20,200);auto b=Read(s.root+"/Fruit.txt");return std::string(b.begin(),b.end());};
    key('f',0x20,10);
    Check(wait("Find..."),"Ctrl+F: the find bar, its hint");
    type("aPPle"); key(10,0,40);
    if(!selected(0,5)) fprintf(stderr,"anchor%u cursor%u sel%u\n",s.word("_anchor"),s.word("_cursor"),Byte(s,"_selecting"));
    Check(selected(0,5) && wait("1 of 3 matches"),"the first match selected, whatever its case: 1 of 3");
    key(10,0,40); Check(selected(13,18) && wait("2 of 3 matches"),"Enter: the next");
    key(10,0,40); Check(selected(26,31),"and APPLE");
    key(10,0,40); Check(selected(0,5),"wrapping to the start");
    key(0x89,0,60); Check(s.lines()==" FIND| REPLACE| REPLACE ALL| CANCEL","Menu: the menu");
    key(0x82); key(10,0,60); Check(idle() && selected(0,5),"its CANCEL (up from FIND) leaves the match selected");
    key(0x92,0,60); // F3
    Check(idle() && selected(13,18) && wait("2 of 3 matches"),"F3 finds the next one again, without the bar");
    key('h',0x20,10);
    Check(wait("apple") && wait("Replace..."),"Ctrl+H: the short selection in the find bar, the replace bar");
    key(9); type("pear"); key(10,0,40);
    Check(wait("1 replaced, 2 left"),"Enter replaces the selected match");
    key(0x89,0,40); Check(s.lines().find("REPLACE ALL|")!=std::string::npos,"Menu: FIND, REPLACE, REPLACE ALL, CANCEL");
    key(0x83); key(0x83); key(10,0,60); // CANCEL (down twice from REPLACE)
    Check(idle(),"CANCEL closes the bars");
    std::string after=saved();
    if(after!="apple Banana\npear cherry\nAPPLE pie\n") fprintf(stderr,"saved '%s'\n",after.c_str());
    Check(after=="apple Banana\npear cherry\nAPPLE pie\n","the one replacement, CANCEL none");
    key('h',0x20,10); Check(wait("Replace..."),"Ctrl+H again");
    type("apple"); key(9); type("kiwi");
    key(0x89,0,40); key(0x83); key(10,0,60); // the menu's REPLACE ALL
    Check(wait("2 replaced"),"REPLACE ALL: the count");
    key(27,0,60); Check(idle(),"Escape closes the bars");
    after=saved();
    Check(after=="kiwi Banana\npear cherry\nkiwi pie\n","every match replaced");
    key('z',0x20,60);
    after=saved();
    Check(after=="kiwi Banana\npear cherry\nAPPLE pie\n","Ctrl+Z undoes the last replacement alone");
    key('z',0x20,60);
    after=saved();
    Check(after=="apple Banana\npear cherry\nAPPLE pie\n","and the one before it");
    key('f',0x20,10); Check(wait("Find..."),"Ctrl+F again");
    type("zzz"); key(10,0,10);
    Check(wait("No matches"),"nothing found: No matches");
    key(0x89,0,40); key(0x82); key(10,0,60); Check(idle(),"and back to the editor");
    // Ctrl+D on "apple Banana\npear cherry\nAPPLE pie\n", the cursor inside the first word, nothing selected
    s.memory->Write(s.syms.at("_cursor"),2); s.memory->Write(s.syms.at("_cursor")+1,0); s.memory->Write(s.syms.at("_selecting"),0);
    auto next=[&](){key('d',0x20,10);return idle();};
    Check(next() && selected(0,5),"Ctrl+D without a selection selects the word at the cursor");
    Check(next() && selected(25,30),"Ctrl+D: its next instance, whatever its case");
    Check(next() && selected(0,5),"Ctrl+D wraps to the start");
    key(0x92,0,60); Check(idle() && selected(25,30) && wait("2 of 2 matches"),"F3 repeats Ctrl+D's text");
    printf("%s find, find again, replace (one, cancel, all), undo, not found and Ctrl+D passed\n",model); fflush(stdout);
}
// column selection (src/editor/column.asm): Alt+Shift+arrows, typing, Backspace, undo, cut and paste on each line
static void ColumnUI(const char* image, const char* symbols, const char* data, bool color) {
    Session s(image,symbols,data,color,"Cols.txt","abcdef\nghijkl\nmn\nopqrst\n");
    const char* model=color?"CGB":"DMG";
    auto key=[&](unsigned code,unsigned mods=0,unsigned frames=20){
        unsigned w=Byte(s,"kb_event_write"),at=s.syms.at("kb_event_buffer")+w*2;
        s.memory->Write(at,code); s.memory->Write(at+1,mods); s.memory->Write(s.syms.at("kb_event_write"),(w+1)&15);
        Frames(s.core,frames);};
    const unsigned ALT_SHIFT=0x50, CTRL=0x20;
    auto text=[&](){key('s',CTRL,200);auto b=Read(s.root+"/Cols.txt");return std::string(b.begin(),b.end());};
    auto expect=[&](const char* want,const char* what){std::string got=text();if(got!=want)fprintf(stderr,"%s: '%s'\n",what,got.c_str());Check(got==want,what);};
    auto start=[&](unsigned pos){s.memory->Write(s.syms.at("_cursor"),pos);s.memory->Write(s.syms.at("_cursor")+1,0);s.memory->Write(s.syms.at("_selecting"),0);key(0x84,0,5);key(0x81,0,5);
        for(unsigned i=1;i<pos;++i) key(0x81,0,5);}; // Home, then Right to pos (the editor's own movement)
    start(1);
    key(0x81,ALT_SHIFT); key(0x81,ALT_SHIFT); // columns 1 to 3
    for(unsigned i=0;i<3;++i) key(0x83,ALT_SHIFT); // down to the fourth line
    Check(Byte(s,"_column")==1 && Byte(s,"_col_a")==1 && Byte(s,"_col_c")==3 && s.word("_anchor")==1 && s.word("_cursor")==20,
          "Alt+Shift+arrows: a column from the cursor, the cursor on the fourth line's column 3");
    unsigned sel=s.syms.at("_render_sel")+2*Byte(s,"_bars");
    auto span=[&](unsigned row){return std::make_pair(s.memory->Read(sel+2*row),s.memory->Read(sel+2*row+1));};
    if(span(0)!=std::make_pair((u8)1,(u8)3) || span(2)!=std::make_pair((u8)1,(u8)2)) fprintf(stderr,"spans %u-%u %u-%u %u-%u %u-%u\n",span(0).first,span(0).second,span(1).first,span(1).second,span(2).first,span(2).second,span(3).first,span(3).second);
    Check(span(0)==std::make_pair((u8)1,(u8)3) && span(1)==std::make_pair((u8)1,(u8)3) && span(2)==std::make_pair((u8)1,(u8)2) && span(3)==std::make_pair((u8)1,(u8)3),
          "each row highlights its columns (a short line what it has)");
    key('X'); key('Y');
    expect("aXYdef\ngXYjkl\nmXY\noXYrst\n","typing replaces the columns on every line, then goes on after them");
    Check(Byte(s,"_column")==1 && Byte(s,"_col_a")==3 && Byte(s,"_col_c")==3,"a column of no width after what was typed");
    key(8);
    expect("aXdef\ngXjkl\nmX\noXrst\n","Backspace deletes the character before the column on each line");
    key('z',CTRL,60);
    expect("aXYdef\ngXYjkl\nmXY\noXYrst\n","Ctrl+Z undoes the whole Backspace at once");
    start(1);
    key(0x81,ALT_SHIFT); key(0x81,ALT_SHIFT); key(0x83,ALT_SHIFT);
    key('x',CTRL,60);
    expect("adef\ngjkl\nmXY\noXYrst\n","Ctrl+X cuts the columns");
    key(0x83,ALT_SHIFT); key(0x83,ALT_SHIFT); // the column (no width now) down over all four lines
    key('v',CTRL,60);
    expect("aXYdef\ngXYjkl\nmXYXY\noXYXYrst\n","Ctrl+V pastes the clipboard's lines one a line, in turn");
    key(0x81,0,60);
    Check(!Byte(s,"_selecting"),"a plain arrow leaves the column");
    printf("%s column selection: keys, highlight, typing, Backspace, undo, cut and paste passed\n",model); fflush(stdout);
}
// multiple selections (src/editor/carets.asm): Ctrl+D keeps each instance, then typing, Backspace, undo, cut and paste
static void CaretUI(const char* image, const char* symbols, const char* data, bool color) {
    Session s(image,symbols,data,color,"Cats.txt","cat dog cat\ncat\n");
    const char* model=color?"CGB":"DMG";
    auto key=[&](unsigned code,unsigned mods=0,unsigned frames=20){
        unsigned w=Byte(s,"kb_event_write"),at=s.syms.at("kb_event_buffer")+w*2;
        s.memory->Write(at,code); s.memory->Write(at+1,mods); s.memory->Write(s.syms.at("kb_event_write"),(w+1)&15);
        Frames(s.core,frames);};
    const unsigned CTRL=0x20;
    auto idle=[&](){for(unsigned n=0;n<900 && Byte(s,"_module_busy");++n) Frames(s.core,1);
        Frames(s.core,10);return !Byte(s,"_module_busy");}; // (module_busy clears before the host's CaretFound runs)
    auto next=[&](){key('d',CTRL,10);return idle();};
    auto text=[&](){key('s',CTRL,200);auto b=Read(s.root+"/Cats.txt");return std::string(b.begin(),b.end());};
    auto expect=[&](const char* want,const char* what){std::string got=text();if(got!=want)fprintf(stderr,"%s: '%s'\n",what,got.c_str());Check(got==want,what);};
    auto sprite=[&](unsigned n){return s.memory->Read(s.syms.at("oam_buffer")+4*n);}; // y, 0 hidden
    Check(next() && next() && next(),"Ctrl+D three times");
    if(Byte(s,"_carets")!=2) fprintf(stderr,"carets%u anchor%u cursor%u\n",Byte(s,"_carets"),s.word("_anchor"),s.word("_cursor"));
    Check(Byte(s,"_carets")==2 && s.word("_anchor")==12 && s.word("_cursor")==15,"the word, then each next instance, the ones before kept");
    unsigned sel=s.syms.at("_render_sel")+2*Byte(s,"_bars");
    unsigned spans=s.syms.at("_render_spans");
    Frames(s.core,30); // (the kept selections drawn after the module returns)
    Check(s.memory->Read(sel)==0 && s.memory->Read(sel+1)==3,"a kept selection is drawn");
    Check(s.memory->Read(spans)==Byte(s,"_bars") && s.memory->Read(spans+1)==8 && s.memory->Read(spans+2)==11 && s.memory->Read(spans+3)==0xFF,
        "two on a row: the second in render_spans");
    { // and on screen: two highlighted runs on row 0's top pixel line (blank in the font), the paper elsewhere
        Frames(s.core,4);
        unsigned y=8*Byte(s,"_bars"),paper=frame[(y+8*4)*160+80],runs=0;
        for(unsigned x=0,in=0;x<150;++x){bool lit=frame[y*160+x]!=paper;if(lit&&!in)++runs;in=lit;}
        if(runs!=2) fprintf(stderr,"highlighted runs on row 0: %u\n",runs);
        Check(runs==2,"two selections on a row are both highlighted");
    }
    Check(next() && Byte(s,"_carets")==2 && s.word("_anchor")==0,"round again to the first: it isn't kept twice");
    key('X');
    { // the carets blink with the cursor (sprite 0): off, then on where they were (CaretBlink)
        auto blink=[&](bool on){for(unsigned n=0;n<70 && !sprite(0)==on;++n) Frames(s.core,1);return !sprite(0)!=on;};
        Check(blink(true) && sprite(4) && sprite(5),"carets show while the cursor does");
        unsigned y4=sprite(4),y5=sprite(5);
        Check(blink(false) && !sprite(4) && !sprite(5) && !sprite(6),"the carets blink off with the cursor");
        Check(blink(true) && sprite(4)==y4 && sprite(5)==y5 && !sprite(6),"and on again where they were");
    }
    expect("X dog X\nX\n","typing replaces every selection");
    Check(Byte(s,"_carets")==2 && s.word("_cursor")==1 && sprite(4) && sprite(5) && !sprite(6),"then carets, each with a sprite");
    Check(s.memory->Read(spans)==0xFF,"carets: no spans");
    key('Y');
    expect("XY dog XY\nXY\n","typing goes on at each caret");
    key(8);
    expect("X dog X\nX\n","Backspace at each caret");
    key('z',CTRL,60);
    expect("XY dog XY\nXY\n","Ctrl+Z undoes it at once");
    Check(!sprite(4),"undo drops the kept ones");
    s.memory->Write(s.syms.at("_cursor"),0); s.memory->Write(s.syms.at("_cursor")+1,0); s.memory->Write(s.syms.at("_selecting"),0);
    Check(next() && next() && Byte(s,"_carets")==1,"Ctrl+D twice: XY and the next");
    key('x',CTRL,60);
    expect(" dog \nXY\n","Ctrl+X cuts both");
    key('v',CTRL,60);
    expect("XY dog XY\nXY\n","Ctrl+V gives each the clipboard's next line");
    key(27); // Escape closes the save's message (expect's Ctrl+S), which would take the Enter
    key(10);
    expect("XY\n dog XY\n\nXY\n","Enter at each caret");
    Check(Byte(s,"_carets")==1 && s.word("_cursor")==11,"carets on the new lines (the main one the second)");
    key('z',CTRL,60);
    expect("XY dog XY\nXY\n","Ctrl+Z undoes the Enters at once");
    key(0x81,0,20);
    Check(!Byte(s,"_selecting") && !sprite(4),"a plain arrow drops them");
    s.memory->Write(s.syms.at("_cursor"),0); s.memory->Write(s.syms.at("_cursor")+1,0);
    Check(next() && next() && Byte(s,"_carets")==1 && s.word("_anchor")==7,"XY, then the next one kept");
    s.memory->Write(s.syms.at("_anchor"),2); // the selection up to the kept one (as an Alt+drag can): [2, 9) and [0, 2)
    key('Q');
    expect("Q\nXY\n","touching selections are merged: their text replaced once (not QQ)");
    Check(!Byte(s,"_carets") && s.word("_cursor")==1,"one caret after it");
    printf("%s multiple selections: Ctrl+D, typing, carets, Backspace, Enter, undo, cut and paste passed\n",model); fflush(stdout);
}
static void CaptureUI(const char* image, const char* symbols, const char* data, bool color) {
    Session s(image,symbols,data,color,"Capture.txt","safe\n");
    s.core.SetIGKBMode(1); Select(s,2);
    s.pad(Start_Key); s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key);
    for(unsigned n=0;n<5;++n) s.pad(Down_Key);
    s.pad(A_Key);
    Check(s.lines().find("TEST")!=std::string::npos,"TEST is inside DRIVERS");
    s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key); Frames(s.core,100); // iGKBv1 is selected; iGKBv2, then TEST follow it
    Check(s.row(0)=="KEYBOARD TEST" && s.row(1)=="iGKBv1","diagnostics identifies the combined adapter");
    Check(s.core.QueueIGKBKey(4,false) && s.core.QueueIGKBMouse(1,127,1) && s.core.QueueIGKBKey(0x28,false),"queue interleaved keyboard and mouse reports");
    Frames(s.core,180);
    auto dump=[&](){std::string text;for(unsigned row=5;row<16;++row)text+=s.row(row)+"|";return text;};
    if(dump().find("61 71 81 FF")==std::string::npos) fprintf(stderr,"capture: %s\n",dump().c_str());
    Check(dump().find("61 71 81 FF")!=std::string::npos && dump().find("85")!=std::string::npos,"raw view retains keyboard, mouse header, coordinates and FF without conversion");
    s.pad(A_Key); Check(s.row(4).find("PAUSED")!=std::string::npos,"A pauses packet display");
    std::string frozen=dump();
    s.core.QueueIGKBMouse(-1,2,0); Frames(s.core,100);
    Check(dump()==frozen,"packet rows remain frozen while paused");
    s.pad(A_Key); Frames(s.core,100);
    Check(dump()!=frozen && dump().find("85 60 81 82")!=std::string::npos,"resume shows bytes captured while paused");
    s.pad(B_Key); Check(!Byte(s,"_module_busy") && Byte(s,"_kb_type")==2 && Byte(s,"_kb_driver")==2 && Byte(s,"_render_text")==1 && Byte(s,"_tb_rows")==16,"TEST preserves the selected driver and restores the editor layout");
    printf("%s combined iGKB raw capture, FF, pause/resume and return passed\n",color?"CGB":"DMG"); fflush(stdout);
}
// iGKBv2 (IGKB2.DRV, type 7; SGBIGKB2.DRV, type 8): the raw HID event firmware's stream through the real menus
enum { PADF_A = 0x01, PADF_DOWN = 0x80, PADF_LEFT = 0x20 }; // src/hardware.inc
static void KeyV2(Session& s, u8 hid, unsigned frames = 6) {
    Check(s.core.QueueIGKBKeyEvent(hid,true) && s.core.QueueIGKBKeyEvent(hid,false),"queue a v2 key"); Frames(s.core,frames);
}
static void V2UI(const char* image, const char* symbols, const char* data, bool color, bool snes = false) {
    Session s(image,symbols,data,color,"V2.txt","abc\ndef\n",{},{},0,snes);
    auto before=Page(s.memory,15);
    s.core.SetIGKBMode(3); Select(s,snes ? 8 : 7);
    Check(Page(s.memory,15)!=before,"iGKBv2 replaces the driver payload");
    const char* model=snes?"SGB":color?"CGB":"DMG";
    s.pad(Start_Key); s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key);
    for(unsigned n=0;n<5;++n) s.pad(Down_Key);
    s.pad(A_Key);
    Check(s.lines().find("iGKBv1")!=std::string::npos && s.lines().find("\x1d iGKBv2")!=std::string::npos,"DRIVERS marks iGKBv2 in use");
    s.pad(B_Key); s.pad(B_Key); Frames(s.core,60);
    Check(!Byte(s,"_module_busy") && Byte(s,"_render_box_top")==255,"back to the editor");
    // typing: a press is the usage, F0 the release; Shift (E1) is a key like any other
    KeyV2(s,0x04);
    s.core.QueueIGKBKeyEvent(0xE1,true); KeyV2(s,0x04); KeyV2(s,0x1E); s.core.QueueIGKBKeyEvent(0xE1,false);
    KeyV2(s,0x2D); KeyV2(s,0x2C); Frames(s.core,60);
    if(s.row(0).find("aA!- abc")!=0) fprintf(stderr,"typed: %s cursor%u\n",s.row(0).c_str(),s.word("_cursor"));
    Check(s.row(0).find("aA!- abc")==0 && s.word("_cursor")==5,"letters, Shift, shifted digits, punctuation and space");
    Check(!(Byte(s,"kb_modifiers")&0x40),"Shift's release lets it go");
    KeyV2(s,0x39); KeyV2(s,0x05); s.core.QueueIGKBKeyEvent(0xE5,true); KeyV2(s,0x05); s.core.QueueIGKBKeyEvent(0xE5,false); KeyV2(s,0x39); KeyV2(s,0x05);
    Frames(s.core,60);
    Check(s.row(0).find("aA!- Bbbabc")==0,"Caps Lock: capitals, the right Shift lower case, again off");
    KeyV2(s,0x2A,30);
    Check(s.word("_cursor")==7 && s.row(0).find("aA!- Bbabc")==0,"Backspace deletes once");
    // held keys repeat on the GB (the firmware sends none): after PAD_REPEAT_DELAY, every PAD_REPEAT_RATE frames
    Check(s.core.QueueIGKBKeyEvent(0x1B,true),"hold x"); Frames(s.core,64);
    Check(s.core.QueueIGKBKeyEvent(0x1B,false),"let x go"); Frames(s.core,30);
    unsigned typed=s.word("_cursor")-7;
    if(typed<3 || typed>14) fprintf(stderr,"repeat typed %u: %s\n",typed,s.row(0).c_str());
    Check(typed>=3 && typed<=14,"a held key repeats (as fast as the editor takes them)");
    Frames(s.core,40); Check(s.word("_cursor")==7+typed,"its release stops it");
    // the left and right modifiers are held separately
    s.core.QueueIGKBKeyEvent(0xE0,true); s.core.QueueIGKBKeyEvent(0xE4,true); s.core.QueueIGKBKeyEvent(0xE0,false); Frames(s.core,10);
    Check(Byte(s,"kb_modifiers")&0x20,"Ctrl still held by the right one");
    s.core.QueueIGKBKeyEvent(0xE4,false); Frames(s.core,10);
    Check(!(Byte(s,"kb_modifiers")&0x20),"both let go: no Ctrl");
    // arrows and Home queue keys; Shift + an arrow selects
    unsigned at=s.word("_cursor");
    KeyV2(s,0x50,20); Check(s.word("_cursor")==at-1,"Left moves the cursor");
    s.core.QueueIGKBKeyEvent(0xE1,true); KeyV2(s,0x4A,20); s.core.QueueIGKBKeyEvent(0xE1,false); Frames(s.core,20);
    Check(s.word("_cursor")==0 && Byte(s,"_selecting"),"Shift + Home selects to the line's start");
    KeyV2(s,0x4F,20);
    // the wheel: a line a notch
    Check(s.core.QueueIGKBWheel(-1),"queue the wheel"); Frames(s.core,30);
    Check(s.word("_cursor")>=s.row(0).size(),"the wheel down moves a line down");
    // the chatpad: Green (DE) held with Q is '!', Orange (DF) with P '='
    Frames(s.core,20); at=s.word("_cursor");
    const u8 chatpad[]={0xDE,0x14,0xF0,0x14,0xF0,0xDE,0xDF,0x13,0xF0,0x13,0xF0,0xDF};
    Check(s.core.QueueIGKBBytes(chatpad,sizeof(chatpad)),"queue chatpad keys"); Frames(s.core,60);
    Check(s.word("_cursor")==at+2 && s.memory->Read(s.syms.at("kb_event_write"))==s.memory->Read(s.syms.at("kb_event_read")),"the chatpad's layers type their symbols");
    // the mouse: E8 dx dy (00 is data within an event, not the idle byte), captured for TEST whole
    Frames(s.core,20);
    unsigned write=Byte(s,"_kb_buffer_write"), y=Byte(s,"_mouse_y"), x=Byte(s,"_mouse_x");
    Check(s.core.QueueIGKBMouse(0,5,0),"queue motion without dx"); Frames(s.core,20);
    if(!snes) Check(Byte(s,"_mouse_y")==y+5 && Byte(s,"_mouse_x")==x,"motion with a 00 byte decodes");
    unsigned buffer=s.syms.at("_kb_scan_code_buffer");
    Check(s.memory->Read(buffer+write)==0xE8 && s.memory->Read(buffer+((write+1)&63))==0 && s.memory->Read(buffer+((write+2)&63))==5,"TEST's capture keeps the event's 00");
    // extended codes (FE): their payloads are skipped, letters' usages or not; the next key types
    Frames(s.core,20); at=s.word("_cursor");
    const u8 extended[]={0xFE,0xBA,0x04,0x01, 0xFE,0xC8,0x05, 0xFE,0xC9,0x06, 0xFE,0x02,0x07,0x08, 0xFE,0xF0,0x02};
    Check(s.core.QueueIGKBBytes(extended,sizeof(extended)),"queue battery, pen pressure and tilt, finger 2"); Frames(s.core,30);
    Check(s.word("_cursor")==at,"extended codes type nothing");
    KeyV2(s,0x04,20); Check(s.word("_cursor")==at+1,"a key after them types");
    if(!snes) {
        const unsigned flags=s.syms.at("igkb_flags");
        Check(s.core.QueueIGKBMouse(80-int(Byte(s,"_mouse_x")),72-int(Byte(s,"_mouse_y")),0),"queue the pointer to the middle"); Frames(s.core,20);
        // a touchpad's finger 1: its motion, half across and a quarter down; a new stroke doesn't jump
        const u8 touch[]={0xFE,0x01,0x10,0x10, 0xFE,0x01,0x30,0x50};
        Check(s.core.QueueIGKBBytes(touch,sizeof(touch)),"queue a stroke"); Frames(s.core,20);
        Check(Byte(s,"_mouse_x")==96 && Byte(s,"_mouse_y")==88,"the touchpad moves the pointer");
        const u8 lift[]={0xFE,0xF0,0x01, 0xFE,0x01,0x80,0x80, 0xFE,0x01,0x81,0x80};
        Check(s.core.QueueIGKBBytes(lift,sizeof(lift)),"queue a lift and a new stroke"); Frames(s.core,20);
        Check(Byte(s,"_mouse_x")==96 && Byte(s,"_mouse_y")==88,"a new stroke starts where it touches, an odd step waits");
        const u8 odd[]={0xFE,0x01,0x82,0x80, 0xFE,0xF0,0x01};
        Check(s.core.QueueIGKBBytes(odd,sizeof(odd)),"queue the odd step's pair"); Frames(s.core,20);
        Check(Byte(s,"_mouse_x")==97 && Byte(s,"_mouse_y")==88,"the odd steps count together");
        const u8 click[]={0xF9}, unclick[]={0xF0,0xF9};
        s.core.QueueIGKBBytes(click,1); Frames(s.core,12);
        Check(s.memory->Read(flags)&1,"the touchpad's click is the left button");
        s.core.QueueIGKBBytes(unclick,2); Frames(s.core,12);
        Check(!(s.memory->Read(flags)&1),"its release");
        // a pen: its place is absolute (x 5/8, y 9/16), its tip the left button; then the mouse again
        const u8 hover[]={0xFE,0xC1,0xE8,0x80,0x40}, tip[]={0xFE,0xC2}, up[]={0xFE,0xC1}, away[]={0xFE,0xC0,0xE8,0x05,0x00};
        s.core.QueueIGKBBytes(hover,sizeof(hover)); Frames(s.core,20);
        Check(Byte(s,"_mouse_x")==80 && Byte(s,"_mouse_y")==36,"a pen places the pointer");
        s.core.QueueIGKBBytes(tip,sizeof(tip)); Frames(s.core,12);
        Check(s.memory->Read(flags)&1,"the pen's tip holds the left button");
        s.core.QueueIGKBBytes(up,sizeof(up)); Frames(s.core,12);
        Check(!(s.memory->Read(flags)&1),"lifting it lets go");
        s.core.QueueIGKBBytes(away,sizeof(away)); Frames(s.core,20);
        Check(Byte(s,"_mouse_x")==85 && Byte(s,"_mouse_y")==36,"out of range, motion is the mouse's again");
    }
    if(!snes) {
        Check(s.core.QueueIGKBMouse(500,500,0),"queue motion off the screen"); Frames(s.core,30);
        Check(Byte(s,"_mouse_x")==159 && Byte(s,"_mouse_y")==143,"the pointer stays on the screen");
    }
    // the gamepad: by position (east the GB's A), the d-pad and left stick the GB's
    const unsigned hram=s.syms.at("kb_button_state");
    const u8 east[]={0xFA,0xA6}, down[]={0xF2}, stick[]={0xF5,0x80,0x00}, center[]={0xF5,0x00,0x00};
    s.core.QueueIGKBBytes(down,1); Frames(s.core,12);
    Check(s.memory->Read(hram)==PADF_DOWN,"the gamepad's d-pad is the GB's");
    const u8 up[]={0xF0,0xF2}; s.core.QueueIGKBBytes(up,2); Frames(s.core,12);
    Check(!s.memory->Read(hram),"its release");
    s.core.QueueIGKBBytes(stick,3); Frames(s.core,12);
    if(s.memory->Read(hram)!=PADF_LEFT) { unsigned w=Byte(s,"_kb_buffer_write"); fprintf(stderr,"stick: %02x bytes",s.memory->Read(hram)); for(unsigned i=8;i;--i) fprintf(stderr," %02x",s.memory->Read(s.syms.at("_kb_scan_code_buffer")+((w-i)&63))); fprintf(stderr,"\n"); }
    Check(s.memory->Read(hram)==PADF_LEFT,"the left stick, out left, is Left");
    s.core.QueueIGKBBytes(center,3); s.core.QueueIGKBBytes(east,2); Frames(s.core,12);
    Check(s.memory->Read(hram)==PADF_A,"east is A, after the player's code");
    const u8 east_up[]={0xF0,0xA6}; s.core.QueueIGKBBytes(east_up,2); Frames(s.core,30);
    Check(!s.memory->Read(hram),"released");
    // each player's buttons are its own: player 2 letting A go leaves player 1's held
    const u8 two[]={0xFA,0xA6,0xFB,0xA6,0xF0,0xA6}, one[]={0xFA,0xF0,0xA6};
    s.core.QueueIGKBBytes(two,sizeof(two)); Frames(s.core,12);
    Check(s.memory->Read(hram)==PADF_A,"player 2's release leaves player 1's A held");
    s.core.QueueIGKBBytes(one,sizeof(one)); Frames(s.core,12);
    Check(!s.memory->Read(hram),"player 1's lets it go");
    // a lost byte (FF where a code starts, or an unknown extended code) lets go of everything held
    const u8 held[]={0x1B,0xE1,0xF2}, lost[]={0xFF}, unknown[]={0xE1,0xF2,0xFE,0x77};
    s.core.QueueIGKBBytes(held,sizeof(held)); Frames(s.core,64);
    Check((Byte(s,"kb_modifiers")&0x40) && s.memory->Read(hram)==PADF_DOWN,"x, Shift and Down held");
    s.core.QueueIGKBBytes(lost,1); Frames(s.core,12);
    at=s.word("_cursor"); Frames(s.core,40);
    Check(!(Byte(s,"kb_modifiers")&0x40) && !s.memory->Read(hram) && s.word("_cursor")==at,"FF lets go: no Shift, no Down, x stops repeating");
    s.core.QueueIGKBBytes(unknown,sizeof(unknown)); Frames(s.core,12);
    Check(!(Byte(s,"kb_modifiers")&0x40) && !s.memory->Read(hram),"an unknown extended code too");
    KeyV2(s,0x04,20); Check(s.word("_cursor")==at+1,"and keys type after it");
    // Super (the GUI key) is the menu, as PS/2's
    Frames(s.core,60); KeyV2(s,0xE3,40);
    Check(!s.lines().empty(),"the GUI key opens the menu");
    KeyV2(s,0x29,40); Check(s.lines().empty(),"Escape closes it");
    if(!snes) {
        GearboyCore cold; cold.Init(); cold.SetEverdriveFolder(s.root.c_str()); cold.SetIGKBMode(3);
        Check(cold.LoadROM(image,!color),"cold boot iGKBv2"); Frames(cold,1000);
        Check(cold.GetMemory()->Read(s.syms.at("_kb_type"))==7 && cold.GetMemory()->Read(s.syms.at("_kb_driver"))==7,"cold boot restores iGKBv2");
    }
    printf("%s iGKBv2 typing, Shift, Caps Lock, repeat, modifiers, arrows, wheel, chatpad, mouse, extended codes, touchpad, pen, capture, gamepad, players, lost bytes and menu passed\n",model); fflush(stdout);
}
// iGKBv2 at the hardware's pace: GEARBOY_IGKB_BRIDGE models the CH559 sending at link.c's rate (235 bytes a
// second, 4 at once) into an AVR bridge with room for 8 bytes (the least the firmware's bursts need: 4 plus
// the rest of an event begun), which loses the rest; linktest.gb, which clocks
// the link every 3 ms or so whatever it's doing, loses none. Fast typing (a key every 5 frames, 12 a second)
// with the mouse moving all the while (the firmware's full rate), in the editor and on the TEST screen, whose
// redraws take frames: every byte must arrive and every key type once.
static void V2PaceUI(const char* image, const char* symbols, const char* data, bool color) {
    setenv("GEARBOY_IGKB_BRIDGE","8",1);
    Session s(image,symbols,data,color,"Pace.txt","\n");
    s.core.SetIGKBMode(3); Select(s,7);
    const char* model=color?"CGB":"DMG";
    const u8 text[]={0x17,0x0B,0x08,0x2C,0x14,0x18,0x0C,0x06,0x0E,0x2C,0x05,0x15,0x12,0x1A,0x11,0x2C,0x09,0x12,0x1B}; // the quick brown fox
    auto type=[&](bool mouse){
        int dx=1;
        for (u8 hid:text) {
            Check(s.core.QueueIGKBKeyEvent(hid,true),"queue a press");
            for (unsigned f=0;f<5;++f) { if (mouse) { s.core.QueueIGKBMouse(dx,0,0); dx=-dx; } Frames(s.core,1); }
            Check(s.core.QueueIGKBKeyEvent(hid,false),"queue a release");
        }
        Frames(s.core,120);
    };
    type(true);
    if(s.row(0)!="the quick brown fox" || s.core.GetIGKBDropped()) fprintf(stderr,"%s typed '%s', bridge dropped %u\n",model,s.row(0).c_str(),s.core.GetIGKBDropped());
    Check(!s.core.GetIGKBDropped() && s.row(0)=="the quick brown fox","fast typing in the editor with the mouse moving: nothing lost");
    s.pad(Start_Key); s.pad(Down_Key); s.pad(Down_Key); s.pad(A_Key);
    for(unsigned n=0;n<5;++n) s.pad(Down_Key);
    s.pad(A_Key); s.pad(Down_Key); s.pad(A_Key); Frames(s.core,100); // iGKBv2 is selected; TEST follows it
    Check(s.row(0)=="KEYBOARD TEST" && s.row(1)=="iGKBv2","TEST names iGKBv2");
    type(false);
    // the screen's 44 bytes (11 rows of "nn: " and 4), less the 00s IGKB2Poll keeps after a code (they may be
    // a payload), must be the stream's last: each key's press, then F0 and the usage
    std::vector<unsigned> shown, sent;
    for(unsigned row=5;row<16;++row) { std::string r=s.row(row); for(size_t at=4;at+1<r.size();at+=3) { unsigned v=std::stoul(r.substr(at,2),nullptr,16); if(v) shown.push_back(v); } }
    for (u8 hid:text) { sent.push_back(hid); sent.push_back(0xF0); sent.push_back(hid); }
    bool tail=shown.size()>=12 && std::equal(shown.begin(),shown.end(),sent.end()-shown.size());
    if(!tail || s.core.GetIGKBDropped()) { fprintf(stderr,"%s TEST shows",model); for(unsigned v:shown) fprintf(stderr," %02X",v); fprintf(stderr,", bridge dropped %u\n",s.core.GetIGKBDropped()); }
    Check(!s.core.GetIGKBDropped() && tail,"fast typing on the TEST screen: every byte, in order");
    s.pad(B_Key);
    unsetenv("GEARBOY_IGKB_BRIDGE");
    printf("%s iGKBv2 at the firmware's pace through an 8-byte bridge: editor and TEST lose nothing\n",model); fflush(stdout);
}
int main(int argc,char** argv) {
    Check(argc==4 || (argc==5 && (!strcmp(argv[4],"mouse") || !strcmp(argv[4],"v2") || !strcmp(argv[4],"pace") || !strcmp(argv[4],"scroll") || !strcmp(argv[4],"find") || !strcmp(argv[4],"column") || !strcmp(argv[4],"carets"))),"usage: test ROM SYM DATA [mouse|v2|pace|scroll|find|column|carets]");
    if (argc==5 && !strcmp(argv[4],"pace")) {
        for(unsigned color=0;color<2;++color) V2PaceUI(argv[1],argv[2],argv[3],color);
        return 0;
    }
    if (argc==5 && !strcmp(argv[4],"v2")) {
        for(unsigned color=0;color<2;++color) V2PaceUI(argv[1],argv[2],argv[3],color);
        for(unsigned color=0;color<2;++color) V2UI(argv[1],argv[2],argv[3],color);
        V2UI(argv[1],argv[2],argv[3],false,true);
        MouseUI(argv[1],argv[2],argv[3],false,false,true);
        MouseUI(argv[1],argv[2],argv[3],false,true,true);
        return 0;
    }
    if (argc==5 && !strcmp(argv[4],"carets")) {
        for(unsigned color=0;color<2;++color) CaretUI(argv[1],argv[2],argv[3],color);
        return 0;
    }
    if (argc==5 && !strcmp(argv[4],"column")) {
        for(unsigned color=0;color<2;++color) ColumnUI(argv[1],argv[2],argv[3],color);
        return 0;
    }
    if (argc==5 && !strcmp(argv[4],"find")) {
        for(unsigned color=0;color<2;++color) FindUI(argv[1],argv[2],argv[3],color);
        return 0;
    }
    if (argc==5 && !strcmp(argv[4],"scroll")) {
        for(unsigned color=0;color<2;++color) ScrollBarUI(argv[1],argv[2],argv[3],color);
        ScrollBarUI(argv[1],argv[2],argv[3],false,true);
        return 0;
    }
    for(unsigned color=0;color<2;++color) ScrollBarUI(argv[1],argv[2],argv[3],color);
    ScrollBarUI(argv[1],argv[2],argv[3],false,true);
    for(unsigned color=0;color<2;++color) FindUI(argv[1],argv[2],argv[3],color);
    for(unsigned color=0;color<2;++color) ColumnUI(argv[1],argv[2],argv[3],color);
    for(unsigned color=0;color<2;++color) CaretUI(argv[1],argv[2],argv[3],color);
    MouseUI(argv[1],argv[2],argv[3],false,true);
    for(unsigned color=0;color<2;++color) V2PaceUI(argv[1],argv[2],argv[3],color);
    for(unsigned color=0;color<2;++color) V2UI(argv[1],argv[2],argv[3],color);
    V2UI(argv[1],argv[2],argv[3],false,true);
    MouseUI(argv[1],argv[2],argv[3],false,false,true);
    MouseUI(argv[1],argv[2],argv[3],false,true,true);
    for(unsigned color=0;color<2;++color) {
        MouseUI(argv[1],argv[2],argv[3],color);
        CaptureUI(argv[1],argv[2],argv[3],color);
        if(argc==5) continue;
        Session s(argv[1],argv[2],argv[3],color,"Typing.txt","abc\ndef\n");
        auto before=Page(s.memory,15);
        s.core.SetIGKBMode(1);
        Select(s,2);
        auto active=Page(s.memory,15);
        Check(before!=active,"selection replaces the driver payload");
        Check(std::vector<u8>(before.begin()+0x570,before.end())==std::vector<u8>(active.begin()+0x570,active.end()),"the rest of page 15 stays intact");
        Check(!s.core.IsPS2KeyboardEnabled() && s.core.GetIGKBMode()==1,"serial devices are exclusive");
        Check(s.core.QueueIGKBKey(4,false) && s.core.QueueIGKBKey(4,true) && s.core.QueueIGKBKey(0x1E,false),"queue manufacturer key bytes");
        Frames(s.core,180);
        if(s.word("_cursor")!=3) fprintf(stderr,"cursor%u row%s\n",s.word("_cursor"),s.row(0).c_str());
        Check(s.word("_cursor")==3 && s.row(0).find("aA1abc")==0,"iGKB serial bytes insert lowercase, uppercase and numbers");
        s.core.QueueIGKBKey(0x2A,false); Frames(s.core,100);
        Check(s.word("_cursor")==2,"iGKB backspace deletes once");
        s.core.QueueIGKBKey(0x7F,false); Frames(s.core,50);
        Check(s.word("_cursor")==2,"unknown adapter bytes are bounded");
        LegacyMouse(s);
        Check(s.core.QueueIGKBMouse(-74,-64,1),"queue mouse move and click"); Frames(s.core,100);
        Check(s.memory->Read(s.syms.at("_mouse_x"))==6 && s.memory->Read(s.syms.at("_mouse_y"))==8,"mouse signs and pixel coordinates decode");
        unsigned anchor=s.word("_cursor");
        Check(s.core.QueueIGKBMouse(18,0,1),"queue drag"); Frames(s.core,100);
        Check(s.memory->Read(s.syms.at("_selecting")) && s.word("_cursor")!=anchor && s.word("_anchor")==anchor,"mouse drag selects text using row hit testing");
        s.core.QueueIGKBMouse(0,0,0); Frames(s.core,30);
        Check(!s.memory->Read(s.syms.at("_mouse_buttons")),"stationary button release reaches the driver");
        s.core.QueueIGKBMouse(127,127,0); Frames(s.core,30);
        Check(s.memory->Read(s.syms.at("_mouse_x"))==151 && s.memory->Read(s.syms.at("_mouse_y"))==135,"$FF movement bytes are valid magnitudes, not idle");
        s.core.QueueIGKBMouse(-127,-127,0); Frames(s.core,30);
        Check(s.memory->Read(s.syms.at("oam_buffer")+9)==32,"mouse pointer uses its own sprite");
        s.core.QueueIGKBMouse(0,0,2); Frames(s.core,100);
        Check(!s.lines().empty(),"right click opens the menu");
        s.core.QueueIGKBMouse(0,0,0); Frames(s.core,30); s.pad(Start_Key);
        Select(s,0);
        unsigned cursor=s.word("_cursor");
        s.core.SetIGKBMode(1); s.core.QueueIGKBKey(4,false); Frames(s.core,80);
        Check(s.word("_cursor")==cursor,"NONE stops peripheral input");
        s.core.SetPS2KeyboardEnabled(true); Select(s,1);
        unsigned insert = s.word("_cursor");
        if (s.memory->Read(s.syms.at("_selecting"))) insert = std::min(insert,s.word("_anchor"));
        s.core.QueuePS2KeyboardScanCode(0x1C); Frames(s.core,100);
        if(s.word("_cursor")!=insert+1) fprintf(stderr,"PS2 cursor%u expected%u type%u SC%02x bytes%u row%s\n",s.word("_cursor"),insert+1,s.memory->Read(s.syms.at("_kb_type")),s.memory->Read(0xFF02),s.memory->Read(s.syms.at("_kb_interrupt_count")),s.row(0).c_str());
        Check(s.word("_cursor")==insert+1,"PS/2 works after swapping back from USB");
        // Shift + an arrow: the keyboard's fake Shift codes around it (E0 F0 12 before, E0 12 after) are ignored,
        // the arrow selects, and the real Shift's release (F0 12) still releases it: lowercase again
        for (u8 code : {0x12, 0xE0,0xF0,0x12, 0xE0,0x74, 0xE0,0xF0,0x74, 0xE0,0x12, 0xF0,0x12}) s.core.QueuePS2KeyboardScanCode(code);
        Frames(s.core,100);
        Check(s.memory->Read(s.syms.at("_selecting")) && s.word("_cursor")==insert+2,"PS/2 Shift + Right selects past the fake Shift codes");
        Check(!(s.memory->Read(s.syms.at("kb_modifiers")) & 0x40),"PS/2 Shift released after an arrow's fake Shift codes");
        s.core.SetIGKBMode(1); Select(s,2);
        GearboyCore cold; cold.Init(); cold.SetEverdriveFolder(s.root.c_str()); cold.SetIGKBMode(1);
        Check(cold.LoadROM(argv[1],!color),"cold boot selected driver"); Frames(cold,1000);
        Check(cold.GetMemory()->Read(s.syms.at("_kb_type"))==2 && cold.GetMemory()->Read(s.syms.at("_kb_driver"))==2,"cold boot restores selected driver from settings and loads its payload");
        printf("%s driver switching, iGKB typing, mouse click/drag, PS/2 return and saved selection passed\n",color?"CGB":"DMG"); fflush(stdout);
        for(unsigned bad=1;bad<=2;++bad) {
            Session rejected(argv[1],argv[2],argv[3],color,"Reject.txt","safe\n",{}, {},bad);
            auto original=Page(rejected.memory,15);
            SelectMenu(rejected,2);
            Check(rejected.lines().find("MODULE DAMAGED")!=std::string::npos,"reject corrupt or mismatched driver file");
            rejected.pad(A_Key); Frames(rejected.core,50);
            Check(Page(rejected.memory,15)==original && rejected.memory->Read(rejected.syms.at("_kb_type"))==1,"bad driver leaves the active PS/2 payload intact");
        }
        printf("%s corrupt payload and foreign OS driver rejected before replacement\n",color?"CGB":"DMG"); fflush(stdout);

    }
}

// SGB fullscreen tile view: TILEVIEW.MOD on the SNES's map (SGBFS_CMD_MAP*), through the real GB frontend and
// Gearboy's protocol model of the SNES side. The browser opens font.tiles; the view sends its fixed tiles (a
// colour each, the frame, the selected tile 2x and 1x), the sheet's 14 rows of the file's tiles and every
// cell: each checked against the file. Right moves the selection (palette 1) and the zoom, Page Down moves
// the sheet, Start's menu and Escape come back to where it was, Close gives the text back; then the same at
// 512x448 (a zoomed pixel 2x2 cells). The page stream goes to build/sgb/tiles.fph.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>
#include <dirent.h>
#include <sys/stat.h>
#include "gearboy.h"
bool g_mcp_stdio_mode=true;
using sgbfs::SGBFS_MAP_HIRES;

static std::vector<u16> pixels(256*224);
static void Check(bool b,const char* msg){if(!b){fprintf(stderr,"FAIL: %s\n",msg);exit(1);}}
static std::vector<u8> Read(const std::string& p){std::ifstream f(p,std::ios::binary);return std::vector<u8>((std::istreambuf_iterator<char>(f)),{});}
static void Write(const std::string& p,const std::vector<u8>& b){std::ofstream f(p,std::ios::binary);f.write((const char*)b.data(),b.size());Check(f.good(),"write SD fixture");}
static std::map<std::string,unsigned> Symbols(const char* p){std::map<std::string,unsigned> r;FILE* f=fopen(p,"r");Check(f,"symbols");char line[512],name[256];unsigned b,a;while(fgets(line,sizeof(line),f))if(sscanf(line,"%x:%x %255s",&b,&a,name)==3)r[name]=a;fclose(f);return r;}
static void Frames(GearboyCore& c,unsigned n){s16 a[AUDIO_BUFFER_SIZE];while(n--){int count=0;c.RunToVBlank(pixels.data(),a,&count);}}
static std::string Chars(const FatPakSGBHost::Row& r){return std::string(r.chars.begin(),r.chars.end());}

int main(int n,char** v){
    setvbuf(stdout,nullptr,_IOLBF,0);
    Check(n==5,"arguments: OS symbols EDITOR.DAT SGB.DAT");
    char dir[]="/tmp/fatpak-sgbtiles-XXXXXX";Check(mkdtemp(dir),"SD");std::string root(dir);
    mkdir((root+"/GBCSYS").c_str(),0700);mkdir((root+"/GBCSYS/MODULES").c_str(),0700);
    Write(root+"/GBCSYS/EDITOR.DAT",Read(v[3]));Write(root+"/GBCSYS/SGB.DAT",Read(v[4]));
    if(DIR* d=opendir("bin/MODULES")){while(dirent* e=readdir(d)){std::string name=e->d_name;
        if(name.size()>4 && name.substr(name.size()-4)==".MOD")Write(root+"/GBCSYS/MODULES/"+name,Read("bin/MODULES/"+name));}closedir(d);}
    std::vector<u8> file=Read("img/ui_font.tiles");
    Check(file.size()>=256*16,"img/ui_font.tiles: 256 tiles or more");
    Write(root+"/font.tiles",file);
    unsigned count=(file.size()+15)/16;

    auto syms=Symbols(v[2]);GearboyCore core;core.Init();core.SetForceSGB(true);core.SetEverdriveFolder(dir);
    auto h=core.GetSGB()->GetFatPakHost();h->Configure(FatPakSGBHost::TerminalV1);
    Check(h->SetRecording("build/sgb/tiles.fph"),"record the session's page stream");
    Check(core.LoadROM(v[1],false),"load OS");auto m=core.GetMemory();
    for(unsigned i=0;i<4000 && !(h->Active() && m->Read(syms.at("_screen_rows"))==28);++i)Frames(core,1);
    Frames(core,600);
    Check(h->Active() && (m->Read(syms.at("sys_info"))&4),"fullscreen");
    auto& model=h->GetModel();
    auto key=[&](unsigned code){Check(h->Inject(1,code,0),"inject key");Frames(core,120);};
    auto selected=[&](){for(const auto& r:model.rows)if(r.start!=r.end)return Chars(r);return std::string();};
    auto box=[&](){std::string b;for(unsigned i=0;i<model.boxRows;++i)b+=Chars(model.boxLines[i])+"|";return b;};
    auto tileByte=[&](unsigned t,unsigned i){return t<count && t*16+i<file.size()?file[t*16+i]:0;};

    // the view's layout (modules/tileview.c): the zoom's top left, the 2x tile's, the sheet's
    unsigned hi=0,unit=1,zx=9,zy=3,bx=20,by=6,sx=9,sy=12;
    auto layout=[&](bool hires){hi=hires;unit=hires?2:1;zx=hires?21:9;zy=hires?13:3;bx=zx+8*unit+3;by=zy+(hires?7:3);
        sx=hires?24:zx;sy=zy+8*unit+1;};
    auto cell=[&](unsigned x,unsigned y){return unsigned(model.mapCells[y*128+x]);};
    // every cell in view against the file: current selected, first the sheet's first tile
    auto matches=[&](unsigned current,unsigned first,bool report)->bool{
        unsigned z=8*unit;
        auto fail=[&](const char* what,unsigned x,unsigned y,unsigned got,unsigned want){
            if(report)fprintf(stderr,"%s at %u,%u: %04x, not %04x\n",what,x,y,got,want);return false;};
        for(unsigned i=0;i<16;++i){
            if(model.mapTiles[16*16+i]!=tileByte(current,i))return fail("the 1x tile's byte",i,0,model.mapTiles[16*16+i],tileByte(current,i));
        }
        for(unsigned r=0;r<14;++r)for(unsigned c=0;c<16;++c){
            unsigned t=first+r*16+c,slot=32+r*16+c,want=slot|(t==current?1u<<10:0);
            if(cell(sx+c,sy+r)!=want)return fail("a sheet cell",sx+c,sy+r,cell(sx+c,sy+r),want);
            for(unsigned i=0;i<16;++i)if(model.mapTiles[slot*16+i]!=tileByte(t,i))return fail("a sheet tile's byte",t,i,model.mapTiles[slot*16+i],tileByte(t,i));
        }
        for(unsigned y=0;y<z;++y)for(unsigned x=0;x<z;++x){
            unsigned py=y/unit,px=x/unit,bit=0x80>>px;
            unsigned want=((tileByte(current,py*2)&bit)?1:0)|((tileByte(current,py*2+1)&bit)?2:0);
            if(cell(zx+x,zy+y)!=want)return fail("a zoomed pixel",zx+x,zy+y,cell(zx+x,zy+y),want);
        }
        if(cell(zx-1,zy-1)!=6 || cell(zx+z,zy-1)!=7 || cell(zx-1,zy+z)!=8 || cell(zx+z,zy+z)!=9)
            return fail("the frame's corners",zx-1,zy-1,cell(zx-1,zy-1),6);
        if(cell(zx,zy-1)!=4 || cell(zx,zy+z)!=5 || cell(zx-1,zy)!=10 || cell(zx+z,zy)!=11)
            return fail("the frame's edges",zx,zy-1,cell(zx,zy-1),4);
        if(cell(bx,by)!=12 || cell(bx+1,by+1)!=15 || cell(bx+3,by+1)!=16)return fail("the 2x and 1x tiles",bx,by,cell(bx,by),12);
        if(cell(0,0)!=0 || cell(sx-1,sy)!=0)return fail("blank cells",0,0,cell(0,0),0);
        return true;};
    auto open=[&](){
        for(unsigned i=0;i<8 && selected().find("font.tiles")==std::string::npos;++i)key(0x83); // Down
        Check(selected().find("font.tiles")!=std::string::npos,"browser selects font.tiles");
        key(10);
        unsigned waited=0;
        for(;waited<3000 && !(model.mapMode==(hi?1|SGBFS_MAP_HIRES:1) && matches(0,0,false));++waited)Frames(core,1);
        printf("tile view sent: %u GB frames\n",waited);};

    open();
    Check(model.mapMode==1,"MAP 1: the view under the bars");
    Check(model.mapColors[0]==0x7FFF && model.mapColors[3]==0 && model.mapColors[4]==0 && model.mapColors[7]==0x7FFF,
          "palette 0 white to black, palette 1 inverted");
    Check(matches(0,0,true),"the first view: every cell and tile");
    for(unsigned i=0;i<600 && Chars(model.bars[1]).find("0/")==std::string::npos;++i)Frames(core,1);
    printf("bars: '%s' '%s'\n",Chars(model.bars[0]).c_str(),Chars(model.bars[1]).c_str());
    Check(Chars(model.bars[0]).find("font.tiles")!=std::string::npos,"the header: the file's name");
    Check(Chars(model.bars[1]).find("0/")!=std::string::npos,"the footer: the tile");
    h->Render(pixels.data());
    Check(h->WritePPM("build/sgb/tiles.ppm"),"screenshot");

    key(0x81); // Right: the next tile selected
    Check(matches(1,0,true),"Right: tile 1 selected, zoomed and copied");
    key(0x87); // Page Down: 224 on, past the sheet: it moves (first 16)
    unsigned waited=0;
    for(;waited<1200 && !(matches(225,16,false) && Chars(model.bars[1]).find("225/")!=std::string::npos);++waited)Frames(core,1);
    printf("Page Down: %u more GB frames, footer '%s'\n",waited,Chars(model.bars[1]).c_str());
    Check(matches(225,16,true),"Page Down: the sheet moves with it");
    Check(Chars(model.bars[1]).find("225/")!=std::string::npos,"the footer follows");

    Check(h->Inject(9,8,8),"Start");Frames(core,4);Check(h->Inject(9,0,0),"release");Frames(core,120);
    Check(model.mapMode==1 && model.boxWidth && box().find("| FILE| EDIT| SETTINGS| HELP| CLOSE|")!=std::string::npos,
          "Start: the host's menu over the view");
    key(27); // Escape: the menu closes, the view again where it was
    for(unsigned i=0;i<600 && !(model.mapMode==1 && !model.boxWidth && matches(225,16,false));++i)Frames(core,1);
    Check(matches(225,16,true) && !model.boxWidth,"the view again where it was");

    Check(h->Inject(9,8,8),"Start");Frames(core,4);Check(h->Inject(9,0,0),"release");Frames(core,120);
    key(0x82);key(10); // CLOSE
    for(unsigned i=0;i<600 && model.mapMode;++i)Frames(core,1);
    Frames(core,180);
    Check(model.mapMode==0 && selected().find("font.tiles")!=std::string::npos,"Close: the browser's text again");

    m->Write(syms.at("_resolution"),2); // SETTINGS > RESOLUTION's 512x448, as the view reads it from its context
    layout(true);
    open();
    Check(model.mapMode==(1|SGBFS_MAP_HIRES),"512x448: MAP 1 at 512x448");
    Check(matches(0,0,true),"512x448: every cell, a zoomed pixel 2x2 cells");
    Check(h->WritePPM("build/sgb/tiles-hires.ppm"),"512x448 screenshot");
    key(0x83); // Down: tile 16
    Check(matches(16,0,true),"512x448: Down selects the next row's tile");
    printf("SGB fullscreen tile view passed\n");
}

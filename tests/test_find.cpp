// EDIT > FIND and REPLACE: FIND.MOD's bars between the text and the on screen keyboard (src/ui/panel.c,
// modules/lib/field.c), typed on a PS/2 keyboard and with the pad and the OSK.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>
#include "GearboyCore.h"
#include "Memory.h"
#include "Processor.h"

bool g_mcp_stdio_mode = true;
static std::vector<u16> frame(256 * 224);
static void Check(bool ok, const char* message) {
    if (!ok) { fflush(stdout); fprintf(stderr, "FAIL: %s\n", message); exit(1); }
}
static std::vector<u8> Read(const std::string& path) {
    std::ifstream file(path.c_str(), std::ios::binary);
    return std::vector<u8>((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}
static void Write(const std::string& path, const std::vector<u8>& bytes) {
    std::ofstream file(path.c_str(), std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    Check(file.good(), "write fixture");
}
static std::map<std::string, unsigned> Symbols(const char* path) {
    std::map<std::string, unsigned> result;
    FILE* file = fopen(path, "r"); Check(file, "open symbols");
    char line[512], name[256]; unsigned bank, address;
    while (fgets(line, sizeof(line), file))
        if (sscanf(line, "%x:%x %255s", &bank, &address, name) == 3) result[name] = address;
    fclose(file); return result;
}
static void Frames(GearboyCore& core, unsigned count) {
    s16 audio[AUDIO_BUFFER_SIZE];
    while (count--) { int n = 0; core.RunToVBlank(frame.data(), audio, &n); }
}

struct Find {
    GearboyCore core;
    Memory* memory;
    std::map<std::string, unsigned> syms;
    std::string root;
    Find(const char* image, const char* symbols, const char* data, bool color, const std::string& text) {
        char folder[] = "/tmp/fatpak-find-XXXXXX"; Check(mkdtemp(folder), "find SD");
        root = folder; mkdir((root + "/GBCSYS").c_str(), 0700); mkdir((root + "/GBCSYS/MODULES").c_str(), 0700);
        Write(root + "/GBCSYS/EDITOR.DAT", Read(data));
        std::string bin = std::string(data).substr(0, std::string(data).find_last_of('/')) + "/MODULES/";
        for (const char* name : {"BROWSER.MOD", "FIND.MOD"}) Write(root + "/GBCSYS/MODULES/" + name, Read(bin + name));
        Write(root + "/Find.txt", std::vector<u8>(text.begin(), text.end()));
        core.Init(); core.SetEverdriveFolder(folder); core.SetPS2KeyboardEnabled(true);
        Check(core.LoadROM(image, !color), "find OS"); Frames(core, 600);
        memory = core.GetMemory(); syms = Symbols(symbols);
        pad(Down_Key); pad(A_Key); Frames(core, 60); // GBCSYS, then the file
        Check(byte("_render_text") == 1, "Find.txt opens in the editor");
    }
    unsigned byte(const char* name) { return memory->Read(syms.at(name)); }
    unsigned word(const char* name) { return byte(name) | (memory->Read(syms.at(name) + 1) << 8); }
    void pad(Gameboy_Keys key) { core.KeyPressed(key); Frames(core, 4); core.KeyReleased(key); Frames(core, 40); }
    void scan(std::initializer_list<u8> codes, unsigned frames = 4) { for (u8 c : codes) core.QueuePS2KeyboardScanCode(c); Frames(core, frames); }
    // a key: its make code (E0 first for an extended one), then its break, then time for the module to draw
    void key(u8 code, bool extended = false) {
        if (extended) scan({0xE0, code}); else scan({code});
        if (extended) scan({0xE0, 0xF0, code}, 90); else scan({0xF0, code}, 90);
    }
    void with(u8 modifier, u8 code, bool extended = false) { scan({modifier}); key(code, extended); scan({0xF0, modifier}, 60); }
    std::string row(unsigned n) { // tile_buffer row n, spaces at its end dropped
        std::string s;
        for (unsigned i = 0; i < 40; ++i) { unsigned c = memory->Read(syms.at("tile_buffer") + n * 40 + i); s += c ? char(c) : ' '; }
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    }
    void shot(const char* name) { // FATPAK_FIND_SHOTS=folder: the screen as a PPM
        const char* dir = getenv("FATPAK_FIND_SHOTS"); if (!dir) return;
        Frames(core, 2);
        FILE* file = fopen((std::string(dir) + "/" + name + ".ppm").c_str(), "wb"); if (!file) return;
        fprintf(file, "P6\n160 144\n255\n");
        for (unsigned i = 0; i < 160 * 144; ++i) { u16 p = frame[i]; const u8 rgb[] = {u8((p >> 11) * 255 / 31), u8(((p >> 5) & 63) * 255 / 63), u8((p & 31) * 255 / 31)}; fwrite(rgb, 1, 3, file); }
        fclose(file);
    }
    void dump() { for (unsigned r = 0; r < 20; ++r) fprintf(stderr, "%2u|%s\n", r, row(r).c_str()); }
};

static std::string Bar(const char* icon, const char* text, bool close) {
    return std::string(icon) + " " + text + (close ? "\x8F\x18" : "");
}

static void Keyboard(const char* image, const char* symbols, const char* data, bool color) {
    Find f(image, symbols, data, color, "one cat two cat three Cat four\nfive cat\n");
    unsigned rows = f.byte("_tb_rows");
    Check(rows == 16, "16 text rows with the bars");
    f.with(0x14, 0x2B); // Ctrl+F
    if (f.byte("_tb_rows") != 15) f.dump();
    Check(f.byte("_tb_rows") == 15 && f.byte("_panel_state") == (0x80 | 1), "Ctrl+F: the find bar takes a row above the footer");
    Check(f.row(15) == Bar("\x05", "\x8D" "Find...", true), "the find bar: its icon, the hint in dim ink, the close button");
    Check(f.byte("_field_caret") == 16, "the cursor in the find bar");
    Check(f.row(19).find("\x1B" "Exit \x0D" "Find \x90Menu") != std::string::npos, "the footer after a key: Escape, Enter and Menu");
    f.shot(color ? "cgb_hint" : "dmg_hint");
    f.key(0x21); f.key(0x1C); f.key(0x2C); // c a t
    Check(f.row(15) == Bar("\x05", "cat", true), "typed: the text replaces the hint");
    f.key(0x5A); // Enter
    Check(f.byte("_selecting") && f.word("_anchor") == 4 && f.word("_cursor") == 7, "Enter selects the first match");
    if (f.row(19).find("1 of 4 matches") == std::string::npos) f.dump();
    Check(f.row(19).find("1 of 4 matches") != std::string::npos, "the footer: 1 of 4 matches");
    f.shot(color ? "cgb_match" : "dmg_match");
    f.key(0x5A);
    Check(f.word("_anchor") == 12 && f.row(19).find("2 of 4 matches") != std::string::npos, "Enter again: the next, 2 of 4");
    f.key(0x66); // Backspace
    Check(f.row(15) == Bar("\x05", "ca", true), "Backspace in the bar");
    f.with(0x14, 0x1A); // Ctrl+Z
    Check(f.row(15) == Bar("\x05", "cat", true), "Ctrl+Z undoes the bar's edit");
    f.with(0x14, 0x35); // Ctrl+Y
    Check(f.row(15) == Bar("\x05", "ca", true), "Ctrl+Y redoes it");
    f.key(0x2F, true); // Menu
    Check(f.byte("_render_box_rows") == 6 && f.byte("_render_box_sel") == 1, "Menu: FIND, REPLACE, REPLACE ALL, CANCEL, on FIND");
    f.key(0x75, true); f.key(0x5A); // up to CANCEL
    Check(!f.byte("_panel_state") && f.byte("_tb_rows") == 16 && f.row(19).find("of 4") == std::string::npos, "CANCEL: the bar goes, the footer's line and column back");
    Check(f.byte("_selecting") && f.word("_anchor") == 12, "the last match stays selected");

    f.key(0x78); // F11: full screen
    Check(!f.byte("_bars_on") && f.byte("_tb_rows") == 18, "F11 hides the bars");
    f.with(0x14, 0x33); // Ctrl+H
    Check(f.byte("_bars_on") && f.byte("_tb_rows") == 14, "Ctrl+H: the bars back, two field rows");
    Check(f.row(14) == Bar("\x05", "cat", true) && f.row(15) == Bar("\x1A", "\x8D" "Replace...", false), "the selection in the find bar, the replace bar's hint");
    f.shot(color ? "cgb_replace" : "dmg_replace");
    f.key(0x0D); // Tab
    Check(f.byte("_field_caret") == 16, "Tab: the cursor in the replace bar");
    f.key(0x23); f.key(0x44); f.key(0x34); // d o g
    Check(f.row(15) == Bar("\x1A", "dog", false), "typed in the replace bar");
    f.key(0x5A); // Enter: the selected match replaced
    if (f.row(19).find("1 replaced, 3 left") == std::string::npos) f.dump();
    Check(f.row(19).find("1 replaced, 3 left") != std::string::npos, "Enter replaces the selected match");
    Check(!f.byte("_selecting") && f.word("_cursor") == 15, "the cursor after the replacement");
    f.scan({0x12}); f.key(0x5A); f.scan({0xF0, 0x12}, 60); // Shift+Enter: no different
    Check(f.byte("_render_box_top") == 255 && f.row(19).find("2 replaced, 2 left") != std::string::npos, "Shift+Enter replaces one, as Enter");
    f.key(0x1F, true); // Super
    Check(f.byte("_render_box_sel") == 2, "Super: the menu on REPLACE");
    f.key(0x72, true); f.key(0x5A); // down to REPLACE ALL
    Check(f.row(19).find("2 replaced") != std::string::npos && f.byte("_render_box_top") == 255, "the menu's REPLACE ALL replaces the rest at once");
    f.key(0x2F, true);
    Check(f.byte("_render_box_sel") == 3, "the menu on REPLACE ALL now");
    f.key(0x76); // Escape
    Check(f.byte("_render_box_top") == 255 && f.byte("_panel_state"), "Escape closes the menu, the bars stay");
    f.key(0x76);
    Check(!f.byte("_bars_on") && f.byte("_tb_rows") == 18 && !f.byte("_panel_state"), "Escape again: CANCEL, full screen again");
    f.pad(Start_Key); f.pad(Down_Key); f.pad(A_Key); // EDIT
    for (unsigned i = 0; i < 8; ++i) f.pad(Down_Key);
    f.pad(A_Key); Frames(f.core, 60); // REPLACE ALL, with the pad: the OSK too
    const std::string find = Bar("\x05", "\x8D" "Find...", true), all = Bar("\x1A", "\x8D" "Replace All", false);
    if (f.row(10) != all) f.dump();
    Check(f.byte("_osk_shown") && f.row(9) == find && f.row(10) == all,
          "EDIT > REPLACE ALL with the pad: the OSK, the empty replace bar says Replace All");
    Check(f.row(19).find("\x03Keyboard \x04Submit") != std::string::npos, "the footer in the pad's buttons");
    f.pad(Select_Key); Frames(f.core, 60);
    Check(!f.byte("_osk_shown") && f.row(14) == find && f.row(15) == all,
          "Select hides the OSK: the bars drawn in their rows again");
    f.pad(Select_Key); Frames(f.core, 60);
    Check(f.byte("_osk_shown") && f.row(9) == find && f.row(10) == all,
          "Select shows it: the bars above it again");
    f.pad(Start_Key);
    Check(f.byte("_render_box_sel") == 3, "Start: the menu on REPLACE ALL");
    f.pad(Down_Key); f.pad(A_Key); // CANCEL
    Check(!f.byte("_osk_shown") && !f.byte("_panel_state"), "CANCEL closes the bars and the OSK");
    printf("%s find and replace with a keyboard passed\n", color ? "CGB" : "DMG");
}

static void Pad(const char* image, const char* symbols, const char* data, bool color) {
    Find f(image, symbols, data, color, "zap zip zap\n");
    f.memory->Write(f.syms.at("_kb_type"), 0); // no keyboard: the pad and the OSK
    f.pad(Start_Key); f.pad(Down_Key); f.pad(A_Key); // EDIT
    for (unsigned i = 0; i < 6; ++i) f.pad(Down_Key);
    f.pad(A_Key); Frames(f.core, 60); // FIND
    Check(f.byte("_osk_shown") && f.byte("_tb_rows") == 10, "without a keyboard the OSK comes up under the find bar");
    Check(f.row(10) == Bar("\x05", "\x8D" "Find...", true), "the find bar above the keyboard");
    Check(f.row(15)[0] == 14, "shift shows the unshifted icon");
    f.shot(color ? "cgb_pad" : "dmg_pad");
    // z: the OSK's fourth row, first key (it starts on 1)
    for (unsigned i = 0; i < 3; ++i) f.pad(Down_Key);
    f.pad(A_Key);
    Check(f.row(10) == Bar("\x05", "z", true), "A types the OSK's key into the bar");
    for (unsigned i = 0; i < 3; ++i) f.pad(Up_Key);
    Check(f.byte("_panel_state") & 4, "the keyboard keeps the pad on its top row");
    f.pad(Up_Key);
    Check(!(f.byte("_panel_state") & 4), "up off the keyboard: the bar has the pad");
    unsigned x = f.memory->Read(f.syms.at("_field_caret") + 1);
    f.pad(Left_Key);
    Check(f.byte("_field_caret") == 11 && f.memory->Read(f.syms.at("_field_caret") + 1) < x, "left moves the cursor in the bar");
    f.pad(Down_Key);
    Check(f.byte("_panel_state") & 4, "down: the keyboard again");
    f.pad(Up_Key);
    Check(!(f.byte("_panel_state") & 4), "and up: the bar again");
    f.pad(A_Key); // a tap: Enter
    if (f.row(19).find("1 of 3 matches") == std::string::npos) f.dump();
    Check(f.byte("_selecting") && f.row(19).find("1 of 3 matches") != std::string::npos, "a tap of A in the bar finds the next match");
    f.pad(Right_Key); // z|
    f.pad(B_Key);
    Check(f.row(10) == Bar("\x05", "\x8D" "Find...", true), "B deletes in the bar");
    f.pad(Right_Key);
    Check(f.byte("_field_sel") == 11 && f.memory->Read(f.syms.at("_field_sel") + 1) == 12 && !f.byte("_field_caret"),
          "right from the bar's end: its close button highlighted, no cursor");
    f.shot(color ? "cgb_close" : "dmg_close");
    f.pad(Left_Key);
    Check(f.byte("_field_sel") == f.memory->Read(f.syms.at("_field_sel") + 1) && f.byte("_field_caret") == 11, "left: back in the bar");
    f.pad(Right_Key);
    f.pad(A_Key);
    Check(!f.byte("_osk_shown") && !f.byte("_panel_state") && f.byte("_tb_rows") == 16, "A on the close button closes the bar and the OSK it opened");
    printf("%s find with the pad passed\n", color ? "CGB" : "DMG");
}

int main(int argc, char** argv) {
    Check(argc == 4, "usage: test_find GBCOS.BIN GBCOS.sym EDITOR.DAT");
    for (bool color : {false, true}) {
        Keyboard(argv[1], argv[2], argv[3], color);
        Pad(argv[1], argv[2], argv[3], color);
    }
    return 0;
}

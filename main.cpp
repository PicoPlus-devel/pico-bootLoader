/*
 * main.cpp - Pico bootLoader: a resident .uf2 bootloader frontend for the
 *            RP2350 retro-emulator family (shared pico_shared framework).
 *
 * Boot flow:
 *   1. The RP2350 bootrom always runs this image (it owns the start of flash).
 *   2. RESUME CHECK: if we got here because an emulator deliberately rebooted
 *      itself to flash a ROM (no-PSRAM path: watchdog_enable), jump straight
 *      back into the already-flashed emulator instead of showing the menu.
 *      A physical reset / power-cycle does NOT set that flag, so it lands here
 *      and shows the menu -- exactly the requested behaviour.
 *   3. Otherwise: init display/SD/USB via the framework, list the emulator
 *      .uf2 files under <BASEDIR>/<HW_CONFIG>/ (BASEDIR defaults to /emu;
 *      overridable via an optional /boot.txt INI on the SD root), identify
 *      which one is currently in the application partition by matching
 *      binary_info program names, and show a picker.
 *
 * Picker semantics (single-slot model):
 *   - One flat list of every .uf2 on SD.
 *   - The entry whose program_name matches the in-flash image is highlighted
 *     as "in flash" (and selected by default).
 *   - Pressing B on the in-flash entry: launch it directly (no flash, VTOR
 *     jump). Pressing B on any other entry: show a "Flashing..." screen for
 *     a brief moment so the user reads it, then flash and launch.
 *
 * The flash map (bootloader region + app partition) lives in
 * pico_shared/BootPartition.cmake and src/boot_config.h (single source).
 *
 * Serial output: all diagnostics go to UART (PICO_DEFAULT_UART, pins 44/45 on
 * Fruit Jam, 115200-8N1). Tag every line with "[bootLoader] " so they stand out
 * when the freshly-launched emulator starts speaking. printf waits for the
 * UART (the SDK's stdio_uart; see main() for why there is no buffered driver),
 * and stdio_flush() before each reboot or launch lets the last line finish.
 */
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <malloc.h>
#include <unistd.h>

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "pico/version.h"
#include "pico/bootrom.h"
#include "pico/rand.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "hardware/structs/powman.h"
#include "hardware/vreg.h"
#include "hardware/flash.h"

#include "FrensHelpers.h"
#include "usb_msc.h"         // C++ linkage (namespace Frens); FRENS_USB_MSC gates it
#include "RomLister.h"
#include "menu.h"
#include "settings.h"
#include "gamepad.h"
#include "gpio_gamepad.h"
#if LCD_ST7789
#include "lcd_video_ext.h"
#endif
#include "nespad.h"
#include "wiipad.h"
#include "tusb.h"
#include "image_convert.h"   // C++ linkage; keep out of the extern "C" block

extern "C" {
#include "boot_config.h"
#include "uf2_loader.h"
#include "uf2_diag.h"
#include "uf2_format.h"
#include "app_launch.h"
#include "storage.h"
#include "program_name.h"
#include "emulators_txt.h"
#include "categories.h"
#include "uf2_crc.h"
#include "flash_record.h"
#include "gui.h"
#include "themes.h"
#include "screensaver.h"
#include "progress_bar.h"
#include "sd_boot_ini.h"
#include "app_display_sync.h"
#include <hardware/divider.h>
}

// Progress-bar colours, picked at compile time to match whichever 16-bit
// pixel format the active backend uses. Hard-coded so the SRAM-resident
// flashProgress callback never has to dereference a palette in flash.
//   HSTX  : RGB555 (5-5-5-1, low bit ignored)
//   !HSTX : RGB444 packed as 0x0RGB (this codebase's PicoDVI encoding,
//           see CC() in pico_shared/menu.cpp)
#if HSTX
#define PB_COL_BORDER 0x0000u   // black
#define PB_COL_EMPTY  0x7FFFu   // white (matches menu background)
#define PB_COL_FILL   0x03E0u   // pure green
#else
#define PB_COL_BORDER 0x0000u   // black
#define PB_COL_EMPTY  0x0FFFu   // white
#define PB_COL_FILL   0x00F0u   // pure green
#endif

// DrawScreen() has external linkage in pico_shared/menu.cpp but is not declared
// in menu.h. It renders the 40x30 charcell screenBuffer into the active video
// framebuffer for one frame. We drive it directly from our own picker loop.
void DrawScreen(int selectedRow, int w = 0, int h = 0, uint16_t *imagebuffer = nullptr,
                int imagex = 0, int imagey = 0);

// splash() is normally provided by each emulator (it is emulator-specific art).
// The bootloader shows no splash, but menu.cpp references the symbol, so give
// the linker a harmless definition.
void splash() {}

// Defined in pico_shared/FrensHelpers.cpp but not declared in FrensHelpers.h.
// Reads the SPI flash JEDEC capacity byte; returns the chip size in bytes.
namespace Frens { uint storage_get_flash_capacity(); }

// Also defined in pico_shared/FrensHelpers.cpp without a header declaration:
// the PSRAM chip size found by initPsram(), 0 when there is none.
namespace Frens { extern size_t psramMemorySize; }

// End of the SRAM heap (linker script); sbrk() never grows past it.
extern char __HeapLimit;

// End of usable flash for app images: build-time partition end, clamped to
// the real chip size reported by the JEDEC ID. Both the loader's runtime
// bound (set in main) and the menu's size gate (buildEmuList) derive from
// this, so the picker never lists an image the loader would refuse.
static uint32_t appFlashEnd()
{
    uint32_t cap = Frens::storage_get_flash_capacity();   // cached after first call
    return (cap >= FLASH_TOTAL_SIZE) ? APP_END_ADDR : (XIP_BASE + cap);
}

#define CPUFREQ_KHZ 252000

#ifndef HW_CONFIG
#define HW_CONFIG 0
#endif

#define COL_FG  DEFAULT_FGCOLOR   // dark text
#define COL_BG  DEFAULT_BGCOLOR   // light background

// Brief on-screen pause (ms) so the "Flashing..." notice registers before
// the bar starts moving. The bar itself is now live during the erase so we
// don't need a long read-time -- just enough to acknowledge the press.
#define FLASH_NOTICE_MS  500

// On picoDVI we have to stop core1 before flashing (see flashAndLaunch
// comment), so the screen goes dark for the whole flash op. Hold the
// "screen will go blank" notice on screen long enough for the user to
// actually read it.
#define PICO_DVI_FLASH_NOTICE_MS  3500

#define LOG(fmt, ...) printf("[bootLoader] " fmt "\n", ##__VA_ARGS__)

// Per-item detail: one line per .uf2, per index row, per category. At 115200
// baud the UART needs ~87 us per character and printf waits for it, so on a
// full card these lines alone would hold up the start-up noticeably. Build with
// EXTRA_CMAKE_ARGS=-DBOOT_VERBOSE_LOG=ON to get them back. The if (0) keeps the
// arguments type-checked when they are compiled out.
#if BOOT_VERBOSE_LOG
#define LOGV(fmt, ...) LOG(fmt, ##__VA_ARGS__)
#else
#define LOGV(fmt, ...) do { if (0) LOG(fmt, ##__VA_ARGS__); } while (0)
#endif

namespace {

#define PROG_NAME_MAX 32
#define IMAGE_KEY_MAX 16
#define DISPLAY_NAME_MAX 40
#define AUX_UF2_MAX 64
// an application's attract feature, its game folders included (pico-system16:
// 130 bytes, picoCPS1 one folder per game: 300 and more); one cut short loses
// folders, and the card check then misses games that are there (see
// src/program_name.c, FEATURE_MAX). The features of all applications share
// one pool (g_attract_pool), each taking what it needs.
#define ATTRACT_FEATURE_MAX 1024
#define ATTRACT_POOL_BYTES 8192
#define REQUIRES_FEATURE_MAX 32

// One entry of the list on screen: 8 bytes. Its file name and program name are
// those of its .uf2 (g_uf2: emuFile, emuProg); the other columns of its row in
// the index file -- artwork key, display name, aux .uf2 -- are read from the
// card when they are needed (emuRow). So the list costs next to nothing in RAM
// however many rows the index file has: the loader runs on boards without
// PSRAM, where it may not grow.
struct SdEmu {
    uint32_t row_ofs;                        // where its row starts in the index file loaded
    uint8_t  uf2;                            // its file in g_uf2
};

// The columns of an entry's row the list does not keep (emuRow).
struct EmuRow {
    char image_key[IMAGE_KEY_MAX];           // emulators.txt column 2 ("md", "nes", ...)
    char display_name[DISPLAY_NAME_MAX];     // emulators.txt column 3 (human-readable)
    char aux_uf2[AUX_UF2_MAX];               // emulators.txt column 4 (aux .uf2 under /roms; "" = none)
};

// One .uf2 found in the config dir. Filled once by scanUf2Dir() and then read
// by buildEmuList() for every category, so walking into a category costs no
// directory scan and no binary_info re-parse.
struct Uf2File {
    char     filename[ROMLISTER_MAXPATH];    // basename
    char     prog_name[PROG_NAME_MAX];       // from binary_info; never empty once stored
    uint32_t ext_hi;                         // last flash address the image touches
    bool     ext_known;                      // false when the extent probe failed
    const char *attract;                     // "attract:<paths>" from binary_info (in g_attract_pool), "" = takes no part
    bool     needs_psram;                    // "requires:psram", or "@psram" in attract
};

char  g_emuDir[80];                   // "<BASEDIR>/<HW_CONFIG>"
Uf2File g_uf2[64];                    // every readable .uf2 in g_emuDir
int   g_uf2_count = 0;
static char g_attract_pool[ATTRACT_POOL_BYTES]; // the attract features of g_uf2[], one after another
static unsigned g_attract_used = 0;
#define EMU_LIST_MAX 128
SdEmu g_emus[EMU_LIST_MAX];           // the list currently on screen (one category's worth)
static_assert(sizeof(g_uf2) / sizeof(g_uf2[0]) <= 256, "SdEmu::uf2 is a uint8_t index into g_uf2");
int   g_emu_count = 0;                // entries actually shown (matched in the index file)
int   g_emu_seen  = 0;                // total .uf2 files found in g_emuDir, pre-filter
int   g_list_need_psram = 0;          // rows buildEmuList() left out: they need PSRAM, the board has none
char  g_flash_prog_name[PROG_NAME_MAX] = {0};   // currently-flashed image's program name
int   g_flash_idx = -1;                         // index into g_emus, or -1 if none matches
// True when the in-flash image has the same program_name as g_emus[g_flash_idx]
// but its CRC32 differs from the SD .uf2 -- meaning the user dropped a newer
// build onto the card. Pressing A on that entry takes the flash path instead
// of the in-flash launch.
bool  g_flash_drift = false;

// An entry's file name and program name (the binary's own spelling).
inline const char *emuFile(int i) { return g_uf2[g_emus[i].uf2].filename; }
inline const char *emuProg(int i) { return g_uf2[g_emus[i].uf2].prog_name; }

// An entry's other columns, read from the card: the last few are kept, so a
// screen of the list or a launch reads each row once. The reference holds
// until EMU_ROW_CACHE other rows have been read.
#define EMU_ROW_CACHE 4
const EmuRow &emuRow(int i)
{
    static struct {
        unsigned gen;    // emulators_txt_generation() it was read in, 0 = empty
        uint32_t ofs;
        uint32_t used;
        EmuRow   row;
    } cache[EMU_ROW_CACHE];
    static uint32_t tick = 0;
    static const EmuRow none = {};
    if (i < 0 || i >= g_emu_count) return none;
    const unsigned gen = emulators_txt_generation();
    const uint32_t ofs = g_emus[i].row_ofs;
    int slot = 0;
    for (int k = 0; k < EMU_ROW_CACHE; k++) {
        if (cache[k].gen == gen && cache[k].ofs == ofs) {
            cache[k].used = ++tick;
            return cache[k].row;
        }
        if (cache[k].used < cache[slot].used) slot = k;   // the least recently used
    }
    auto &c = cache[slot];
    if (!emulators_txt_row_at(ofs, c.row.image_key, sizeof(c.row.image_key),
                              c.row.display_name, sizeof(c.row.display_name),
                              c.row.aux_uf2, sizeof(c.row.aux_uf2))) {
        c.gen = 0;
        c.used = 0;
        return none;
    }
    c.gen = gen;
    c.ofs = ofs;
    c.used = ++tick;
    return c.row;
}

// The name the menu shows: the row's display name, else the program name.
const char *emuName(int i)
{
    const EmuRow &r = emuRow(i);
    return r.display_name[0] ? r.display_name : emuProg(i);
}

// Paths built at boot from /boot.txt (or its defaults). Consumed everywhere
// the old EMULATORS_TXT_PATH / GUI_MODE_PATH macros used to be.
char  g_index_path[144];              // "<BASEDIR>/<INDEX>"
char  g_guimode_path[80];             // "<BASEDIR>/.guimode"
char  g_base_dir[64];                 // BASEDIR, for building category config paths
char  g_categories_path[144];         // "<BASEDIR>/categories.txt"

// True when categories.txt parsed and holds at least one row. When false the
// picker is what it always was: one flat carousel driven by the INDEX file.
bool  g_have_categories = false;

// Bare filename of the categories index. Not configurable in /boot.txt: a card
// either has categories or it doesn't, and INDEX already names the flat list.
#define CATEGORIES_TXT "categories.txt"

// What the loader last wrote to flash, mirrored from <g_emuDir>/.flashed (see
// flash_record.h). g_flashrec is the working copy, g_flashrec_disk what the
// file holds, so the card is only written when something changed.
flash_records_t g_flashrec;
flash_records_t g_flashrec_disk;
char  g_flashrec_path[96];            // "<BASEDIR>/<HW_CONFIG>/.flashed"

// --- Attract mode (pico_shared/attract.h) -------------------------------------
// After a while without input the picker runs to a random application that
// takes part and starts it; the application starts a random game and hands
// back when nobody touched a control for ATTRACT_GAME_MINUTES.
//
// The game time travels in the attract word, so changing it needs no change
// in the applications.
#define ATTRACT_GAME_MINUTES 3
// Non-zero while attract mode starts an application: handoffToApp() writes the
// attract word (0 = a normal start, which also clears a word an earlier attract
// start left), and the screens that wait for a button give up by themselves.
uint32_t g_launch_attract_minutes = 0;
// This boot follows an application that attract mode started and that handed
// back: the picker starts the next one soon, without the idle wait.
bool g_attract_continue = false;
// ATTRACT= as the help screen reports it.
bool g_attract_on = true;
// Text-mode footer line while attract mode runs the menu; nullptr otherwise.
const char *g_attract_footer = nullptr;

// The applications attract mode can start, built at its first run (it reads
// every category's config file and checks the card for each application's
// games). cats: bit per category that lists it (bit 0 without categories).
struct AttractCand {
    uint8_t  uf2;       // g_uf2 index
    uint32_t cats;
};
AttractCand g_att_cand[64];
int      g_att_cand_count = -1;       // -1: not built yet this boot
uint64_t g_att_dead = 0;              // bit per candidate that could not be started

// Boot-time checkpoint: ms since power-on and since the previous checkpoint,
// so a serial log shows where the start-up time goes.
void logPhase(const char *what)
{
    static uint32_t prev = 0;
    uint32_t now = to_ms_since_boot(get_absolute_time());
    LOG("T+%lu ms (+%lu): %s", (unsigned long)now, (unsigned long)(now - prev), what);
    prev = now;
}

// A recorded range comes from a file on the card, so check that it lies in
// this chip's app partition before CRCing it through XIP.
bool rangeInPartition(const uf2_fingerprint_t &fp)
{
    uint32_t end = appFlashEnd();
    return fp.image_base >= APP_BASE_ADDR && fp.image_base < end &&
           fp.image_size > 0 && fp.image_size <= end - fp.image_base;
}

// True when the `role` record names `filename` and the flash range it names
// still CRCs to the recorded value: flash still holds what was written from
// that file. Flash-only CRC, no SD access at all.
bool recordRangeIntact(flash_record_role_t role, const char *filename)
{
    const flash_record_t &rec = g_flashrec.row[role];
    if (!rec.valid || strcmp(rec.filename, filename) != 0) return false;
    if (!rangeInPartition(rec.fp)) return false;
    uint32_t crc = 0;
    return uf2_fingerprint_from_xip(rec.fp.image_base, rec.fp.image_size, &crc) &&
           crc == rec.fp.crc;
}

// True when the `role` record names `filename`, <dir>/<filename> still has the
// recorded size and timestamp, and the flash range the record names still
// CRCs to the recorded value: then flash holds exactly what the file holds,
// without reading the file. Flash-only CRC, no SD reads beyond one f_stat.
bool recordStillMatches(flash_record_role_t role, const char *dir, const char *filename)
{
    return flash_record_file_unchanged(&g_flashrec.row[role], dir, filename) &&
           recordRangeIntact(role, filename);
}

// Note that flash now holds the image of <dir>/<filename> (fingerprint `fp`).
void recordInFlash(flash_record_role_t role, const char *dir, const char *filename,
                   const uf2_fingerprint_t &fp)
{
    if (!flash_record_set(&g_flashrec.row[role], dir, filename, &fp)) {
        LOG("flash record: cannot stat %s/%s; row left out", dir, filename);
    }
}

// Where emulators.txt column 4 is looked for first: the value is a path
// relative to this folder ("doom/doom1-whx-bootloader.uf2"), so the data sits
// with the application's other files and updateAll can install it.
#define AUX_ROMS_DIR "/roms"

// Room for either place resolveAuxPath() looks: "/roms/<column 4>", or
// "<g_emuDir>/<file name>". Sized to that rather than FF_MAX_LFN, as these
// buffers sit on core0's 3 KB stack on top of main()'s own frame.
#define AUX_PATH_MAX (sizeof(g_emuDir) + AUX_UF2_MAX)

// The file name part of a column-4 value.
const char *auxBaseName(const char *aux)
{
    const char *slash = strrchr(aux, '/');
    return slash ? slash + 1 : aux;
}

// Find the file a column-4 value names: /roms/<aux> first, then the same file
// name in the config dir, next to the application. `full` (AUX_PATH_MAX) gets
// its path and, unless it is null, `dir` (AUX_PATH_MAX) its folder. When
// neither exists, they describe the /roms place -- the one to tell the user
// about -- and the result is false.
bool resolveAuxPath(const char *aux, char *full, char *dir)
{
    while (*aux == '/') aux++;
    FILINFO fi;
    snprintf(full, AUX_PATH_MAX, "%s/%s", AUX_ROMS_DIR, aux);
    bool found = f_stat(full, &fi) == FR_OK && !(fi.fattrib & AM_DIR);
    if (!found) {
        snprintf(full, AUX_PATH_MAX, "%s/%s", g_emuDir, auxBaseName(aux));
        found = f_stat(full, &fi) == FR_OK && !(fi.fattrib & AM_DIR);
        if (!found) snprintf(full, AUX_PATH_MAX, "%s/%s", AUX_ROMS_DIR, aux);
    }
    if (dir) snprintf(dir, AUX_PATH_MAX, "%.*s", (int)(auxBaseName(full) - full - 1), full);
    return found;
}

// Write .flashed if the working copy differs from the file. A failure (write-
// protected or full card) only means the next boot checks the slow way.
void saveFlashRecord()
{
    bool same = true;
    for (int r = 0; r < FLASH_RECORD_COUNT; r++) {
        if (!flash_record_equal(&g_flashrec.row[r], &g_flashrec_disk.row[r])) same = false;
    }
    if (same || !g_flashrec_path[0]) return;
    if (flash_record_save(g_flashrec_path, &g_flashrec)) {
        g_flashrec_disk = g_flashrec;
        LOG("flash record: %s updated", g_flashrec_path);
    } else {
        LOG("flash record: writing %s failed; the next boot checks the slow way",
            g_flashrec_path);
    }
}

#define GUI_SLIDE_PX_PER_FRAME 20            // 320 / 20 = 16 frames ≈ 270 ms
// Vertical travel is 240 rows rather than 320 columns, so the per-frame step
// is scaled to keep both transitions the same 16 frames long -- a level
// change that ran visibly quicker than a neighbour change would read as a
// different kind of movement rather than the same gesture on another axis.
#define GUI_SLIDE_PY_PER_FRAME 15            // 240 / 15 = 16 frames

// Fallback label derived from filename when binary_info parsing fails:
//   "picogenesisPlus_AdafruitFruitJam_arm_piousb.uf2" -> "picogenesisPlus"
void makeLabelFromFilename(const char *fname, char *out, size_t n)
{
    char tmp[ROMLISTER_MAXPATH];
    strncpy(tmp, fname, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';

    char *dot = strrchr(tmp, '.');
    if (dot && strcasecmp(dot, ".uf2") == 0) *dot = '\0';
    char *us = strchr(tmp, '_');
    if (us) *us = '\0';

    strncpy(out, tmp, n - 1);
    out[n - 1] = '\0';
}

void centerText(int row, const char *text, int fg, int bg)
{
    int len = (int)strlen(text);
    int x = (SCREEN_COLS - len) / 2;
    if (x < 0) x = 0;
    putText(x, row, text, fg, bg);
}

// Paint one menu frame. The flashed entry (g_flash_idx) gets a leading marker
// to identify it as "the one currently in flash"; the selected row is shown
// inverted. Both compose when the flashed row is also the selected row.
void drawMenu(int sel, int top, int visible)
{
    ClearScreen(COL_BG);
    centerText(0, "RP2350 bootloader " SWVERSION, COL_FG, COL_BG);

    char hdr[SCREEN_COLS + 1];
    snprintf(hdr, sizeof(hdr), "Config %d   %s", HW_CONFIG, g_emuDir);
    centerText(1, hdr, COL_FG, COL_BG);

    char bar[SCREEN_COLS + 1];
    memset(bar, ' ', SCREEN_COLS);
    bar[SCREEN_COLS] = '\0';

    for (int i = 0; i < visible && (top + i) < g_emu_count; i++) {
        int idx = top + i;
        bool seld    = (idx == sel);
        bool flashed = (idx == g_flash_idx);
        int fg = seld ? COL_BG : COL_FG;
        int bg = seld ? COL_FG : COL_BG;
        int row = STARTROW + i;
        putText(0, row, bar, fg, bg);
        // Prefer the friendly name from emulators.txt; fall back to the
        // binary_info / filename-derived label when the txt has no row for
        // this prog_name.
        const char *name = emuName(idx);
        char line[SCREEN_COLS + 1];
        // Two prefix characters: selection marker, then flash-state marker.
        // ">" = cursor; "*" = currently in flash and matches SD;
        // "!" = currently in flash but SD copy differs (will reflash on launch).
        char flashMark = ' ';
        if (flashed) flashMark = g_flash_drift ? '!' : '*';
        snprintf(line, sizeof(line), "%c %c %s",
                 seld ? '>' : ' ',
                 flashMark,
                 name);
        putText(1, row, line, fg, bg);
    }

    // buttonLabel1 is the label of the button that triggers Btn::A on the
    // attached pad (e.g. "A" on NES, "B" on XInput, "O" on PlayStation).
    char buttonLabel1[2];
    char buttonLabel2[2];
    getButtonLabels(buttonLabel1, buttonLabel2);

    char hint[SCREEN_COLS + 1];
    centerText(SCREEN_ROWS - 4, "* in flash    ! SD differs (reflash)",
               COL_FG, COL_BG);
    centerText(SCREEN_ROWS - 3, g_attract_footer ? g_attract_footer
                                                 : "UP / DOWN : choose   SELECT : options", COL_FG, COL_BG);
    // '_' rather than spaces for the gap: putText collapses whitespace runs,
    // so a space-padded string would render shorter than centerText measured
    // it with strlen() and the line would sit off-centre. putText turns '_'
    // back into a literal space (menu.cpp:598).
    if (g_have_categories) {
        snprintf(hint, sizeof(hint), "%s : start____%s : back____START : help",
                 buttonLabel1, buttonLabel2);
    } else {
        snprintf(hint, sizeof(hint), "%s : start____START : help", buttonLabel1);
    }
    centerText(SCREEN_ROWS - 2, hint, COL_FG, COL_BG);
}

// The category level's text menu. Same chrome as drawMenu(), minus the
// flash-state markers -- a category is not a thing that can be in flash.
void drawCategoryMenu(int sel, int top, int visible)
{
    ClearScreen(COL_BG);
    centerText(0, "RP2350 bootloader " SWVERSION, COL_FG, COL_BG);

    char hdr[SCREEN_COLS + 1];
    snprintf(hdr, sizeof(hdr), "Config %d   %s", HW_CONFIG, g_emuDir);
    centerText(1, hdr, COL_FG, COL_BG);

    char bar[SCREEN_COLS + 1];
    memset(bar, ' ', SCREEN_COLS);
    bar[SCREEN_COLS] = '\0';

    const int count = categories_count();
    for (int i = 0; i < visible && (top + i) < count; i++) {
        int idx = top + i;
        bool seld = (idx == sel);
        int fg = seld ? COL_BG : COL_FG;
        int bg = seld ? COL_FG : COL_BG;
        int row = STARTROW + i;
        putText(0, row, bar, fg, bg);
        char line[SCREEN_COLS + 1];
        snprintf(line, sizeof(line), "%c %s",
                 seld ? '>' : ' ', categories_name(idx));
        putText(1, row, line, fg, bg);
    }

    char buttonLabel1[2];
    char buttonLabel2[2];
    getButtonLabels(buttonLabel1, buttonLabel2);

    char hint[SCREEN_COLS + 1];
    centerText(SCREEN_ROWS - 3, g_attract_footer ? g_attract_footer
                                                 : "UP / DOWN : choose   SELECT : options", COL_FG, COL_BG);
    snprintf(hint, sizeof(hint), "%s : open____START : help", buttonLabel1);
    centerText(SCREEN_ROWS - 2, hint, COL_FG, COL_BG);
}

void showMessage(const char *l1, const char *l2, const char *l3)
{
    ClearScreen(COL_BG);
    if (l1) centerText(12, l1, COL_FG, COL_BG);
    if (l2) centerText(14, l2, COL_FG, COL_BG);
    if (l3) centerText(16, l3, COL_FG, COL_BG);
}

// --- Graphical error-screen rendering --------------------------------------
//
// The error screen is composed in two layers per frame:
//   1. Charcell layer (via DrawScreen): title in a red bar, message body in an
//      ASCII-bordered box, "Press RESET" line. Carries all the words.
//   2. Direct-framebuffer overlay (overlayErrorDecor below): diagonal yellow/
//      black caution-tape bands top + bottom, a big yellow disk with a red
//      "!" punched through the top stripe band. Pure pixel writes -- nothing
//      goes through the charcell pipeline. Drawn AFTER DrawScreen so it sits
//      on top of (and overwrites) any charcell content in those bands.
//
// Both layers are repainted every frame in the fatalErrorScreen pump loop, so
// nothing has to persist between frames.

// NesMenuPalette indices used by the charcell layer. 0x16 / 0x06 are NES reds,
// 0x30 is white. Picked to match the bright FB-direct red so the layers don't
// clash visually.
#define COL_ERR_BG  0x06
#define COL_ERR_FG  0x30

// 16-bit pixel colours for the FB-direct overlay. Two encodings depending on
// the active backend -- the same split progress_bar.cpp uses.
//   HSTX  : RGB555  (bit layout 0RRRRR GGGGG BBBBB)
//   !HSTX : RGB444  packed as 0x0RGB (this codebase's PicoDVI encoding)
#if HSTX
#define ERRPX_YELLOW  0x7FE0u
#define ERRPX_BLACK   0x0000u
#define ERRPX_RED     0x7C00u
#else
#define ERRPX_YELLOW  0x0FF0u
#define ERRPX_BLACK   0x0000u
#define ERRPX_RED     0x0F00u
#endif

// Get the active backend's 320x240 framebuffer. Returns nullptr when there
// isn't one (PicoDVI line-stream mode without a framebuffer) -- the caller
// silently skips overlay in that case and the user still gets the charcell
// layer alone.
static uint16_t *getActiveFramebuffer()
{
#if FRENS_VIDEO_HAS_FRAMEBUFFER
    return Frens::Video::fbActive() ? Frens::Video::fbBase() : nullptr;
#else
    return nullptr;
#endif
}

// Caution-tape stripe band: diagonal yellow/black stripes filling a horizontal
// strip [y0, y0+h). Stripe width fixed at 12 px which gives a clear "caution"
// look without going dizzy.
static void drawStripeBand(uint16_t *fb, int y0, int h)
{
    const int W = 320;
    for (int dy = 0; dy < h; dy++) {
        int y = y0 + dy;
        uint16_t *row = fb + y * W;
        for (int x = 0; x < W; x++) {
            row[x] = (((x + y) / 12) & 1) ? ERRPX_YELLOW : ERRPX_BLACK;
        }
    }
}

// Big yellow "!" disk centered horizontally at x=cx, vertically at y=cy.
// Sits half-embedded in the top stripe band so the icon visually breaks
// through it -- the whole point of having it there.
static void drawWarningDisk(uint16_t *fb, int cx, int cy, int r)
{
    const int W = 320;
    const int rSq        = r * r;
    const int rSqInner   = (r - 3) * (r - 3);
    // Yellow disk (with black outline ring carved out of the same loop).
    for (int y = cy - r; y <= cy + r; y++) {
        if (y < 0 || y >= 240) continue;
        for (int x = cx - r; x <= cx + r; x++) {
            int dx = x - cx, dy = y - cy;
            int d  = dx * dx + dy * dy;
            if (d > rSq) continue;
            fb[y * W + x] = (d >= rSqInner) ? ERRPX_BLACK : ERRPX_YELLOW;
        }
    }
    // Red "!" inside: a 5-px-wide bar above a 5x5 dot below.
    auto fillRect = [&](int x0, int y0, int x1, int y1, uint16_t col) {
        for (int y = y0; y <= y1; y++) {
            if (y < 0 || y >= 240) continue;
            for (int x = x0; x <= x1; x++) {
                if (x < 0 || x >= W) continue;
                fb[y * W + x] = col;
            }
        }
    };
    fillRect(cx - 2, cy - 14, cx + 2, cy + 4,  ERRPX_RED);  // tall bar
    fillRect(cx - 2, cy + 8,  cx + 2, cy + 13, ERRPX_RED);  // dot
}

// Direct-framebuffer overlay. Called after DrawScreen() each frame so it
// stays on top of the charcell pipeline.
static void overlayErrorDecor()
{
    uint16_t *fb = getActiveFramebuffer();
    if (!fb) return;

    drawStripeBand(fb, 0,   16);     // top caution-tape band
    drawStripeBand(fb, 224, 16);     // bottom caution-tape band
    drawWarningDisk(fb, 160, 16, 22);  // breaks through the top band
}

// Charcell layout. Avoids rows 0..1 and 28..29 since those get overwritten
// by the stripe overlay. Title and "Press RESET" use the same red bg as the
// FB-direct red so the layers blend rather than clash.
// Paint a full-width solid background row.
//
// putText() collapses consecutive whitespace -- a 40-space string ends up
// writing only one cell, leaving the rest of the row untouched. Use '_' so
// each cell is treated as a non-space character; putText converts it back to
// a literal space at write time (menu.cpp:598), giving us a proper solid-bg
// row with no visible characters.
void solidBar(int row, int fg, int bg)
{
    char bar[SCREEN_COLS + 1];
    memset(bar, '_', SCREEN_COLS);
    bar[SCREEN_COLS] = '\0';
    putText(0, row, bar, fg, bg);
}

void drawErrorScreen(const char *title, const char *l1, const char *l2, const char *l3)
{
    ClearScreen(COL_BG);

    // Title bar: solid red row with white centered title. Sits below the
    // bottom edge of the warning disk (which lands around scanline 38 ~= row 4).
    solidBar(5, COL_ERR_FG, COL_ERR_BG);
    if (title) centerText(5, title, COL_ERR_FG, COL_ERR_BG);

    // ASCII box around the three message lines (rows 10..14).
    const int boxW = 36;
    const int boxX = (SCREEN_COLS - boxW) / 2;
    char border[SCREEN_COLS + 1];
    border[0] = '+';
    for (int i = 1; i < boxW - 1; i++) border[i] = '-';
    border[boxW - 1] = '+';
    border[boxW] = '\0';

    putText(boxX, 10, border, COL_FG, COL_BG);
    for (int r = 11; r <= 13; r++) {
        putText(boxX,            r, "|", COL_FG, COL_BG);
        putText(boxX + boxW - 1, r, "|", COL_FG, COL_BG);
    }
    putText(boxX, 14, border, COL_FG, COL_BG);

    const char *lines[3] = { l1, l2, l3 };
    for (int i = 0; i < 3; i++) {
        if (lines[i]) centerText(11 + i, lines[i], COL_FG, COL_BG);
    }

    // "Press RESET" bar: another solid red row above the bottom stripe band.
    solidBar(21, COL_ERR_FG, COL_ERR_BG);
    centerText(21, "Press a button or RESET to retry", COL_ERR_FG, COL_ERR_BG);
}

uint32_t readPads(bool pace);   // below; the error screen polls the controls too

// True while any key of a USB keyboard is down (modifiers included).
bool anyKeyDown()
{
    const io::KeyboardState &kb = io::getCurrentKeyboardState();
    if (kb.modifier)
        return true;
    for (int i = 0; i < 6; i++) {
        if (kb.keycode[i])
            return true;
    }
    return false;
}

// Render the error screen and never return.
//
// The screen is entirely static (no animation), so on backends with
// a persistent framebuffer (HSTX, PicoDVI in framebuffer mode) we paint once
// and then just pump USB. Redrawing every frame causes visible flicker: the
// stripe rows go briefly blank between DrawScreen (which writes charcell bg
// to those rows) and overlayErrorDecor (which paints stripes on top), and
// the DMA scanout catches that gap.
//
// PicoDVI in line-stream mode has no framebuffer; every scanline is rebuilt
// from screenBuffer on the fly, so DrawScreen must run every frame. The
// overlay does nothing there (no framebuffer to write to) -- but DrawScreen
// alone never tears because the line pipeline is single-pass.
[[noreturn]] void fatalErrorScreen(const char *title,
                                   const char *l1, const char *l2, const char *l3)
{
    LOG("FATAL: %s", title ? title : "(no title)");
    if (l1) LOG("       %s", l1);
    if (l2) LOG("       %s", l2);
    if (l3) LOG("       %s", l3);
    drawErrorScreen(title, l1, l2, l3);

    bool persistentFB = (getActiveFramebuffer() != nullptr);

    // One-shot paint. DrawScreen pushes the charcell layer into the FB (or
    // the line pipeline on line-stream); overlay then sits on top on FB-mode.
    DrawScreen(-1);
    if (persistentFB) overlayErrorDecor();

    // Any button or key restarts the board, as RESET does. It has to be let go
    // first, so that one still held when the screen comes up does not restart
    // it straight away.
    bool released = false;
    for (;;) {
        const bool pressed = readPads(true) != 0 || anyKeyDown();   // paces to vsync, pumps USB
        if (!persistentFB) DrawScreen(-1);  // line-stream needs every frame
        if (!pressed) {
            released = true;
        } else if (released) {
            LOG("Button pressed on the error screen: restarting");
            watchdog_reboot(0, 0, 0);
            for (;;) tight_loop_contents();
        }
    }
}

// One frame's worth of input, merged from every source the board has, in
// io::GamePadState::Button bits. Paces to 60 fps, pumps USB, blinks the
// onboard LED, and hot-plug-probes the Wii pad -- i.e. this is the whole
// per-frame housekeeping, not just the button read.
//
// Shared by the picker loop and the help screen; edge detection
// (pushed = btns & ~prev) stays with each caller since they track their own
// prevButtons. The nespad_read_start() / _finish() bracket keeps its original
// spacing: the frame-counter and LED work sits between them so the PIO shift
// register has time to clock out before we block on the result.
//
// `pace` exists only for USB drive mode. PaceFrames60fps() busy-waits for
// vsync, which is what every other screen wants, but there it would cap
// Frens::usbMscTask() at 60 calls a second and throttle the transfer to a
// crawl. That screen passes false and spends the frame on USB instead; it
// repaints only when the mounted state changes, so nothing needs the pacing.
uint32_t readPads(bool pace = true)
{
    using Btn = io::GamePadState::Button;

    if (pace) Frens::PaceFrames60fps(false, true);
#if NES_PIN_CLK != -1
    nespad_read_start();
#endif
    auto count = Frens::Video::frameCount();
    auto onOff = hw_divider_s32_quotient_inlined(count, 60) & 1;
    Frens::blinkLed(onOff);
#if NES_PIN_CLK != -1
    nespad_read_finish();   // populates nespad_states[]
#endif
    tuh_task();
#if WIIPAD_DELAYED_START and WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    // Probe once per second (onOff toggles at 60 frames) so we pick up a
    // pad that was plugged in after boot. wiipad_begin() is a no-op once
    // connected.
    if (!wiipad_is_connected() && onOff) {
        wiipad_begin();
    }
#endif
    uint32_t btns = io::getCurrentGamePadState(0).buttons |
                    io::getCurrentGamePadState(1).buttons;
#if FRENS_GPIO_GAMEPAD
    btns |= io::readGpioGamePad();
#endif
    // nespad_states_ext[] and wiipad_read() use their own bit layouts (wire
    // order / Wii nunchuk layout). Translate them into the same
    // io::GamePadState::Button bits the callers check via Btn::*.
#if NES_PIN_CLK != -1 || NES_PIN_CLK_1 != -1
    auto nesToBtn = [](uint16_t ext, uint8_t type) -> uint32_t {
        // nespad_states_ext is LSB-first wire order. A NES pad shifts out
        // 0x01=A, 0x02=B, 0x04=Select, 0x08=Start, 0x10=Up, 0x20=Down,
        // 0x40=Left, 0x80=Right. A SNES pad puts B and Y in bits 0/1 and its
        // A and X in bits 8/9, so its face buttons are named rather than
        // taken positionally -- otherwise SNES B chooses and Y goes back.
        // Mirrors nespadMenuBits() in pico_shared/menu.cpp: a pad that has
        // not yet proven itself SNES (only it drives bits 8-11) keeps NES
        // order, which is also right for a SNES->NES adapter cable.
        uint32_t b = 0;
        if (ext & 0x04) b |= Btn::SELECT;
        if (ext & 0x08) b |= Btn::START;
        if (ext & 0x10) b |= Btn::UP;
        if (ext & 0x20) b |= Btn::DOWN;
        if (ext & 0x40) b |= Btn::LEFT;
        if (ext & 0x80) b |= Btn::RIGHT;
        if (type == NESPAD_TYPE_SNES) {
            if (ext & 0x100) b |= Btn::A;
            if (ext & 0x001) b |= Btn::B;
            if (ext & 0x200) b |= Btn::X;
            if (ext & 0x002) b |= Btn::Y;
        } else {
            if (ext & 0x01) b |= Btn::A;
            if (ext & 0x02) b |= Btn::B;
        }
        return b;
    };
#endif
#if NES_PIN_CLK != -1
    btns |= nesToBtn(nespad_states_ext[0], nespad_padtype[0]);
#endif
#if NES_PIN_CLK_1 != -1
    btns |= nesToBtn(nespad_states_ext[1], nespad_padtype[1]);
#endif
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    {
        // wiipad_read() layout (see wiipad.cpp): A=1<<0, B=1<<1, SELECT=1<<2,
        // START=1<<3, UP=1<<4, DOWN=1<<5, LEFT=1<<6, RIGHT=1<<7, X=1<<8, Y=1<<9.
        uint16_t w = wiipad_read();
        if (w & (1 << 0)) btns |= Btn::A;
        if (w & (1 << 1)) btns |= Btn::B;
        if (w & (1 << 2)) btns |= Btn::SELECT;
        if (w & (1 << 3)) btns |= Btn::START;
        if (w & (1 << 4)) btns |= Btn::UP;
        if (w & (1 << 5)) btns |= Btn::DOWN;
        if (w & (1 << 6)) btns |= Btn::LEFT;
        if (w & (1 << 7)) btns |= Btn::RIGHT;
        if (w & (1 << 8)) btns |= Btn::X;
        if (w & (1 << 9)) btns |= Btn::Y;
    }
#endif
    return btns;
}

// --- Help screen ------------------------------------------------------------

// NesMenuPalette indices. 0x16 is a NES red for section headings; the title /
// footer bars reuse a blue-on-white pairing so they read as chrome rather than
// as an error (which owns the red bars).
#define COL_HELP_HDR   0x16
#define COL_BAR_FG     0x30
#define COL_BAR_BG     0x02

// Static rows of the help page. Two columns because putText() collapses
// whitespace runs -- a single string with padding between key and description
// would render with the gap squeezed to one space. col 1 marks a section
// heading (drawn in COL_HELP_HDR), col 3 / col 18 are the key / description
// columns. Rows needing runtime state are painted separately below.
struct HelpLine { uint8_t row, col; const char *text; };

const HelpLine HELP_BODY[] = {
    { 2,  1, "TEXT MODE" },
    { 3,  3, "UP / DOWN" },      { 3,  18, "select application" },
    { 5,  3, "SELECT" },         { 5,  18, "options menu" },
    { 6,  3, "START" },          { 6,  18, "this help screen" },

    { 8,  1, "GRAPHICAL MODE" },
    { 9,  3, "LEFT / RIGHT" },   { 9,  18, "select application" },
    { 10, 3, "UP / DOWN" },      { 10, 18, "change artwork theme" },
    { 12, 3, "SELECT" },         { 12, 18, "options menu" },
    { 13, 3, "START" },          { 13, 18, "this help screen" },

    { 15, 1, "LIST MARKERS" },
    { 16, 3, "*" },              { 16, 18, "in flash, up to date" },
    { 17, 3, "!" },              { 17, 18, "in flash, SD differs" },
    { 18, 18, "- starts by reflashing" },

    { 20, 1, "STATUS" },
};

// The same page for a card WITH categories. Rows are at a premium -- the
// static table already runs from row 2 to the footer bar at 28 -- so each mode
// section pairs SELECT with START on one line to make room for the back
// button, and the two flash markers lose their continuation line.
const HelpLine HELP_BODY_CATEGORIES[] = {
    { 2,  1, "TEXT MODE" },
    { 3,  3, "UP / DOWN" },      { 3,  18, "choose" },
    { 6,  3, "SELECT / START" }, { 6,  18, "options / help" },

    { 8,  1, "GRAPHICAL MODE" },
    { 9,  3, "LEFT / RIGHT" },   { 9,  18, "choose" },
    { 10, 3, "UP / DOWN" },      { 10, 18, "change artwork theme" },
    { 13, 3, "SELECT / START" }, { 13, 18, "options / help" },

    { 15, 1, "LIST MARKERS" },
    { 16, 3, "*" },              { 16, 18, "in flash, up to date" },
    { 17, 3, "!" },              { 17, 18, "SD differs, reflashes" },

    { 20, 1, "STATUS" },
};

// Paint the help page into the charcell layer. Pure charcell on purpose: it
// renders identically on all three backends and reuses the screenBuffer that
// is already allocated, so the screen costs no extra RAM.
void drawHelpScreen(bool graphical_mode, const char *index_file, bool cfg_save_failed)
{
    ClearScreen(COL_BG);

    char btn1[2], btn2[2];
    getButtonLabels(btn1, btn2);

    solidBar(0, COL_BAR_FG, COL_BAR_BG);
    centerText(0, "HELP - RP2350 bootloader " SWVERSION, COL_BAR_FG, COL_BAR_BG);

    const HelpLine *body = g_have_categories ? HELP_BODY_CATEGORIES : HELP_BODY;
    const size_t body_n  = g_have_categories ? (sizeof(HELP_BODY_CATEGORIES) /
                                                sizeof(HELP_BODY_CATEGORIES[0]))
                                             : (sizeof(HELP_BODY) / sizeof(HELP_BODY[0]));
    for (size_t i = 0; i < body_n; i++) {
        const HelpLine &h = body[i];
        putText(h.col, h.row, h.text, h.col == 1 ? COL_HELP_HDR : COL_FG, COL_BG);
    }

    // The button labels follow the attached pad ("A"/"B" on NES, "B"/"A" on
    // XInput, "O"/"X" on DualShock, "X"/"Z" on a keyboard), so these rows
    // can't live in a static table.
    for (int row : { 4, 11 }) {
        putText(3,  row, btn1, COL_FG, COL_BG);
        putText(18, row, g_have_categories ? "open / start"
                                           : "start selected app", COL_FG, COL_BG);
    }
    if (g_have_categories) {
        for (int row : { 5, 12 }) {
            putText(3,  row, btn2,                 COL_FG, COL_BG);
            putText(18, row, "back to categories", COL_FG, COL_BG);
        }
    }

    char val[28];
    putText(3, 21, "Mode",  COL_FG, COL_BG);
    putText(18, 21, graphical_mode ? "graphical" : "text", COL_FG, COL_BG);

    // "3 (2 of 4)" -- the theme number (what THEME= in boot.txt holds), then
    // its position among the themes that exist. Listing every present theme
    // instead ran to 28 characters with all ten on the card, overflowing both
    // this buffer and the 22-cell description column. Worst case here is
    // "9 (10 of 10)", 12 characters. Single spaces only: putText collapses
    // whitespace runs, so wider padding would not survive anyway.
    {
        const int active = themes_active();
        int pos = 0;
        for (int t = 0; t <= active && t < THEME_MAX; t++) {
            if (themes_exists(t)) pos++;
        }
        snprintf(val, sizeof(val), "%d (%d of %d)", active, pos, themes_count());
        putText(3,  22, "Theme", COL_FG, COL_BG);
        putText(18, 22, val,     COL_FG, COL_BG);
    }

    putText(3,  23, "Config", COL_FG, COL_BG);
    putText(18, 23, g_emuDir, COL_FG, COL_BG);
    // With categories, INDEX is not read at all -- each category names its own
    // config file -- so naming it here would just mislead.
    putText(3,  24, g_have_categories ? "Categories" : "Index",  COL_FG, COL_BG);
    putText(18, 24, g_have_categories ? CATEGORIES_TXT
                                      : (index_file ? index_file : ""), COL_FG, COL_BG);

    if (cfg_save_failed) {
        putText(3, 25, "Settings not saved - SD write failed",
                COL_ERR_FG, COL_ERR_BG);
    }

    // What 30 s without input brings: attract mode (options menu), or the
    // screensaver. Attract mode falls back to the screensaver when no
    // application on the card takes part.
    putText(3, 26, g_attract_on ? "After 30 s idle: attract mode." : "Screensaver: after 30 s idle.",
            COL_FG, COL_BG);
    putText(3, 27, g_attract_on ? "Any button stops it." : "Any button wakes it.", COL_FG, COL_BG);

    // Own buffer: val[] is sized for the 22-cell description column, and this
    // line is wider than that.
    char foot[SCREEN_COLS + 1];
    solidBar(28, COL_BAR_FG, COL_BAR_BG);
    snprintf(foot, sizeof(foot), "Press START, %s or %s to return", btn1, btn2);
    centerText(28, foot, COL_BAR_FG, COL_BAR_BG);
}

// Show the help page until the user dismisses it.
//
// Unlike fatalErrorScreen(), this redraws every frame on every backend. The
// flicker rule documented above applies to screens that alternate a charcell
// pass with an FB-direct pass -- the gap between the two is what tears. The
// help page has no FB-direct layer, so a full-screen charcell rewrite is
// idempotent and safe, exactly as the picker's own text mode already does.
void showHelpScreen(bool graphical_mode, const char *index_file, bool cfg_save_failed)
{
    using Btn = io::GamePadState::Button;

    drawHelpScreen(graphical_mode, index_file, cfg_save_failed);

    // ~0u so the START press that opened this screen isn't immediately read
    // as the press that closes it.
    uint32_t prev = ~0u;
    for (;;) {
        uint32_t btns   = readPads();
        uint32_t pushed = btns & ~prev;
        prev = btns;

        DrawScreen(-1);

        if (pushed & (Btn::START | Btn::A | Btn::B | Btn::SELECT)) break;
    }
}

// Defined further down, next to the flashing helpers, but needed by the two
// screens below.
void idleFor(int ms);

// --- USB drive mode ---------------------------------------------------------
//
// Hands the raw SD card to a PC as a mass-storage device and sits here until the
// host lets go or the user presses B. Reduced port of showUsbDriveScreen() in
// pico_shared/menu.cpp, which is static and so cannot be called from here.
//
// The reference has a second path for line-buffer DVI (RP2040): core0 cannot
// serve both the SD and a scanline every 63.5us, so it parks the display and
// runs blind. We never need it -- this loader is RP2350-only and passes
// useFrameBuffer=true to Frens::initAll, so isFrameBufferUsed() is always true
// and core1 scans out of the framebuffer without core0's help. The check below
// is a guard, not a branch: if that assumption ever breaks we decline the screen
// rather than show a collapsing picture.
//
// NOTHING here may touch FatFs. usbMscBegin() unmounts the volume and the PC
// owns the filesystem until usbMscEnd() puts it back, so no sd_boot_ini_save(),
// no gui_load_image(), no themes_*, no screensaver -- which is why this screen
// is pure charcell.
#if FRENS_USB_MSC
void showUsbDriveScreen()
{
    using Btn = io::GamePadState::Button;

    // Long enough for a PC to notice and enumerate a new device, short enough
    // that a board whose only pad is on the USB port it just gave away is never
    // stuck here.
    constexpr uint32_t NO_HOST_TIMEOUT_MS = 20000;

    char btn1[2], btn2[2];
    getButtonLabels(btn1, btn2);
    char line[SCREEN_COLS + 1];

    // Same pump as showHelpScreen(): draw once, then push the buffer every
    // frame until a press is seen. prev = ~0u swallows the A press that got
    // us here.
    auto notice = [&](const char *l1, const char *l2, const char *l3) {
        showMessage(l1, l2, l3);
        uint32_t prev = ~0u;
        for (;;) {
            uint32_t btns   = readPads();
            uint32_t pushed = btns & ~prev;
            prev = btns;
            DrawScreen(-1);
            if (pushed & (Btn::START | Btn::A | Btn::B | Btn::SELECT)) break;
        }
    };

    if (!Frens::isFrameBufferUsed()) {
        // Cannot happen on the configurations we build (see the note above).
        LOG("USB drive mode declined: no framebuffer on this build.");
        notice("USB drive mode", "Not available on this build.", nullptr);
        return;
    }

    if (!Frens::usbMscBegin()) {
        LOG("usbMscBegin() failed; staying in the picker.");
        notice("Cannot read SD card", "USB drive mode unavailable.", nullptr);
        return;
    }
    LOG("USB drive mode: device stack up.");

    const uint32_t started = Frens::time_ms();
    uint32_t prev    = ~0u;   // swallow the A press that opened this screen
    int      painted = -1;    // last painted state; -1 = nothing painted yet
    bool     done    = false;

    while (!done) {
        // 0 = waiting for a host, 1 = mounted, 2 = mounted but bus suspended.
        const bool mounted = Frens::usbMscHostConnected();
        const int  state   = !mounted ? 0 : (Frens::usbMscHostSuspended() ? 2 : 1);

        // Repaint only on a state change. This screen is static otherwise, and
        // every cycle not spent in DrawScreen() is a cycle spent on the
        // transfer -- see the `pace` note on readPads().
        if (state != painted) {
            painted = state;
            ClearScreen(COL_BG);
            solidBar(0, COL_BAR_FG, COL_BAR_BG);
            centerText(0, "USB DRIVE MODE", COL_BAR_FG, COL_BAR_BG);

            if (mounted) {
                centerText(8, state == 2 ? "SD card is mounted (computer asleep)."
                                         : "SD card is mounted on your computer.",
                           COL_FG, COL_BG);
                centerText(10, "Copy or delete files, then eject the", COL_FG, COL_BG);
                centerText(11, "drive on your computer.", COL_FG, COL_BG);
            } else {
                centerText(8,  "Connect the USB port to a computer.", COL_FG, COL_BG);
                centerText(10, "Waiting for the computer...",         COL_FG, COL_BG);
            }

            centerText(14, "Do not remove the SD card.", COL_FG, COL_BG);
#if !CFG_TUH_RPI_PIO_USB
            // The reference prints "USB controllers are off until you exit."
            // here, which cannot be true on these boards: the USB host runs on
            // the native port, so the cable now going to the computer is the
            // same one a gamepad would use and there was never one attached.
            // What the user does need to know is that the way out costs a
            // restart -- usbMscNeedsRebootOnExit() is unconditionally true
            // here, because handing rhport 0 back leaks spinlocks.
            centerText(16, "The board restarts when you leave.", COL_FG, COL_BG);
#endif
            solidBar(28, COL_BAR_FG, COL_BAR_BG);
            snprintf(line, sizeof(line), "Eject on the computer, or press %s", btn2);
            centerText(28, line, COL_BAR_FG, COL_BAR_BG);
            DrawScreen(-1);
        }

        // Spend the bulk of the iteration pumping the device stack. tud_task()
        // is where the SCSI transfers actually happen, so this is the transfer
        // rate; readPads(false) below skips the vsync wait for the same reason.
        absolute_time_t until = make_timeout_time_ms(12);
        while (!time_reached(until)) {
            Frens::usbMscTask();
        }

        uint32_t btns   = readPads(false);
        uint32_t pushed = btns & ~prev;
        prev = btns;

        if (pushed & Btn::B) {
            LOG("USB drive mode: cancelled by the user.");
            done = true;
        } else if (Frens::usbMscEverConnected()) {
            // A computer had the drive; leave the moment it lets go. A bus
            // suspend is not letting go, so a sleeping host does not drop us
            // out mid-copy -- that is why usbMscHostConnected() ignores it.
            done = !Frens::usbMscHostConnected();
            if (done) LOG("USB drive mode: host ejected or unplugged.");
        } else if (Frens::time_ms() - started > NO_HOST_TIMEOUT_MS) {
            LOG("USB drive mode: no computer connected within %u ms.",
                (unsigned)NO_HOST_TIMEOUT_MS);
            done = true;
        }
    }

    const bool wrote = Frens::usbMscMediaDirty();
    Frens::usbMscEnd();
    LOG("USB drive mode: ended. mediaDirty=%d needsReboot=%d",
        (int)wrote, (int)Frens::usbMscNeedsRebootOnExit());

    // Two independent reasons to restart:
    //  - the board demands it. Without PIO USB the host must take rhport 0
    //    back, which forces a tud_deinit() that leaks two hardware spinlocks
    //    TinyUSB never frees; a second visit would run the pool dry.
    //  - the PC wrote to the card. The .uf2 list, the in-flash CRC comparison,
    //    the theme scan and the cached .444/.555 conversions were all built at
    //    boot from what was on the card then. Rebooting re-reads all of it,
    //    which is exactly what we would have to do here anyway.
    if (Frens::usbMscNeedsRebootOnExit() || wrote) {
        showMessage("Restarting", wrote ? "The SD card was changed." : nullptr, nullptr);
        DrawScreen(-1);
        idleFor(1000);
        // No Frens::resetWifi() here, unlike the pico_shared version: the Pico 2 W
        // builds have no room for USB drive mode and compile this out entirely
        // (see ENABLE_USB_MSC in CMakeLists.txt), so there is never a CYW43 to
        // shut down. The loader's other reboot paths don't call it either.
        // watchdog_reboot(), NOT watchdog_enable(): the latter stamps the SDK
        // magic that our own resume check reads back through
        // watchdog_enable_caused_reboot(), which would make the next boot jump
        // straight into the application instead of showing the picker.
        stdio_flush();
        watchdog_reboot(0, 0, 0);
        while (1) {
            tight_loop_contents();
        }
    }
}
#endif // FRENS_USB_MSC

// --- Display mode (DISPLAY= in /boot.txt) ------------------------------------
//
// HDMI or DVI on boards with HSTX video, the choice the emulators offer as
// "Display Mode". Without a DISPLAY= key the board's default applies: DVI on
// the Murmulator M2 (HW_CONFIG 13), HDMI everywhere else -- the same default
// pico_shared's resetsettings() gives the emulators.
static bool displayIsDvi(const sd_boot_ini_t *ini)
{
    return ini->display_set ? ini->display_dvi : (HW_CONFIG == 13);
}

#if FRENS_HDMI
// Switch the running signal. hstx_init() read the flag at boot; dvi_mode is
// only a flag the HSTX DMA IRQ checks on every scanline, so changing it while
// the picture runs is safe (pico_shared's savesettings() does the same).
static void applyDisplayMode(bool dvi)
{
    settings.flags.useDVIModeForHDMI = dvi;
    video_output_set_dvi_mode(dvi);
}
#endif

// --- Options menu (SELECT) --------------------------------------------------
//
// The picker's secondary screen: help, the text/graphical toggle, the display
// mode (HSTX boards), Invert colors (ST7789 LCD), attract mode and its history
// of games, BOOTSEL mode, (where it is built in) USB drive mode, and the About
// window, which describes the build and the board, its flash, SRAM, PSRAM and
// SD card. Same charcell chrome and the same pump as showHelpScreen(); A
// applies the highlighted entry, B or SELECT returns.

enum OptionsResult {
    OPT_BACK,           // nothing the caller has to act on
    OPT_MODE_CHANGED,   // ini->gui_graphical was flipped
};

// Entry ids rather than array indices: the display-mode row exists only on
// HSTX builds and the USB row only with FRENS_USB_MSC, and the rows must close
// up behind them.
enum OptionId {
    OPTID_HELP,
    OPTID_MENU_MODE,
    OPTID_DISPLAY_MODE,
    OPTID_ATTRACT,
    OPTID_ATTRACT_HISTORY,
    OPTID_BOOTSEL,
    OPTID_USB_DRIVE,
    OPTID_ABOUT,
#if LCD_ST7789
    OPTID_LCD_INVERT,
#endif
};

// Help, Menu mode, [Display mode], Attract mode, Attract history, BOOTSEL, USB
// drive, About. Everything below the entries is placed from this count: builds
// without the display-mode row have the hint on row 17 and the save-failed
// line on 19, HDMI builds move down by one entry (hint 19, save-failed 21).
// Not on the LCD (HW_CONFIG 19): it has no HDMI or DVI signal to choose.
// The ST7789 LCD (HW_CONFIG 20) has Invert colors in its place.
#if LCD_ST7789
#define OPT_LCD_ENTRIES 1
#else
#define OPT_LCD_ENTRIES 0
#endif
#define OPT_MAX_ENTRIES (7 + FRENS_HDMI + OPT_LCD_ENTRIES)

#define OPT_FIRST_ROW  3    // first entry row; entries are two rows apart
#define OPT_ROW_STEP   2
#define OPT_LABEL_COL  6
#define OPT_VALUE_COL  24
#define OPT_HINT_ROW   (OPT_FIRST_ROW + OPT_MAX_ENTRIES * OPT_ROW_STEP)   // below the last entry
#define OPT_SAVEFAIL_ROW (OPT_HINT_ROW + 2)

// SYSTEM block of the About window. The three value columns are right-aligned
// SYS_COL_W cells apart against the right edge; fmtBytes() never exceeds 8
// characters, so neighbouring values always keep a space between them.
#define SYS_LABEL_COL  3
#define SYS_BOARD_COL  12
#define SYS_COL_W      9

// Board name per HW_CONFIG, following the README's board table. "<n> <name>"
// must fit from SYS_BOARD_COL in the 38-column menu mode, which keeps the
// names to 23 characters (24 for a single-digit config).
static const char *hwConfigName()
{
    switch (HW_CONFIG) {
    case 1:  return "Pimoroni Pico DV Base";
    case 2:  return "Adafruit DVI/PicoNES";
    case 5:  return "Adafruit Metro RP2350";
    case 6:  return "RP2350-Zero/PicoNES Mini";
    case 7:  return "Waveshare RP2350-PiZero";
    case 8:  return "Adafruit Fruit Jam";
    case 9:  return "Waveshare RP2350-USB-A";
    case 13: return "Murmulator M2/PicoSNES";
    case 14: return "Adafruit Feather RP2350";
    case 15: return "Olimex RP2040-PICO-PC";
    case 17: return "Pico Computer 3";
    case 18: return "RP2350-PiZero Liu PCB";
    case 19: return "Fruit Jam Touch Deck";
    case 20: return "PicoPocket";
    default: return "";
    }
}

struct SysInfo {
    uint32_t    flash_total;
    uint32_t    flash_used;         // boot partition + installed application
    bool        flash_used_known;   // false when the app's size can't be read
    uint32_t    sram_total;
    uint32_t    sram_free;          // heap still available to malloc
    bool        psram;              // PSRAM detected and serving f_malloc
    uint32_t    psram_total;
    uint32_t    psram_free;
    bool        sd_ok;
    const char *sd_fs;              // "FAT32", "exFAT", ...
    uint64_t    sd_total;
    uint64_t    sd_free;
};

// Collected each time the About window opens. Every source is cheap: the
// flash size is the cached JEDEC read, the app size comes from binary_info
// over XIP, and f_getfree() returns the free-cluster count FatFs has kept up
// to date since initSDCard() first computed it at boot.
void gatherSysInfo(SysInfo *si)
{
    *si = {};

    // The whole boot partition counts as used -- an application can never
    // be flashed into it -- plus the image of the application installed now.
    // Data an application writes past its own image (a ROM on boards without
    // PSRAM, an aux blob such as Doom's WAD) is not counted.
    si->flash_total = Frens::storage_get_flash_capacity();
    uint32_t app       = 0;
    bool     app_known = true;
    if (app_launch_present()) {
        uint32_t end;
        if (binary_end_from_xip(APP_BASE_ADDR, appFlashEnd() - APP_BASE_ADDR, &end)) {
            app = end - APP_BASE_ADDR;
        } else {
            // No binary-end entry: use the extent scanUf2Dir() probed for the
            // SD file with the same program name, if there is one.
            app_known = false;
            for (int i = 0; i < g_uf2_count && g_flash_prog_name[0]; i++) {
                if (g_uf2[i].ext_known &&
                    strcmp(g_uf2[i].prog_name, g_flash_prog_name) == 0) {
                    app       = g_uf2[i].ext_hi - APP_BASE_ADDR + 1;
                    app_known = true;
                    break;
                }
            }
        }
    }
    si->flash_used       = BOOTLOADER_SIZE + app;
    si->flash_used_known = app_known && si->flash_used <= si->flash_total;

    // All 520 KB, scratch banks included. Free is what malloc can still hand
    // out: the free chunks inside the heap arena plus whatever lies between
    // the program break and the heap limit. Without PSRAM, claimHeap() has
    // already grown the arena to the limit, so the second term is ~0 there.
    // Used is everything else -- static data, the framebuffer, both stacks
    // and live heap blocks.
    {
        const struct mallinfo mi = mallinfo();
        const uint32_t unclaimed = (uint32_t)(&__HeapLimit - (char *)sbrk(0));
        si->sram_total = SRAM_END_ADDR - SRAM_BASE;
        si->sram_free  = (uint32_t)mi.fordblks + unclaimed;
    }

    if (Frens::isPsramEnabled()) {
        si->psram       = true;
        si->psram_total = (uint32_t)Frens::psramMemorySize;
        si->psram_free  = Frens::GetAvailableMemory();   // lwmem's free bytes
    }

    DWORD  fre = 0;
    FATFS *fs  = nullptr;
    if (f_getfree("", &fre, &fs) == FR_OK && fs) {
        si->sd_ok = true;
        switch (fs->fs_type) {
        case FS_FAT12: si->sd_fs = "FAT12"; break;
        case FS_FAT16: si->sd_fs = "FAT16"; break;
        case FS_FAT32: si->sd_fs = "FAT32"; break;
        case FS_EXFAT: si->sd_fs = "exFAT"; break;
        default:       si->sd_fs = "?";     break;
        }
#if FF_MAX_SS == FF_MIN_SS
        const uint64_t clst = (uint64_t)fs->csize * FF_MAX_SS;
#else
        const uint64_t clst = (uint64_t)fs->csize * fs->ssize;
#endif
        si->sd_total = (uint64_t)(fs->n_fatent - 2) * clst;
        si->sd_free  = (uint64_t)fre * clst;
    }

    LOG("System: HW_CONFIG %d, flash %u KB used%s of %u KB, SRAM %u KB free of %u KB, "
        "PSRAM %u KB free of %u KB, SD %s %u KB free of %u KB",
        HW_CONFIG, (unsigned)(si->flash_used >> 10), si->flash_used_known ? "" : " (app size unknown)",
        (unsigned)(si->flash_total >> 10), (unsigned)(si->sram_free >> 10),
        (unsigned)(si->sram_total >> 10), (unsigned)(si->psram_free >> 10),
        (unsigned)(si->psram_total >> 10), si->sd_ok ? si->sd_fs : "unavailable",
        (unsigned)(si->sd_free >> 10), (unsigned)(si->sd_total >> 10));
}

// "512 KB", "15.5 MB", "29.7 GB": 1024-based, one decimal from MB up, integer
// math only. The decimal is dropped from 1000 upwards ("1023 MB") so the
// result never exceeds 8 characters.
static void fmtBytes(char *out, size_t n, uint64_t b)
{
    static const char *const units[] = { "MB", "GB", "TB" };
    if (b < (1ull << 20)) {
        snprintf(out, n, "%u KB", (unsigned)((b + 512) >> 10));
        return;
    }
    int      u   = 0;
    uint64_t div = 1ull << 20;
    while (u < 2 && b >= (div << 10)) { div <<= 10; u++; }
    const unsigned tenths = (unsigned)((b * 10 + div / 2) / div);
    if (tenths >= 10000) snprintf(out, n, "%u %s", tenths / 10, units[u]);
    else                 snprintf(out, n, "%u.%u %s", tenths / 10, tenths % 10, units[u]);
}

// putText() at the column that makes `text` end in column `right`.
static void putTextRight(int right, int row, const char *text, int fg, int bg)
{
    putText(right - (int)strlen(text) + 1, row, text, fg, bg);
}

// One "label  total  used  free" row. Used and Free read "--" when the used
// figure isn't known.
static void drawSysRow(int row, const char *label, uint64_t total, uint64_t used,
                       bool used_known)
{
    char v[12];
    putText(SYS_LABEL_COL, row, label, COL_FG, COL_BG);
    fmtBytes(v, sizeof(v), total);
    putTextRight(SCREEN_COLS - 1 - 2 * SYS_COL_W, row, v, COL_FG, COL_BG);
    if (used_known) fmtBytes(v, sizeof(v), used);
    else            strcpy(v, "--");
    putTextRight(SCREEN_COLS - 1 - SYS_COL_W, row, v, COL_FG, COL_BG);
    if (used_known) fmtBytes(v, sizeof(v), total - used);
    putTextRight(SCREEN_COLS - 1, row, v, COL_FG, COL_BG);
}

// The SYSTEM heading on hdr_row, the board below it, then the column headings
// and the Flash, SRAM, [PSRAM] and SD rows: six rows, seven with PSRAM.
void drawSysInfo(const SysInfo *si, int hdr_row)
{
    char line[SCREEN_COLS + 1];

    putText(1, hdr_row, "SYSTEM", COL_HELP_HDR, COL_BG);

    putText(SYS_LABEL_COL, hdr_row + 1, "Board", COL_FG, COL_BG);
    snprintf(line, sizeof(line), "%d %s", HW_CONFIG, hwConfigName());
    putText(SYS_BOARD_COL, hdr_row + 1, line, COL_FG, COL_BG);

    int row = hdr_row + 2;
    putTextRight(SCREEN_COLS - 1 - 2 * SYS_COL_W, row, "Total", COL_FG, COL_BG);
    putTextRight(SCREEN_COLS - 1 - SYS_COL_W,     row, "Used",  COL_FG, COL_BG);
    putTextRight(SCREEN_COLS - 1,                 row, "Free",  COL_FG, COL_BG);
    row++;

    drawSysRow(row++, "Flash", si->flash_total, si->flash_used, si->flash_used_known);
    drawSysRow(row++, "SRAM", si->sram_total, si->sram_total - si->sram_free,
               si->sram_free <= si->sram_total);
    if (si->psram) {
        drawSysRow(row++, "PSRAM", si->psram_total,
                   si->psram_total - si->psram_free, true);
    }
    if (si->sd_ok) {
        snprintf(line, sizeof(line), "SD %s", si->sd_fs);
        drawSysRow(row, line, si->sd_total, si->sd_total - si->sd_free, true);
    } else {
        putText(SYS_LABEL_COL, row, "SD card unavailable", COL_FG, COL_BG);
    }
}

// --- About window (options menu) --------------------------------------------
//
// What this loader is, how it was built and what it runs on. Pure charcell,
// like the help page. Rows: program block 2-7, BUILD 9-13, SYSTEM 15-21 (one
// row less without PSRAM), CREDITS 23-26, footer 28. Every line fits 38
// columns and has no '_', which putText() shows as a space.

#define ABOUT_BUILD_ROW   9
#define ABOUT_SYSTEM_ROW  15
#define ABOUT_CREDITS_ROW 23

void drawAboutScreen(const SysInfo *si)
{
    char btn1[2], btn2[2];
    getButtonLabels(btn1, btn2);
    char line[SCREEN_COLS + 1];

    ClearScreen(COL_BG);
    solidBar(0, COL_BAR_FG, COL_BAR_BG);
    centerText(0, "ABOUT", COL_BAR_FG, COL_BAR_BG);

    // CI writes the release tag into SWVERSION; a local build keeps "VX.X".
    if (strcmp(SWVERSION, "VX.X") == 0) {
        centerText(2, "pico-bootLoader (development build)", COL_HELP_HDR, COL_BG);
    } else {
        centerText(2, "pico-bootLoader " SWVERSION, COL_HELP_HDR, COL_BG);
    }
    centerText(3, "Boot menu for RP2350 boards", COL_FG, COL_BG);
    centerText(4, "Copyright (c) 2026 Frank Hoedemakers", COL_FG, COL_BG);
    centerText(5, "Licence: GNU GPL v3", COL_FG, COL_BG);
    // The whole URL is 41 characters, one more than a row holds.
    centerText(6, "github.com/PicoPlus-devel/", COL_FG, COL_BG);
    centerText(7, "pico-bootLoader", COL_FG, COL_BG);

    int row = ABOUT_BUILD_ROW;
    putText(1, row++, "BUILD", COL_HELP_HDR, COL_BG);

    // __DATE__ pads a one-digit day with a space ("Dec  2 2026"); putText()
    // collapses the double space.
    snprintf(line, sizeof(line), "%s %.5s", __DATE__, __TIME__);
    putText(SYS_LABEL_COL, row, "Built", COL_FG, COL_BG);
    putText(SYS_BOARD_COL, row++, line, COL_FG, COL_BG);

    putText(SYS_LABEL_COL, row, "SDK", COL_FG, COL_BG);
    putText(SYS_BOARD_COL, row++, PICO_SDK_VERSION_STRING, COL_FG, COL_BG);

#if defined(__riscv)
    const char *arch = "RISC-V";
#else
    const char *arch = "ARM";
#endif
    snprintf(line, sizeof(line), "RP2350 %s at %u MHz", arch,
             (unsigned)((clock_get_hz(clk_sys) + 500000) / 1000000));
    putText(SYS_LABEL_COL, row, "CPU", COL_FG, COL_BG);
    putText(SYS_BOARD_COL, row++, line, COL_FG, COL_BG);

    putText(SYS_LABEL_COL, row, "Video", COL_FG, COL_BG);
    putText(SYS_BOARD_COL, row, FRENS_LCD ? "LCD" : HSTX ? "HSTX" : "PicoDVI", COL_FG, COL_BG);

    drawSysInfo(si, ABOUT_SYSTEM_ROW);

    row = ABOUT_CREDITS_ROW;
    putText(1, row++, "CREDITS", COL_HELP_HDR, COL_BG);
    putText(SYS_LABEL_COL, row++, "Developed with the assistance of AI", COL_FG, COL_BG);
    putText(SYS_LABEL_COL, row++, "(Anthropic Claude / Claude Code).", COL_FG, COL_BG);
    putText(SYS_LABEL_COL, row,   "Other credits: see the README.", COL_FG, COL_BG);

    solidBar(28, COL_BAR_FG, COL_BAR_BG);
    snprintf(line, sizeof(line), "Press %s or %s to return", btn1, btn2);
    centerText(28, line, COL_BAR_FG, COL_BAR_BG);
}

// Show the About window until the user dismisses it. Same pump as
// showHelpScreen(): drawn once, pushed every frame.
void showAboutScreen()
{
    using Btn = io::GamePadState::Button;

    SysInfo si;
    gatherSysInfo(&si);
    drawAboutScreen(&si);

    // ~0u so the A press that opened this window isn't read as the one
    // that closes it.
    uint32_t prev = ~0u;
    for (;;) {
        uint32_t btns   = readPads();
        uint32_t pushed = btns & ~prev;
        prev = btns;

        DrawScreen(-1);

        if (pushed & (Btn::START | Btn::A | Btn::B | Btn::SELECT)) break;
    }
}

// The emulators keep attract mode's rounds of games here (pico_shared menu.cpp,
// ATTRACTDIR): /attract/attract_<EMU>.txt, _popular.txt and _last.txt. Without
// them every emulator starts new rounds; they are made again as games are shown.
#define ATTRACT_HISTORY_DIR "/attract"

// The files in ATTRACT_HISTORY_DIR; with remove, deletes them first and returns
// how many are left. Folders in it are left alone. Static scratch: core0's
// stack is 3 KB. FatFs allows f_unlink() between f_readdir() calls on the same
// folder (its delete_node example does it).
static int attractHistoryFiles(bool remove)
{
    static DIR     dir;
    static FILINFO fi;
    static char    path[FF_MAX_LFN + sizeof(ATTRACT_HISTORY_DIR) + 1];
    int left = 0, deleted = 0;
    if (f_opendir(&dir, ATTRACT_HISTORY_DIR) != FR_OK) return 0;
    while (f_readdir(&dir, &fi) == FR_OK && fi.fname[0]) {
        if (fi.fattrib & AM_DIR) continue;
        if (remove) {
            snprintf(path, sizeof(path), ATTRACT_HISTORY_DIR "/%s", fi.fname);
            const FRESULT fr = f_unlink(path);
            if (fr == FR_OK) { deleted++; continue; }
            LOG("Attract history: cannot delete %s: %d", path, (int)fr);
        }
        left++;
    }
    f_closedir(&dir);
    if (remove) LOG("Options -> attract history: %d file(s) deleted, %d left", deleted, left);
    return left;
}

void drawOptionsScreen(const OptionId *ids, int count, int sel,
                       const sd_boot_ini_t *ini, bool cfg_save_failed,
                       int att_files)
{
    char btn1[2], btn2[2];
    getButtonLabels(btn1, btn2);

    ClearScreen(COL_BG);
    solidBar(0, COL_BAR_FG, COL_BAR_BG);
    centerText(0, "OPTIONS", COL_BAR_FG, COL_BAR_BG);

    for (int i = 0; i < count; i++) {
        const int  row  = OPT_FIRST_ROW + i * OPT_ROW_STEP;
        const bool here = (i == sel);
        // Selection is shown with a marker rather than an inverted row:
        // putText collapses whitespace runs, so painting a full-width
        // background would need the '_' trick and would fight the value
        // column. ClearScreen above already wiped the previous marker.
        if (here) putText(OPT_LABEL_COL - 3, row, ">", COL_HELP_HDR, COL_BG);

        const char *label = "";
        const char *value = nullptr;
        char files[16];
        switch (ids[i]) {
        case OPTID_HELP:       label = "Help";              break;
        case OPTID_MENU_MODE:  label = "Menu mode";
                               value = ini->gui_graphical ? "graphical" : "text";
                               break;
        case OPTID_DISPLAY_MODE: label = "Display mode";
                               value = displayIsDvi(ini) ? "DVI" : "HDMI";
                               break;
        case OPTID_ATTRACT:    label = "Attract mode";
                               value = ini->attract ? "on" : "off";
                               break;
        case OPTID_ATTRACT_HISTORY: label = "Attract history";
                               if (att_files <= 0) {
                                   value = "empty";
                               } else {
                                   snprintf(files, sizeof(files), "%d file%s", att_files,
                                            att_files == 1 ? "" : "s");
                                   value = files;
                               }
                               break;
        case OPTID_BOOTSEL:    label = "Enter BOOTSEL mode"; break;
        case OPTID_USB_DRIVE:  label = "USB drive mode";     break;
        case OPTID_ABOUT:      label = "About";              break;
#if LCD_ST7789
        case OPTID_LCD_INVERT: label = "Invert colors";
                               value = lcd_video_get_invert() ? "on" : "off";
                               break;
#endif
        }
        putText(OPT_LABEL_COL, row, label,
                here ? COL_HELP_HDR : COL_FG, COL_BG);
        if (value) putText(OPT_VALUE_COL, row, value,
                           here ? COL_HELP_HDR : COL_FG, COL_BG);
    }

    // One-line explanation of the highlighted entry, so nothing needs guessing.
    const char *hint = "";
    switch (ids[sel]) {
    case OPTID_HELP:      hint = "Show the controls and current settings"; break;
    case OPTID_MENU_MODE: hint = "Application list, or full-screen artwork"; break;
    case OPTID_DISPLAY_MODE: hint = "Video signal: HDMI, or plain DVI"; break;
    case OPTID_ATTRACT:   hint = "Play random games when nobody plays"; break;
    case OPTID_ATTRACT_HISTORY: hint = "Forget the games attract mode showed"; break;
    case OPTID_BOOTSEL:   hint = "Restart for flashing over USB"; break;
    case OPTID_USB_DRIVE: hint = "Show the SD card on your computer"; break;
    case OPTID_ABOUT:     hint = "Version, build, system and credits"; break;
#if LCD_ST7789
    case OPTID_LCD_INVERT: hint = "On when the colors look like a negative"; break;
#endif
    }
    centerText(OPT_HINT_ROW, hint, COL_FG, COL_BG);

    if (cfg_save_failed) {
        centerText(OPT_SAVEFAIL_ROW, "Settings not saved - SD write failed",
                   COL_ERR_FG, COL_ERR_BG);
    }

    char foot[SCREEN_COLS + 1];
    solidBar(28, COL_BAR_FG, COL_BAR_BG);
    snprintf(foot, sizeof(foot), "%s : apply____%s : back", btn1, btn2);
    centerText(28, foot, COL_BAR_FG, COL_BAR_BG);
}

#if FRENS_HDMI
// Choose a display mode from the options screen: switch the picture now and
// write DISPLAY= to /boot.txt. A failed write is non-fatal, exactly like the
// menu-mode toggle: the mode stays for this session and the screen says it
// wasn't saved.
static void setDisplayMode(sd_boot_ini_t *ini, bool dvi, bool *cfg_save_failed)
{
    ini->display_dvi = dvi;
    ini->display_set = true;
    applyDisplayMode(dvi);
    LOG("Options -> display=%s", dvi ? "DVI" : "HDMI");
    if (!sd_boot_ini_save("/boot.txt", ini)) {
        LOG("boot.txt write FAILED; display mode kept in RAM only");
        *cfg_save_failed = true;
    } else {
        *cfg_save_failed = false;
    }
}
#endif

OptionsResult showOptionsScreen(sd_boot_ini_t *ini, bool *cfg_save_failed,
                                bool graphical_mode)
{
    using Btn = io::GamePadState::Button;

    OptionId ids[OPT_MAX_ENTRIES];
    int count = 0;
    ids[count++] = OPTID_HELP;
    ids[count++] = OPTID_MENU_MODE;
#if FRENS_HDMI
    ids[count++] = OPTID_DISPLAY_MODE;
#endif
#if LCD_ST7789
    ids[count++] = OPTID_LCD_INVERT;
#endif
    ids[count++] = OPTID_ATTRACT;
    ids[count++] = OPTID_ATTRACT_HISTORY;
    ids[count++] = OPTID_BOOTSEL;
#if FRENS_USB_MSC
    ids[count++] = OPTID_USB_DRIVE;
#endif
    ids[count++] = OPTID_ABOUT;

    const bool mode_on_entry = ini->gui_graphical;
    // What the help screen reports as the current mode. Starts at what the
    // picker is actually doing -- which is not always ini->gui_graphical, since
    // enter_graphical() falls back to text mode when the GUI buffers won't
    // allocate -- and follows the toggle from then on.
    bool help_mode = graphical_mode;
    int  sel   = 0;
    bool dirty = true;          // force the first paint
    // ~0u so the SELECT press that opened this screen isn't read as input.
    uint32_t prev = ~0u;

    int att_files = attractHistoryFiles(false);

    for (;;) {
        if (dirty) {
            drawOptionsScreen(ids, count, sel, ini, *cfg_save_failed, att_files);
            dirty = false;
        }

        uint32_t btns   = readPads();
        uint32_t pushed = btns & ~prev;
        prev = btns;

        DrawScreen(-1);

        if (pushed & (Btn::B | Btn::SELECT)) break;

        if (pushed & Btn::UP)   { if (sel > 0)         { sel--; dirty = true; } }
        if (pushed & Btn::DOWN) { if (sel < count - 1) { sel++; dirty = true; } }

#if FRENS_HDMI
        // SELECT + A: back to DVI without having to see the screen, the same
        // combination the emulators' menu uses. SELECT opened this screen on
        // its press and prev swallowed it, so a SELECT still held is in btns
        // but not in pushed and does not count as "back". A screen that shows
        // no picture in HDMI mode is the case this is for. Only in this order:
        // an A that reaches the picker before SELECT starts the selected
        // application, as in the emulators' menu (README and boot.txt say so).
        if ((btns & Btn::SELECT) && (pushed & Btn::A)) {
            if (!displayIsDvi(ini)) {
                LOG("Options -> SELECT + A: forcing DVI.");
                setDisplayMode(ini, true, cfg_save_failed);
            }
            dirty = true;
            continue;
        }
#endif

        if (pushed & Btn::A) {
            switch (ids[sel]) {
            case OPTID_HELP:
                // Returns here, not to the picker: B walks back one level.
                showHelpScreen(help_mode, ini->index_file, *cfg_save_failed);
                prev  = ~0u;    // swallow the press that dismissed it
                dirty = true;
                break;

            case OPTID_MENU_MODE:
                ini->gui_graphical = !ini->gui_graphical;
                help_mode = ini->gui_graphical;
                LOG("Options -> mode=%s", ini->gui_graphical ? "graphical" : "text");
                // Non-fatal on failure, exactly like the picker's persist_cfg():
                // a write-protected or full card must not stop the loader, so
                // the setting still takes effect for this session and the
                // screen says it wasn't saved.
                if (!sd_boot_ini_save("/boot.txt", ini)) {
                    LOG("boot.txt write FAILED; setting kept in RAM only");
                    *cfg_save_failed = true;
                } else {
                    *cfg_save_failed = false;
                }
                dirty = true;
                break;

            case OPTID_DISPLAY_MODE:
#if FRENS_HDMI
                setDisplayMode(ini, !displayIsDvi(ini), cfg_save_failed);
                dirty = true;
#endif
                break;

            case OPTID_ATTRACT:
                // Written from now on (attract_set), so the choice sticks.
                ini->attract     = !ini->attract;
                ini->attract_set = true;
                g_attract_on     = ini->attract;
                LOG("Options -> attract mode %s", ini->attract ? "on" : "off");
                if (!sd_boot_ini_save("/boot.txt", ini)) {
                    LOG("boot.txt write FAILED; setting kept in RAM only");
                    *cfg_save_failed = true;
                } else {
                    *cfg_save_failed = false;
                }
                dirty = true;
                break;

            case OPTID_ATTRACT_HISTORY:
                // Every emulator starts new rounds of games. The loader's own
                // round of applications is in POWMAN registers, not here.
                att_files = attractHistoryFiles(true);
                dirty = true;
                break;

            case OPTID_BOOTSEL:
                // The picture dies with the reset, so say what is about to
                // happen while there is still a screen to say it on.
                LOG("Options -> BOOTSEL mode.");
                showMessage("Entering BOOTSEL mode",
                            "The board appears on your computer",
                            "as a drive named RP2350.");
                DrawScreen(-1);
                idleFor(1200);
                stdio_flush();
                reset_usb_boot(0, 0);   // does not return
                break;

            case OPTID_USB_DRIVE:
#if FRENS_USB_MSC
                LOG("Options -> USB drive mode.");
                showUsbDriveScreen();   // may reboot instead of returning
                prev  = ~0u;
                dirty = true;
#endif
                break;

            case OPTID_ABOUT:
                // Returns here, like Help: B walks back one level.
                showAboutScreen();
                prev  = ~0u;    // swallow the press that dismissed it
                dirty = true;
                break;

#if LCD_ST7789
            case OPTID_LCD_INVERT:
                // At once, and in /lcd.txt, which every emulator reads too. A failed
                // write is non-fatal, as for the settings in /boot.txt.
                lcd_video_set_invert(!lcd_video_get_invert());
                LOG("Options -> invert colors %s", lcd_video_get_invert() ? "on" : "off");
                *cfg_save_failed = !Frens::saveLcdSettings();
                dirty = true;
                break;
#endif
            }
        }
    }

    return (ini->gui_graphical != mode_on_entry) ? OPT_MODE_CHANGED : OPT_BACK;
}

// --- Rejected-.uf2 error screen ---------------------------------------------
//
// Shown when flashAndLaunch()'s pre-flight validation refuses a file. That
// check runs before anything is erased, so unlike fatalErrorScreen() this page
// is dismissible and drops the user straight back into the picker.
//
// Layout and styling follow drawHelpScreen(): pure charcell, section headings
// in col 1, body in col 3. Pure charcell means it renders identically on HSTX,
// PicoDVI-framebuffer and PicoDVI-line-stream, costs nothing beyond the
// screenBuffer that is already allocated, and -- having no FB-direct layer --
// is safe to redraw every frame (see the flicker note above fatalErrorScreen).

#define ERR_COL_BODY 3   // section body
#define ERR_COL_ITEM 5   // indented sub-item (a command line, a family name)

// putText() collapses runs of whitespace AND maps '_' to a space
// (menu.cpp:589-599). Both are fatal here: this screen prints CMake flags such
// as -DBUILD_FOR_BOOTLOADER=ON that the user is meant to type back verbatim,
// underscores and all. Write the cells directly so what is on screen is exactly
// what was passed in.
void putTextRaw(int x, int y, const char *text, int fg, int bg)
{
    if (!text || x < 0 || y < 0 || y >= SCREEN_ROWS) return;
    for (int i = 0; text[i] && x + i < SCREEN_COLS; i++) {
        unsigned char ch = (unsigned char)text[i];
        if (ch < 32 || ch > 126) ch = ' ';
        charCell &cell = screenBuffer[y * SCREEN_COLS + x + i];
        cell.charvalue = (char)ch;
        cell.fgcolor   = (uint8_t)fg;
        cell.bgcolor   = (uint8_t)bg;
    }
}

struct ErrLine { uint8_t col; const char *text; };

void drawUf2ErrorScreen(const char *filename, const uf2_diag_t *d, bool isAux)
{
    ClearScreen(COL_BG);

    char btn1[2], btn2[2];
    getButtonLabels(btn1, btn2);

    solidBar(0, COL_ERR_FG, COL_ERR_BG);
    centerText(0, d->reason == UF2_DIAG_NOT_FOUND ? "DATA FILE NOT FOUND" :
                  isAux ? "CANNOT FLASH THIS DATA FILE" : "CANNOT FLASH THIS FILE",
               COL_ERR_FG, COL_ERR_BG);

    putText(1, 2, "FILE", COL_HELP_HDR, COL_BG);
    char shown[SCREEN_COLS + 1];
    ic_truncate_for_display(filename ? filename : "(unknown)", shown,
                            SCREEN_COLS - ERR_COL_BODY - 1);
    putTextRaw(ERR_COL_BODY, 3, shown, COL_FG, COL_BG);

    // Scratch for the lines that carry addresses. Declared here because the
    // tables below hold pointers only, so these must outlive them.
    char a0[SCREEN_COLS + 1], a1[SCREEN_COLS + 1], a2[SCREEN_COLS + 1];

    ErrLine problem[5] = {};
    ErrLine fix[9]     = {};
    int np = 0, nf = 0;
    bool docRef = false;

    auto P = [&](int col, const char *t) { if (np < 5) problem[np++] = { (uint8_t)col, t }; };
    auto F = [&](int col, const char *t) { if (nf < 9) fix[nf++]     = { (uint8_t)col, t }; };

    // How to produce an image this loader accepts. Kept in sync with the README
    // section "Creating a bootable build of your own application".
    auto appBuildRecipe = [&]() {
        F(ERR_COL_BODY, "Rebuild the application with:");
        F(ERR_COL_ITEM, "-DBUILD_FOR_BOOTLOADER=ON");
        F(ERR_COL_ITEM, "-DPICO_PLATFORM=rp2350-arm-s");
        F(ERR_COL_BODY, "and call, in its CMakeLists.txt:");
        F(ERR_COL_ITEM, "frens_offset_for_bootloader()");
        F(ERR_COL_BODY, "");
        F(ERR_COL_BODY, "Projects built on pico_shared can");
        F(ERR_COL_BODY, "use: ./bld.sh -2 -c <CONFIG> -b");
        docRef = true;
    };

    // The aux blob is a data image from the application's own release (the
    // Doom WAD), which updateAll installs, so there is no recipe to hand the user.
    auto auxAdvice = [&]() {
        F(ERR_COL_BODY, "This is a data file. Install it");
        F(ERR_COL_BODY, "again with updateAll, or copy it");
        F(ERR_COL_BODY, "again from the application's");
        F(ERR_COL_BODY, "release.");
    };

    switch (d->reason) {
    case UF2_DIAG_WRONG_LINK_ADDR:
        // The headline case: a standalone build still linked at 0x10000000.
        snprintf(a1, sizeof(a1), "0x%08X-0x%08X.",
                 (unsigned)d->region_base, (unsigned)(d->region_end - 1));
        if (d->have_extent) {
            snprintf(a0, sizeof(a0), "Image is linked at 0x%08X.",
                     (unsigned)d->image_base);
            P(ERR_COL_BODY, a0);
        } else {
            P(ERR_COL_BODY, "Image is linked below the app");
            P(ERR_COL_BODY, "partition.");
        }
        P(ERR_COL_BODY, "The loader can only write to");
        P(ERR_COL_ITEM, a1);
        isAux ? auxAdvice() : appBuildRecipe();
        break;

    case UF2_DIAG_WRONG_FAMILY:
        snprintf(a0, sizeof(a0), "%s (0x%08X)",
                 uf2_family_name(d->family), (unsigned)d->family);
        snprintf(a1, sizeof(a1), "%s (0x%08X)",
                 uf2_family_name(d->expected_family), (unsigned)d->expected_family);
        P(ERR_COL_BODY, "This file is built for:");
        P(ERR_COL_ITEM, a0);
        P(ERR_COL_BODY, "The loader needs:");
        P(ERR_COL_ITEM, a1);
        isAux ? auxAdvice() : appBuildRecipe();
        break;

    case UF2_DIAG_TOO_LARGE:
        snprintf(a1, sizeof(a1), "Usable flash ends at 0x%08X.",
                 (unsigned)d->region_end);
        if (d->have_extent) {
            snprintf(a0, sizeof(a0), "Image ends at 0x%08X.", (unsigned)d->image_end);
            P(ERR_COL_BODY, a0);
            P(ERR_COL_BODY, a1);
            if (d->image_end > d->region_end) {
                snprintf(a2, sizeof(a2), "%u KB too big for this board.",
                         (unsigned)((d->image_end - d->region_end + 1023) / 1024));
                P(ERR_COL_BODY, a2);
            }
        } else {
            P(ERR_COL_BODY, "The image does not fit in this");
            P(ERR_COL_BODY, "board's flash.");
            P(ERR_COL_BODY, a1);
        }
        F(ERR_COL_BODY, "Use a board with more flash, or");
        F(ERR_COL_BODY, "a smaller build of this");
        F(ERR_COL_BODY, isAux ? "data file." : "application.");
        break;

    case UF2_DIAG_CORRUPT:
        P(ERR_COL_BODY, "This is not a valid UF2 file");
        P(ERR_COL_BODY, "(bad magic, or blocks that are");
        P(ERR_COL_BODY, "misaligned or truncated).");
        F(ERR_COL_BODY, "Copy the file to the SD card");
        F(ERR_COL_BODY, "again - the copy on the card is");
        F(ERR_COL_BODY, "damaged or incomplete.");
        break;

    case UF2_DIAG_NOT_FOUND:
        // Only for an aux file: the FILE line shows where it belongs.
        P(ERR_COL_BODY, "The application needs this data");
        P(ERR_COL_BODY, "file, and it is not on the SD");
        P(ERR_COL_BODY, "card.");
        F(ERR_COL_BODY, "Run updateAll on a computer to");
        F(ERR_COL_BODY, "install it, or copy the file to");
        F(ERR_COL_BODY, "the folder shown above.");
        break;

    case UF2_DIAG_UNREADABLE:
        // Covers both a real SD read error and a file that ends mid-block,
        // which is what an interrupted copy to the card looks like.
        P(ERR_COL_BODY, "The file could not be read in");
        P(ERR_COL_BODY, "full - it is damaged, or was");
        P(ERR_COL_BODY, "copied to the card incompletely.");
        F(ERR_COL_BODY, "Check the SD card, then copy the");
        F(ERR_COL_BODY, "file again.");
        break;

    default:
        P(ERR_COL_BODY, "The loader rejected it:");
        P(ERR_COL_ITEM, uf2_load_result_str(d->result));
        isAux ? auxAdvice() : appBuildRecipe();
        break;
    }

    putText(1, 5, "PROBLEM", COL_HELP_HDR, COL_BG);
    for (int i = 0; i < np; i++) {
        putTextRaw(problem[i].col, 6 + i, problem[i].text, COL_FG, COL_BG);
    }

    if (nf > 0) {
        putText(1, 11, "HOW TO FIX", COL_HELP_HDR, COL_BG);
        for (int i = 0; i < nf; i++) {
            putTextRaw(fix[i].col, 12 + i, fix[i].text, COL_FG, COL_BG);
        }
    }

    if (docRef) {
        putTextRaw(ERR_COL_BODY, 25, "More: the pico-bootLoader README,", COL_FG, COL_BG);
        putTextRaw(ERR_COL_BODY, 26, "\"Creating a bootable build\".", COL_FG, COL_BG);
    }

    char foot[SCREEN_COLS + 1];
    solidBar(28, COL_BAR_FG, COL_BAR_BG);
    snprintf(foot, sizeof(foot), "Press START or %s to return", btn1);
    centerText(28, foot, COL_BAR_FG, COL_BAR_BG);
}

// Show the rejection page until the user dismisses it. Same pump as
// showHelpScreen(): pure charcell, so redrawing every frame is idempotent.
void showUf2ErrorScreen(const char *filename, const uf2_diag_t *d, bool isAux)
{
    using Btn = io::GamePadState::Button;

    drawUf2ErrorScreen(filename, d, isAux);

    // ~0u so the A press that started the launch isn't immediately read as the
    // press that dismisses this screen.
    uint32_t prev = ~0u;
    // Attract mode has nobody to press a button: it moves on after a while.
    int frames = 0;
    for (;;) {
        uint32_t btns   = readPads();
        uint32_t pushed = btns & ~prev;
        prev = btns;

        DrawScreen(-1);

        if (pushed & (Btn::START | Btn::A | Btn::B | Btn::SELECT)) break;
        if (g_launch_attract_minutes && ++frames >= 6 * 60) break;
    }
}

// Pump USB + render for a fixed time (display stays live).
void idleFor(int ms)
{
    for (int i = 0; i < ms / 16; i++) {
        tuh_task();
        DrawScreen(-1);
        sleep_ms(16);
    }
}

// Why did we boot? Useful breadcrumb for diagnosing the resume-vs-menu split.
void logBootCause()
{
    bool wd          = watchdog_caused_reboot();
    bool wd_enable   = watchdog_enable_caused_reboot();
    LOG("Boot cause: watchdog=%d  watchdog_enable=%d  (menu-triggered reboot if both true)",
        (int)wd, (int)wd_enable);

    // The last chip-level reset, which a watchdog reset leaves as it is: after
    // a boot that was not a watchdog reset it says whether the board was
    // switched on (POR), reset with its RUN pin, lost its supply (BOR) or had a
    // glitch, so an application that failed to reset can be told apart from a
    // board that was reset by hand. The watchdog's own reason (TIMER, FORCE)
    // and the bootrom's boot type complete the picture.
    static const struct { uint32_t bit; const char *name; } chip_resets[] = {
        {POWMAN_CHIP_RESET_HAD_POR_BITS,                       "POR"},
        {POWMAN_CHIP_RESET_HAD_BOR_BITS,                       "BOR"},
        {POWMAN_CHIP_RESET_HAD_RUN_LOW_BITS,                   "RUN"},
        {POWMAN_CHIP_RESET_HAD_DP_RESET_REQ_BITS,              "DEBUG"},
        {POWMAN_CHIP_RESET_HAD_RESCUE_BITS,                    "RESCUE"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_POWMAN_ASYNC_BITS, "WD_POWMAN_ASYNC"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_POWMAN_BITS,     "WD_POWMAN"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_SWCORE_BITS,     "WD_SWCORE"},
        {POWMAN_CHIP_RESET_HAD_SWCORE_PD_BITS,                 "SWCORE_PD"},
        {POWMAN_CHIP_RESET_HAD_GLITCH_DETECT_BITS,             "GLITCH"},
        {POWMAN_CHIP_RESET_HAD_HZD_SYS_RESET_REQ_BITS,         "SYSRESETREQ"},
        {POWMAN_CHIP_RESET_HAD_WATCHDOG_RESET_PSM_BITS,        "WD_PSM"},
    };
    const uint32_t chip = powman_hw->chip_reset;
    char names[96] = "";
    size_t len = 0;
    for (const auto &r : chip_resets) {
        if ((chip & r.bit) && len < sizeof(names))
            len += snprintf(names + len, sizeof(names) - len, "%s%s", len ? "+" : "", r.name);
    }
    const uint32_t reason = watchdog_hw->reason;
    LOG("Reset cause: last chip reset %s (CHIP_RESET=0x%08lX)  watchdog reason=%s%s%s  boot type=%d",
        names[0] ? names : "none", (unsigned long)chip,
        (reason & WATCHDOG_REASON_TIMER_BITS) ? "TIMER" : "",
        (reason & WATCHDOG_REASON_FORCE_BITS) ? ((reason & WATCHDOG_REASON_TIMER_BITS) ? "+FORCE" : "FORCE") : "",
        reason ? "" : "none",
        rom_get_last_boot_type());
}

// Inspect the application partition's vector table and report whether it looks
// like a runnable image.
void logAppPartitionState(const char *when)
{
    const uint32_t *vt = (const uint32_t *)APP_BASE_ADDR;
    uint32_t sp    = vt[0];
    uint32_t reset = vt[1];
    bool present = app_launch_present();
    LOG("App partition %s: SP=0x%08X  reset=0x%08X  app_launch_present=%d",
        when, (unsigned)sp, (unsigned)reset, (int)present);
}

// Status-line words for flashProgress(). __not_in_flash puts them in .data:
// a plain const array would land in flash .rodata, and the callback reads
// nothing from flash (see uf2_loader.h).
static const char __not_in_flash("pb_status") PB_TXT_ERASING[] = "Erasing ";
static const char __not_in_flash("pb_status") PB_TXT_WRITING[] = "Writing ";

// Unsigned decimal into dst without printf, for the flash callback. Returns
// the number of digits written; no terminator.
static int __not_in_flash_func(pbPutDec)(char *dst, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do { tmp[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    for (int i = 0; i < n; i++) dst[i] = tmp[n - 1 - i];
    return n;
}

// __not_in_flash_func: the whole callback path is SRAM-resident so we never
// have to worry about XIP state. No printf/LOG inside -- bookend logging
// happens in flashAndLaunch around uf2_load_file. The throttle (done & 0x3F)
// keeps redraw cost down for large images (otherwise ~16 K calls).
//
// Each phase fills the bar on its own -- 0..100 for the erase, then again for
// the write -- and the status line above it names the phase and how far it
// has got, e.g. "Erasing 512/2048 KB". Units per uf2_loader.h: erase ticks
// are 4 KB sectors, write ticks 256-byte pages.
//
// LED heartbeat: on picoDVI HW configs the DVI receiver loses sync during the
// ~50 ms-per-sector erase windows even with the full SRAM audit -- HSTX's
// HW-accelerated IRQ is microseconds, picoDVI's PIO encoder isn't. The
// progress bar is invisible while the screen is dark, so toggle the onboard
// LED here too: it's a direct gpio_put on core0 between flash calls (XIP is
// restored at each callback boundary), and gives the user some "still alive"
// feedback during the dark stretch. On HSTX configs the screen also stays up
// so the LED is just bonus.
extern "C" void __not_in_flash_func(flashProgress)(int phase, uint32_t done, uint32_t total)
{
    bool erase = (phase == UF2_PROGRESS_ERASE);
    if (!erase) {
        // Throttle write-phase redraws: a 2 MB image is ~8192 pages, plenty
        // of opportunity to skip frames where the bar didn't move visibly.
        // done == 1 is drawn so the status switches to "Writing" at once.
        bool boundary = (done <= 1 || done == total);
        if (!boundary && (done & 0x3F) != 0) return;
    }

    // Write pages round up, so the last tick reads N/N KB.
    uint32_t kb, tkb;
    if (erase) {
        kb  = done  * (FLASH_SECTOR_SIZE / 1024u);
        tkb = total * (FLASH_SECTOR_SIZE / 1024u);
    } else {
        const uint32_t per_kb = 1024u / FLASH_PAGE_SIZE;
        kb  = (done  + per_kb - 1u) / per_kb;
        tkb = (total + per_kb - 1u) / per_kb;
    }
    const char *what = erase ? PB_TXT_ERASING : PB_TXT_WRITING;
    char st[40];
    int n = 0;
    while (what[n]) { st[n] = what[n]; n++; }
    n += pbPutDec(st + n, kb);
    st[n++] = '/';
    n += pbPutDec(st + n, tkb);
    st[n++] = ' '; st[n++] = 'K'; st[n++] = 'B'; st[n] = '\0';
    progress_bar_draw_status(st, PB_COL_BORDER, PB_COL_EMPTY);

    progress_bar_draw(done, total, PB_COL_FILL, PB_COL_EMPTY, PB_COL_BORDER);

    // LED heartbeat -- toggle on every accepted callback so the user sees
    // activity even while the picoDVI signal is gone.
    static bool led_on = false;
    led_on = !led_on;
    Frens::blinkLed(led_on);
}

// True when the '|'-separated list after the "<prefix>:" of a binary_info
// feature ("attract:@psram|/roms/SNES", "requires:psram") holds item exactly.
static bool featureHasItem(const char *feature, const char *item)
{
    const char *p = strchr(feature, ':');
    if (!p) return false;
    const size_t len = strlen(item);
    for (p++; *p; ) {
        const char *end = strchr(p, '|');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        if (n == len && strncmp(p, item, len) == 0) return true;
        if (!end) break;
        p = end + 1;
    }
    return false;
}

// Read the SD directory once, parsing each .uf2's program_name from its
// binary_info into g_uf2[], and settle everything about the image currently in
// flash (g_flash_prog_name, g_flash_drift).
//
// This half is category-independent: which files are on the card, and whether
// the flashed image still matches its copy on the card, do not change when the
// user walks into a different category. The per-category half is
// buildEmuList() below.
void scanUf2Dir()
{
    g_uf2_count = 0;
    g_emu_seen  = 0;
    g_attract_used = 0;

    // f_stat first: RomLister::list() silently falls back to chdir("/") when
    // its target directory doesn't exist (RomLister.cpp:118) and then lists
    // the root, which would show whatever the user has at the top of the SD
    // (e.g. 10 unrelated .uf2 files) as if they were emulators for this
    // config. Skip the lister entirely when the config dir is missing so
    // the post-scan path lands on the right "nothing here" error.
    FILINFO fi;
    FRESULT fr = f_stat(g_emuDir, &fi);
    bool dir_ok = (fr == FR_OK) && (fi.fattrib & AM_DIR);
    if (!dir_ok) {
        LOG("Config dir %s not present (f_stat=%d, attr=0x%02x); leaving emu list empty.",
            g_emuDir, (int)fr, (unsigned)fi.fattrib);
    } else {
        snprintf(g_flashrec_path, sizeof(g_flashrec_path), "%s/" FLASH_RECORD_FILE, g_emuDir);
        flash_record_load(g_flashrec_path, &g_flashrec);
        g_flashrec_disk = g_flashrec;

        Frens::RomLister lister(32 * 1024, ".uf2");
        lister.list(g_emuDir);
        int count = (int)lister.Count();
        auto *entries = lister.GetEntries();

        int cap = (int)(sizeof(g_uf2) / sizeof(g_uf2[0]));
        if (count > cap) {
            LOG("WARNING: %d entries found, capping scan at %d", count, cap);
            count = cap;
        }

        g_emu_seen  = count;
        int skipped = 0;
        for (int i = 0; i < count; i++) {
            Uf2File &u = g_uf2[g_uf2_count];
            strncpy(u.filename, entries[i].Path, sizeof(u.filename) - 1);
            u.filename[sizeof(u.filename) - 1] = '\0';

            char full[FF_MAX_LFN];
            snprintf(full, sizeof(full), "%s/%s", g_emuDir, u.filename);

            // The extent comes back from the same open as the name. Cached here
            // so entering a category costs no extra SD reads -- the app extent
            // depends only on the file, never on the index row.
            u.prog_name[0] = '\0';
            u.ext_hi       = 0;
            u.ext_known    = false;
            u.attract      = "";
            u.needs_psram  = false;
            uint32_t hi = 0;
            char requires[REQUIRES_FEATURE_MAX];
            // the attract feature straight into the pool's free part
            char *att = g_attract_pool + g_attract_used;
            unsigned att_cap = ATTRACT_POOL_BYTES - g_attract_used;
            if (att_cap > ATTRACT_FEATURE_MAX) att_cap = ATTRACT_FEATURE_MAX;
            bool ok = program_name_from_uf2_file(full, u.prog_name, sizeof(u.prog_name), &hi,
                                                 att_cap > 1 ? att : nullptr, att_cap,
                                                 requires, sizeof(requires));
            if (!ok || !u.prog_name[0]) {
                LOG("  SKIP %s (binary_info parse failed; no program_name)", u.filename);
                skipped++;
                continue;
            }
            if (hi) {
                u.ext_hi    = hi;
                u.ext_known = true;
            }
            if (att_cap > 1 && att[0]) {
                const unsigned n = (unsigned)strlen(att);
                if (n + 1 >= att_cap)
                    LOG("  %s: attract feature cut to %u bytes", u.filename, n);
                u.attract = att;
                g_attract_used += n + 1;
            } else if (att_cap <= 1) {
                LOG("  %s: no room left for its attract feature", u.filename);
            }
            // A requirement this loader does not know is ignored here: hiding an
            // entry that may well run is worse than listing one that may not.
            u.needs_psram = featureHasItem(requires, "psram") ||
                            featureHasItem(u.attract, "@psram");
            LOGV("  [%2d] %-40s  prog_name=\"%s\"%s%s%s%s", g_uf2_count, u.filename, u.prog_name,
                 u.attract[0] ? "  " : "", u.attract,
                 requires[0] ? "  " : "", requires);
            g_uf2_count++;
        }
        LOG("Scanned %d of %d .uf2 file(s) in %s (%d unreadable).",
            g_uf2_count, g_emu_seen, g_emuDir, skipped);
    }
    logPhase("scan of program names");

    g_flash_prog_name[0] = '\0';
    g_flash_drift = false;
    if (app_launch_present()) {
        if (program_name_from_xip(APP_BASE_ADDR, APP_PARTITION_SIZE,
                                  g_flash_prog_name, sizeof(g_flash_prog_name))) {
            LOG("In-flash program_name: \"%s\"", g_flash_prog_name);
        } else {
            LOG("In-flash image present but binary_info parse failed.");
        }
    } else {
        LOG("No valid image currently in flash.");
    }

    // If the in-flash image corresponds to a file on the card, CRC32-compare
    // the two to detect "user dropped a new build on the card". If the bytes
    // differ, set g_flash_drift so the picker reflashes on launch. Keyed on
    // program_name against the scan, not against a category's list: the answer
    // is the same whichever category the file is shown in -- or none at all.
    if (g_flash_prog_name[0]) {
        int fidx = -1;
        for (int i = 0; i < g_uf2_count; i++) {
            if (strcmp(g_uf2[i].prog_name, g_flash_prog_name) == 0) { fidx = i; break; }
        }
        const char *fname = (fidx >= 0) ? g_uf2[fidx].filename : nullptr;
        if (fidx < 0) {
            LOG("In-flash image has no counterpart on the card.");
        } else if (recordStillMatches(FLASH_RECORD_EMU, g_emuDir, fname)) {
            // The cheap path: the card file is unchanged since the loader last
            // recorded it, and flash still CRCs to what it recorded.
            const uf2_fingerprint_t &rfp = g_flashrec.row[FLASH_RECORD_EMU].fp;
            LOG("In-flash image matches SD copy (CRC 0x%08X, %u bytes; %s unchanged since %s).",
                (unsigned)rfp.crc, (unsigned)rfp.image_size, fname, FLASH_RECORD_FILE);
        } else {
            // The full check reads the whole .uf2. When it finds a match, record
            // it, so the next boot can take the path above.
            LOG("No matching %s entry for %s; comparing the whole file.",
                FLASH_RECORD_FILE, fname);
            char full[FF_MAX_LFN];
            snprintf(full, sizeof(full), "%s/%s", g_emuDir, fname);

            uf2_fingerprint_t fp = {0};
            if (uf2_fingerprint_from_file(full, &fp)) {
                uint32_t flash_crc = 0;
                if (uf2_fingerprint_from_xip(fp.image_base, fp.image_size, &flash_crc)) {
                    if (flash_crc != fp.crc) {
                        g_flash_drift = true;
                        LOG("DRIFT: SD CRC=0x%08X  flash CRC=0x%08X  -> reflash on launch",
                            (unsigned)fp.crc, (unsigned)flash_crc);
                    } else {
                        LOG("In-flash image matches SD copy (CRC 0x%08X, %u bytes).",
                            (unsigned)fp.crc, (unsigned)fp.image_size);
                        recordInFlash(FLASH_RECORD_EMU, g_emuDir, fname, fp);
                        saveFlashRecord();
                    }
                } else {
                    LOG("WARN: XIP fingerprint failed (base=0x%08X size=%u)",
                        (unsigned)fp.image_base, (unsigned)fp.image_size);
                }
            } else {
                LOG("WARN: SD fingerprint failed for %s", full);
            }
        }
    }
    logPhase("check of the in-flash image");
}

// Build g_emus[] from the index file currently loaded in emulators_txt, and
// locate the in-flash entry within it (g_flash_idx). Called once at boot in
// flat mode, and once per category as the user enters one -- it only walks
// tables already in RAM plus, at most, one extent probe per aux blob.
//
// Order is the INDEX FILE's order, not the directory's: the list the user sees
// is the list they wrote. Filtering is still mandatory -- a row with no .uf2 on
// the card is dropped, and an .uf2 with no row is never shown. This is how the
// maintainer of a card curates what is launchable.
int buildEmuList()
{
    g_emu_count = 0;
    g_flash_idx = -1;
    g_list_need_psram = 0;

    const uint32_t flash_end = appFlashEnd();
    const bool have_psram = Frens::isPsramEnabled();
    const int rows = emulators_txt_count();
    int missing = 0, skipped = 0;

    for (int r = 0; r < rows && g_emu_count < EMU_LIST_MAX; r++) {
        char prog[PROG_NAME_MAX], key[IMAGE_KEY_MAX], disp[DISPLAY_NAME_MAX], aux[AUX_UF2_MAX];
        uint32_t ofs = 0;
        if (!emulators_txt_row(r, &ofs, prog, sizeof(prog), key, sizeof(key), disp, sizeof(disp),
                               aux, sizeof(aux))) {
            continue;
        }

        // Locate the file this row names. strcasecmp: emulators_txt_lookup()
        // has always matched program names case-insensitively. The entry
        // takes the binary's spelling (emuProg), which is compared with
        // strcmp against the in-flash name just below.
        int fidx = -1;
        for (int i = 0; i < g_uf2_count; i++) {
            if (strcasecmp(g_uf2[i].prog_name, prog) == 0) { fidx = i; break; }
        }
        if (fidx < 0) {
            LOG("  no .uf2 for \"%s\" in %s", prog, g_emuDir);
            missing++;
            continue;
        }
        const char *filename = g_uf2[fidx].filename;

        // PSRAM gate: an application that declares it needs PSRAM cannot run
        // on this board, so it is not offered (nor picked by attract mode,
        // whose candidates come from this list).
        if (g_uf2[fidx].needs_psram && !have_psram) {
            LOG("  SKIP %s (needs PSRAM)", filename);
            g_list_need_psram++;
            continue;
        }

        // Size gate: hide entries whose image (or companion data image)
        // extends past the end of the actual flash chip. An extent probe
        // failure is NOT a skip -- the flash-time validate in
        // flashAndLaunch() remains the backstop for odd files.
        if (g_uf2[fidx].ext_known && g_uf2[fidx].ext_hi > flash_end) {
            LOG("  SKIP %s (image ends 0x%08X, past flash end 0x%08X, %u KB over)",
                filename, (unsigned)g_uf2[fidx].ext_hi, (unsigned)flash_end,
                (unsigned)((g_uf2[fidx].ext_hi - flash_end + 1023) / 1024));
            skipped++;
            continue;
        }
        if (aux[0]) {
            char auxFull[AUX_PATH_MAX];
            uint32_t lo, hi;
            if (resolveAuxPath(aux, auxFull, nullptr) &&
                uf2_extent_from_file_family(auxFull, UF2_FAMILY_RP2350_DATA,
                                            &lo, &hi) && hi > flash_end) {
                LOG("  SKIP %s (aux %s at 0x%08X-0x%08X exceeds flash end 0x%08X)",
                    filename, aux, (unsigned)lo, (unsigned)hi,
                    (unsigned)flash_end);
                skipped++;
                continue;
            }
        }

        if (g_flash_prog_name[0] && g_flash_idx < 0 &&
            strcmp(g_uf2[fidx].prog_name, g_flash_prog_name) == 0) {
            g_flash_idx = g_emu_count;
        }

        LOGV("  [%2d] %-40s  prog_name=\"%s\"  img_key=\"%s\"  display=\"%s\"%s%s",
            g_emu_count, filename, g_uf2[fidx].prog_name, key, disp,
            aux[0] ? "  aux=" : "", aux[0] ? aux : "");
        g_emus[g_emu_count].row_ofs = ofs;
        g_emus[g_emu_count].uf2 = (uint8_t)fidx;
        g_emu_count++;
    }

    LOG("Built list: %d entry/entries from %d row(s) (%d not on card, %d too big, "
        "%d need PSRAM). In-flash idx=%d",
        g_emu_count, rows, missing, skipped, g_list_need_psram, g_flash_idx);
    return g_emu_count;
}

// "@unless=<program name>" in an attract feature: the application steps aside
// when the one named takes part (doom_tiny for doom_tiny_full, the same demo).
#define ATTRACT_UNLESS     "@unless="
#define ATTRACT_UNLESS_LEN (sizeof(ATTRACT_UNLESS) - 1)

// Why an application cannot take part in attract mode, from its attract feature
// ("attract:<item>|<item>..."), or nullptr when it can. An item that starts
// with '@' is a requirement: "@psram", the board must have PSRAM;
// "@unless=<program name>", decided once every candidate is known
// (attractBuildCandidates); one this loader does not know is not met. Any
// other item is a path, and one of them must be on the card: a file, or a
// folder that is not empty. No paths: no check. Static scratch: core0's stack
// is 3 KB.
const char *attractUnavailable(const char *feature)
{
    static FILINFO fi;
    static DIR     dir;
    static char    path[ATTRACT_FEATURE_MAX];
    const char *p = feature + strlen(FRENS_ATTRACT_FEATURE_PREFIX);
    bool paths = false, found = false;
    while (*p) {
        const char *end = strchr(p, '|');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (n && *p == '@') {
            const bool psram  = n == 6 && strncmp(p, "@psram", 6) == 0;
            const bool unless = n > ATTRACT_UNLESS_LEN &&
                                strncmp(p, ATTRACT_UNLESS, ATTRACT_UNLESS_LEN) == 0;
            if (!psram && !unless) return "needs a newer loader";
            if (psram && !Frens::isPsramEnabled()) return "needs PSRAM";
        } else if (n && !found) {
            paths = true;
            if (n >= sizeof(path)) n = sizeof(path) - 1;
            memcpy(path, p, n);
            path[n] = '\0';
            if (f_stat(path, &fi) == FR_OK) {
                if (!(fi.fattrib & AM_DIR)) {
                    found = true;
                } else if (f_opendir(&dir, path) == FR_OK) {
                    found = f_readdir(&dir, &fi) == FR_OK && fi.fname[0];
                    f_closedir(&dir);
                }
            }
        }
        if (!end) break;
        p = end + 1;
    }
    return (!paths || found) ? nullptr : "nothing on the card";
}

// The candidate that an "@unless=<program name>" item of candidate c's attract
// feature names, or -1 when no such item names a candidate.
static int attractUnlessTaker(int c)
{
    const char *p = strchr(g_uf2[g_att_cand[c].uf2].attract, ':');
    if (!p) return -1;
    for (p++; *p; ) {
        const char *end = strchr(p, '|');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        if (n > ATTRACT_UNLESS_LEN && strncmp(p, ATTRACT_UNLESS, ATTRACT_UNLESS_LEN) == 0) {
            const char  *name = p + ATTRACT_UNLESS_LEN;
            const size_t len  = n - ATTRACT_UNLESS_LEN;
            for (int o = 0; o < g_att_cand_count; o++) {
                const char *pn = g_uf2[g_att_cand[o].uf2].prog_name;
                if (o != c && strlen(pn) == len && strncmp(pn, name, len) == 0) return o;
            }
        }
        if (!end) break;
        p = end + 1;
    }
    return -1;
}

// Fill g_att_cand from every category (or from the flat list on a card without
// categories), through buildEmuList() so that it holds exactly what the menu
// shows. With categories it leaves g_emus and the loaded config file at the
// last category: the caller reloads its own.
void attractBuildCandidates()
{
    static char path[FF_MAX_LFN];
    bool checked[sizeof(g_uf2) / sizeof(g_uf2[0])] = {};
    bool usable[sizeof(g_uf2) / sizeof(g_uf2[0])]  = {};
    g_att_cand_count = 0;
    g_att_dead = 0;

    auto consider = [&](int cat) {
        for (int i = 0; i < g_emu_count; i++) {
            int u = -1;
            for (int k = 0; k < g_uf2_count; k++) {
                if (strcmp(g_uf2[k].prog_name, emuProg(i)) == 0) { u = k; break; }
            }
            if (u < 0 || !g_uf2[u].attract[0]) continue;
            if (!checked[u]) {
                checked[u] = true;
                char auxFull[AUX_PATH_MAX];
                const char *why = attractUnavailable(g_uf2[u].attract);
                if (!why && emuRow(i).aux_uf2[0] && !resolveAuxPath(emuRow(i).aux_uf2, auxFull, nullptr))
                    why = "nothing on the card";
                usable[u] = !why;
                LOG("  attract: %-20s %s (%s)", g_uf2[u].prog_name,
                    why ? why : "takes part", g_uf2[u].attract);
            }
            if (!usable[u]) continue;
            const uint32_t bit = (cat >= 0 && cat < 32) ? (1u << cat) : 1u;
            int c = 0;
            while (c < g_att_cand_count && g_att_cand[c].uf2 != u) c++;
            if (c == g_att_cand_count) {
                if (g_att_cand_count >= (int)(sizeof(g_att_cand) / sizeof(g_att_cand[0]))) continue;
                g_att_cand[c].uf2  = (uint8_t)u;
                g_att_cand[c].cats = 0;
                g_att_cand_count++;
            }
            g_att_cand[c].cats |= bit;
        }
    };

    LOG("Attract mode: looking for applications that take part");
    if (g_have_categories) {
        for (int c = 0; c < categories_count() && c < 32; c++) {
            const char *cfg = categories_config(c);
            if (!cfg[0]) continue;                  // the options row
            snprintf(path, sizeof(path), "%s/%s", g_base_dir, cfg);
            if (!emulators_txt_load(path)) continue;
            buildEmuList();
            consider(c);
        }
    } else {
        consider(-1);
    }

    // "@unless=<program name>": out when the application named takes part.
    // Decided against the list as found, so two that name each other both
    // drop out.
    uint64_t out = 0;
    for (int c = 0; c < g_att_cand_count; c++) {
        const int o = attractUnlessTaker(c);
        if (o < 0) continue;
        out |= 1ull << c;
        LOG("  attract: %-20s left out: %s takes part", g_uf2[g_att_cand[c].uf2].prog_name,
            g_uf2[g_att_cand[o].uf2].prog_name);
    }
    if (out) {
        int k = 0;
        for (int c = 0; c < g_att_cand_count; c++) {
            if (!(out & (1ull << c))) g_att_cand[k++] = g_att_cand[c];
        }
        g_att_cand_count = k;
    }
    LOG("Attract mode: %d application(s) to choose from", g_att_cand_count);
}

// --- Attract mode's rounds ------------------------------------------------------
// As in Galagino, in rounds: every application that takes part is started once,
// in random order, before any is started again, so each comes up as often as
// the others, whichever category lists it. The category is only the route the
// menu walks to it: one of those that list it, and not the one the last start
// went through while an application elsewhere is still to come in this round.
// The application that has just run (the one in flash) is never next. Without
// categories the whole list is one category.
//
// The rounds must outlive the runs, and the watchdog scratch registers are all
// taken (0..3 and 5 by applications, 4 by the SDK, 6 and 7 by the loader
// contract). The RP2350's power manager has eight more: they keep their value
// through the watchdog reset an application hands back with (checked on the
// Fruit Jam) and are cleared by a power cycle, which then simply starts new
// rounds. Nothing the loader starts uses them; the SDK's pico_low_power (6 and
// 7) is not linked.
//
//   POWMAN scratch[0]  ATTRACT_ROUND_MAGIC << 16 | number of candidates
//   POWMAN scratch[1]  hash of the candidates' program names and categories
//   POWMAN scratch[2]  started in this round: candidates 0..31, a bit each
//   POWMAN scratch[3]  candidates 32..63
//   POWMAN scratch[4]  unused (categories shown, when categories had rounds)
//   POWMAN scratch[5]  1 + the category the last start went through; 0: none
//
// A card whose applications changed has another count or hash: new rounds.
// The magic changed with the meaning of the bits (0xA77E: rounds per category).
#define ATTRACT_ROUND_MAGIC 0xA77Fu

struct AttractRound {
    uint64_t started;   // applications started in this round
    int      last_cat;  // the category the last start went through, -1: none
};

uint32_t attractCandHash()
{
    uint32_t h = 2166136261u;                 // FNV-1a
    for (int c = 0; c < g_att_cand_count; c++) {
        for (const char *p = g_uf2[g_att_cand[c].uf2].prog_name; *p; p++) {
            h = (h ^ (uint8_t)*p) * 16777619u;
        }
        h = (h ^ 0xFFu) * 16777619u;          // name separator
        h = (h ^ g_att_cand[c].cats) * 16777619u;
    }
    return h;
}

AttractRound attractRoundLoad()
{
    AttractRound r = {0, -1};
    if (powman_hw->scratch[0] != ((ATTRACT_ROUND_MAGIC << 16) | (uint32_t)g_att_cand_count) ||
        powman_hw->scratch[1] != attractCandHash()) {
        return r;
    }
    r.started  = (uint64_t)powman_hw->scratch[2] | ((uint64_t)powman_hw->scratch[3] << 32);
    r.last_cat = (int)powman_hw->scratch[5] - 1;
    if (r.last_cat < -1 || r.last_cat >= 32) r.last_cat = -1;
    return r;
}

void attractRoundSave(const AttractRound &r)
{
    powman_hw->scratch[0] = (ATTRACT_ROUND_MAGIC << 16) | (uint32_t)g_att_cand_count;
    powman_hw->scratch[1] = attractCandHash();
    powman_hw->scratch[2] = (uint32_t)r.started;
    powman_hw->scratch[3] = (uint32_t)(r.started >> 32);
    powman_hw->scratch[4] = 0;
    powman_hw->scratch[5] = (uint32_t)(r.last_cat + 1);
}

// The categories a candidate is reached through, as bits; one without categories.
static uint32_t attractCatsOf(int c)
{
    return g_att_cand[c].cats ? g_att_cand[c].cats : 1u;
}

static bool attractInFlash(int c)
{
    return strcmp(g_uf2[g_att_cand[c].uf2].prog_name, g_flash_prog_name) == 0;
}

// A random set bit of mask (not 0).
static int attractRandomBit(uint64_t mask)
{
    int n = 0;
    for (uint64_t m = mask; m; m &= m - 1) n++;
    int k = (int)(get_rand_32() % (uint32_t)n);
    for (int b = 0; b < 64; b++) {
        if ((mask & (1ull << b)) && k-- == 0) return b;
    }
    return -1;
}

static const char *attractCatName(int k)
{
    return g_have_categories ? categories_name(k) : "the list";
}

// Attract mode starts candidate c through category cat (-1: no categories).
void attractRoundStarted(int c, int cat)
{
    AttractRound r = attractRoundLoad();
    const int k = cat < 0 ? 0 : cat;
    r.started |= 1ull << c;
    r.last_cat = k;
    attractRoundSave(r);
    int started = 0;
    for (int i = 0; i < g_att_cand_count; i++) {
        if (r.started & (1ull << i)) started++;
    }
    LOG("Attract mode: %d of %d applications this round; through %s",
        started, g_att_cand_count, attractCatName(k));
}

// The next candidate, and in *cat the category to reach it through (-1 without
// categories). The candidate: one this round has not started, that can start
// now -- not failed this boot, and not the one in flash, the one that just
// ran; with none left a new round. Among those, one that can be reached
// through another category than the last start went through, when there is
// one. The category: one that lists it, not the last one when it has another.
// -1 when nothing can be started.
int attractPick(int *cat)
{
    AttractRound r = attractRoundLoad();
    uint64_t usable = 0;
    int alive = 0, only = -1;
    for (int c = 0; c < g_att_cand_count; c++) {
        if (g_att_dead & (1ull << c)) continue;
        alive++;
        only = c;
        if (!attractInFlash(c)) usable |= 1ull << c;
    }
    *cat = -1;
    if (alive == 0) return -1;
    if (!usable) {
        // A single application, the one in flash: it is all there is to show.
        if (g_have_categories) *cat = attractRandomBit(attractCatsOf(only));
        return only;
    }
    uint64_t apps = usable & ~r.started;
    if (!apps) {
        LOG("Attract mode: every application shown, a new round");
        r.started = 0;
        attractRoundSave(r);
        apps = usable;
    }
    const uint32_t not_last = (g_have_categories && r.last_cat >= 0) ? ~(1u << r.last_cat) : ~0u;
    uint64_t elsewhere = 0;
    for (int c = 0; c < g_att_cand_count; c++) {
        if ((apps & (1ull << c)) && (attractCatsOf(c) & not_last)) elsewhere |= 1ull << c;
    }
    if (elsewhere) apps = elsewhere;
    const int c = attractRandomBit(apps);
    if (g_have_categories) {
        uint32_t cats = attractCatsOf(c);
        if (cats & not_last) cats &= not_last;
        *cat = attractRandomBit(cats);
    }
    return c;
}

// The candidate for the application called prog_name, or -1.
int attractFindCand(const char *prog_name)
{
    for (int c = 0; c < g_att_cand_count; c++) {
        if (strcmp(g_uf2[g_att_cand[c].uf2].prog_name, prog_name) == 0) return c;
    }
    return -1;
}

// The category to show a candidate in after it hands back: the one attract mode
// went through to start it (the round keeps it), else the one the menu
// remembers (home, /boot.txt CATEGORY=) when it lists the application, else the
// first that does. -1 without categories.
int attractCategoryOf(int cand, const char *home)
{
    if (!g_have_categories || cand < 0) return -1;
    const uint32_t cats = g_att_cand[cand].cats;
    const int last = attractRoundLoad().last_cat;
    if (last >= 0 && (cats & (1u << last))) return last;
    const int h = categories_find(home);
    if (h >= 0 && h < 32 && (cats & (1u << h))) return h;
    for (int k = 0; k < 32; k++) {
        if (cats & (1u << k)) return k;
    }
    return -1;
}

// AuxState tells the launch dispatcher how to handle a row's aux blob.
//   NO_AUX  : emulators.txt has no 4th column for this row -- ignore aux entirely.
//   MATCH   : SD file's CRC matches the bytes already at its target XIP address.
//   DRIFT   : SD and flash differ (or the flash region is blank) -- reflash needed.
//   ERROR   : couldn't fingerprint the SD file -- log and proceed without flashing.
//   MISSING : the file is in neither /roms nor the config dir, and flash does
//             not hold it either -- the application cannot run; tell the user.
enum AuxState { AUX_NO_AUX, AUX_MATCH, AUX_DRIFT, AUX_ERROR, AUX_MISSING };

static AuxState computeAuxDrift(int idx, uf2_fingerprint_t *out_fp)
{
    if (out_fp) *out_fp = {};
    if (idx < 0 || idx >= g_emu_count) return AUX_NO_AUX;
    const char *aux = emuRow(idx).aux_uf2;
    if (!aux[0]) return AUX_NO_AUX;
    const char *name = auxBaseName(aux);
    const uf2_fingerprint_t &rfp = g_flashrec.row[FLASH_RECORD_AUX].fp;

    char full[AUX_PATH_MAX], dir[AUX_PATH_MAX];
    if (!resolveAuxPath(aux, full, dir)) {
        // Not on the card. If this very file was flashed before and that range
        // still CRCs to the record, flash holds the data and the app can run.
        if (recordRangeIntact(FLASH_RECORD_AUX, name)) {
            LOG("Aux %s not on the card, but still in flash (CRC 0x%08X, %u bytes at "
                "0x%08X); launching.", name, (unsigned)rfp.crc,
                (unsigned)rfp.image_size, (unsigned)rfp.image_base);
            if (out_fp) *out_fp = rfp;
            return AUX_MATCH;
        }
        LOG("Aux %s not found in %s or %s, and not in flash", name, dir, g_emuDir);
        return AUX_MISSING;
    }

    // The cheap path, as for the emulator at boot: an aux file unchanged since
    // it was recorded, over a flash range that still CRCs to the record.
    if (recordStillMatches(FLASH_RECORD_AUX, dir, name)) {
        LOG("Aux blob already in flash (CRC 0x%08X, %u bytes at 0x%08X; %s unchanged "
            "since %s); skipping.", (unsigned)rfp.crc, (unsigned)rfp.image_size,
            (unsigned)rfp.image_base, full, FLASH_RECORD_FILE);
        if (out_fp) *out_fp = rfp;
        return AUX_MATCH;
    }

    uf2_fingerprint_t fp = {0};
    if (!uf2_fingerprint_from_file_family(full, UF2_FAMILY_RP2350_DATA, &fp)) {
        LOG("WARN: aux fingerprint failed for %s -- launching without flashing it", full);
        return AUX_ERROR;
    }
    if (out_fp) *out_fp = fp;

    uint32_t flash_crc = 0;
    if (!uf2_fingerprint_from_xip(fp.image_base, fp.image_size, &flash_crc)) {
        LOG("WARN: aux XIP fingerprint failed (base=0x%08X size=%u)",
            (unsigned)fp.image_base, (unsigned)fp.image_size);
        return AUX_DRIFT;   // safest: reflash
    }
    if (flash_crc == fp.crc) {
        LOG("Aux blob already in flash (CRC 0x%08X, %u bytes at 0x%08X); skipping.",
            (unsigned)fp.crc, (unsigned)fp.image_size, (unsigned)fp.image_base);
        recordInFlash(FLASH_RECORD_AUX, dir, name, fp);
        saveFlashRecord();
        return AUX_MATCH;
    }
    LOG("Aux drift: SD CRC=0x%08X  flash CRC=0x%08X  -> reflash on launch",
        (unsigned)fp.crc, (unsigned)flash_crc);
    return AUX_DRIFT;
}

// Do the final "hand off to the emulator" sequence: quiesce I2C/core1, mark
// the handshake register, and VTOR-jump. Never returns on success.
[[noreturn]] void handoffToApp(const char *label)
{
    LOG("Launching %s%s; bye!", label ? label : "(unknown)",
        g_launch_attract_minutes ? " (attract mode)" : "");
    stdio_flush();
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    wiipad_end();
#endif
    multicore_reset_core1();   // hand HSTX over; emulator brings its own driver up
    Frens::markLaunchedFromBootloader();
    // The attract word, or 0: a normal start clears what an earlier attract
    // start may have left in scratch[7] (attract.h).
    frens_attract_mark_launch(g_launch_attract_minutes);
    app_launch_run();          // VTOR jump; no return on success
    LOG("app_launch_run() returned unexpectedly.");
    stdio_flush();
    watchdog_reboot(0, 0, 0);
    for (;;) tight_loop_contents();
}

// Launch the already-flashed emulator. No flash op; just quiesce and jump.
void launchInFlash()
{
    LOG("Launching in-flash emulator: %s", g_flash_prog_name);
    if (!app_launch_present()) {
        LOG("ERROR: app_launch_present()=false at launch time; refusing.");
        showMessage("App partition is empty.", "Pick an emulator to flash.", nullptr);
        idleFor(2500);
        return;
    }
    handoffToApp(g_flash_prog_name);
}

// Flash paths (emulator .uf2 and optional aux .uf2) into flash and launch the
// emulator. Either or both flashes can be requested:
//   flashEmu=true  : write emuFile(idx) to the app partition.
//   flashAux=true  : write emuRow(idx).aux_uf2 at *auxFp's target address.
// If both are false, callers should use launchInFlash() instead -- but this
// function still handles that case gracefully by just jumping.
void flashAndLaunch(int idx, bool flashEmu, bool flashAux, const uf2_fingerprint_t *auxFp)
{
    char full[FF_MAX_LFN];
    snprintf(full, sizeof(full), "%s/%s", g_emuDir, emuFile(idx));
    LOG("Flash & launch: [%d] %s  flashEmu=%d flashAux=%d",
        idx, full, (int)flashEmu, (int)flashAux);

    uf2_load_stats_t st;
    logPhase("flash requested");

    // Pre-flight the emulator UF2 first (display still alive). Skip if the
    // caller just wants the aux flashed. The loader reuses these stats rather
    // than walking the file a second time.
    if (flashEmu) {
        LOG("Pre-flight validating emulator UF2 (pass 1, no flash writes)...");
        uf2_load_result_t vr = uf2_validate_file(full, &st);
        LOG("  result: %s", uf2_load_result_str(vr));
        if (vr != UF2_LOAD_OK) {
            // Nothing has been erased yet, so this is recoverable: diagnose why
            // the file was refused and hold a dismissible page up until the user
            // acknowledges it, rather than flashing a terse notice for 3 s and
            // dropping back into the picker as if nothing happened.
            uf2_diag_t d;
            uf2_diagnose(full, vr, APP_BASE_ADDR, appFlashEnd(),
                         UF2_FAMILY_RP2350_ARM_S, &d);
            LOG("REJECTED: %s -> %s (image 0x%08X-0x%08X%s, family 0x%08X, "
                "first out-of-range block 0x%08X)",
                uf2_load_result_str(vr), uf2_diag_reason_str(d.reason),
                (unsigned)d.image_base, (unsigned)d.image_end,
                d.have_extent ? "" : ", unknown", (unsigned)d.family,
                (unsigned)st.lowest_out_of_range);
            showUf2ErrorScreen(emuFile(idx), &d, false);
            return;
        }
    }

    // Pre-flight the aux UF2 too, using its own target range (derived from
    // the fingerprint pass, so we don't re-scan the file).
    char auxFull[AUX_PATH_MAX] = {0}, auxDir[AUX_PATH_MAX] = {0};
    uf2_load_stats_t astp = {};
    if (flashAux) {
        if (!auxFp || !emuRow(idx).aux_uf2[0]) {
            LOG("BUG: flashAux=true but no aux fingerprint / column");
            return;
        }
        // computeAuxDrift() found it a moment ago; a card pulled since then
        // fails the validation below as unreadable.
        resolveAuxPath(emuRow(idx).aux_uf2, auxFull, auxDir);
        LOG("Pre-flight validating aux UF2 %s at [0x%08X..0x%08X)...",
            auxFull, (unsigned)auxFp->image_base,
            (unsigned)(auxFp->image_base + auxFp->image_size));
        uf2_load_result_t vr = uf2_validate_file_ex(auxFull,
            auxFp->image_base, auxFp->image_base + auxFp->image_size,
            UF2_FAMILY_RP2350_DATA, &astp);
        LOG("  result: %s", uf2_load_result_str(vr));
        if (vr != UF2_LOAD_OK) {
            uf2_diag_t d;
            uf2_diagnose(auxFull, vr,
                         auxFp->image_base, auxFp->image_base + auxFp->image_size,
                         UF2_FAMILY_RP2350_DATA, &d);
            LOG("REJECTED aux: %s -> %s (image 0x%08X-0x%08X%s, family 0x%08X)",
                uf2_load_result_str(vr), uf2_diag_reason_str(d.reason),
                (unsigned)d.image_base, (unsigned)d.image_end,
                d.have_extent ? "" : ", unknown", (unsigned)d.family);
            showUf2ErrorScreen(auxFull, &d, true);
            return;
        }
    }

    logPhase("pre-flight validation");

    // Build a short header line naming what's being flashed. The user cares
    // about "Flashing" more than which one; keep the extra line short.
    // Prefer display_name so this repaint matches the instant acknowledgment
    // the picker loop already put up at A-press time (no visible text swap).
    const char *line1 = "Flashing";
    const char *line2 = emuName(idx);
    const char *line3 = "Do not power off.";
    if (flashAux && !flashEmu) {
        line1 = "Flashing WAD";
    } else if (flashAux && flashEmu) {
        line3 = "WAD + emulator...";
    }

#if HSTX
    // HSTX path: hardware-accelerated TMDS encoding gives microsecond IRQs
    // on core1, so it keeps running cleanly through every flash erase/write
    // window. The live progress bar updates in real time and the audit in
    // framework-flash-while-running.md keeps core1 SRAM-only throughout.
    showMessage(line1, line2, line3);
    DrawScreen(-1);
    idleFor(FLASH_NOTICE_MS);

    // Paint an empty 0% bar so the user sees the bar's box appear before any
    // flash writes start. Colours are compile-time literals (see PB_COL_*),
    // so the flash callback never has to dereference flash for them.
    progress_bar_draw(0, 100, PB_COL_FILL, PB_COL_EMPTY, PB_COL_BORDER);

    LOG("Pre-flight OK. core1 left running; beginning flash sequence.");
#else
    // picoDVI path: software TMDS encoding on core1 (PIO encoder) is too
    // timing-sensitive to survive multi-second flash ops -- the DVI
    // receiver drops sync inside the first sector erase even with a full
    // SRAM audit of core1. Stop core1 entirely before flashing so it can't
    // hardfault on anything; the screen goes intentionally dark and the
    // LED heartbeat in flashProgress() carries progress for the user.
    // Of the picoDVI configs only HW_CONFIG 1 has an LED at all (6, 7 and 9 set
    // LED_GPIO_PIN -1), and that config runs one pico2 image on both a Pico 2
    // and a Pico 2 W -- where pin 25 is the radio's chip select and nothing
    // lights up. So the blink is offered as a maybe, never promised.
    showMessage("Screen will go blank.",
                LED_GPIO_PIN == -1 ? "Do not power off."
                                   : "LED may blink. Do not power off.",
                "Be patient...");
    DrawScreen(-1);
    idleFor(PICO_DVI_FLASH_NOTICE_MS);

    LOG("Pre-flight OK. picoDVI: stopping core1 before flash sequence.");
    multicore_reset_core1();
#endif

    // Aux blob first (small, and we want it in place before the emulator
    // boots and reads from it). See plan for the ordering rationale.
    if (flashAux) {
        LOG("Flashing aux blob %s ...", auxFull);
        uf2_load_stats_t ast;
        uf2_load_result_t r = uf2_load_file_ex(auxFull,
            auxFp->image_base, auxFp->image_base + auxFp->image_size,
            UF2_FAMILY_RP2350_DATA, &astp, &ast, flashProgress);
        if (r != UF2_LOAD_OK) {
            LOG("Aux flash FAILED: %s (after %u programmed, %u skipped)",
                uf2_load_result_str(r),
                (unsigned)ast.programmed_blocks, (unsigned)ast.skipped_blocks);
            stdio_flush();
            watchdog_reboot(0, 0, 0);
            for (;;) tight_loop_contents();
        }
        LOG("Aux flash OK: %u blocks written to 0x%08X..0x%08X",
            (unsigned)ast.programmed_blocks,
            (unsigned)ast.lowest_addr, (unsigned)ast.highest_addr);
        logPhase("aux flash (erase + write)");
        // Flash now holds the bytes the fingerprint at A-press was taken from.
        recordInFlash(FLASH_RECORD_AUX, auxDir, auxBaseName(emuRow(idx).aux_uf2), *auxFp);
#if HSTX
        // Reset the bar to 0% for the next phase so the second flash starts
        // fresh instead of finishing full-on-full.
        if (flashEmu) progress_bar_draw(0, 100, PB_COL_FILL, PB_COL_EMPTY, PB_COL_BORDER);
#endif
    }

    if (flashEmu) {
        LOG("Flashing emulator %s ...", full);
        uf2_load_result_t r = uf2_load_file(full, &st, &st, flashProgress);
        if (r != UF2_LOAD_OK) {
            LOG("Flash FAILED: %s (after %u programmed, %u skipped)",
                uf2_load_result_str(r),
                (unsigned)st.programmed_blocks, (unsigned)st.skipped_blocks);
            stdio_flush();
            watchdog_reboot(0, 0, 0);
            for (;;) tight_loop_contents();
        }
        LOG("Flash OK: %u blocks written to 0x%08X..0x%08X",
            (unsigned)st.programmed_blocks,
            (unsigned)st.lowest_addr, (unsigned)st.highest_addr);
        logPhase("flash (erase + write)");

        // Every page was verified against the file as it was written, so a CRC
        // of the written range through XIP is the file's fingerprint -- and is
        // exactly what the next boot compares against.
        uf2_fingerprint_t fp = {};
        fp.image_base = st.lowest_addr;
        fp.image_size = st.highest_addr - st.lowest_addr;
        if (uf2_fingerprint_from_xip(fp.image_base, fp.image_size, &fp.crc)) {
            recordInFlash(FLASH_RECORD_EMU, g_emuDir, emuFile(idx), fp);
        }
    }
    saveFlashRecord();

#if HSTX
    // Force a final 100% paint before we tear down core1.
    progress_bar_draw(100, 100, PB_COL_FILL, PB_COL_EMPTY, PB_COL_BORDER);
#endif
    logAppPartitionState("after flash");
    if (app_launch_present()) {
        handoffToApp(emuProg(idx));
    }
    LOG("ERROR: app_launch_present()=false after flash; rebooting.");

    // The image flashed and verified but has no usable vector table, so we are
    // about to reboot into the menu. Say so first: an unexplained bounce back
    // to the picker right after a full progress bar is exactly the "it silently
    // did nothing" experience this screen work exists to remove.
    //
    // HSTX only -- the picoDVI path reset core1 before flashing, so there is no
    // display left to draw on and the LED heartbeat is all the user gets.
#if HSTX
    showMessage("Flashed, but the app will",
                "not start. Returning to menu.",
                "Rebuild it for the bootloader.");
    DrawScreen(-1);
    idleFor(4000);
#endif

    // Reboot to recover a clean state; the resume check's app_launch_present()
    // guard prevents jumping into a half-written partition.
    LOG("Rebooting bootloader to recover a clean state.");
    stdio_flush();
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    wiipad_end();
#endif
    watchdog_reboot(0, 0, 0);
    for (;;) tight_loop_contents();
}

// /boot.txt, loaded inside Frens::initAll() by the pre-video task below so that
// DISPLAY= can pick the video signal before the display starts. main() reports
// a parse error later, once there is a screen to show it on.
sd_boot_ini_t        g_boot_ini;
sd_boot_ini_status_t g_boot_ini_status = SD_BOOT_INI_ERROR;
char                 g_boot_ini_err[64];
bool                 g_boot_ini_loaded = false;

// Runs once the SD card is mounted and right before initDVandAudio(), which
// hands settings.flags.useDVIModeForHDMI to hstx_init(). Not called at all when
// the card fails to mount; main() then stops at "SD CARD NOT FOUND" and the
// board's default display mode (resetsettings()) applies.
void loadBootIniBeforeVideo()
{
    g_boot_ini_status = sd_boot_ini_load("/boot.txt", &g_boot_ini,
                                         g_boot_ini_err, sizeof(g_boot_ini_err));
    g_boot_ini_loaded = true;
#if FRENS_HDMI
    // On a parse error the parser has stopped at the bad line: a DISPLAY= above
    // it is still honoured, otherwise the board's default applies. Either way
    // the BOOT.TXT INVALID screen appears in the mode the user most likely has.
    settings.flags.useDVIModeForHDMI = displayIsDvi(&g_boot_ini);
#endif
}

} // namespace

int main()
{
    // --- RESUME CHECK -------------------------------------------------------
    // First, ahead of the clock and stdio setup. An emulator that rebooted
    // itself with watchdog_enable (to flash a ROM on a board without PSRAM)
    // goes straight back into its own main(). All this needs is the watchdog
    // scratch registers and the app's vector table, and the app sets up clocks
    // and stdio itself, so this path skips the 160-260 ms of clock settling and
    // the banner. It is silent on the UART for the same reason; the emulator's
    // own output follows at once.
    //
    // If the previously-running emulator asked to return to the picker
    // (Frens::rebootToBootloader() before its watchdog_reboot), honour that
    // request and fall through to the menu even though watchdog_enable
    // would otherwise trigger the resume jump.
    bool returnRequested = Frens::consumeReturnToBootloaderRequest();
    bool resumeWanted    = !returnRequested && watchdog_enable_caused_reboot();
    if (resumeWanted && app_launch_present()) {
        Frens::markLaunchedFromBootloader();
        app_launch_run();          // VTOR jump; no return on success
    }
    // Not resuming: an application that attract mode started handed back with
    // the attract word still in scratch[7]. The picker goes on to the next one.
    g_attract_continue = frens_attract_consume_return();

    Frens::setClocksAndStartStdio(CPUFREQ_KHZ, VREG_VOLTAGE_1_30);
    // stdio stays the SDK's stdio_uart: printf waits for the UART. A buffered
    // driver (an 8 KB ring sent by the UART interrupt) was tried and removed:
    // with it the HSTX picture dropped out -- and the board sometimes locked
    // up -- while an application was being written to flash (Fruit Jam, and a
    // Pico Plus 2 on HW_CONFIG 2), and it saved little start-up time.
    logPhase("clocks and stdio up");

    // --- BANNER -------------------------------------------------------------
    LOG("---- Pico bootLoader booting ----");
    LOG("Build: %s %s   SDK: " PICO_SDK_VERSION_STRING, __DATE__, __TIME__);
    LOG("HW_CONFIG=%d  sys_clk=%lu Hz  vreg=1.30V",
        HW_CONFIG, (unsigned long)clock_get_hz(clk_sys));
    LOG("Flash map: bootloader [0x%08X..0x%08X)  app [0x%08X..0x%08X)",
        (unsigned)XIP_BASE,     (unsigned)APP_BASE_ADDR,
        (unsigned)APP_BASE_ADDR,(unsigned)APP_END_ADDR);
    LOG("App partition size: %u bytes (%u KB)",
        (unsigned)APP_PARTITION_SIZE, (unsigned)(APP_PARTITION_SIZE / 1024));
    logBootCause();
    logAppPartitionState("at boot");
    if (returnRequested) {
        LOG("Return-to-loader requested by app; skipping resume jump.");
    } else if (resumeWanted) {
        LOG("Resume requested but refused (no valid image); falling through to menu.");
    }
    LOG("No resume: showing emulator picker.");

    // --- FULL INIT (display/SD/USB/input via the shared framework) ----------
    LOG("Initializing shared framework (display/SD/USB/audio)...");
    FrensSettings::initSettings(FrensSettings::emulators::MULTI);
    char dummyRom[FF_MAX_LFN];
    dummyRom[0] = '\0';
    // useFrameBuffer=true: HSTX always has its own FB; on RP2350 PicoDVI
    // (FRAMEBUFFERISPOSSIBLE) this picks the framebuffer path instead of
    // line-streaming, which is what the FB-direct overlays (progress bar,
    // error screen decor) need to have something to write to. RP2040 is
    // out of scope -- FRAMEBUFFERISPOSSIBLE is false there and the flag
    // is ignored at the !HSTX && FRAMEBUFFERISPOSSIBLE gate in
    // FrensHelpers.cpp:1639.
    //
    // audiobufferSize=1024 (not 256): in PicoDVI framebuffer mode the
    // emulators all use 1024; pico-infonesPlus main.cpp explicitly notes
    // "When using framebuffer, AUDIOBUFFERSIZE must be increased to 1024".
    // (256 was once blamed for an intermittent startup deadlock here --
    // core1 wedged in the DVI DMA IRQ, core0 in PaceFrames60fps waiting
    // for vsync. Real cause found 2026-07: our global -Os left
    // std::lock_guard & friends out of line in flash, so the DMA IRQ
    // fetched flash code every scanline and, under core0 XIP/SD traffic,
    // could miss its control-block reload deadline, silently killing the
    // DMA chain. Fixed in pico_lib (SpinLockGuard etc.); the buffer size
    // only shifted the timing.)
    //
    // /boot.txt is read inside initAll(), between mounting the card and
    // starting the display, so its DISPLAY= key decides HDMI or DVI from the
    // first frame on.
    Frens::setPreVideoInitTask(loadBootIniBeforeVideo);
    bool sdOk = Frens::initAll(dummyRom, CPUFREQ_KHZ, 0, 0, 1024, false, true);
    LOG("initAll done. SD mounted=%d  PSRAM=%d  framebufferUsed=%d",
        (int)sdOk, (int)Frens::isPsramEnabled(), (int)Frens::isFrameBufferUsed());
    logPhase("shared framework up (display, SD, USB)");

    // Force 1:1 scaling so the full 320x240 framebuffer is shown. The global
    // scaleMode8_7_ defaults to true and is read by the DVI core1 render loop
    // to pick convertScanBuffer12bppScaled16_7 (clips 34 src px off the left)
    // vs convertScanBuffer12bpp (1:1). applyScreenMode returns the new value
    // -- we must assign it to the extern, like pico-infonesPlus does.
    scaleMode8_7_ = Frens::applyScreenMode(ScreenMode::NOSCANLINE_1_1);
    if (sdOk) {
        char fstype[16] = {0};
        Frens::getFsInfo(fstype, sizeof(fstype));
        LOG("Filesystem: %s", fstype);
    }

    // Clamp the loader's app-partition end to the real chip capacity. The
    // build-time APP_END_ADDR assumes a 16 MB chip (Fruit Jam); on a smaller
    // chip we'd otherwise let an over-large image march past real flash.
    {
        uint32_t end = appFlashEnd();
        uf2_loader_set_app_end_addr(end);
        LOG("Flash capacity (JEDEC): %u bytes  app-end clamp: 0x%08X",
            (unsigned)Frens::storage_get_flash_capacity(), (unsigned)end);
    }
    screenBuffer = (charCell *)Frens::f_malloc(screenbufferSize);
    LOG("Allocated %u-byte screenBuffer at %p", (unsigned)screenbufferSize, screenBuffer);

    if (!sdOk) {
        fatalErrorScreen("SD CARD NOT FOUND",
                         "Insert a FAT-formatted card",
                         "and reset.",
                         nullptr);
    }

    // /boot.txt. Missing file -> defaults ("/emu", "emulators.txt",
    // STARFIELD). Present but malformed -> fatal, so the user knows the
    // config didn't take effect instead of silently reverting to defaults.
    // Normally loadBootIniBeforeVideo() has already read it inside initAll();
    // load it here only if that did not happen.
    sd_boot_ini_t &ini = g_boot_ini;
    if (!g_boot_ini_loaded) {
        LOG("Loading /boot.txt (optional)...");
        g_boot_ini_status = sd_boot_ini_load("/boot.txt", &ini, g_boot_ini_err,
                                             sizeof(g_boot_ini_err));
        g_boot_ini_loaded = true;
    }
    if (g_boot_ini_status != SD_BOOT_INI_OK) {
        fatalErrorScreen("BOOT.TXT INVALID",
                         g_boot_ini_err,
                         "Fix /boot.txt and reset.",
                         nullptr);
    }
    LOG("boot_ini: BASEDIR=%s INDEX=%s SCREENSAVER=%s GUI=%d THEME=%u DISPLAY=%s%s",
        ini.base_dir, ini.index_file,
        ini.screensaver == SS_MODE_STARFIELD ? "STARFIELD" : "BLOCKS",
        (int)ini.gui_graphical, (unsigned)ini.theme,
        displayIsDvi(&ini) ? "DVI" : "HDMI", ini.display_set ? "" : " (board default)");

    snprintf(g_emuDir,       sizeof(g_emuDir),       "%s/%d",      ini.base_dir, HW_CONFIG);
    snprintf(g_index_path,   sizeof(g_index_path),   "%s/%s",      ini.base_dir, ini.index_file);
    snprintf(g_guimode_path, sizeof(g_guimode_path), "%s/.guimode", ini.base_dir);
    snprintf(g_base_dir,     sizeof(g_base_dir),     "%s",         ini.base_dir);
    snprintf(g_categories_path, sizeof(g_categories_path), "%s/" CATEGORIES_TXT,
             ini.base_dir);
    gui_set_asset_dir(ini.base_dir);
    screensaver_set_asset_dir(ini.base_dir);
    screensaver_set_mode(ini.screensaver);
    themes_init(ini.base_dir);

    // Legacy .guimode -> /boot.txt GUI=. Only when boot.txt doesn't already
    // carry the key, so an explicit GUI= always wins. Runs once ever: the file
    // is deleted as soon as the value is safely in boot.txt.
    {
        FILINFO gi;
        if (!ini.seen_gui && f_stat(g_guimode_path, &gi) == FR_OK) {
            ini.gui_graphical = gui_load_mode(g_guimode_path);
            LOG("Migrating %s -> /boot.txt GUI=%d", g_guimode_path, (int)ini.gui_graphical);
            if (sd_boot_ini_save("/boot.txt", &ini)) f_unlink(g_guimode_path);
            else LOG("boot.txt write failed; keeping %s for now", g_guimode_path);
        }
    }

    // Cards written before themes existed keep their artwork loose in
    // <BASEDIR>/assets. Move it into themes/0 so there is always a theme 0.
    if (themes_migration_needed()) {
        showMessage("Updating SD card layout...", "assets -> assets/themes/0", nullptr);
        DrawScreen(-1);
        themes_migrate_default();
    }
    themes_scan();
    {
        int theme = ini.theme;
        if (!themes_exists(theme)) {
            // Configured theme was deleted from the card (or never existed).
            int fallback = themes_exists(0) ? 0 : themes_lowest();
            theme = (fallback >= 0) ? fallback : 0;
            LOG("Theme %u not on card; using %d", (unsigned)ini.theme, theme);
            ini.theme = (uint8_t)theme;
        }
        themes_set_active(theme);

        char td[80];
        themes_dir_of(theme, td, sizeof(td));
        gui_set_theme_dir(td);
        if (themes_exists(0)) {
            themes_dir_of(0, td, sizeof(td));
            gui_set_theme_fallback_dir(td);
        } else {
            // No theme 0 to fall back to -- misses go straight to black.
            gui_set_theme_fallback_dir(nullptr);
        }
        LOG("themes: mask=0x%03X count=%d active=%d",
            (unsigned)themes_mask(), themes_count(), theme);
    }

    // Categories are optional. When <BASEDIR>/categories.txt is there the
    // picker gains a level above the application list; when it isn't, the
    // INDEX file drives a single flat list exactly as it always has.
    g_have_categories = categories_load(g_categories_path);

    // Without categories, pre-load the INDEX file. It's the allow-list that
    // buildEmuList() filters the scanned .uf2 files against, so a missing or
    // empty file means we'd hide every emulator and confuse the user with a
    // "no matching emulators" screen. Name the real cause directly instead.
    // With categories, each one names its own config file and INDEX is unused.
    if (!g_have_categories) {
        LOG("Loading %s...", g_index_path);
        if (!emulators_txt_load(g_index_path)) {
            fatalErrorScreen("INDEX FILE MISSING",
                             "Place the index file at",
                             g_index_path,
                             "and reset.");
        }
    }

    logPhase("boot.txt, themes and lists loaded");

    // Parse program_name from every .uf2 on SD and from the in-flash image.
    // Briefly tell the user what's happening (this can take a second or two
    // while we seek through 5+ files on slow SD cards). Done once: entering a
    // category re-filters this table rather than re-reading the card.
    showMessage("Scanning emulators...", g_emuDir, nullptr);
    DrawScreen(-1);
    LOG("Scanning %s for *.uf2 and parsing binary_info...", g_emuDir);
    scanUf2Dir();
    if (!g_have_categories) buildEmuList();

    // An empty config dir is fatal either way -- there is nothing to launch on
    // this card. The "listed nowhere" case can only be diagnosed here in flat
    // mode; with categories it is reported per category, on entry, since each
    // one has its own list and the others may well be fine.
    if (g_emu_seen == 0) {
        char m[48];
        snprintf(m, sizeof(m), "Nothing in %s", g_emuDir);
        fatalErrorScreen("NO EMULATORS FOUND",
                         m,
                         "Copy emulator .uf2 files there",
                         "and reset.");
    }
    if (!g_have_categories && g_emu_count == 0) {
        char m[48];
        snprintf(m, sizeof(m), "%d UF2 file(s) found in %s",
                 g_emu_seen, g_emuDir);
        if (g_list_need_psram > 0) {
            fatalErrorScreen("NO MATCHING EMULATORS",
                             m,
                             "but those listed need PSRAM,",
                             "which this board lacks");
        }
        fatalErrorScreen("NO MATCHING EMULATORS",
                         m,
                         "but none listed in",
                         g_index_path);
    }

    // Materialise .444/.555 caches for any PNG/JPG images on the card. On
    // boards without PSRAM this must happen NOW: the converter needs ~60 KB
    // of contiguous SRAM heap (dominated by the PNG decoder state) and that
    // stops being available once the GUI slide buffers (~190 KB) are
    // allocated below. PSRAM boards keep the existing behaviour -- picker
    // tiles convert lazily on first view and the screensaver batches at
    // first activation -- since their scratch lives in lwmem, not here.
    //
    // Every present theme is converted, not just the active one: switching
    // theme at runtime must not need the converter, which by then has no heap
    // left to run in.
    if (!Frens::isPsramEnabled()) {
        themes_convert_all();
        screensaver_convert_batch();
        logPhase("artwork caches checked");
    }

    // --- PICKER LOOP --------------------------------------------------------
    LOG("Entering picker loop. D-pad: navigate, A: start, SELECT: options, START: help.");
    const int visible = ENDROW - STARTROW + 1;
    int sel = (g_flash_idx >= 0) ? g_flash_idx : 0;
    int top = 0;
    if (sel >= visible) top = sel - visible + 1;
    uint32_t prevButtons = 0;
    using Btn = io::GamePadState::Button;

    // Which of the two levels is on screen. Pinned to LVL_APPS -- and B left
    // inert -- on a card with no categories.txt.
    enum Level { LVL_CATEGORIES, LVL_APPS };
    Level level   = g_have_categories ? LVL_CATEGORIES : LVL_APPS;
    int   cat_sel = 0;
    int   cat_top = 0;

    // Graphical-mode state. Buffers are allocated lazily on first entry so
    // text-only sessions don't pay for them.
    bool graphical_mode = false;
    bool buffers_ready  = false;
    // Without PSRAM the artwork lives only in the framebuffer (gui.h,
    // gui_draws_in_place()), so a screen drawn over it -- help, options, a
    // notice, the screensaver, a refused launch -- leaves nothing to repaint
    // from. Those set this, and the next graphical frame reloads the picture.
    bool art_stale      = false;
    int  slide_p        = 0;        // 0..SCREENWIDTH, pixels of the new image visible
    int  slide_dir      = 0;        // +1 = new enters from right, -1 = from left, 0 = idle
    int  slide_px       = GUI_SLIDE_PX_PER_FRAME;   // horizontal slide speed; attract mode varies it

    // Screensaver state. Activates after 30 s of no input; loads up to 5
    // small bouncing images from /emu/assets/screensaver/ and exits on any
    // button press. `ss_unavailable` latches when the first init attempt
    // finds nothing usable so we don't keep retrying every frame.
    constexpr uint32_t SS_IDLE_THRESHOLD = 30 * 60;   // 30 s @ 60 fps
    uint32_t idle_frames    = 0;
    bool     ss_active      = false;
    bool     ss_unavailable = false;

    bool cfg_save_failed = false;
    bool pos_dirty       = false;

    // Copy the on-screen position into `ini`. Names, not indices: a config file
    // the user has since edited then degrades to "first entry" instead of
    // selecting something else entirely.
    //
    // Called before EVERY write, including the ones the options screen makes on
    // its own -- otherwise a theme change or a mode toggle made while a
    // selection change was still waiting on its debounce would commit the
    // previous position.
    auto capture_position = [&]() {
        ini.view_categories = (level == LVL_CATEGORIES);
        if (g_have_categories) {
            snprintf(ini.category, sizeof(ini.category), "%s", categories_name(cat_sel));
        }
        if (level == LVL_APPS && sel >= 0 && sel < g_emu_count) {
            snprintf(ini.app, sizeof(ini.app), "%s", emuProg(sel));
        }
        pos_dirty = false;
    };

    // Persist GUI= / THEME= / VIEW= / CATEGORY= / APP= to /boot.txt. Failure is
    // deliberately non-fatal: a write-protected or full card must not stop the
    // picker from working, so the change still takes effect for this session
    // and the help screen reports that it wasn't saved.
    //
    // Writes are driven by transitions plus a short idle debounce (below), not
    // by every LEFT/RIGHT: a rewrite is a full read-modify-write of /boot.txt
    // through a .tmp and a rename, which has no business running once per
    // carousel step.
    auto persist_cfg = [&]() {
        capture_position();
        if (sd_boot_ini_save("/boot.txt", &ini)) {
            cfg_save_failed = false;
        } else {
            LOG("boot.txt write FAILED; setting kept in RAM only");
            cfg_save_failed = true;
        }
    };

    // Land on the remembered application (ini.app), else on the one already in
    // flash, else on the first entry. Used for the boot-time restore and again
    // every time a category is entered -- which is what makes walking out of a
    // category and back in return to the same tile.
    auto select_initial_app = [&]() {
        sel = -1;
        if (ini.app[0]) {
            for (int i = 0; i < g_emu_count; i++) {
                if (strcasecmp(emuProg(i), ini.app) == 0) { sel = i; break; }
            }
        }
        if (sel < 0) sel = (g_flash_idx >= 0) ? g_flash_idx : 0;
        top = (sel >= visible) ? sel - visible + 1 : 0;
    };

    // Single loader that picks the full-res or half-res variant based on the
    // target buffer's size. Used for both cur (always full) and next (half
    // when no PSRAM, full otherwise). The level decides which table the key
    // comes from and which directory gui.cpp resolves it in.
    auto load_image_into = [&](int idx, uint16_t *dest, bool half_res) {
        const char *key = nullptr;
        if (level == LVL_CATEGORIES) {
            gui_set_image_subdir(THEMES_CATEGORY_SUBDIR);
            if (idx >= 0 && idx < categories_count()) key = categories_image_key(idx);
        } else {
            gui_set_image_subdir(nullptr);
            if (idx >= 0 && idx < g_emu_count) key = emuRow(idx).image_key;
        }
        if (key && key[0]) {
            bool ok = half_res ? gui_load_image_half_res(key, dest)
                               : gui_load_image(key, dest);
            if (ok) return;
        }
        if (half_res) gui_fill_solid_half_res(dest, 0);
        else          gui_fill_solid(dest, 0);
    };

    // Repaint the current level from scratch: reload cur at full res and drop
    // any slide in progress. Used on entering graphical mode, on a theme
    // change, and on every level transition.
    auto reload_current = [&]() {
        if (!buffers_ready) return;
        art_stale = false;
        load_image_into(level == LVL_CATEGORIES ? cat_sel : sel, gui_buf_cur(), false);
        slide_p   = 0;
        slide_dir = 0;
    };

    // Stage the incoming level's artwork in the slide buffer and start a
    // vertical transition: the two levels sit above one another, so opening a
    // category travels UP into it and backing out travels DOWN. `cur` keeps the
    // outgoing image, exactly as it does for a LEFT/RIGHT slide, so this costs
    // no memory beyond the two buffers that already exist -- and on a board
    // without PSRAM the incoming image lands in the same half-res buffer the
    // horizontal slide uses.
    //
    // Falls back to a straight reload when there is no slide buffer at all, and
    // is a no-op in text mode, where reload_current() is one too.
    auto start_level_slide = [&](int dir) {
        if (!buffers_ready) return;
        uint16_t *next_buf = gui_buf_next();
        if (!next_buf) { reload_current(); return; }
        load_image_into(level == LVL_CATEGORIES ? cat_sel : sel,
                        next_buf, gui_next_is_half_res());
        slide_dir = dir;
        slide_p   = 0;
    };

    auto enter_graphical = [&]() {
        if (!buffers_ready) buffers_ready = gui_buffers_alloc();
        if (!buffers_ready) {
            LOG("GUI buffer allocation failed; staying in text mode.");
            graphical_mode = false;
            return;
        }
        reload_current();
    };

    // A dismissible notice, in the charcell layer so it works in both menu
    // modes. Any button, or the timeout, returns to the caller.
    auto showNotice = [&](const char *l1, const char *l2, const char *l3) {
        showMessage(l1, l2, l3);
        DrawScreen(-1);
        art_stale = true;
        const int MAX_FRAMES = 4 * 60;              // ~4 s @ 60 fps
        uint32_t prev = ~0u;                        // swallow the press that got here
        for (int f = 0; f < MAX_FRAMES; f++) {
            uint32_t b = readPads();
            if (b & ~prev) break;
            prev = b;
            DrawScreen(-1);
        }
    };

    // Load a category's config file and build its list. Returns false -- with
    // the reason already on screen -- when the category has nothing to show,
    // leaving the caller at the category level. `quiet` suppresses the notice
    // for the boot-time restore, where there is no press to answer.
    auto open_category = [&](int idx, bool quiet) -> bool {
        const char *cfg = categories_config(idx);
        if (!cfg[0]) return false;                  // options row; not a list

        char path[FF_MAX_LFN];
        snprintf(path, sizeof(path), "%s/%s", g_base_dir, cfg);
        LOG("Opening category \"%s\" -> %s", categories_name(idx), path);

        if (!emulators_txt_load(path)) {
            // emulators_txt_load() reports false for a missing file and for one
            // that parsed to no rows alike, so f_stat to tell the user which it
            // is -- "not found" sent someone looking for a file that is sitting
            // right there with nothing but comments in it.
            g_emu_count = 0;   // its rows were those of the file before
            FILINFO fi;
            bool present = (f_stat(path, &fi) == FR_OK) && !(fi.fattrib & AM_DIR);
            LOG("  config file %s", present ? "lists nothing" : "missing");
            if (!quiet) {
                char l3[SCREEN_COLS + 1];
                if (present) snprintf(l3, sizeof(l3), "%s lists no applications", cfg);
                else         snprintf(l3, sizeof(l3), "%s not found in %s", cfg, g_base_dir);
                showNotice("NOTHING IN THIS CATEGORY", categories_name(idx), l3);
            }
            return false;
        }
        if (buildEmuList() == 0) {
            if (!quiet) {
                char l3[SCREEN_COLS + 1];
                if (g_list_need_psram > 0)
                    snprintf(l3, sizeof(l3), "Needs PSRAM, which this board lacks");
                else
                    snprintf(l3, sizeof(l3), "No matching .uf2 files in %s", g_emuDir);
                showNotice("NOTHING IN THIS CATEGORY", categories_name(idx), l3);
            }
            return false;
        }
        return true;
    };

    // After a hand-back attract mode needs its table at once (below). Built
    // before the restore, as it walks every category's list.
    if (g_attract_continue && ini.attract) attractBuildCandidates();

    // Restore the position /boot.txt remembers. An unknown name, or a category
    // that has since gone empty, lands on the categories carousel rather than
    // on an empty list.
    if (g_have_categories) {
        int c = categories_find(ini.category);
        if (c >= 0) cat_sel = c;
        if (cat_sel >= visible) cat_top = cat_sel - visible + 1;
        LOG("Restoring VIEW=%s CATEGORY=%s APP=%s",
            ini.view_categories ? "CATEGORIES" : "APPS",
            ini.category[0] ? ini.category : "(none)",
            ini.app[0] ? ini.app : "(none)");
        if (!ini.view_categories && open_category(cat_sel, /*quiet=*/true)) {
            level = LVL_APPS;
        }
    }

    select_initial_app();

    // After a hand-back the menu opens on the application that just ran -- the
    // one in flash -- in the category attract mode took it from, and the reel
    // runs on from there to the next one (attract_start). Nothing is written:
    // /boot.txt keeps the user's place.
    if (g_attract_continue && ini.attract) {
        const int c = attractFindCand(g_flash_prog_name);
        bool shown = c >= 0;
        if (shown && g_have_categories) {
            const int cat = attractCategoryOf(c, ini.category);
            shown = cat >= 0 && open_category(cat, /*quiet=*/true);
            if (shown) {
                level   = LVL_APPS;
                cat_sel = cat;
                cat_top = (cat_sel >= visible) ? cat_sel - visible + 1 : 0;
            } else if (level == LVL_APPS) {
                open_category(cat_sel, /*quiet=*/true);   // the user's again
            }
        }
        if (shown) {
            for (int i = 0; i < g_emu_count; i++) {
                if (strcmp(emuProg(i), g_flash_prog_name) == 0) { sel = i; break; }
            }
            top = (sel >= visible) ? sel - visible + 1 : 0;
            LOG("Attract mode: back from %s%s%s", g_flash_prog_name,
                g_have_categories ? " in " : "", g_have_categories ? categories_name(cat_sel) : "");
        }
    }

    // Restore the last mode the user left us in (/boot.txt GUI= key).
    graphical_mode = ini.gui_graphical;
    LOG("Initial menu mode: %s, level: %s", graphical_mode ? "graphical" : "text",
        level == LVL_CATEGORIES ? "categories" : "apps");
    if (graphical_mode) enter_graphical();
    bool firstFrame = true;     // for the last boot-time checkpoint

    // Selection-change debounce: a change is written back once the user has
    // stopped moving for ~2 s, so a power-off while browsing still comes back
    // where they left off without a write per button press.
    constexpr uint32_t POS_SETTLE_FRAMES = 2 * 60;
    int pos_settle = -1;                // frames left, or -1 when nothing pending

    // --- Attract mode (pico_shared/attract.h) ----------------------------------
    // After SS_IDLE_THRESHOLD without input (in place of the screensaver), or
    // ATTRACT_CONTINUE_FRAMES after an application attract mode started handed
    // back, the menu runs to a random application and starts it, the way
    // Galagino's menu runs to a game: the carousel spins, slows down, stops on
    // it, the artwork blinks, and it starts. The steps are the presses a user
    // would make -- B out of a category, RIGHT, A into one, RIGHT, A -- fed to
    // the code below, so the slides, the level changes and the launch are the
    // ordinary ones. Any button stops it where it is. Attract mode never writes
    // /boot.txt: the menu keeps the place the user left it at.
    enum AttractPhase { ATT_OFF, ATT_CATS, ATT_APPS, ATT_BLINK };
    AttractPhase att = ATT_OFF;
    int  att_cand    = -1;      // g_att_cand index the reel runs to
    int  att_cat     = -1;      // the category it is reached through; -1 without categories
    int  att_steps   = -1;      // steps left in this phase; -1 = not worked out yet
    int  att_wait    = 0;       // frames until the next step
    int  att_blink   = 0;       // frames of blinking left before the start
    bool att_unavailable = false;   // nothing to start this boot: the screensaver runs instead
    // After a hand-back: the display takes up to ~3 s to lock on to the signal
    // again; the reel starts as it comes back, from the application that just ran.
    constexpr uint32_t ATTRACT_CONTINUE_FRAMES = 3 * 60;
    constexpr int ATTRACT_MIN_STEPS    = 8;                 // the reel runs at least this far
    constexpr int ATTRACT_BLINK_PERIOD = 9;                 // frames off, then as many on
    constexpr int ATTRACT_BLINK_FRAMES = 4 * 2 * ATTRACT_BLINK_PERIOD;   // four blinks
    static const char ATTRACT_FOOTER[] = "ATTRACT MODE - any button stops it";
    g_attract_on = ini.attract;
    LOG("Attract mode: %s%s", ini.attract ? "on" : "off",
        g_attract_continue ? ", an application handed back: next one soon" : "");

    auto attract_stop = [&](const char *why) {
        LOG("Attract mode: stopped (%s)", why);
        att       = ATT_OFF;
        att_steps = -1;
        g_attract_footer         = nullptr;
        g_launch_attract_minutes = 0;
        slide_px  = GUI_SLIDE_PX_PER_FRAME;
        // Where the reel stopped is not the user's place: nothing to write back.
        pos_dirty  = false;
        pos_settle = -1;
    };

    // Pick the next application and set the reel going. False when there is
    // nothing to start; the screensaver then takes over for this boot.
    auto attract_start = [&]() -> bool {
        if (g_att_cand_count < 0) {
            attractBuildCandidates();
            // That walked every category: put the one on screen back.
            if (g_have_categories && level == LVL_APPS) open_category(cat_sel, /*quiet=*/true);
        }
        int cat = -1;
        const int c = attractPick(&cat);
        if (c < 0) {
            LOG("Attract mode: no application to start; screensaver instead");
            return false;
        }
        att_cand = c;
        // The category the round picked; the hand-back shows the application
        // there again (attractCategoryOf).
        att_cat  = cat;
        att       = g_have_categories ? ATT_CATS : ATT_APPS;
        att_steps = -1;
        att_wait  = 0;
        g_attract_footer = ATTRACT_FOOTER;
        LOG("Attract mode: on to %s%s%s", g_uf2[g_att_cand[c].uf2].prog_name,
            att_cat >= 0 ? " in " : "", att_cat >= 0 ? categories_name(att_cat) : "");
        return true;
    };

    // One step of the reel, `left` steps (this one included) before it stops:
    // fast at first, slowing down over the last four. Graphical: a RIGHT press
    // with the slide running at the speed of this step. Text mode: the cursor
    // moves down, wrapping at the end, as UP/DOWN never do for the user.
    // Returns the press to feed the picker (0 in text mode).
    auto attract_step = [&](int left) -> uint32_t {
        if (graphical_mode && buffers_ready) {
            static const int slow_px[5] = { 0, 12, 18, 28, 40 };
            slide_px = left > 4 ? 64 : slow_px[left];
            att_wait = left > 4 ? 0 : (5 - left) * 3;
            return Btn::RIGHT;
        }
        att_wait = left > 4 ? 4 : 4 + (5 - left) * 6;
        int &cur = (level == LVL_CATEGORIES) ? cat_sel : sel;
        int &scr = (level == LVL_CATEGORIES) ? cat_top : top;
        const int n = (level == LVL_CATEGORIES) ? categories_count() : g_emu_count;
        if (n > 0) cur = (cur + 1) % n;
        if (scr > cur) scr = cur;
        if (cur >= scr + visible) scr = cur - visible + 1;
        return 0;
    };

    for (;;) {
        uint32_t btns   = readPads();
        uint32_t pushed = btns & ~prevButtons;
        prevButtons = btns;

        // A button stops attract mode where it is. Like waking the screensaver,
        // the press does nothing else; a slide under way finishes by itself.
        if (att != ATT_OFF && btns) {
            attract_stop("button pressed");
            idle_frames = 0;
            prevButtons = ~0u;
            continue;
        }
        // Someone is there: attract mode waits the full idle time again.
        if (btns) g_attract_continue = false;

        // Idle counter feeds the screensaver. Tick only while no button is
        // pressed -- a held button is not "idle".
        if (btns) idle_frames = 0;
        else      idle_frames++;

        if (ss_active) {
            if (btns) {
                // Any press exits. The press itself must NOT also drive
                // navigation, A-launch, or the SELECT options menu this frame --
                // the user just meant "wake up". Setting prevButtons = ~0u
                // prevents *future* frames from seeing this press as a fresh
                // edge, and the `continue` below stops this frame's already-
                // computed `pushed` (which still contains the wake button)
                // from reaching the rest of the loop.
                screensaver_free();
                ss_active   = false;
                art_stale   = true;
                idle_frames = 0;
                prevButtons = ~0u;
                continue;
            } else {
                screensaver_run_one_frame();
                continue;   // skip nav + normal render while running
            }
        } else if (att == ATT_OFF && ini.attract && !att_unavailable &&
                   (idle_frames >= SS_IDLE_THRESHOLD ||
                    (g_attract_continue && idle_frames >= ATTRACT_CONTINUE_FRAMES))) {
            // Attract mode takes the screensaver's place.
            g_attract_continue = false;
            if (!attract_start()) att_unavailable = true;
        } else if (att == ATT_OFF && !ss_unavailable && idle_frames >= SS_IDLE_THRESHOLD) {
            if (screensaver_init()) ss_active = true;
            else                    ss_unavailable = true;
        }

        // START: help screen, kept as a direct shortcut alongside the options
        // menu's Help entry. Checked before SELECT so a press of both on the
        // same frame lands on one screen only.
        if (pushed & Btn::START) {
            showHelpScreen(graphical_mode, ini.index_file, cfg_save_failed);
            art_stale   = true;
            prevButtons = ~0u;   // swallow the press that dismissed it
            idle_frames = 0;
            continue;            // repaint from scratch next frame
        }

        // SELECT: the options menu (help, menu mode, BOOTSEL, USB drive mode).
        // It owns /boot.txt while it is open -- it writes GUI= itself -- so the
        // only thing left to do here is act on a mode change.
        if (pushed & Btn::SELECT) {
            // The options screen writes /boot.txt itself when the mode is
            // toggled, so hand it an `ini` that already reflects where we are.
            capture_position();
            OptionsResult r = showOptionsScreen(&ini, &cfg_save_failed, graphical_mode);
            art_stale = true;
            if (r == OPT_MODE_CHANGED) {
                graphical_mode = ini.gui_graphical;
                LOG("Options -> mode=%s", graphical_mode ? "graphical" : "text");
                if (graphical_mode) enter_graphical();
            }
            prevButtons = ~0u;   // swallow the press that dismissed it
            idle_frames = 0;
            continue;            // repaint from scratch next frame
        }

        // Attract mode's next press, once the slide under way has finished and
        // the pause after it is over.
        bool att_launch = false;    // this frame's A is attract mode's start
        if (att != ATT_OFF) {
            const bool sliding = graphical_mode && buffers_ready && slide_dir != 0;
            const char *target = g_uf2[g_att_cand[att_cand].uf2].prog_name;
            if (sliding) {
                // the slide first
            } else if (att_wait > 0) {
                att_wait--;
            } else if (att == ATT_CATS) {
                if (level == LVL_APPS) {
                    if (cat_sel == att_cat) { att = ATT_APPS; att_steps = -1; }
                    else                    pushed |= Btn::B;   // out of this category
                } else {
                    const int n = categories_count();
                    if (att_steps < 0) att_steps = n > 0 ? (att_cat - cat_sel + n) % n : 0;
                    if (att_steps > 0) {
                        pushed |= attract_step(att_steps);
                        att_steps--;
                    } else {
                        pushed |= Btn::A;                       // into the category
                        att = ATT_APPS;
                        att_steps = -1;
                    }
                }
            } else if (att == ATT_APPS) {
                if (level != LVL_APPS) {
                    g_att_dead |= 1ull << att_cand;
                    attract_stop("the category did not open");
                } else {
                    if (att_steps < 0) {
                        int t = -1;
                        for (int i = 0; i < g_emu_count; i++) {
                            if (strcmp(emuProg(i), target) == 0) { t = i; break; }
                        }
                        if (t < 0) {
                            g_att_dead |= 1ull << att_cand;
                            attract_stop("not in this list");
                        } else {
                            const int n = g_emu_count;
                            int d = (t - sel + n) % n;
                            if (n > 1) while (d < ATTRACT_MIN_STEPS) d += n;
                            att_steps = d;
                        }
                    }
                    if (att == ATT_APPS) {
                        if (att_steps > 0) {
                            pushed |= attract_step(att_steps);
                            att_steps--;
                        } else {
                            att       = ATT_BLINK;
                            att_blink = ATTRACT_BLINK_FRAMES;
                        }
                    }
                }
            } else if (att == ATT_BLINK) {
                if (att_blink > 0) {
                    att_blink--;
                } else {
                    LOG("Attract mode: starting %s", target);
                    attractRoundStarted(att_cand, att_cat);
                    g_launch_attract_minutes = ATTRACT_GAME_MINUTES;
                    pushed |= Btn::A;
                    att_launch = true;
                }
            }
        }

        // Mode-specific navigation. `count` and `cursor` alias whichever level
        // is on screen, so the movement code below is written once.
        const int count   = (level == LVL_CATEGORIES) ? categories_count() : g_emu_count;
        int      &cursor  = (level == LVL_CATEGORIES) ? cat_sel : sel;
        int      &scroll  = (level == LVL_CATEGORIES) ? cat_top : top;

        if (graphical_mode && buffers_ready) {
            if (slide_dir == 0) {
                // Idle: a fresh LEFT/RIGHT picks the neighbour.
                // Wraps around at the ends so the user can keep cycling.
                // gui_buf_next() is NULL on SRAM-only builds (no PSRAM) --
                // in that case we snap-load the new image instead of sliding.
                //
                // A lone entry wraps onto itself: its own image slides out and
                // back in, so the press visibly registers instead of looking
                // ignored. Nothing changes, so there is nothing to persist.
                bool right = (pushed & Btn::RIGHT) != 0;
                bool left  = (pushed & Btn::LEFT)  != 0;
                if ((right || left) && count > 0) {
                    const bool moved = count > 1;
                    cursor = right ? (cursor + 1) % count
                                   : (cursor + count - 1) % count;
                    LOG("%s -> %s=%d (%s)", right ? "RIGHT" : "LEFT",
                        level == LVL_CATEGORIES ? "cat" : "sel", cursor,
                        level == LVL_CATEGORIES ? categories_name(cursor)
                                                : emuProg(cursor));
                    if (moved) {
                        pos_dirty  = true;
                        pos_settle = POS_SETTLE_FRAMES;
                    }
                    uint16_t *next_buf = gui_buf_next();
                    if (next_buf) {
                        load_image_into(cursor, next_buf, gui_next_is_half_res());
                        slide_dir = right ? GUI_SLIDE_RIGHT : GUI_SLIDE_LEFT;
                        slide_p   = 0;
                    } else if (moved) {
                        // No slide buffer at all: just reload cur with the new image.
                        load_image_into(cursor, gui_buf_cur(), false);
                    }
                }

                // UP/DOWN cycles the artwork theme (they do nothing else in
                // graphical mode). Only themes actually present on the card
                // are reachable. No slide: this repaints the SAME entry, so a
                // transition would be staging the neighbour buffer for nothing.
                bool tdn = (pushed & Btn::DOWN) != 0;
                bool tup = (pushed & Btn::UP)   != 0;
                if ((tdn || tup) && themes_count() > 1) {
                    int t = themes_next(themes_active(), tdn ? +1 : -1);
                    if (t != themes_active()) {
                        themes_set_active(t);
                        char td[80];
                        themes_dir_of(t, td, sizeof(td));
                        gui_set_theme_dir(td);
                        LOG("%s -> theme=%d", tdn ? "DOWN" : "UP", t);
                        ini.theme = (uint8_t)t;
                        persist_cfg();
                        load_image_into(cursor, gui_buf_cur(), false);
                        slide_p   = 0;
                        slide_dir = 0;
                    }
                }
            } else {
                // Mid-slide: advance progress. Ignore further input until done.
                const bool vertical = (slide_dir == GUI_SLIDE_UP ||
                                       slide_dir == GUI_SLIDE_DOWN);
                const int  extent   = gui_slide_extent(slide_dir);
                slide_p += vertical ? GUI_SLIDE_PY_PER_FRAME : slide_px;
                if (slide_p > extent) slide_p = extent;
            }
        } else {
            // Text mode (also the fallback when GUI buffers can't be allocated).
            if (pushed & Btn::UP) {
                if (cursor > 0) {
                    cursor--;
                    pos_dirty = true; pos_settle = POS_SETTLE_FRAMES;
                }
            }
            if (pushed & Btn::DOWN) {
                if (cursor < count - 1) {
                    cursor++;
                    pos_dirty = true; pos_settle = POS_SETTLE_FRAMES;
                }
            }
            if (scroll > cursor)             scroll = cursor;
            if (cursor >= scroll + visible)  scroll = cursor - visible + 1;
        }

        // B backs out of a category. Nothing to back out of at the category
        // level, or on a card without categories, so it stays inert there.
        if ((pushed & Btn::B) && g_have_categories && level == LVL_APPS) {
            LOG("B -> back to categories");
            level = LVL_CATEGORIES;
            start_level_slide(GUI_SLIDE_DOWN);
            if (att == ATT_OFF) persist_cfg();      // attract mode leaves boot.txt alone
            idle_frames = 0;
            continue;                       // repaint at the new level
        }

        // A enters a category, or launches the selected application.
        if ((pushed & Btn::A) && level == LVL_CATEGORIES) {
            const char *cfg = categories_config(cat_sel);
            if (!cfg[0]) {
                // The options row: no application list behind it, just the
                // screen SELECT opens.
                LOG("A on \"%s\" (no config file) -> options", categories_name(cat_sel));
                capture_position();     // it may write /boot.txt itself
                OptionsResult r = showOptionsScreen(&ini, &cfg_save_failed, graphical_mode);
                art_stale = true;
                if (r == OPT_MODE_CHANGED) {
                    graphical_mode = ini.gui_graphical;
                    LOG("Options -> mode=%s", graphical_mode ? "graphical" : "text");
                    if (graphical_mode) enter_graphical();
                }
            } else if (open_category(cat_sel, /*quiet=*/false)) {
                level = LVL_APPS;
                select_initial_app();
                start_level_slide(GUI_SLIDE_UP);
                if (att == ATT_OFF) persist_cfg();  // attract mode leaves boot.txt alone
            }
            prevButtons = ~0u;   // swallow the press
            idle_frames = 0;
            continue;            // repaint at the new level
        }

        // A launches the selected entry.
        if ((pushed & Btn::A) && level == LVL_APPS) {
            LOG("A pressed. sel=%d (%s) flashed_idx=%d emu_drift=%d aux=\"%s\"",
                sel, emuProg(sel), g_flash_idx, (int)g_flash_drift,
                emuRow(sel).aux_uf2);
            bool emuDrift = (sel != g_flash_idx) || g_flash_drift;

            // Remember where we are before the launch takes the board away:
            // returning from the application has to land back on this entry.
            // Not for attract mode: the menu comes back at the user's place.
            if (!att_launch) persist_cfg();

            // Acknowledge the press on screen BEFORE any SD I/O.
            // computeAuxDrift() CRC-walks a possibly multi-MB aux .uf2 and
            // flashAndLaunch() pre-flight-validates the whole emulator .uf2;
            // on a slow card that is several seconds during which a frozen
            // menu reads as a hang. emuDrift comes from state cached at scan
            // time, so we already know whether this press flashes or just
            // launches and can show the right message immediately.
            const char *dispName = emuName(sel);
            if (emuDrift) showMessage("Flashing", dispName, "Do not power off.");
            else          showMessage("Starting", dispName, nullptr);
            DrawScreen(-1);
            art_stale = true;           // only matters if the launch is refused

            uf2_fingerprint_t auxFp;
            AuxState auxState = computeAuxDrift(sel, &auxFp);
            bool flashAux = (auxState == AUX_DRIFT);

            if (auxState == AUX_MISSING) {
                // Nothing flashed yet: say where the file belongs and go
                // back to the picker.
                char auxFull[AUX_PATH_MAX];
                resolveAuxPath(emuRow(sel).aux_uf2, auxFull, nullptr);
                uf2_diag_t d = {};
                d.reason = UF2_DIAG_NOT_FOUND;
                showUf2ErrorScreen(auxFull, &d, true);
            } else {
#if FRENS_HDMI
                // An emulator starts in its own display mode: set it to ours
                // first (app_display_sync.cpp). Here, after the aux check, so
                // a refused launch changes nothing. The native ports read
                // DISPLAY= from /boot.txt, which persist_cfg() just wrote.
                appDisplaySync(emuProg(sel), displayIsDvi(&ini));
#endif
                if (emuDrift || flashAux) {
                    flashAndLaunch(sel, emuDrift, flashAux, flashAux ? &auxFp : nullptr);
                } else {
                    launchInFlash();
                }
            }
            // If we get here, the launch was refused (a rejected file, or
            // missing data) and the user dismissed the page saying so; a
            // failed flash reboots instead. Force a fresh button read.
            prevButtons = ~0u;
        }

        // Attract mode's start was refused (the page saying why closed by
        // itself): leave that application out for this boot and go on.
        if (att_launch) {
            LOG("Attract mode: %s could not be started",
                g_uf2[g_att_cand[att_cand].uf2].prog_name);
            g_att_dead |= 1ull << att_cand;
            attract_stop("start refused");
            if (!attract_start()) att_unavailable = true;
        }

        // Write the position back once the user has settled. Deliberately not
        // per keypress: sd_boot_ini_save() rewrites the whole file through a
        // .tmp and a rename.
        if (pos_settle > 0 && --pos_settle == 0 && pos_dirty && att == ATT_OFF) {
            persist_cfg();
        }

        // Render.
        if (graphical_mode && buffers_ready) {
            // Rebuilt every frame so the A-button label tracks pad hot-plug
            // (NES "A", XInput "B", DualShock "O", ...). gui only caches
            // the pointer so the stack buffer must live across the call,
            // which it does -- we set it immediately before gui_draw_frame.
            char bl1[2], bl2[2];
            getButtonLabels(bl1, bl2);
            char footer[SCREEN_COLS + 1];
            if (att != ATT_OFF) {
                snprintf(footer, sizeof(footer), "%s", ATTRACT_FOOTER);
            } else if (level == LVL_CATEGORIES) {
                snprintf(footer, sizeof(footer),
                         "L/R:category U/D:theme %s:open SEL:opt", bl1);
            } else if (g_have_categories) {
                snprintf(footer, sizeof(footer),
                         "L/R:app %s:go %s:back SEL:opt ST:help", bl1, bl2);
            } else {
                snprintf(footer, sizeof(footer),
                         "L/R:app U/D:theme %s:go SEL:opt ST:help", bl1);
            }
            gui_set_footer(footer);
            const bool blink_off = att == ATT_BLINK &&
                                   ((att_blink / ATTRACT_BLINK_PERIOD) & 1) && slide_dir == 0;
            uint16_t *blank = nullptr;
            if (gui_draws_in_place()) {
                // The picture is only in the framebuffer: bring it back after
                // another screen, and blink it by inverting it -- once
                // blacked out there would be nothing to restore it from.
                if (art_stale) reload_current();
                gui_set_inverted(blink_off);
            } else if (blink_off) {
                // Attract mode's blink: the artwork off. The slide buffer is
                // free between slides; painted black, it covers the screen.
                blank = gui_buf_next();
                if (blank) {
                    if (gui_next_is_half_res()) gui_fill_solid_half_res(blank, 0);
                    else                        gui_fill_solid(blank, 0);
                }
            }
            art_stale = false;
            if (blank) {
                gui_draw_frame(gui_buf_cur(), blank, gui_slide_extent(GUI_SLIDE_RIGHT),
                               GUI_SLIDE_RIGHT, gui_next_is_half_res());
            } else {
                gui_draw_frame(gui_buf_cur(),
                               slide_dir != 0 ? gui_buf_next() : nullptr,
                               slide_p, slide_dir,
                               gui_next_is_half_res());
            }
            if (slide_dir != 0 && slide_p >= gui_slide_extent(slide_dir)) {
                if (gui_next_is_half_res()) {
                    // Half-res slide: don't swap (next is a 160x120 scratch).
                    // Reload cur at full res so the static display sharpens
                    // back up. Brief snap from blocky to full-res is the
                    // tradeoff for keeping the animation on no-PSRAM configs.
                    load_image_into(cursor, gui_buf_cur(), false);
                } else {
                    // Both buffers full-res: just swap pointers.
                    gui_swap_buffers();
                }
                slide_dir = 0;
                slide_p   = 0;
            }
        } else {
            // Attract mode's blink: the selection bar off.
            const bool blink_off = att == ATT_BLINK && ((att_blink / ATTRACT_BLINK_PERIOD) & 1);
            if (level == LVL_CATEGORIES) drawCategoryMenu(cat_sel, cat_top, visible);
            else                         drawMenu(blink_off ? -1 : sel, top, visible);
            DrawScreen(-1);
        }
        if (firstFrame) {
            logPhase("first menu frame");
            firstFrame = false;
        }
    }
}

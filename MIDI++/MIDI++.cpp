#include "Player.hpp"
#include "LiveMidi.hpp"
#include "LegitWindow.hpp"
#include "SplashScreen.h"
#include "TrackControl.hpp"
#include "Transpose.h"
#include "VelocityCurveEditor.hpp"
#include "Widgets.hpp"
#include "resource.h"

#include <CommCtrl.h>
#include <GdiPlus.h>
#include <dbt.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <windowsx.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <memory>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#pragma comment(lib, "Comctl32.lib")
#pragma comment(lib, "Gdiplus.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace fs = std::filesystem;

namespace {

    constexpr wchar_t kClass[] = L"MIDI++";
    constexpr wchar_t kTitle[] = L"MIDI++ v1.0.6";
    constexpr UINT WM_APP_LOG = WM_APP + 101;
    constexpr UINT WM_APP_PLAYER = WM_APP + 102;
    constexpr UINT WM_APP_HOTKEY = WM_APP + 103;
    constexpr UINT WM_APP_LOADED = WM_APP + 104;
    constexpr UINT WM_APP_IMPORTED = WM_APP + 105;
    constexpr UINT_PTR IDT_FRAME = 1;
    constexpr UINT_PTR IDT_STATS = 2;
    constexpr UINT_PTR IDT_DEVICES = 3;
    constexpr UINT_PTR IDT_LIBRARY = 4;
    constexpr int kCompactHeight = 202;
    constexpr int kPianoTop = 500;
    constexpr int kPianoHeaderHeight = 22;
    constexpr int kPianoHeight = 54;
    constexpr int kCollapsedLogHeight = 24;
    constexpr int kStatusHeight = 22;
    constexpr int kBottomGap = 6;
    const fs::path kLibrary = L"midi";
    constexpr wchar_t kImportPrefix[] = L".midipp-import-";

    enum : int {
        ID_SEARCH = 101, ID_CB_SORT, ID_BTN_REFRESH, ID_LB_MIDI, ID_BTN_PREV, ID_BTN_NEXT, ID_CHK_SHUFFLE,
        ID_SEEK, ID_BTN_LOAD, ID_BTN_PLAY, ID_BTN_RESTART, ID_BTN_REW, ID_BTN_SKIP, ID_BTN_SPEEDDN, ID_BTN_SPEEDUP,
        ID_BTN_OUTPUT, ID_BTN_88KEY, ID_BTN_TRANSPOSEOUT, ID_BTN_VELOCITY, ID_CB_VELOCITY_CURVE, ID_BTN_VLCURVE,
        ID_BTN_SUSTAIN, ID_SLIDER_SUSTAIN, ID_BTN_VOLADJ, ID_CB_BATCH, ID_BTN_LEGIT, ID_BTN_TRANSPOSE,
        ID_CB_MIDIDEV, ID_CB_MIDICH, ID_BTN_MIDI2QWERTY, ID_BTN_MIDICONNECT, ID_BTN_REFRESH_MIDI,
        ID_CHK_GAME, ID_CHK_TOP, ID_CHK_DARK, ID_SLIDER_OPACITY, ID_BTN_FOLDER, ID_BTN_STOP,
        ID_EDIT_LOG, ID_BTN_CLEARLOG, ID_BTN_KEYDN, ID_BTN_KEYUP, ID_BTN_LOOP, ID_BTN_COMPACT, ID_BTN_PREVIEW,
        ID_BTN_NEW_PLAYLIST, ID_BTN_IMPORT_FOLDER, ID_BTN_LANGUAGE, ID_SLIDER_PREVIEW_VOLUME,
        ID_BTN_INTRO, ID_BTN_REPEAT_NOTE, ID_BTN_ENDING, ID_BTN_FADE, ID_BTN_TOGGLE_LOG, ID_BTN_TOGGLE_PIANO,
        ID_BTN_IMPORT_SONG,
    };

    enum Hotkey : WPARAM { HK_PLAY, HK_REWIND, HK_SKIP, HK_STOP };

    constexpr int kBatchMs[] = { -1, 0, 1, 2, 4, 8, 16 };

    struct Item {
        std::wstring name;
        fs::path path;
        bool folder = false;
        bool favorite = false;
        std::time_t written = 0;
        int depth = 0;
    };

    enum class SongAction { Load, Play, Preview };

    struct Loaded {
        uint64_t seq = 0;
        fs::path path;
        std::shared_ptr<Song> song;
        std::string error;
        double ms = 0.0;
        int64_t keep = -1;
    };

    struct ImportedPlaylist {
        fs::path folder;
        size_t tracks = 0;
        std::wstring error;
        fs::path source;
    };

    struct Panel {
        RECT r{};
        const wchar_t* title = L"";
    };

    struct Caption {
        HWND control;
        const wchar_t* english;
        const wchar_t* russian;
    };

    struct App {
        HINSTANCE inst = nullptr;
        HWND wnd = nullptr;
        int dpi = 96;
        HBRUSH brBg = nullptr, brPanel = nullptr, brField = nullptr, brLog = nullptr;
        HWND search = nullptr, sortCombo = nullptr, list = nullptr;
        HWND speed = nullptr, tempoLabel = nullptr, keyLabel = nullptr, keyValue = nullptr;
        HWND previewVolumeLabel = nullptr, previewVolumeValue = nullptr;
        HWND curveCombo = nullptr, batchCombo = nullptr, cutoffValue = nullptr;
        HWND devCombo = nullptr, chanCombo = nullptr, latency = nullptr, opacityLabel = nullptr, log = nullptr;
        HWND logTip = nullptr;
        ui::Slider seek, previewVolume, cutoff, opacity;
        ui::PianoView piano;
        ui::Visualizer visual;
        ui::Display lcd;
        ui::StatusBar status;
        TrackControl tracks;
        std::vector<Panel> panels;
        std::vector<Caption> captions;
        std::vector<RECT> frames;
        std::vector<RECT> screens;
        std::vector<TrackControl::TrackInfo> songRows;
        bool liveRows = false;
        bool awayNoted = false;
        int key = 0;
        int songNo = 0, songTotal = 0;
        Player player;
        std::shared_ptr<const Song> song;
        std::thread loader;
        std::thread importer;
        std::atomic<bool> cancelImport{ false };
        ImportedPlaylist importResult;
        bool syncingLibrary = false;
        bool sourceUpdatePending = true;
        HANDLE libraryWatch = INVALID_HANDLE_VALUE;
        std::map<fs::path, HANDLE> sourceWatches;
        std::atomic<bool> cancelLoad{ false };
        std::atomic<int> loadProgress{ 0 };
        uint64_t loadSeq = 0;
        bool loading = false;
        SongAction loadAction = SongAction::Load;
        int64_t loadingKeep = -1;
        fs::path loadingPath;
        std::vector<Item> items;
        std::vector<int> shown;
        std::set<fs::path> expanded;
        std::set<fs::path> collapsedSearch;
        std::wstring searchQuery;
        std::vector<live::Device> devices;
        HWND lastExternal = nullptr;
        HWINEVENTHOOK hook = nullptr;
        std::thread hotkeys;
        std::atomic<bool> quit{ false };
        bool shuffle = false;
        bool connectBegun = false;
        bool freshSong = false;
        bool wasPlaying = false;
        bool wasPreviewing = false;
        int gameTranspose = 0;
        int shownSecond = -1;
        int away = 0;
        uint64_t lastSent = 0, lastNotes = 0;
        std::chrono::steady_clock::time_point lastStats = std::chrono::steady_clock::now();
        std::chrono::steady_clock::time_point lastFrame = std::chrono::steady_clock::now();
        double notesPerSec = 0.0, keysPerSec = 0.0;
        input::Delivery delivery;
        uint64_t lastStrikes = 0, lastMerged = 0, liveBase = 0;
        double merged = 0.0, keyCost = 0.0;
        uint8_t userMods = 0;
        bool costNoted = false;
        int loopMode = 0;
        int64_t loopA = -1, loopB = -1;
        bool compact = false;
        bool tabFocus = false;
    };

    App g;
    std::mutex g_logMutex;
    std::wstring g_logPending;
    std::atomic<bool> g_logPosted{ false };

    midi::Config& cfg() { return midi::Config::getInstance(); }
    int S(int v) { return MulDiv(v, g.dpi, 96); }
    void start_playing(bool restart);

    std::wstring widen(const std::string& s) {
        if (s.empty())
            return {};
        UINT cp = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), static_cast<int>(s.size()), nullptr, 0) ? CP_UTF8 : CP_ACP;
        int n = MultiByteToWideChar(cp, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(cp, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
        return w;
    }

    std::string narrow(const std::wstring& w) {
        if (w.empty())
            return {};
        int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string s(n, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
        return s;
    }

    std::wstring thousands(uint64_t v) {
        std::wstring s = std::to_wstring(v);
        for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3)
            s.insert(static_cast<size_t>(i), L",");
        return s;
    }

    void say(const char* fmt, ...) {
        char buf[2048];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
        SYSTEMTIME st;
        GetLocalTime(&st);
        wchar_t ts[16];
        swprintf_s(ts, L"[%02d:%02d:%02d] ", st.wHour, st.wMinute, st.wSecond);
        std::wstring line = ts + widen(buf) + L"\r\n";
        {
            std::lock_guard l(g_logMutex);
            g_logPending += line;
        }
        if (g.wnd && !g_logPosted.exchange(true))
            PostMessageW(g.wnd, WM_APP_LOG, 0, 0);
    }

    void flush_log() {
        g_logPosted = false;
        std::wstring text;
        {
            std::lock_guard l(g_logMutex);
            text.swap(g_logPending);
        }
        if (text.empty() || !g.log)
            return;
        int len = GetWindowTextLengthW(g.log);
        if (len + static_cast<int>(text.size()) > 200000) {
            SendMessageW(g.log, EM_SETSEL, 0, len / 2);
            SendMessageW(g.log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
            len = GetWindowTextLengthW(g.log);
        }
        SendMessageW(g.log, EM_SETSEL, len, len);
        SendMessageW(g.log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
        SendMessageW(g.log, EM_SCROLLCARET, 0, 0);
    }

    void save_config() {
        try {
            cfg().saveToFile("config.json");
        }
        catch (const std::exception& e) {
            say("[Config] %s", e.what());
        }
    }

    std::string window_title(HWND h) {
        wchar_t t[256] = {};
        GetWindowTextW(h, t, 256);
        std::string s = narrow(t);
        return s.empty() ? "the game window" : s;
    }

    bool ours(HWND h) {
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        return pid == GetCurrentProcessId();
    }

    HWND root(HWND h) {
        HWND r = h ? GetAncestor(h, GA_ROOTOWNER) : nullptr;
        return r ? r : h;
    }

    HWND find_roblox() {
        HWND h = FindWindowW(nullptr, L"Roblox");
        return h && IsWindowVisible(h) ? h : nullptr;
    }

    HWND pick_target() {
        HWND fg = root(GetForegroundWindow());
        if (fg && !ours(fg) && IsWindowVisible(fg))
            return fg;
        if (HWND rb = find_roblox())
            return rb;
        if (g.lastExternal && IsWindow(g.lastExternal) && IsWindowVisible(g.lastExternal))
            return g.lastExternal;
        return nullptr;
    }

    DWORD token_integrity(HANDLE token, bool& ok) {
        ok = false;
        DWORD n = 0;
        GetTokenInformation(token, TokenIntegrityLevel, nullptr, 0, &n);
        std::vector<BYTE> buf(n);
        if (!n || !GetTokenInformation(token, TokenIntegrityLevel, buf.data(), n, &n))
            return 0;
        auto* tml = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buf.data());
        ok = true;
        return *GetSidSubAuthority(tml->Label.Sid, *GetSidSubAuthorityCount(tml->Label.Sid) - 1);
    }

    void check_elevation(HWND target) {
        DWORD pid = 0;
        GetWindowThreadProcessId(target, &pid);
        HANDLE self = nullptr;
        bool selfOk = false, otherOk = false, denied = false;
        DWORD mine = 0, theirs = 0;
        if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &self)) {
            mine = token_integrity(self, selfOk);
            CloseHandle(self);
        }
        if (HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
            HANDLE tok = nullptr;
            if (OpenProcessToken(proc, TOKEN_QUERY, &tok)) {
                theirs = token_integrity(tok, otherOk);
                CloseHandle(tok);
            }
            else {
                denied = GetLastError() == ERROR_ACCESS_DENIED;
            }
            CloseHandle(proc);
        }
        if (!selfOk || mine >= SECURITY_MANDATORY_HIGH_RID)
            return;
        if ((otherOk && theirs > mine) || (!otherOk && denied))
            say("[Keys] %s is running as administrator, so Windows blocks the keys MIDI++ sends to it. "
                "Start MIDI++ as administrator too.", window_title(target).c_str());
    }

    void aim(const char* what) {
        HWND t = cfg().playback.gameWindowOnly ? pick_target() : nullptr;
        input::set_guard(cfg().playback.gameWindowOnly);
        input::set_target(t);
        if (!t) {
            if (cfg().playback.gameWindowOnly)
                say("[Keys] No game window found. Click into the game and press %s.",
                    input::key_label(cfg().hotkeys.PLAY_PAUSE_KEY).c_str());
            return;
        }
        out::set_layout(GetKeyboardLayout(GetWindowThreadProcessId(t, nullptr)));
        if (IsIconic(t))
            ShowWindow(t, SW_RESTORE);
        if (root(GetForegroundWindow()) != t)
            SetForegroundWindow(t);
        say("[Keys] %s into: %s", what, window_title(t).c_str());
        check_elevation(t);
    }

    std::wstring fmt_time(int64_t ns) {
        int s = static_cast<int>(std::max<int64_t>(0, ns) / 1'000'000'000);
        wchar_t buf[32];
        if (s >= 3600)
            swprintf_s(buf, L"%d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
        else
            swprintf_s(buf, L"%d:%02d", s / 60, s % 60);
        return buf;
    }

    bool playing() { return g.player.playing(); }
    bool preview_mode() { return g.player.output() == out::Mode::Preview; }

    bool system_dark() {
        DWORD light = 1, size = sizeof(light);
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
        return light == 0;
    }

    const wchar_t* sustain_label() {
        switch (cfg().playback.sustain) {
        case midi::SustainMode::Down: return ui::tr(L"Sustain: Pedal", L"Сустейн: Педаль");
        case midi::SustainMode::Up: return ui::tr(L"Sustain: Inverted", L"Сустейн: Инверт.");
        case midi::SustainMode::Hold: return ui::tr(L"Sustain: Hold", L"Сустейн: Ноты");
        case midi::SustainMode::Always: return ui::tr(L"Sustain: Always", L"Сустейн: Всегда");
        default: return ui::tr(L"Sustain: Off", L"Сустейн: Выкл.");
        }
    }

    const wchar_t* output_label() {
        const auto& p = cfg().playback;
        return p.output == midi::OutputMode::MidiConnect ? ui::tr(L"Out: MidiConnect", L"MidiConnect")
            : p.typedKeys ? ui::tr(L"Out: Typed", L"Текст") : ui::tr(L"Out: Keys", L"Клавиши");
    }

    const wchar_t* play_label(bool playingToGame) {
        return playingToGame ? ui::tr(L"Pause game", L"Пауза в игре") : ui::tr(L"Play in game", L"Играть в игре");
    }

    const wchar_t* preview_label(bool active) {
        return active ? ui::tr(L"Pause preview", L"Пауза") : ui::tr(L"Preview audio", L"Прослушать");
    }

    const wchar_t* compact_label() {
        return g.compact ? ui::tr(L"Full", L"Полный") : ui::tr(L"Compact", L"Компактно");
    }

    const wchar_t* section_toggle_label(int id) {
        if (id == ID_BTN_TOGGLE_LOG)
            return cfg().ui.logCollapsed ? ui::tr(L"Expand log", L"Развернуть журнал") : ui::tr(L"Collapse log", L"Свернуть журнал");
        return cfg().ui.pianoCollapsed ? ui::tr(L"Expand keyboard", L"Развернуть клавиатуру") :
            ui::tr(L"Collapse keyboard", L"Свернуть клавиатуру");
    }

    int log_top() {
        return kPianoTop + kPianoHeaderHeight + (cfg().ui.pianoCollapsed ? 0 : kPianoHeight) + 8;
    }

    std::wstring stop_label() {
        if (g.compact)
            return ui::tr(L"Stop", L"Стоп");
        return ui::tr(L"Stop all keys (", L"Остановить (") + widen(input::key_label(cfg().hotkeys.EMERGENCY_EXIT_KEY)) + L")";
    }

    bool is_on(int id) {
        const auto& p = cfg().playback;
        switch (id) {
        case ID_BTN_88KEY: return p.keys88;
        case ID_BTN_VOLADJ: return p.autoVolume;
        case ID_BTN_VELOCITY: return p.velocityKeys;
        case ID_BTN_SUSTAIN: return p.sustain != midi::SustainMode::Ignore;
        case ID_BTN_TRANSPOSEOUT: return p.outOfRange;
        case ID_BTN_LEGIT: return cfg().legit.enabled();
        case ID_BTN_MIDI2QWERTY: return live::active() && live::mode() == out::Mode::Keys;
        case ID_BTN_MIDICONNECT: return live::active() && live::mode() == out::Mode::MidiConnect;
        case ID_BTN_PLAY: return playing() && !preview_mode();
        case ID_BTN_PREVIEW: return playing() && preview_mode();
        case ID_CHK_SHUFFLE: return g.shuffle;
        case ID_BTN_LOOP: return g.loopMode != 0;
        case ID_CHK_GAME: return p.gameWindowOnly;
        case ID_CHK_TOP: return cfg().ui.alwaysOnTop;
        case ID_CHK_DARK: return ui::dark();
        default: return false;
        }
    }

    void redraw(int id) {
        InvalidateRect(GetDlgItem(g.wnd, id), nullptr, TRUE);
    }

    void update_focusability() {
        const bool active = playing();
        const bool previewing = active && preview_mode();
        const bool now = active && !previewing;
        const bool cueAvailable = g.song && !g.loading && !live::active();
        for (int id : { ID_BTN_INTRO, ID_BTN_REPEAT_NOTE, ID_BTN_ENDING, ID_BTN_FADE })
            EnableWindow(GetDlgItem(g.wnd, id), cueAvailable && (id != ID_BTN_REPEAT_NOTE || !active));
        const bool noActivate = live::active() || now || (!preview_mode() && g.player.cue_playing());
        if (now != g.wasPlaying) {
            g.wasPlaying = now;
            SetDlgItemTextW(g.wnd, ID_BTN_PLAY, play_label(now));
            redraw(ID_BTN_PLAY);
        }
        if (previewing != g.wasPreviewing) {
            g.wasPreviewing = previewing;
            SetDlgItemTextW(g.wnd, ID_BTN_PREVIEW, preview_label(previewing));
            redraw(ID_BTN_PREVIEW);
        }
        LONG ex = GetWindowLongW(g.wnd, GWL_EXSTYLE);
        if (((ex & WS_EX_NOACTIVATE) != 0) == noActivate)
            return;
        ex = noActivate ? (ex | WS_EX_NOACTIVATE) : (ex & ~WS_EX_NOACTIVATE);
        SetWindowLongW(g.wnd, GWL_EXSTYLE, ex);
        SetWindowPos(g.wnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
    }

    void draw_star(HDC hdc, int cx, int cy, int r, COLORREF c) {
        POINT pts[10];
        for (int i = 0; i < 10; ++i) {
            double a = -1.5707963 + i * 0.6283185;
            double rr = (i & 1) ? r * 0.45 : r;
            pts[i] = { cx + static_cast<LONG>(std::lround(std::cos(a) * rr)), cy + static_cast<LONG>(std::lround(std::sin(a) * rr)) };
        }
        HBRUSH b = CreateSolidBrush(c);
        HPEN pen = CreatePen(PS_SOLID, 1, c);
        HGDIOBJ ob = SelectObject(hdc, b), op = SelectObject(hdc, pen);
        Polygon(hdc, pts, 10);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(b);
        DeleteObject(pen);
    }

    void draw_folder(HDC hdc, int x, int y, int w, int h, COLORREF c) {
        HBRUSH b = CreateSolidBrush(c);
        RECT tab{ x, y, x + w / 2, y + h / 4 + 1 };
        RECT body{ x, y + h / 5, x + w, y + h };
        FillRect(hdc, &tab, b);
        FillRect(hdc, &body, b);
        DeleteObject(b);
    }

    void draw_list_item(const DRAWITEMSTRUCT* dis) {
        const ui::Palette& p = ui::pal();
        HDC hdc = dis->hDC;
        RECT rc = dis->rcItem;
        const bool sel = (dis->itemState & ODS_SELECTED) != 0;
        SetDCBrushColor(hdc, sel ? p.select : p.field);
        FillRect(hdc, &rc, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        if (dis->itemID == static_cast<UINT>(-1) || dis->itemID >= g.shown.size())
            return;
        const Item& it = g.items[g.shown[dis->itemID]];
        const int icon = S(12), cy = (rc.top + rc.bottom) / 2;
        const int ix = rc.left + S(20 + 13 * std::min(it.depth, 9));
        if (it.folder) {
            const bool expanded = g.searchQuery.empty() ? g.expanded.contains(it.path) : !g.collapsedSearch.contains(it.path);
            const int x = ix - S(11), d = S(3);
            POINT triangle[3] = { { x - d, cy - d }, { x + d, cy }, { x - d, cy + d } };
            if (expanded) {
                triangle[1] = { x + d, cy - d };
                triangle[2] = { x, cy + d };
            }
            COLORREF color = sel ? p.selectText : p.fieldText;
            SetDCBrushColor(hdc, color);
            SetDCPenColor(hdc, color);
            HGDIOBJ brush = SelectObject(hdc, GetStockObject(DC_BRUSH));
            HGDIOBJ pen = SelectObject(hdc, GetStockObject(DC_PEN));
            Polygon(hdc, triangle, 3);
            SelectObject(hdc, pen);
            SelectObject(hdc, brush);
            draw_folder(hdc, ix, cy - icon / 2, icon, icon - S(1), p.folder);
        }
        else if (it.favorite)
            draw_star(hdc, ix + icon / 2, cy, icon / 2 + S(1), p.star);
        RECT t = rc;
        t.left = ix + icon + S(6);
        t.right -= S(4);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, sel ? p.selectText : p.fieldText);
        HGDIOBJ old = SelectObject(hdc, ui::font(g.dpi, 12, FW_NORMAL));
        DrawTextW(hdc, it.name.c_str(), -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(hdc, old);
        if ((dis->itemState & ODS_FOCUS) && !(dis->itemState & ODS_NOFOCUSRECT)) {
            InflateRect(&rc, -1, -1);
            DrawFocusRect(hdc, &rc);
        }
    }

    HWND control(const wchar_t* cls, const wchar_t* text, DWORD style, int id = 0, DWORD ex = 0) {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, g.wnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.inst, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui::font(g.dpi, 12, FW_NORMAL)), FALSE);
        return c;
    }

    HWND button(const wchar_t* text, int id) {
        return control(L"button", text, BS_OWNERDRAW | WS_TABSTOP, id);
    }

    void caption(HWND control, const wchar_t* english, const wchar_t* russianText) {
        g.captions.push_back({ control, english, russianText });
        SetWindowTextW(control, ui::tr(english, russianText));
    }

    void button(const wchar_t* english, const wchar_t* russianText, int id) {
        caption(button(L"", id), english, russianText);
    }

    void apply_fonts() {
        HFONT f = ui::font(g.dpi, 12, FW_NORMAL);
        for (HWND c = GetWindow(g.wnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(f), FALSE);
        SendMessageW(g.latency, WM_SETFONT, reinterpret_cast<WPARAM>(ui::font(g.dpi, 11, FW_NORMAL)), FALSE);
        SendMessageW(g.log, WM_SETFONT, reinterpret_cast<WPARAM>(ui::font(g.dpi, 12, FW_NORMAL, L"Consolas")), FALSE);
        SendMessageW(g.list, LB_SETITEMHEIGHT, 0, S(20));
        SendMessageW(g.search, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(4), S(4)));
        SendMessageW(g.log, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(4), S(4)));
        for (ui::Slider* s : { &g.seek, &g.previewVolume, &g.cutoff, &g.opacity })
            s->set_dpi(g.dpi);
        g.piano.set_dpi(g.dpi);
        g.visual.set_dpi(g.dpi);
        g.lcd.set_dpi(g.dpi);
        g.status.set_dpi(g.dpi);
        g.tracks.SetDpi(g.dpi);
    }

    void apply_theme() {
        int mode = cfg().ui.darkMode;
        ui::set_dark(mode < 0 ? system_dark() : mode == 1);
        const ui::Palette& p = ui::pal();
        for (HBRUSH* b : { &g.brBg, &g.brPanel, &g.brField, &g.brLog })
            if (*b)
                DeleteObject(*b);
        g.brBg = CreateSolidBrush(p.bg);
        g.brPanel = CreateSolidBrush(p.panel);
        g.brField = CreateSolidBrush(p.field);
        g.brLog = CreateSolidBrush(p.logBg);
        ui::theme_window(g.wnd);
        ui::theme_control(g.list, L"DarkMode_Explorer");
        ui::theme_control(g.log, L"DarkMode_Explorer");
        ui::theme_control(g.tracks.GetWindowHandle(), L"DarkMode_Explorer");
        ui::theme_control(g.search, L"DarkMode_CFD");
        for (HWND c : { g.sortCombo, g.curveCombo, g.batchCombo, g.devCombo, g.chanCombo })
            ui::theme_control(c, L"DarkMode_CFD");
        g.tracks.Restyle();
        RedrawWindow(g.wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
        EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM owner) -> BOOL {
            if (GetWindow(w, GW_OWNER) == reinterpret_cast<HWND>(owner))
                SendMessageW(w, WM_THEMECHANGED, 0, 0);
            return TRUE;
        }, reinterpret_cast<LPARAM>(g.wnd));
    }

    void layout() {
        RECT rc;
        GetClientRect(g.wnd, &rc);
        const int W = rc.right, H = rc.bottom;
        if (W <= 0 || H <= 0)
            return;
        const bool showLog = !g.compact && !cfg().ui.logCollapsed;
        const bool showPiano = !g.compact && !cfg().ui.pianoCollapsed;
        ShowWindow(g.log, showLog ? SW_SHOWNA : SW_HIDE);
        ShowWindow(GetDlgItem(g.wnd, ID_BTN_CLEARLOG), showLog ? SW_SHOWNA : SW_HIDE);
        ShowWindow(g.piano.hwnd(), showPiano ? SW_SHOWNA : SW_HIDE);
        HDWP dw = BeginDeferWindowPos(64);
        auto put = [&](HWND h, int x, int y, int w, int hh) {
            if (h && dw)
                dw = DeferWindowPos(dw, h, nullptr, x, y, std::max(0, w), std::max(0, hh), SWP_NOZORDER | SWP_NOACTIVATE);
        };
        auto at = [&](int id, int x, int y, int w, int hh) { put(GetDlgItem(g.wnd, id), x, y, w, hh); };
        g.panels.clear();
        g.frames.clear();
        auto panel = [&](const wchar_t* title, int x, int y, int w, int hh) { g.panels.push_back({ { x, y, x + w, y + hh }, title }); };
        auto frame = [&](HWND h, int x, int y, int w, int hh) {
            put(h, x, y, w, hh);
            g.frames.push_back({ x - 1, y - 1, x + w + 1, y + hh + 1 });
        };
        auto playback_sliders = [&](int x, int width) {
            const int y = S(136), h = S(24), volumeX = x + width - S(187);
            put(g.seek.hwnd(), x - S(6), y, width - S(186), h);
            put(g.previewVolumeLabel, volumeX, y, S(76), h);
            put(g.previewVolume.hwnd(), volumeX + S(74), y, S(81), h);
            put(g.previewVolumeValue, volumeX + S(155), y, S(36), h);
        };

        const int m = S(8), gap = S(4), bh = S(24);
        const int top = S(364);
        const int lw = g.compact ? std::clamp(W - S(648), S(152), S(360)) : S(232);
        const int lx = m + S(8), liw = lw - S(16);
        const int x0 = m + lw + S(8), rw = W - x0 - m;
        auto cue_buttons = [&](int x, int width) {
            const int ids[] = { ID_BTN_INTRO, ID_BTN_REPEAT_NOTE, ID_BTN_ENDING, ID_BTN_FADE };
            const int available = width - 3 * gap;
            for (int i = 0; i < 4; ++i)
                at(ids[i], x + i * gap + i * available / 4, S(164), (i + 1) * available / 4 - i * available / 4, bh);
        };
        if (g.compact) {
            panel(ui::tr(L"Library", L"Треки"), m, S(6), lw, S(188));
            at(ID_BTN_IMPORT_SONG, m + lw - S(65), S(7), S(57), S(18));
            const int buttonWidth = (liw - gap) / 2;
            at(ID_BTN_REFRESH, lx, S(164), buttonWidth, bh);
            at(ID_BTN_LOAD, lx + buttonWidth + gap, S(164), liw - buttonWidth - gap, bh);
            frame(g.search, lx, S(28), liw, S(22));
            frame(g.list, lx, S(56), liw, S(102));

            const int nx = x0 + S(10), nw = rw - S(20), vw = S(196);
            panel(ui::tr(L"Now Playing", L"Воспроизведение"), x0, S(6), rw, S(188));
            at(ID_BTN_COMPACT, x0 + rw - S(78), S(7), S(70), S(18));
            at(ID_BTN_PREVIEW, x0 + rw - S(184), S(7), S(100), S(18));
            at(ID_BTN_STOP, x0 + rw - S(250), S(7), S(60), S(18));
            at(ID_BTN_LANGUAGE, x0 + rw - S(308), S(7), S(52), S(18));
            at(ID_BTN_LEGIT, x0 + rw - S(390), S(7), S(76), S(18));
            g.screens.clear();
            g.screens.push_back({ nx, S(26), nx + nw, S(98) });
            put(g.lcd.hwnd(), nx + S(1), S(27), nw - vw - S(9), S(70));
            put(g.visual.hwnd(), nx + nw - vw - S(8), S(33), vw, S(58));
            const struct { int id; HWND h; int w; int after; } transport[] = {
                { ID_BTN_PREV, nullptr, 34, 0 }, { ID_BTN_PLAY, nullptr, 82, 0 }, { ID_BTN_NEXT, nullptr, 34, 0 }, { ID_BTN_RESTART, nullptr, 54, 0 },
                { ID_BTN_REW, nullptr, 40, 0 }, { ID_BTN_SKIP, nullptr, 40, 10 },
                { 0, g.tempoLabel, 44, 0 }, { ID_BTN_SPEEDDN, nullptr, 24, 0 }, { 0, g.speed, 42, 0 }, { ID_BTN_SPEEDUP, nullptr, 24, 10 },
                { 0, g.keyLabel, 28, 0 }, { ID_BTN_KEYDN, nullptr, 24, 0 }, { 0, g.keyValue, 34, 0 }, { ID_BTN_KEYUP, nullptr, 24, 0 },
            };
            int bx = nx;
            for (const auto& t : transport) {
                if (t.id)
                    at(t.id, bx, S(104), S(t.w), S(26));
                else
                    put(t.h, bx, S(104), S(t.w), S(26));
                bx += S(t.w) + gap + S(t.after);
            }
            playback_sliders(nx, nw);
            cue_buttons(nx, nw);
            if (dw)
                EndDeferWindowPos(dw);
            InvalidateRect(g.wnd, nullptr, TRUE);
            return;
        }
        panel(ui::tr(L"Library", L"Треки"), m, S(6), lw, top - S(6));
        at(ID_BTN_IMPORT_FOLDER, m + lw - S(180), S(7), S(82), S(18));
        at(ID_BTN_NEW_PLAYLIST, m + lw - S(92), S(7), S(84), S(18));
        frame(g.search, lx, S(28), liw, S(22));
        put(g.sortCombo, lx, S(56), S(136), S(300));
        at(ID_BTN_REFRESH, lx + S(140), S(55), liw - S(140), bh);
        at(ID_BTN_IMPORT_SONG, lx, S(84), S(92), bh);
        frame(g.list, lx, S(114), liw, S(208));
        const int nav = S(ui::russian() ? 43 : 50);
        const int modes = 2 * (nav + gap), sw = (liw - modes - gap) / 2;
        at(ID_BTN_PREV, lx, S(330), nav, bh);
        at(ID_BTN_NEXT, lx + nav + gap, S(330), nav, bh);
        at(ID_CHK_SHUFFLE, lx + modes, S(330), sw, bh);
        at(ID_BTN_LOOP, lx + modes + sw + gap, S(330), liw - modes - sw - gap, bh);

        panel(ui::tr(L"Now Playing", L"Воспроизведение"), x0, S(6), rw, S(188));
        at(ID_BTN_COMPACT, x0 + rw - S(78), S(7), S(70), S(18));
        at(ID_BTN_PREVIEW, x0 + rw - S(184), S(7), S(100), S(18));
        at(ID_BTN_LANGUAGE, x0 + rw - S(242), S(7), S(52), S(18));
        const int nx = x0 + S(10), nw = rw - S(20);
        const int vw = S(196);
        g.screens.clear();
        g.screens.push_back({ nx, S(26), nx + nw, S(98) });
        put(g.lcd.hwnd(), nx + S(1), S(27), nw - vw - S(9), S(70));
        put(g.visual.hwnd(), nx + nw - vw - S(8), S(33), vw, S(58));
        const struct { int id; HWND h; int w; int after; } transport[] = {
            { ID_BTN_LOAD, nullptr, ui::russian() ? 60 : 46, 0 }, { ID_BTN_PLAY, nullptr, 82, 0 }, { ID_BTN_RESTART, nullptr, 54, 0 },
            { ID_BTN_REW, nullptr, 40, 0 }, { ID_BTN_SKIP, nullptr, 40, 10 },
            { 0, g.tempoLabel, 44, 0 }, { ID_BTN_SPEEDDN, nullptr, 24, 0 }, { 0, g.speed, 42, 0 }, { ID_BTN_SPEEDUP, nullptr, 24, 10 },
            { 0, g.keyLabel, 28, 0 }, { ID_BTN_KEYDN, nullptr, 24, 0 }, { 0, g.keyValue, 34, 0 }, { ID_BTN_KEYUP, nullptr, 24, 0 },
        };
        int bx = nx;
        for (const auto& t : transport) {
            if (t.id)
                at(t.id, bx, S(104), S(t.w), S(26));
            else
                put(t.h, bx, S(104), S(t.w), S(26));
            bx += S(t.w) + gap + S(t.after);
        }
        playback_sliders(nx, nw);
        cue_buttons(nx, nw);

        const int gy = S(200), gh = top - gy;
        const int wOut = S(228), wLive = (rw - wOut - 2 * S(6)) / 2, wWin = rw - wOut - wLive - 2 * S(6);
        const int ox = x0, lvx = ox + wOut + S(6), wx = lvx + wLive + S(6);
        panel(ui::tr(L"Output", L"Вывод"), ox, gy, wOut, gh);
        panel(ui::tr(L"Live MIDI", L"Вход MIDI"), lvx, gy, wLive, gh);
        panel(ui::tr(L"Window", L"Окно"), wx, gy, wWin, gh);
        const int r1 = gy + S(21), r2 = gy + S(49), r3 = gy + S(77), r4 = gy + S(105), r5 = gy + S(133);
        {
            const int x = ox + S(8), w = wOut - S(16);
            const int a = S(90), b = (w - a - 2 * gap) / 2;
            at(ID_BTN_OUTPUT, x, r1, a, bh);
            at(ID_BTN_88KEY, x + a + gap, r1, b, bh);
            at(ID_BTN_TRANSPOSEOUT, x + a + b + 2 * gap, r1, w - a - b - 2 * gap, bh);
            at(ID_BTN_VELOCITY, x, r2, S(64), bh);
            put(g.curveCombo, x + S(64) + gap, r2, w - S(64) - S(40) - 2 * gap, S(300));
            at(ID_BTN_VLCURVE, x + w - S(40), r2, S(40), bh);
            at(ID_BTN_SUSTAIN, x, r3, S(104), bh);
            put(g.cutoff.hwnd(), x + S(104) + gap, r3, w - S(104) - S(28) - 2 * gap, bh);
            put(g.cutoffValue, x + w - S(28), r3, S(28), bh);
            at(ID_BTN_VOLADJ, x, r4, S(64), bh);
            put(g.batchCombo, x + S(64) + gap, r4, w - S(64) - gap, S(300));
            at(ID_BTN_LEGIT, x, r5, (w - gap) / 2, bh);
            at(ID_BTN_TRANSPOSE, x + (w - gap) / 2 + gap, r5, w - (w - gap) / 2 - gap, bh);
        }
        {
            const int x = lvx + S(8), w = wLive - S(16), half = (w - gap) / 2;
            put(g.devCombo, x, r1, w, S(300));
            put(g.chanCombo, x, r2, w, S(300));
            at(ID_BTN_MIDI2QWERTY, x, r3, half, bh);
            at(ID_BTN_MIDICONNECT, x + half + gap, r3, w - half - gap, bh);
            at(ID_BTN_REFRESH_MIDI, x, r4, w, bh);
            put(g.latency, x, r5, w, bh);
        }
        {
            const int x = wx + S(8), w = wWin - S(16), half = (w - gap) / 2;
            at(ID_CHK_GAME, x, r1, w, bh);
            at(ID_CHK_TOP, x, r2, half, bh);
            at(ID_CHK_DARK, x + half + gap, r2, w - half - gap, bh);
            const int labelWidth = S(ui::russian() ? 84 : 48);
            put(g.opacityLabel, x, r3, labelWidth, bh);
            put(g.opacity.hwnd(), x + labelWidth, r3, w - labelWidth, bh);
            at(ID_BTN_FOLDER, x, r4, w, bh);
            at(ID_BTN_STOP, x, r5, w, bh);
        }

        const int statusH = S(kStatusHeight);
        const int logBottom = H - statusH - S(kBottomGap);
        const int logY = S(log_top());
        const int logH = logBottom - logY;
        frame(g.tracks.GetWindowHandle(), m + 1, top + S(7), W - 2 * m - 2, S(122));
        panel(ui::tr(L"Keyboard", L"Клавиатура"), m, S(kPianoTop), W - 2 * m, S(kPianoHeaderHeight));
        at(ID_BTN_TOGGLE_PIANO, W - m - S(30), S(kPianoTop) + S(2), S(24), S(18));
        if (showPiano)
            frame(g.piano.hwnd(), m + 1, S(kPianoTop + kPianoHeaderHeight), W - 2 * m - 2, S(kPianoHeight));
        panel(ui::tr(L"Log", L"Журнал"), m, logY, W - 2 * m, logH);
        at(ID_BTN_TOGGLE_LOG, W - m - S(30), logY + S(3), S(24), S(18));
        if (showLog) {
            frame(g.log, m + S(8), logY + S(22), W - 2 * m - S(16), logH - S(30));
            at(ID_BTN_CLEARLOG, W - m - S(64), logY + S(3), S(30), S(18));
        }
        put(g.status.hwnd(), 0, H - statusH, W, statusH);
        if (dw)
            EndDeferWindowPos(dw);
        InvalidateRect(g.wnd, nullptr, TRUE);
    }

    void paint(HWND wnd) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(wnd, &ps);
        RECT rc;
        GetClientRect(wnd, &rc);
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, std::max<LONG>(1, rc.right), std::max<LONG>(1, rc.bottom));
        HGDIOBJ oldBmp = SelectObject(mem, bmp);
        const ui::Palette& p = ui::pal();
        FillRect(mem, &rc, g.brBg);
        SetBkMode(mem, TRANSPARENT);
        HGDIOBJ oldFont = SelectObject(mem, ui::font(g.dpi, 11, FW_SEMIBOLD));
        for (const Panel& pn : g.panels) {
            FillRect(mem, &pn.r, g.brPanel);
            SetDCBrushColor(mem, p.border);
            FrameRect(mem, &pn.r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
            RECT t{ pn.r.left + S(8), pn.r.top + S(3), pn.r.right - S(8), pn.r.top + S(20) };
            SetTextColor(mem, p.subtext);
            DrawTextW(mem, pn.title, -1, &t, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
        }
        for (const RECT& f : g.frames) {
            SetDCBrushColor(mem, p.border);
            FrameRect(mem, &f, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        }
        for (const RECT& s : g.screens) {
            HGDIOBJ oldBrush = SelectObject(mem, GetStockObject(DC_BRUSH));
            HGDIOBJ oldPen = SelectObject(mem, GetStockObject(DC_PEN));
            SetDCBrushColor(mem, ui::lcd().bg);
            SetDCPenColor(mem, ui::lcd().bezel);
            RoundRect(mem, s.left, s.top, s.right, s.bottom, S(8), S(8));
            SelectObject(mem, oldPen);
            SelectObject(mem, oldBrush);
        }
        SelectObject(mem, oldFont);
        BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(wnd, &ps);
    }

    bool favorites_folder(const fs::path& folder) {
        return folder.parent_path() == kLibrary && _wcsicmp(folder.filename().c_str(), L"favorite") == 0;
    }

    bool favorite(const Item& item) {
        if (item.folder)
            return false;
        if (favorites_folder(item.path.parent_path()))
            return true;
        std::error_code ec;
        return fs::exists(kLibrary / L"favorite" / item.path.filename(), ec);
    }

    bool song_file(const fs::path& path) {
        const auto ext = path.extension();
        return _wcsicmp(ext.c_str(), L".mid") == 0 || _wcsicmp(ext.c_str(), L".midi") == 0 ||
            _wcsicmp(ext.c_str(), L".rmi") == 0 || _wcsicmp(ext.c_str(), L".kar") == 0 || is_note_sequence_file(path);
    }

    std::wstring lowercase(std::wstring text) {
        if (!text.empty())
            CharLowerBuffW(text.data(), static_cast<DWORD>(text.size()));
        return text;
    }

    auto hidden_folder(const fs::path& folder) {
        auto& hidden = cfg().hiddenLibraryFolders;
        const auto key = lowercase(folder.lexically_relative(kLibrary).wstring());
        return std::find_if(hidden.begin(), hidden.end(),
            [&](const std::string& name) { return lowercase(widen(name)) == key; });
    }

    std::vector<Item> read_folder(const fs::path& folder, int depth) {
        std::vector<Item> items;
        std::error_code ec;
        for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            const auto& entry = *it;
            Item item;
            item.name = entry.path().filename().wstring();
            item.path = entry.path();
            item.depth = depth;
            const DWORD attributes = GetFileAttributesW(item.path.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES)
                continue;
            item.folder = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (item.folder && ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) ||
                (depth == 0 && lowercase(item.name).starts_with(kImportPrefix)) ||
                hidden_folder(item.path) != cfg().hiddenLibraryFolders.end()))
                continue;
            if (!item.folder) {
                if (!song_file(item.path))
                    continue;
                std::error_code timeError;
                auto ft = fs::last_write_time(entry.path(), timeError);
                if (!timeError)
                    item.written = std::chrono::system_clock::to_time_t(std::chrono::clock_cast<std::chrono::system_clock>(ft));
                item.favorite = favorite(item);
            }
            items.push_back(std::move(item));
        }
        const int mode = cfg().ui.sortMode;
        auto byName = [&](const Item& a, const Item& b) {
            int c = _wcsicmp(a.name.c_str(), b.name.c_str());
            return mode == 1 ? c > 0 : c < 0;
        };
        std::stable_sort(items.begin(), items.end(), [&](const Item& a, const Item& b) {
            if (a.folder != b.folder)
                return a.folder;
            if (a.folder)
                return byName(a, b);
            if (a.favorite != b.favorite)
                return a.favorite;
            if (a.written != b.written && mode == 2)
                return a.written < b.written;
            if (a.written != b.written && mode == 3)
                return a.written > b.written;
            return byName(a, b);
        });
        return items;
    }

    void scan_folder(const fs::path& folder, int depth = 0) {
        for (const Item& item : read_folder(folder, depth)) {
            g.items.push_back(item);
            if (item.folder)
                scan_folder(item.path, depth + 1);
        }
    }

    int selected() {
        int sel = static_cast<int>(SendMessageW(g.list, LB_GETCURSEL, 0, 0));
        return sel >= 0 && sel < static_cast<int>(g.shown.size()) ? g.shown[sel] : -1;
    }

    fs::path selected_path() {
        const int index = selected();
        return index < 0 ? fs::path{} : g.items[index].path;
    }

    std::vector<const Item*> playlist_tracks(const fs::path& folder) {
        std::vector<const Item*> tracks;
        for (const Item& item : g.items)
            if (!item.folder && item.path.parent_path() == folder)
                tracks.push_back(&item);
        return tracks;
    }

    void update_song_counters() {
        const auto tracks = playlist_tracks(g.song ? g.song->path.parent_path() : kLibrary);
        g.songTotal = static_cast<int>(tracks.size());
        g.songNo = 0;
        if (g.song) {
            const auto song = std::find_if(tracks.begin(), tracks.end(), [](const Item* item) {
                return item->path == g.song->path;
            });
            if (song != tracks.end())
                g.songNo = static_cast<int>(song - tracks.begin()) + 1;
        }
    }

    bool matches_search(fs::path path) {
        if (g.searchQuery.empty())
            return true;
        for (; !path.empty() && path != kLibrary; path = path.parent_path())
            if (lowercase(path.filename().wstring()).find(g.searchQuery) != std::wstring::npos)
                return true;
        return false;
    }

    void fill_list(fs::path preferred = {}) {
        if (preferred.empty())
            preferred = selected_path();
        wchar_t query[256] = {};
        GetWindowTextW(g.search, query, 256);
        const std::wstring q = lowercase(query);
        if (g.searchQuery != q) {
            g.searchQuery = q;
            g.collapsedSearch.clear();
        }
        std::set<fs::path> matches;
        if (!q.empty()) {
            for (const Item& item : g.items) {
                if (!matches_search(item.path))
                    continue;
                for (fs::path path = item.path; path != kLibrary; path = path.parent_path())
                    if (!matches.insert(path).second)
                        break;
            }
        }
        g.shown.clear();
        int selection = 0, hiddenBelow = -1;
        const int top = static_cast<int>(SendMessageW(g.list, LB_GETTOPINDEX, 0, 0));
        SendMessageW(g.list, WM_SETREDRAW, FALSE, 0);
        SendMessageW(g.list, LB_RESETCONTENT, 0, 0);
        for (int i = 0; i < static_cast<int>(g.items.size()); ++i) {
            const Item& item = g.items[i];
            if (hiddenBelow >= 0 && item.depth > hiddenBelow)
                continue;
            hiddenBelow = -1;
            if (!q.empty() && !matches.contains(item.path))
                continue;
            if (item.path == preferred)
                selection = static_cast<int>(g.shown.size());
            SendMessageW(g.list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.name.c_str()));
            g.shown.push_back(i);
            if (item.folder && (q.empty() ? !g.expanded.contains(item.path) : g.collapsedSearch.contains(item.path)))
                hiddenBelow = item.depth;
        }
        if (!g.shown.empty()) {
            SendMessageW(g.list, LB_SETTOPINDEX, std::min(top, static_cast<int>(g.shown.size()) - 1), 0);
            SendMessageW(g.list, LB_SETCURSEL, selection, 0);
        }
        SendMessageW(g.list, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g.list, nullptr, TRUE);
    }

    void refresh_list(fs::path preferred = {}) {
        if (preferred.empty())
            preferred = selected_path();
        g.shown.clear();
        g.items.clear();
        scan_folder(kLibrary);
        update_song_counters();
        fill_list(preferred);
    }

    void toggle_folder(fs::path folder) {
        auto& state = g.searchQuery.empty() ? g.expanded : g.collapsedSearch;
        if (!state.erase(folder))
            state.insert(folder);
        fill_list(folder);
    }

    void reveal_folder(fs::path folder) {
        for (; !folder.empty() && folder != kLibrary; folder = folder.parent_path()) {
            g.expanded.insert(folder);
            g.collapsedSearch.erase(folder);
        }
    }

    void remove_library_folder(const fs::path& folder) {
        if (hidden_folder(folder) == cfg().hiddenLibraryFolders.end()) {
            cfg().hiddenLibraryFolders.push_back(narrow(folder.lexically_relative(kLibrary).wstring()));
            save_config();
            refresh_list(folder.parent_path());
        }
    }

    void toggle_favorite(const fs::path& source) {
        std::error_code ec;
        const fs::path favDir = kLibrary / L"favorite";
        const fs::path dest = favDir / source.filename();
        if (source == dest || fs::exists(dest, ec))
            fs::remove(dest, ec);
        else if (!ec) {
            fs::create_directories(favDir, ec);
            if (!ec)
                fs::copy_file(source, dest, fs::copy_options::none, ec);
        }
        if (ec)
            say("[Library] Could not update Favorites: %s", ec.message().c_str());
        refresh_list(source);
    }

    INT_PTR CALLBACK playlist_dialog(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_INITDIALOG) {
            SetWindowLongPtrW(wnd, DWLP_USER, lp);
            SetWindowTextW(wnd, ui::tr(L"New playlist", L"Новый плейлист"));
            SetDlgItemTextW(wnd, IDC_PLAYLIST_LABEL, ui::tr(L"Playlist name", L"Имя плейлиста"));
            SetDlgItemTextW(wnd, IDOK, ui::tr(L"Create", L"Создать"));
            SetDlgItemTextW(wnd, IDCANCEL, ui::tr(L"Cancel", L"Отмена"));
            SendDlgItemMessageW(wnd, IDC_PLAYLIST_NAME, EM_SETLIMITTEXT, 255, 0);
            return TRUE;
        }
        if (msg != WM_COMMAND)
            return FALSE;
        if (LOWORD(wp) == IDCANCEL) {
            EndDialog(wnd, IDCANCEL);
            return TRUE;
        }
        if (LOWORD(wp) != IDOK)
            return FALSE;
        wchar_t text[256]{};
        GetDlgItemTextW(wnd, IDC_PLAYLIST_NAME, text, static_cast<int>(std::size(text)));
        const std::wstring name = text;
        if (name.empty() || name.back() == L' ' || name.back() == L'.' ||
            name.find_first_of(L"<>:\"/\\|?*") != std::wstring::npos ||
            std::any_of(name.begin(), name.end(), [](wchar_t ch) { return ch < 32; })) {
            MessageBoxW(wnd, ui::tr(L"Enter a valid Windows folder name.", L"Введите допустимое имя папки Windows."), ui::tr(L"New playlist", L"Новый плейлист"), MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        auto& folder = *reinterpret_cast<fs::path*>(GetWindowLongPtrW(wnd, DWLP_USER));
        const bool reserved = folder == kLibrary &&
            (_wcsicmp(name.c_str(), L"favorite") == 0 || lowercase(name).starts_with(kImportPrefix));
        const fs::path target = folder / name;
        std::error_code ec;
        if (reserved || !fs::create_directory(target, ec)) {
            const std::wstring message = ec ? ui::tr(L"Could not create the playlist. ", L"Не удалось создать плейлист. ") + widen(ec.message())
                : ui::tr(L"This name is already used or reserved in this folder.", L"Это имя уже занято или зарезервировано.");
            MessageBoxW(wnd, message.c_str(), ui::tr(L"New playlist", L"Новый плейлист"), MB_OK | MB_ICONWARNING);
            return TRUE;
        }
        folder = target;
        EndDialog(wnd, IDOK);
        return TRUE;
    }

    fs::path new_playlist(fs::path parent) {
        const INT_PTR result = DialogBoxParamW(g.inst, MAKEINTRESOURCEW(IDD_NEW_PLAYLIST), g.wnd, playlist_dialog,
            reinterpret_cast<LPARAM>(&parent));
        if (result == -1)
            say("[Library] Could not open the New playlist dialog.");
        if (result != IDOK)
            return {};
        reveal_folder(parent);
        SetWindowTextW(g.search, L"");
        refresh_list(parent);
        return parent;
    }

    void add_to_playlist(const fs::path& source, const fs::path& folder) {
        const fs::path target = folder / source.filename();
        std::error_code ec;
        const bool alreadyHere = fs::equivalent(source, target, ec);
        ec.clear();
        if (!alreadyHere && !fs::copy_file(source, target, fs::copy_options::none, ec)) {
            const std::wstring message = ec == std::errc::file_exists
                ? ui::tr(L"This playlist already has a MIDI file with that name.", L"В плейлисте уже есть MIDI-файл с таким именем.")
                : ui::tr(L"Could not add MIDI to the playlist. ", L"Не удалось добавить MIDI в плейлист. ") + widen(ec.message());
            MessageBoxW(g.wnd, message.c_str(), ui::tr(L"Add to playlist", L"Добавить в плейлист"), MB_OK | MB_ICONWARNING);
            return;
        }
        reveal_folder(folder);
        SetWindowTextW(g.search, L"");
        refresh_list(target);
        const auto selected = SendMessageW(g.list, LB_GETCURSEL, 0, 0);
        if (selected != LB_ERR)
            SendMessageW(g.list, LB_SETTOPINDEX, selected, 0);
    }

    HRESULT pick_import_path(fs::path& path, bool folder) {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (FAILED(initialized))
            return initialized;
        struct ComApartment {
            ~ComApartment() { CoUninitialize(); }
        } apartment;

        Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
        HRESULT hr = CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(dialog.GetAddressOf()));
        if (FAILED(hr))
            return hr;
        FILEOPENDIALOGOPTIONS options{};
        if (SUCCEEDED(hr = dialog->GetOptions(&options)))
            hr = dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
        if (FAILED(hr))
            return hr;
        if (!folder) {
            const COMDLG_FILTERSPEC filter[] = {
                {ui::tr(L"Supported song files", L"Поддерживаемые файлы"), L"*.mid;*.midi;*.rmi;*.kar;*.notes.json"}
            };
            if (FAILED(hr = dialog->SetFileTypes(static_cast<UINT>(std::size(filter)), filter)))
                return hr;
        }
        dialog->SetTitle(folder ? ui::tr(L"Import MIDI folder as a playlist", L"Импорт папки MIDI в плейлист")
            : ui::tr(L"Add a song", L"Добавить песню"));
        dialog->SetOkButtonLabel(ui::tr(L"Import", L"Импорт"));
        if (FAILED(hr = dialog->Show(g.wnd)))
            return hr;
        Microsoft::WRL::ComPtr<IShellItem> item;
        if (FAILED(hr = dialog->GetResult(item.GetAddressOf())))
            return hr;
        PWSTR name = nullptr;
        if (FAILED(hr = item->GetDisplayName(SIGDN_FILESYSPATH, &name)))
            return hr;
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> selected(name, CoTaskMemFree);
        path = selected.get();
        return S_OK;
    }

    void import_song(const fs::path& folder) {
        fs::path source;
        const HRESULT hr = pick_import_path(source, false);
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
            return;
        if (FAILED(hr) || !song_file(source)) {
            MessageBoxW(g.wnd, ui::tr(L"Choose a supported song file.", L"Выберите песню поддерживаемого формата."),
                ui::tr(L"Add a song", L"Добавить песню"), MB_OK | MB_ICONWARNING);
            return;
        }
        add_to_playlist(source, folder);
    }

    struct ImportStaging {
        fs::path directory;
        fs::path library;

        ~ImportStaging() {
            if (directory.empty())
                return;
            std::error_code ec;
            const fs::path resolved = fs::canonical(directory, ec);
            if (!ec && resolved.parent_path() == library && resolved.filename().wstring().starts_with(kImportPrefix))
                fs::remove_all(resolved, ec);
        }
    };

    bool safe_playlist_directory(const fs::path& library, const fs::path& folder) {
        fs::path current = library;
        for (const auto& part : folder.lexically_relative(library)) {
            current /= part;
            const DWORD attrs = GetFileAttributesW(current.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES &&
                (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT)))
                return false;
        }
        return true;
    }

    ImportedPlaylist import_playlist(const fs::path& selected, fs::path name = {}) {
        if (name.empty())
            name = selected.filename();
        ImportedPlaylist result;
        if (name.empty() || name.filename() != name || name == L"." || name == L".." ||
            _wcsicmp(name.c_str(), L"favorite") == 0 || lowercase(name.wstring()).starts_with(kImportPrefix)) {
            result.error = ui::tr(L"Choose a named folder that can be used as a playlist.", L"Выберите папку с именем, которое можно использовать для плейлиста.");
            return result;
        }

        const fs::path source = fs::canonical(selected);
        const fs::path library = fs::canonical(kLibrary);
        const auto shared = std::mismatch(source.begin(), source.end(), library.begin(), library.end(),
            [](const fs::path& a, const fs::path& b) {
                return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
            });
        if (shared.first == source.end() || shared.second == library.end()) {
            result.error = ui::tr(L"Choose a folder that does not contain the MIDI++ library.", L"Выберите папку, которая находится вне библиотеки MIDI++ и не содержит её.");
            return result;
        }
        result.folder = kLibrary / name;
        const fs::path destination = library / name;
        if (!safe_playlist_directory(library, destination)) {
            result.error = ui::tr(L"Cannot use this name for a playlist.", L"Это имя нельзя использовать для плейлиста.");
            return result;
        }
        const bool updating = fs::is_directory(fs::symlink_status(destination));

        std::vector<fs::path> pending;
        for (auto it = fs::recursive_directory_iterator(source); it != fs::recursive_directory_iterator(); ++it) {
            if (g.cancelImport.load())
                return {};
            const auto& entry = *it;
            const DWORD attrs = GetFileAttributesW(entry.path().c_str());
            if (attrs == INVALID_FILE_ATTRIBUTES)
                throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Reading the source folder");
            if (attrs & FILE_ATTRIBUTE_REPARSE_POINT) {
                WIN32_FIND_DATAW data{};
                const HANDLE found = FindFirstFileW(entry.path().c_str(), &data);
                if (found == INVALID_HANDLE_VALUE)
                    throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Reading a linked item");
                FindClose(found);
                if (IsReparseTagNameSurrogate(data.dwReserved0)) {
                    it.disable_recursion_pending();
                    continue;
                }
            }
            if ((attrs & FILE_ATTRIBUTE_DIRECTORY) || !song_file(entry.path()))
                continue;
            const fs::path relative = entry.path().lexically_relative(source);
            if (updating && fs::exists(fs::symlink_status(destination / relative)))
                continue;
            pending.push_back(relative);
        }
        result.source = source;
        if (updating && pending.empty())
            return result;
        if (!updating && pending.empty()) {
            result.error = ui::tr(L"No supported song files were found in this folder.", L"В папке нет треков поддерживаемого формата.");
            return result;
        }
        if (g.cancelImport.load())
            return {};
        const fs::path temporary = library / (kImportPrefix + std::to_wstring(GetCurrentProcessId()) +
            L"-" + std::to_wstring(GetTickCount64()));
        if (!fs::create_directory(temporary)) {
            result.error = ui::tr(L"Could not prepare a temporary folder for the import.", L"Не удалось подготовить временную папку для импорта.");
            return result;
        }
        ImportStaging staging{ temporary, library };
        for (const fs::path& relative : pending) {
            if (g.cancelImport.load())
                return {};
            const fs::path copied = staging.directory / relative;
            fs::create_directories(copied.parent_path());
            fs::copy_file(source / relative, copied, fs::copy_options::none);
        }
        if (updating) {
            for (const fs::path& relative : pending) {
                if (g.cancelImport.load())
                    return {};
                const fs::path target = destination / relative;
                if (!safe_playlist_directory(library, target.parent_path()))
                    continue;
                fs::create_directories(target.parent_path());
                if (MoveFileW((staging.directory / relative).c_str(), target.c_str()))
                    ++result.tracks;
                else {
                    const DWORD error = GetLastError();
                    if (error != ERROR_ALREADY_EXISTS && error != ERROR_FILE_EXISTS)
                        throw std::system_error(static_cast<int>(error), std::system_category(), "Adding a new song to the playlist");
                }
            }
            return result;
        }
        if (!MoveFileW(staging.directory.c_str(), destination.c_str())) {
            const DWORD error = GetLastError();
            if (error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS) {
                result.error = ui::tr(L"A playlist or file with this name already exists in the library.", L"В библиотеке уже есть плейлист или файл с таким именем.");
                return result;
            }
            throw std::system_error(static_cast<int>(error), std::system_category(), "Saving the imported playlist");
        }
        staging.directory.clear();
        result.tracks = pending.size();
        return result;
    }

    void start_import() {
        if (g.importer.joinable())
            return;
        fs::path source;
        const HRESULT hr = pick_import_path(source, true);
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED))
            return;
        if (FAILED(hr)) {
            MessageBoxW(g.wnd, ui::tr(L"Could not open the folder picker.", L"Не удалось открыть выбор папки."),
                ui::tr(L"Import folder", L"Импорт папки"), MB_OK | MB_ICONWARNING);
            return;
        }
        const auto filename = lowercase(source.filename().wstring());
        for (const auto& [folder, previous] : cfg().importedFolderSources) {
            if (lowercase(widen(folder)) != filename)
                continue;
            std::error_code ec;
            if (!fs::equivalent(source, fs::path(widen(previous)), ec)) {
                MessageBoxW(g.wnd, ui::tr(L"A playlist with this name is already connected to a different source folder.",
                    L"Плейлист с этим именем уже связан с другой исходной папкой."),
                    ui::tr(L"Import folder", L"Импорт папки"), MB_OK | MB_ICONWARNING);
                return;
            }
        }
        g.cancelImport.store(false);
        g.importer = std::thread([source, wnd = g.wnd] {
            try {
                g.importResult = import_playlist(source);
            }
            catch (const std::exception& error) {
                g.importResult = { {}, 0, ui::tr(L"Could not import the folder. ", L"Не удалось импортировать папку. ") + widen(error.what()) };
            }
            PostMessageW(wnd, WM_APP_IMPORTED, 0, 0);
        });
        HWND button = GetDlgItem(g.wnd, ID_BTN_IMPORT_FOLDER);
        SetWindowTextW(button, ui::tr(L"Importing...", L"Импорт…"));
        EnableWindow(button, FALSE);
        say("[Library] Importing %s", narrow(source.filename().wstring()).c_str());
    }

    void finish_import() {
        if (!g.importer.joinable())
            return;
        g.importer.join();
        HWND button = GetDlgItem(g.wnd, ID_BTN_IMPORT_FOLDER);
        SetWindowTextW(button, ui::tr(L"Import folder", L"Из папки"));
        EnableWindow(button, TRUE);
        const auto result = std::move(g.importResult);
        if (g.syncingLibrary) {
            g.syncingLibrary = false;
            refresh_list();
            return;
        }
        if (!result.error.empty()) {
            MessageBoxW(g.wnd, result.error.c_str(), ui::tr(L"Import folder", L"Импорт папки"), MB_OK | MB_ICONWARNING);
            return;
        }
        if (result.folder.empty())
            return;
        cfg().importedFolderSources[narrow(result.folder.filename().wstring())] = narrow(result.source.wstring());
        const auto hidden = hidden_folder(result.folder);
        if (hidden != cfg().hiddenLibraryFolders.end())
            cfg().hiddenLibraryFolders.erase(hidden);
        save_config();
        reveal_folder(result.folder);
        SetWindowTextW(g.search, L"");
        refresh_list(result.folder);
        say("[Library] Imported %zu tracks into %s", result.tracks, narrow(result.folder.filename().wstring()).c_str());
    }

    HANDLE watch_folder(const fs::path& folder) {
        return FindFirstChangeNotificationW(folder.c_str(), TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
    }

    bool folder_changed(HANDLE& watch) {
        if (watch == INVALID_HANDLE_VALUE)
            return false;
        const DWORD status = WaitForSingleObject(watch, 0);
        if (status == WAIT_TIMEOUT)
            return false;
        if (status == WAIT_FAILED || !FindNextChangeNotification(watch)) {
            FindCloseChangeNotification(watch);
            watch = INVALID_HANDLE_VALUE;
        }
        return true;
    }

    void poll_library() {
        bool libraryChanged = folder_changed(g.libraryWatch);
        if (g.libraryWatch == INVALID_HANDLE_VALUE) {
            g.libraryWatch = watch_folder(kLibrary);
            libraryChanged = libraryChanged || g.libraryWatch != INVALID_HANDLE_VALUE;
        }
        if (libraryChanged)
            refresh_list();
        for (const auto& [name, path] : cfg().importedFolderSources) {
            if (hidden_folder(kLibrary / widen(name)) != cfg().hiddenLibraryFolders.end())
                continue;
            const fs::path source = widen(path);
            auto found = g.sourceWatches.find(source);
            if (found == g.sourceWatches.end()) {
                g.sourceWatches.emplace(source, watch_folder(source));
                g.sourceUpdatePending = true;
            }
            else if (folder_changed(found->second)) {
                g.sourceUpdatePending = true;
            }
        }
        if (!g.sourceUpdatePending || g.importer.joinable())
            return;
        g.sourceUpdatePending = false;
        std::map<std::string, std::string> sources;
        for (const auto& [name, path] : cfg().importedFolderSources)
            if (hidden_folder(kLibrary / widen(name)) == cfg().hiddenLibraryFolders.end())
                sources.emplace(name, path);
        if (sources.empty())
            return;
        g.syncingLibrary = true;
        EnableWindow(GetDlgItem(g.wnd, ID_BTN_IMPORT_FOLDER), FALSE);
        g.cancelImport.store(false);
        g.importResult = {};
        g.importer = std::thread([sources = std::move(sources), wnd = g.wnd] {
            for (const auto& [name, path] : sources) {
                if (g.cancelImport.load())
                    break;
                try {
                    const auto result = import_playlist(fs::path(widen(path)), fs::path(widen(name)));
                    if (result.tracks)
                        say("[Library] Added %zu new tracks to %s", result.tracks, name.c_str());
                    else if (!result.error.empty())
                        say("[Library] %s", narrow(result.error).c_str());
                }
                catch (const std::exception& error) {
                    say("[Library] Could not update %s: %s", name.c_str(), error.what());
                }
            }
            PostMessageW(wnd, WM_APP_IMPORTED, 0, 0);
        });
    }

    std::wstring menu_text(std::wstring text) {
        for (size_t pos = 0; (pos = text.find(L'&', pos)) != std::wstring::npos; pos += 2)
            text.insert(pos, 1, L'&');
        return text;
    }

    void library_menu(int row, POINT point) {
        constexpr UINT newId = 1, favoriteId = 2, toggleId = 3, addSongId = 4, removeId = 5,
            restoreId = 6, firstFolderId = 10;
        const Item* item = row >= 0 && row < static_cast<int>(g.shown.size()) ? &g.items[g.shown[row]] : nullptr;
        const fs::path path = item ? item->path : fs::path{};
        const bool isFolder = item && item->folder;
        HMENU menu = CreatePopupMenu();
        if (!menu)
            return;
        const fs::path targetFolder = !item ? kLibrary : isFolder ? path : path.parent_path();
        AppendMenuW(menu, MF_STRING, addSongId, ui::tr(L"Add a song...", L"Добавить песню…"));
        std::vector<fs::path> destinations;
        if (item && !isFolder) {
            AppendMenuW(menu, MF_STRING, favoriteId, item->favorite ? ui::tr(L"Remove from Favorites", L"Убрать из избранного") : ui::tr(L"Add to Favorites", L"Добавить в избранное"));
            HMENU playlists = CreatePopupMenu();
            if (playlists) {
                AppendMenuW(playlists, MF_STRING, newId, ui::tr(L"New playlist...", L"Новый плейлист…"));
                for (const Item& folder : g.items) {
                    if (!folder.folder || favorites_folder(folder.path) || folder.path == path.parent_path())
                        continue;
                    const std::wstring label = menu_text(folder.path.lexically_relative(kLibrary).wstring());
                    if (AppendMenuW(playlists, MF_STRING, firstFolderId + destinations.size(), label.c_str()))
                        destinations.push_back(folder.path);
                }
                if (!AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(playlists), ui::tr(L"Add to playlist", L"Добавить в плейлист")))
                    DestroyMenu(playlists);
            }
        }
        else {
            AppendMenuW(menu, MF_STRING, newId, isFolder ? ui::tr(L"New subfolder...", L"Новая подпапка…") : ui::tr(L"New playlist...", L"Новый плейлист…"));
            if (isFolder) {
                const bool expanded = g.searchQuery.empty() ? g.expanded.contains(path) : !g.collapsedSearch.contains(path);
                AppendMenuW(menu, MF_STRING, toggleId, expanded ? ui::tr(L"Collapse", L"Свернуть") : ui::tr(L"Expand", L"Раскрыть"));
                AppendMenuW(menu, MF_STRING, removeId, ui::tr(L"Remove folder from list", L"Убрать папку из списка"));
            }
        }
        if (!cfg().hiddenLibraryFolders.empty())
            AppendMenuW(menu, MF_STRING, restoreId, ui::tr(L"Show hidden folders", L"Показать скрытые папки"));
        const UINT command = static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
            point.x, point.y, 0, g.wnd, nullptr));
        DestroyMenu(menu);
        if (command == newId) {
            fs::path folder = new_playlist(isFolder ? path : kLibrary);
            if (!path.empty() && !isFolder && !folder.empty())
                add_to_playlist(path, folder);
        }
        else if (command == favoriteId)
            toggle_favorite(path);
        else if (command == toggleId)
            toggle_folder(path);
        else if (command == addSongId)
            import_song(targetFolder);
        else if (command == removeId)
            remove_library_folder(path);
        else if (command == restoreId) {
            cfg().hiddenLibraryFolders.clear();
            save_config();
            g.sourceUpdatePending = true;
            refresh_list();
        }
        else if (command >= firstFolderId && command - firstFolderId < destinations.size())
            add_to_playlist(path, destinations[command - firstFolderId]);
    }

    LRESULT CALLBACK list_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
        if (msg == WM_CONTEXTMENU) {
            POINT point{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            int row = -1;
            if (point.x == -1 && point.y == -1) {
                row = static_cast<int>(SendMessageW(hwnd, LB_GETCURSEL, 0, 0));
                RECT rect{};
                if (row >= 0)
                    SendMessageW(hwnd, LB_GETITEMRECT, row, reinterpret_cast<LPARAM>(&rect));
                point = { rect.left + S(12), rect.bottom };
                ClientToScreen(hwnd, &point);
            }
            else {
                POINT client = point;
                ScreenToClient(hwnd, &client);
                const LRESULT hit = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, MAKELPARAM(client.x, client.y));
                if (!HIWORD(hit)) {
                    row = LOWORD(hit);
                    SendMessageW(hwnd, LB_SETCURSEL, row, 0);
                }
            }
            library_menu(row, point);
            return 0;
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
            const LRESULT hit = SendMessageW(hwnd, LB_ITEMFROMPOINT, 0, lp);
            const size_t row = LOWORD(hit);
            if (!HIWORD(hit) && row < g.shown.size()) {
                const Item& item = g.items[g.shown[row]];
                const int indent = S(13 * std::min(item.depth, 9));
                const int x = GET_X_LPARAM(lp);
                if (item.folder && x >= indent && x < indent + S(19)) {
                    if (msg == WM_LBUTTONDOWN) {
                        SetFocus(hwnd);
                        toggle_folder(item.path);
                    }
                    return 0;
                }
            }
        }
        if (msg == WM_KEYDOWN && wp == VK_RETURN) {
            SendMessageW(g.wnd, WM_COMMAND, MAKEWPARAM(ID_LB_MIDI, LBN_DBLCLK), reinterpret_cast<LPARAM>(hwnd));
            return 0;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    void fill_devices() {
        g.devices = live::devices();
        SendMessageW(g.devCombo, CB_RESETCONTENT, 0, 0);
        int sel = 0;
        for (size_t i = 0; i < g.devices.size(); ++i) {
            SendMessageW(g.devCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(g.devices[i].name.c_str()));
            if (narrow(g.devices[i].name) == cfg().ui.midiDevice)
                sel = static_cast<int>(i);
        }
        if (g.devices.empty())
            SendMessageW(g.devCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ui::tr(L"No MIDI input devices", L"Нет MIDI-устройств")));
        SendMessageW(g.devCombo, CB_SETCURSEL, sel, 0);
    }

    const live::Device* chosen_device() {
        int sel = static_cast<int>(SendMessageW(g.devCombo, CB_GETCURSEL, 0, 0));
        return sel >= 0 && sel < static_cast<int>(g.devices.size()) ? &g.devices[sel] : nullptr;
    }

    void fill_curves() {
        SendMessageW(g.curveCombo, CB_RESETCONTENT, 0, 0);
        for (const wchar_t* n : { ui::tr(L"Linear Coarse", L"Линейная"), ui::tr(L"Linear Fine", L"Линейная, точная"), ui::tr(L"Improved Low Volume", L"Мягкая динамика"), ui::tr(L"Logarithmic", L"Логарифмическая"), ui::tr(L"Exponential", L"Экспоненциальная") })
            SendMessageW(g.curveCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n));
        for (const auto& c : cfg().playback.customVelocityCurves)
            SendMessageW(g.curveCombo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(widen(c.name).c_str()));
        int count = static_cast<int>(SendMessageW(g.curveCombo, CB_GETCOUNT, 0, 0));
        SendMessageW(g.curveCombo, CB_SETCURSEL, std::clamp(cfg().playback.velocityCurveIndex, 0, count - 1), 0);
    }

    void refresh_piano_keys() {
        std::array<std::wstring, 128> labels;
        bool connect = live::active() ? live::mode() == out::Mode::MidiConnect : cfg().playback.output == midi::OutputMode::MidiConnect;
        if (connect)
            labels.fill(L" ");
        else
            labels = out::labels();
        g.piano.set_keys(labels);
    }

    void show_live_rows(bool on);

    void stop_live(bool quiet = false) {
        if (!live::active())
            return;
        out::Mode m = live::mode();
        live::close();
        show_live_rows(false);
        if (m == out::Mode::MidiConnect)
            out::sink(m).end();
        if (!quiet)
            say(m == out::Mode::MidiConnect ? "[MidiConnect] DISABLED" : "[MIDI->QWERTY] DISABLED");
        redraw(ID_BTN_MIDI2QWERTY);
        redraw(ID_BTN_MIDICONNECT);
        refresh_piano_keys();
        update_focusability();
    }

    void start_live(out::Mode m) {
        const live::Device* dev = chosen_device();
        if (!dev) {
            MessageBoxW(g.wnd, ui::tr(L"No MIDI input device found.\nPlug in your keyboard or start loopMIDI / LoopBe, then press Refresh MIDI.",
                L"MIDI-устройство не найдено.\nПодключите клавиатуру или запустите loopMIDI / LoopBe, затем нажмите «Обновить MIDI»."),
                L"MIDI++", MB_OK | MB_ICONWARNING);
            return;
        }
        g.player.pause();
        aim("Live MIDI");
        if (m == out::Mode::MidiConnect)
            out::sink(m).begin();
        std::wstring err;
        if (!live::open(*dev, m, err)) {
            if (m == out::Mode::MidiConnect)
                out::sink(m).end();
            say("[MIDI] Could not open %s: %s", narrow(dev->name).c_str(), narrow(err).c_str());
            std::wstring text = ui::tr(L"Could not open ", L"Не удалось открыть ") + dev->name + L":\n" + err;
            MessageBoxW(g.wnd, text.c_str(), L"MIDI++", MB_OK | MB_ICONERROR);
            return;
        }
        g.liveBase = live::messages();
        g.delivery = {};
        live::set_channel(cfg().ui.midiChannel);
        live::set_key(g.key - g.gameTranspose);
        if (m == out::Mode::Keys && cfg().playback.autoVolume)
            out::calibrate_volume();
        show_live_rows(true);
        if (m == out::Mode::MidiConnect)
            say("[MidiConnect] ENABLED on %s through %s (NumLock is kept on while it runs)", narrow(dev->name).c_str(), narrow(live::path()).c_str());
        else
            say("[MIDI->QWERTY] ENABLED on %s through %s", narrow(dev->name).c_str(), narrow(live::path()).c_str());
        redraw(ID_BTN_MIDI2QWERTY);
        redraw(ID_BTN_MIDICONNECT);
        refresh_piano_keys();
        update_focusability();
    }

    void toggle_live(out::Mode m) {
        bool was = live::active() && live::mode() == m;
        stop_live();
        if (!was)
            start_live(m);
    }

    void apply_rows(const std::vector<TrackControl::TrackInfo>& t, bool channels) {
        bool solo = std::any_of(t.begin(), t.end(), [](const TrackControl::TrackInfo& i) { return i.isSoloed; });
        for (size_t i = 0; i < t.size(); ++i) {
            const bool on = solo ? t[i].isSoloed : !t[i].isMuted;
            if (channels)
                live::set_channel_enabled(static_cast<int>(i), on);
            else
                g.player.set_track_enabled(i, on);
        }
    }

    void apply_tracks() {
        apply_rows(g.tracks.Tracks(), g.liveRows);
        if (!g.liveRows && preview_mode() && (playing() || g.player.cue_playing()))
            g.player.release();
    }

    void show_live_rows(bool on) {
        if (on == g.liveRows)
            return;
        if (on) {
            g.songRows = g.tracks.Tracks();
            std::vector<TrackControl::TrackInfo> rows;
            for (int ch = 0; ch < 16; ++ch) {
                TrackControl::TrackInfo info;
                info.trackName = "Channel " + std::to_string(ch + 1);
                info.instrumentName = ch == 9 ? "Live input, drum channel" : "Live input";
                info.noteCount = -1;
                info.channel = ch;
                rows.push_back(std::move(info));
            }
            g.liveRows = true;
            g.tracks.SetTracks(rows);
            apply_tracks();
            return;
        }
        g.liveRows = false;
        g.tracks.SetTracks(g.songRows);
        for (int ch = 0; ch < 16; ++ch)
            live::set_channel_enabled(ch, true);
        apply_tracks();
    }

    void show_tracks(bool keepStates) {
        std::vector<TrackControl::TrackInfo> old = keepStates ? (g.liveRows ? g.songRows : g.tracks.Tracks()) : std::vector<TrackControl::TrackInfo>{};
        std::vector<TrackControl::TrackInfo> list;
        if (g.song) {
            list.reserve(g.song->tracks.size());
            for (size_t i = 0; i < g.song->tracks.size(); ++i) {
                const SongTrack& s = g.song->tracks[i];
                TrackControl::TrackInfo info;
                info.trackName = s.name;
                info.instrumentName = s.instrument;
                info.noteCount = static_cast<int>(std::min<uint64_t>(s.notes, INT_MAX));
                info.channel = s.channel;
                info.programNumber = s.program;
                info.isDrums = s.drums;
                info.isMuted = s.drums;
                if (i < old.size()) {
                    info.isMuted = old[i].isMuted;
                    info.isSoloed = old[i].isSoloed;
                }
                list.push_back(std::move(info));
            }
        }
        if (g.liveRows) {
            g.songRows = list;
            apply_rows(list, false);
            return;
        }
        g.tracks.SetTracks(list);
        apply_tracks();
    }

    void show_song() {
        update_focusability();
        update_song_counters();
        if (!g.song) {
            const wchar_t* hint = ui::tr(L"Pick a track, then use Load or Preview audio.",
                L"Выберите трек и нажмите «Загрузить» или «Прослушать».");
            g.lcd.set_text(g.loading ? ui::tr(L"Loading ", L"Загрузка ") + g.loadingPath.filename().wstring() + L"..." : std::wstring(ui::tr(L"No song loaded", L"Трек не загружен")),
                hint);
            return;
        }
        const Song& s = *g.song;
        int active = 0;
        for (const auto& t : s.tracks)
            active += t.notes > 0;
        std::wstring info = thousands(s.notes) + ui::tr(L" notes, ", L" нот, ") +
            std::to_wstring(active) + (active == 1 ? ui::tr(L" track, ", L" дорожка, ") : ui::tr(L" tracks, ", L" дорожек, "));
        wchar_t bpm[32];
        swprintf_s(bpm, L"%.0f BPM", s.bpm);
        info += bpm;
        info += L", " + std::to_wstring(s.tsNum) + L"/" + std::to_wstring(s.tsDen) + L", " + fmt_time(s.length);
        if (s.peakNotesPerSec >= 2000)
            info += L", black MIDI";
        if (s.performancePreset != midi::PerformancePreset::Original) {
            std::wstring performance = PerformancePresetLabel(s.performancePreset);
            if (s.skipped)
                performance += ui::tr(L" · skipped ", L" · пропущено ") + thousands(s.skipped);
            info = performance + L"  |  " + info;
        }
        std::wstring title;
        const auto name = is_note_sequence_file(s.path) ? s.path.stem().stem() : s.path.stem();
        for (wchar_t ch : name.wstring()) {
            if (ch == L'_')
                ch = L' ';
            if (ch != L' ' || (!title.empty() && title.back() != L' '))
                title += ch;
        }
        g.lcd.set_text(title, info);
    }

    void show_time(bool force = false) {
        if (!g.song) {
            if (force || g.shownSecond != -2) {
                g.seek.set(0);
                g.shownSecond = -2;
            }
            g.lcd.set_counters(g.songNo, g.songTotal, 0, 0, 0, false);
            return;
        }
        const int64_t len = std::max<int64_t>(1, g.song->length);
        int64_t pos = g.seek.dragging() ? static_cast<int64_t>(g.seek.value() / 10000.0 * len)
            : std::clamp<int64_t>(g.player.position(), 0, len);
        if (!g.seek.dragging())
            g.seek.set(static_cast<int>(static_cast<double>(pos) / len * 10000.0));
        g.shownSecond = static_cast<int>(pos / 1'000'000'000);
        g.lcd.set_counters(g.songNo, g.songTotal, pos, g.song->length,
            static_cast<int>(std::lround(g.song->bpm_at(pos) * g.player.speed())), playing());
    }

    void show_key() {
        std::wstring k = g.key > 0 ? L"+" + std::to_wstring(g.key) : std::to_wstring(g.key);
        SetWindowTextW(g.keyValue, k.c_str());
    }

    void show_speed() {
        wchar_t buf[32];
        swprintf_s(buf, L"%.2fx", g.player.speed());
        SetWindowTextW(g.speed, buf);
    }

    void show_status() {
        auto now = std::chrono::steady_clock::now();
        double secs = std::chrono::duration<double>(now - g.lastStats).count();
        if (secs >= 0.25) {
            uint64_t sent = input::sent_events(), notes = g.player.notes_played();
            g.keysPerSec = static_cast<double>(sent - g.lastSent) / secs;
            g.notesPerSec = static_cast<double>(notes - g.lastNotes) / secs;
            g.lastSent = sent;
            g.lastNotes = notes;
            g.lastStats = now;
            const input::Health h = input::health();
            const uint64_t strikes = h.strikes - g.lastStrikes, merged = h.merged - g.lastMerged;
            g.lastStrikes = h.strikes;
            g.lastMerged = h.merged;
            g.merged = strikes ? 100.0 * static_cast<double>(merged) / static_cast<double>(strikes) : 0.0;
            g.keyCost = h.costUs;
            g.userMods = h.user;
            const input::Delivery d = input::delivery();
            if (d.count)
                g.delivery = d;
            if (!g.costNoted && g.keysPerSec > 500 && g.keyCost > 100) {
                g.costNoted = true;
                say("[Keys] Windows takes %.0f us per key on this PC because other programs hook the keyboard (Discord, overlays, "
                    "keyboard software), so it tops out near %s keys/s. Past that, repeats on the same key merge.",
                    g.keyCost, narrow(thousands(static_cast<uint64_t>(1e6 / g.keyCost))).c_str());
            }
        }
        if (preview_mode() && !live::active()) {
            g.status.set(ui::tr(L"Preview  |  Windows piano", L"Прослушивание  |  Фортепиано Windows"),
                thousands(static_cast<uint64_t>(g.notesPerSec)) + ui::tr(L" notes/s", L" нот/с"));
            SetWindowTextW(g.latency, ui::tr(L"Live input off", L"MIDI-вход выключен"));
            return;
        }
        HWND t = input::target();
        std::wstring left = ui::tr(L"Target: ", L"Окно: ") + (t && IsWindow(t) ? widen(window_title(t)) : std::wstring(ui::tr(L"none", L"нет")));
        const auto& p = cfg().playback;
        left += p.output == midi::OutputMode::MidiConnect ? L"  |  MidiConnect"
            : p.keys88 ? ui::tr(L"  |  88 keys", L"  |  88 клавиш") : ui::tr(L"  |  61 keys", L"  |  61 клавиша");
        if (p.output != midi::OutputMode::MidiConnect && p.typedKeys)
            left += ui::tr(L", typed", L", текст");
        int batch = g.player.batching();
        left += ui::tr(L"  |  batching ", L"  |  группировка ") +
            (batch ? std::to_wstring(batch) + ui::tr(L" ms", L" мс") : std::wstring(ui::tr(L"off", L"выкл.")));
        if (p.batchMs < 0)
            left += ui::tr(L" (auto)", L" (авто)");
        wchar_t buf[96];
        std::wstring right = thousands(static_cast<uint64_t>(g.notesPerSec)) + ui::tr(L" notes/s  |  ", L" нот/с  |  ") +
            thousands(static_cast<uint64_t>(g.keysPerSec)) + ui::tr(L" keys/s", L" клавиш/с");
        if (g.merged >= 0.5) {
            swprintf_s(buf, ui::tr(L"  |  %.0f%% merged", L"  |  %.0f%% объединено"), g.merged);
            right += buf;
        }
        swprintf_s(buf, ui::tr(L"  |  delay %.1f ms, worst %.1f ms", L"  |  задержка %.1f мс, макс. %.1f мс"),
            g.delivery.avgUs / 1000.0, g.delivery.maxUs / 1000.0);
        right += buf;
        if (g.keyCost > 0.0) {
            swprintf_s(buf, ui::tr(L"  |  %.0f us per key", L"  |  %.0f мкс на клавишу"), g.keyCost);
            right += buf;
        }
        if (g.userMods && (playing() || live::active()))
            right += std::wstring(ui::tr(L"  |  keys wait while you hold ", L"  |  ожидание отпускания ")) +
                (g.userMods & input::Ctrl ? L"Ctrl" : g.userMods & input::Alt ? L"Alt" : L"Win");
        g.status.set(left, right);

        wchar_t lat[96];
        if (live::active() && live::messages() != g.liveBase)
            swprintf_s(lat, ui::tr(L"%.1f us avg, %.0f us worst", L"%.1f мкс сред., %.0f мкс макс."), g.delivery.avgUs, g.delivery.maxUs);
        else
            wcscpy_s(lat, live::active() ? ui::tr(L"Waiting for notes", L"Ожидание нот") : ui::tr(L"Live input off", L"MIDI-вход выключен"));
        SetWindowTextW(g.latency, lat);
    }

    TransposePlan plan_transpose() {
        TransposeOptions o;
        o.layout = cfg().playback.keys88 ? "FULL" : "LIMITED";
        o.fold = cfg().playback.outOfRange;
        o.batchMs = cfg().playback.batchMs;
        o.key = g.key;
        o.range = 12;
        const std::vector<TrackControl::TrackInfo> rows = g.liveRows ? g.songRows : g.tracks.Tracks();
        const bool solo = std::any_of(rows.begin(), rows.end(), [](const TrackControl::TrackInfo& i) { return i.isSoloed; });
        for (const TrackControl::TrackInfo& r : rows)
            o.tracks.push_back(solo ? r.isSoloed : !r.isMuted);
        return TransposeEngine().plan(*g.song, o);
    }

    int suggest_transpose() {
        if (!g.song)
            return 0;
        const TransposePlan p = plan_transpose();
        if (!p.total) {
            say("[TRANSPOSE] No notes.");
            return 0;
        }
        say("[TRANSPOSE] %s (%.0f%%), game %+d: out of range %d -> %d, shift/ctrl %d -> %d, same key %d -> %d",
            p.key.c_str(), p.keyConfidence * 100.0, p.semitones, p.unshifted.outOfRange, p.outOfRange,
            p.unshifted.needsModifier, p.needsModifier, p.unshifted.sameKeyCollisions, p.sameKeyCollisions);
        return p.semitones;
    }

    void apply_key() {
        g.player.set_key(preview_mode() ? g.key : g.key - g.gameTranspose);
        live::set_key(g.key - g.gameTranspose);
    }

    LoadOptions options() {
        LoadOptions o;
        o.pairing = cfg().playback.noteHandlingMode;
        o.legit = cfg().legit;
        o.detectDrums = cfg().midi.DETECT_DRUMS;
        return o;
    }

    void open_song(const fs::path& path, SongAction action = SongAction::Load, int64_t keep = -1) {
        g.cancelLoad = true;
        if (g.loader.joinable())
            g.loader.join();
        g.cancelLoad = false;
        g.loadProgress = 0;
        g.loading = true;
        g.loadAction = action;
        g.loadingKeep = keep;
        g.loadingPath = path;
        uint64_t seq = ++g.loadSeq;
        if (keep < 0)
            g.player.pause();
        update_focusability();
        LoadOptions opt = options();
        HWND wnd = g.wnd;
        g.loader = std::thread([path, opt, seq, keep, wnd] {
            auto* r = new Loaded{ seq, path, nullptr, {}, 0.0, keep };
            auto t0 = std::chrono::steady_clock::now();
            try {
                r->song = load_song(path, opt, &g.loadProgress, &g.cancelLoad);
            }
            catch (const std::exception& e) {
                r->error = e.what();
            }
            r->ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            if (!PostMessageW(wnd, WM_APP_LOADED, 0, reinterpret_cast<LPARAM>(r)))
                delete r;
        });
        if (keep < 0)
            show_song();
    }

    bool in_compact(HWND c) {
        static constexpr int ids[] = { ID_BTN_PREV, ID_BTN_PLAY, ID_BTN_NEXT, ID_BTN_RESTART, ID_BTN_REW, ID_BTN_SKIP,
            ID_BTN_SPEEDDN, ID_BTN_SPEEDUP, ID_BTN_KEYDN, ID_BTN_KEYUP, ID_BTN_COMPACT, ID_BTN_PREVIEW,
            ID_BTN_STOP, ID_BTN_LANGUAGE, ID_BTN_LEGIT, ID_BTN_INTRO, ID_BTN_REPEAT_NOTE, ID_BTN_ENDING, ID_BTN_FADE,
            ID_SEARCH, ID_LB_MIDI, ID_BTN_REFRESH, ID_BTN_LOAD, ID_BTN_IMPORT_SONG };
        for (int id : ids)
            if (GetDlgItem(g.wnd, id) == c)
                return true;
        return c == g.lcd.hwnd() || c == g.visual.hwnd() || c == g.seek.hwnd() || c == g.tempoLabel || c == g.speed
            || c == g.keyLabel || c == g.keyValue || c == g.previewVolume.hwnd() || c == g.previewVolumeLabel
            || c == g.previewVolumeValue;
    }

    SIZE window_size_for_client(int clientWidth, int clientHeight) {
        RECT r{ 0, 0, S(clientWidth), S(clientHeight) };
        AdjustWindowRectExForDpi(&r, GetWindowLongW(g.wnd, GWL_STYLE), FALSE,
            GetWindowLongW(g.wnd, GWL_EXSTYLE), g.dpi);
        return { r.right - r.left, r.bottom - r.top };
    }

    int full_window_height() {
        if (cfg().ui.logCollapsed)
            return window_size_for_client(0, log_top() + kCollapsedLogHeight + kStatusHeight + kBottomGap).cy;
        return S(760) - (cfg().ui.pianoCollapsed ? S(kPianoHeight) : 0);
    }

    void place_window(int w, int h, UINT flags = 0) {
        RECT wr{};
        GetWindowRect(g.wnd, &wr);
        int x = wr.left, y = wr.top;
        MONITORINFO mi{ sizeof(mi) };
        if (GetMonitorInfoW(MonitorFromWindow(g.wnd, MONITOR_DEFAULTTONEAREST), &mi)) {
            x = std::max<int>(mi.rcWork.left, std::min<int>(x, mi.rcWork.right - w));
            y = std::max<int>(mi.rcWork.top, std::min<int>(y, mi.rcWork.bottom - h));
        }
        SetWindowPos(g.wnd, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE | flags);
    }

    void set_compact(bool on) {
        g.compact = on;
        const LONG style = GetWindowLongW(g.wnd, GWL_STYLE);
        SetWindowLongW(g.wnd, GWL_STYLE, on ? style | WS_THICKFRAME : style & ~WS_THICKFRAME);
        for (HWND c = GetWindow(g.wnd, GW_CHILD); c; c = GetWindow(c, GW_HWNDNEXT))
            ShowWindow(c, !on || in_compact(c) ? SW_SHOWNA : SW_HIDE);
        SetDlgItemTextW(g.wnd, ID_BTN_COMPACT, compact_label());
        SetDlgItemTextW(g.wnd, ID_BTN_STOP, stop_label().c_str());
        const SIZE compact = window_size_for_client(cfg().ui.compactWidth, kCompactHeight);
        place_window(on ? compact.cx : S(880), on ? compact.cy : full_window_height(), SWP_FRAMECHANGED);
        if (!g.song)
            show_song();
        layout();
    }

    void apply_loop() {
        g.player.set_loop(g.loopMode, g.loopA, g.loopB);
        if (g.song && g.song->length > 0) {
            const double len = static_cast<double>(g.song->length);
            g.seek.set_band(g.loopA >= 0 ? static_cast<int>(g.loopA / len * 10000.0) : -1, g.loopB >= 0 ? static_cast<int>(g.loopB / len * 10000.0) : -1);
        }
        else {
            g.seek.set_band(-1, -1);
        }
        redraw(ID_BTN_LOOP);
    }

    void loop_menu(HWND wnd) {
        const int64_t pos = g.song ? std::clamp<int64_t>(g.player.position(), 0, g.song->length) : 0;
        const bool ready = g.loopA >= 0 && g.loopB > g.loopA;
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, 1, ui::tr(L"Off", L"Выкл."));
        AppendMenuW(menu, MF_STRING, 2, ui::tr(L"Whole song", L"Весь трек"));
        AppendMenuW(menu, MF_STRING | (ready ? 0 : MF_GRAYED), 3, ui::tr(L"Section from A to B", L"Отрезок от A до B"));
        CheckMenuRadioItem(menu, 1, 3, 1 + static_cast<UINT>(g.loopMode), MF_BYCOMMAND);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        const std::wstring a = ui::tr(L"Set A here (", L"Поставить A (") + fmt_time(pos) + L")", b = ui::tr(L"Set B here (", L"Поставить B (") + fmt_time(pos) + L")";
        AppendMenuW(menu, MF_STRING | (g.song ? 0 : MF_GRAYED), 4, a.c_str());
        AppendMenuW(menu, MF_STRING | (g.song ? 0 : MF_GRAYED), 5, b.c_str());
        AppendMenuW(menu, MF_STRING | (g.loopA >= 0 || g.loopB >= 0 ? 0 : MF_GRAYED), 6, ui::tr(L"Clear A and B", L"Сбросить A и B"));
        RECT r{};
        GetWindowRect(GetDlgItem(wnd, ID_BTN_LOOP), &r);
        if (!(GetWindowLongW(wnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE))
            SetForegroundWindow(wnd);
        const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN, r.left, r.bottom, 0, wnd, nullptr);
        PostMessageW(wnd, WM_NULL, 0, 0);
        DestroyMenu(menu);
        switch (cmd) {
        case 1:
            g.loopMode = 0;
            say("[LOOP] Off");
            break;
        case 2:
            g.loopMode = 1;
            say("[LOOP] Whole song");
            break;
        case 3:
            g.loopMode = 2;
            say("[LOOP] %s to %s", narrow(fmt_time(g.loopA)).c_str(), narrow(fmt_time(g.loopB)).c_str());
            break;
        case 4:
            g.loopA = pos;
            if (g.loopB >= 0 && g.loopB <= pos)
                g.loopB = -1;
            say("[LOOP] A at %s", narrow(fmt_time(pos)).c_str());
            break;
        case 5:
            if (pos <= std::max<int64_t>(0, g.loopA)) {
                say("[LOOP] B has to come after A");
                return;
            }
            g.loopB = pos;
            if (g.loopA < 0)
                g.loopA = 0;
            g.loopMode = 2;
            say("[LOOP] %s to %s", narrow(fmt_time(g.loopA)).c_str(), narrow(fmt_time(g.loopB)).c_str());
            break;
        case 6:
            g.loopA = g.loopB = -1;
            if (g.loopMode == 2)
                g.loopMode = 0;
            say("[LOOP] Cleared A and B");
            break;
        default:
            return;
        }
        apply_loop();
    }

    void start_preview(bool fromBeginning = false) {
        if (!out::open_preview()) {
            MessageBoxW(g.wnd, ui::tr(L"Windows could not open Microsoft GS Wavetable Synth.", L"Windows не удалось открыть синтезатор Microsoft GS Wavetable Synth."),
                ui::tr(L"MIDI++ Preview", L"Прослушивание MIDI++"), MB_OK | MB_ICONWARNING);
            return;
        }
        g.player.pause();
        if (fromBeginning)
            g.player.seek(0);
        g.player.set_output(out::Mode::Preview);
        apply_key();
        g.player.play();
        update_focusability();
    }

    void on_loaded(Loaded* raw) {
        std::unique_ptr<Loaded> r(raw);
        if (r->seq != g.loadSeq)
            return;
        g.loading = false;
        const SongAction action = g.loadAction;
        g.loadAction = SongAction::Load;
        if (!r->error.empty() || !r->song) {
            if (!r->error.empty())
                say("[Load] Error in %s: %s", narrow(r->path.filename().wstring()).c_str(), r->error.c_str());
            show_song();
            return;
        }
        const bool keep = r->keep >= 0;
        const bool was = keep && playing();
        g.song = r->song;
        g.player.load(g.song, keep ? static_cast<int64_t>(static_cast<double>(r->keep) / 1e9 * g.song->length) : 0);
        if (!keep) {
            g.loopA = g.loopB = -1;
            if (g.loopMode == 2)
                g.loopMode = 0;
        }
        apply_loop();
        show_tracks(keep);
        if (was)
            g.player.play();
        if (!keep)
            g.freshSong = true;
        show_song();
        show_time(true);
        if (g.song->skipped)
            say("[Performance] Skipped %s note events.", narrow(thousands(g.song->skipped)).c_str());
        if (keep) {
            say("[LEGIT] Song rebuilt in %.1f ms", r->ms);
            return;
        }
        for (size_t i = 0; i < g.song->tracks.size(); ++i)
            if (g.song->tracks[i].drums)
                say("[DRUMS] Track #%zu \"%s\" looks like drums, muted it", i + 1, g.song->tracks[i].name.c_str());
        say("[Load] Loaded: %s (%s notes, %s) in %.1f ms", narrow(r->path.filename().wstring()).c_str(),
            narrow(thousands(g.song->notes)).c_str(), narrow(fmt_time(g.song->length)).c_str(), r->ms);
        if (g.song->peakNotesPerSec >= 2000 && cfg().playback.batchMs < 0)
            say("[Load] Black MIDI: %s notes/s at its peak. Keys go out in %d ms batches as fast as the game takes them, repeats on a key merge past that.",
                narrow(thousands(static_cast<uint64_t>(g.song->peakNotesPerSec))).c_str(), g.player.batching());
        if (cfg().playback.autoVolume)
            g.player.recalibrate();
        if (action == SongAction::Preview && !live::active())
            start_preview();
        else if (action == SongAction::Play && !live::active())
            start_playing(false);
    }

    void load_selected() {
        int sel = selected();
        if (sel < 0 || g.items[sel].folder) {
            say("[Load] No MIDI file selected.");
            return;
        }
        open_song(g.items[sel].path);
    }

    bool live_blocks() {
        if (!live::active())
            return false;
        MessageBoxW(g.wnd, ui::tr(L"Auto controls are disabled while MIDI input is active.", L"Остановите живой MIDI-вход, чтобы управлять автовоспроизведением."), ui::tr(L"Info", L"Информация"), MB_OK | MB_ICONINFORMATION);
        return true;
    }

    bool need_song() {
        if (g.song)
            return true;
        MessageBoxW(g.wnd, g.loading ? ui::tr(L"The song is still loading.", L"Трек ещё загружается.") : ui::tr(L"Please load a track first.", L"Сначала загрузите трек."), L"MIDI++", MB_OK | MB_ICONINFORMATION);
        return false;
    }

    void begin_output() {
        if (cfg().playback.output == out::Mode::MidiConnect && !g.connectBegun) {
            out::sink(out::Mode::MidiConnect).begin();
            g.connectBegun = true;
        }
        else if (cfg().playback.output != out::Mode::MidiConnect && g.connectBegun) {
            out::sink(out::Mode::MidiConnect).end();
            g.connectBegun = false;
        }
        g.player.set_output(cfg().playback.output);
    }

    void start_playing(bool restart) {
        const bool fromPreview = preview_mode();
        if (fromPreview) {
            g.player.pause();
            restart = true;
        }
        aim("Playing");
        begin_output();
        if (fromPreview)
            apply_key();
        if ((g.freshSong || restart) && cfg().auto_transpose.ENABLED && cfg().playback.output == midi::OutputMode::Keys) {
            int want = suggest_transpose();
            int diff = want - g.gameTranspose;
            if (diff) {
                say("Suggested Transposition: %d, adjusting by %d steps.", want, diff);
                g.player.transpose(diff);
                g.gameTranspose = want;
            }
            apply_key();
        }
        g.freshSong = false;
        if (restart)
            g.player.restart();
        else
            g.player.play();
        update_focusability();
    }

    void play_cue(SongCue kind) {
        if (!g.song || g.loading || live::active() || (kind == SongCue::Repeat && playing()))
            return;
        if (!preview_mode()) {
            aim("Playing MIDI fragment");
            begin_output();
            apply_key();
        }
        if (!g.player.play_cue(kind))
            say("%s", narrow(ui::tr(L"[Cue] No active notes in this fragment.", L"[Фрагмент] Здесь нет нот на активных дорожках.")).c_str());
        update_focusability();
        show_time(true);
    }

    void play_pause() {
        if (live_blocks() || !need_song())
            return;
        if (playing() && !preview_mode()) {
            g.player.pause(true);
            say("[PLAYBACK] Paused");
            update_focusability();
            return;
        }
        if (g.loading)
            return;
        start_playing(false);
        say("[PLAYBACK] Playing");
    }

    void toggle_preview() {
        if (live_blocks() || g.loading)
            return;
        if (preview_mode() && (playing() || g.player.cue_playing())) {
            g.player.pause(true);
            update_focusability();
            return;
        }
        const int sel = selected();
        if (sel >= 0 && !g.items[sel].folder && (!g.song || g.song->path != g.items[sel].path)) {
            open_song(g.items[sel].path, SongAction::Preview);
        }
        else if (need_song())
            start_preview(!preview_mode());
    }

    void emergency_stop() {
        g.loadAction = SongAction::Load;
        g.player.pause();
        stop_live(true);
        {
            input::Batch b(true);
            out::sink(out::Mode::Keys).reset(b);
            out::sink(out::Mode::MidiConnect).reset(b);
        }
        say("[EMERGENCY] Stopped playback and live input, released every key.");
        update_focusability();
    }

    void step_song(int dir, bool random) {
        const int selection = selected();
        const Item* item = selection < 0 ? nullptr : &g.items[selection];
        fs::path current, folder = kLibrary;
        if (g.song && (random || !item)) {
            current = g.song->path;
            folder = current.parent_path();
        }
        else if (item && item->folder) {
            folder = item->path;
        }
        else if (item) {
            current = item->path;
            folder = current.parent_path();
        }
        auto files = playlist_tracks(folder);
        std::erase_if(files, [](const Item* candidate) { return !matches_search(candidate->path); });
        if (files.empty())
            return;
        const Item* next = files.front();
        if (random) {
            static std::mt19937 rng(std::random_device{}());
            if (files.size() > 1)
                do next = files[std::uniform_int_distribution<size_t>(0, files.size() - 1)(rng)]; while (next->path == current);
        }
        else {
            auto it = std::find_if(files.begin(), files.end(), [&](const Item* file) { return file->path == current; });
            if (it == files.end())
                next = dir > 0 ? files.front() : files.back();
            else if (dir > 0)
                next = (it + 1 == files.end()) ? files.front() : *(it + 1);
            else
                next = it == files.begin() ? files.back() : *(it - 1);
        }
        reveal_folder(folder);
        fill_list(next->path);
        const bool preview = preview_mode() || g.loadAction == SongAction::Preview;
        open_song(next->path, preview ? SongAction::Preview : SongAction::Play);
    }

    void set_toggle(int id) {
        auto& p = cfg().playback;
        switch (id) {
        case ID_BTN_88KEY:
            p.keys88 = !p.keys88;
            say("[88-KEY MODE] %s", p.keys88 ? "Enabled (notes outside the 61 keys use ctrl+key, only for games that support it)" : "Disabled");
            break;
        case ID_BTN_VOLADJ:
            p.autoVolume = !p.autoVolume;
            if (p.autoVolume)
                say("[AUTOVOL] On. Initial=%d%% Step=%d%% Max=%d%%", cfg().volume.INITIAL_VOLUME, cfg().volume.VOLUME_STEP, cfg().volume.MAX_VOLUME);
            else
                say("[AUTOVOL] Off.");
            break;
        case ID_BTN_VELOCITY:
            p.velocityKeys = !p.velocityKeys;
            say("[VELOCITY KEY] %s", p.velocityKeys ? "Enabled (ALT+key combos in use)" : "Disabled");
            break;
        case ID_BTN_TRANSPOSEOUT:
            p.outOfRange = !p.outOfRange;
            say("[TRANSPOSE] Out of range notes %s", p.outOfRange ? "move into range" : "are dropped");
            break;
        case ID_BTN_OUTPUT:
            if (p.output == midi::OutputMode::Keys && !p.typedKeys) {
                p.typedKeys = true;
            }
            else if (p.output == midi::OutputMode::Keys) {
                p.output = midi::OutputMode::MidiConnect;
                p.typedKeys = false;
            }
            else {
                p.output = midi::OutputMode::Keys;
            }
            SetDlgItemTextW(g.wnd, ID_BTN_OUTPUT, output_label());
            say("[OUTPUT] %s", p.output == midi::OutputMode::MidiConnect ? "Autoplayer sends MidiConnect numpad codes"
                : p.typedKeys ? "Keys follow the characters of the game window's keyboard layout (for apps that read text)"
                : "Keys are sent by position like a US keyboard (Roblox)");
            if (!preview_mode()) {
                if (playing())
                    begin_output();
                else
                    g.player.set_output(p.output);
            }
            break;
        default:
            return;
        }
        out::reload();
        if (playing())
            g.player.release();
        else
            live::resync();
        if (id == ID_BTN_VOLADJ && p.autoVolume) {
            if (live::active()) {
                aim("Volume calibration");
                out::calibrate_volume();
            }
            else if (g.song)
                g.player.recalibrate();
        }
        refresh_piano_keys();
        redraw(id);
        save_config();
    }

    void sustain_menu(HWND wnd) {
        auto& p = cfg().playback;
        auto& h = cfg().hotkeys;
        static const struct { midi::SustainMode mode; const wchar_t* text; } modes[] = {
            { midi::SustainMode::Ignore, ui::tr(L"Off (ignore the pedal)", L"Выкл. (игнорировать педаль)") },
            { midi::SustainMode::Down, ui::tr(L"Pedal: hold the sustain key while the pedal is down", L"Педаль: удерживать клавишу сустейна при нажатии педали") },
            { midi::SustainMode::Up, ui::tr(L"Inverted: hold the sustain key while the pedal is up", L"Инверсия: удерживать клавишу сустейна, когда педаль отпущена") },
            { midi::SustainMode::Hold, ui::tr(L"Hold notes: keep the keys down while the pedal is down", L"Держать ноты, пока нажата педаль") },
            { midi::SustainMode::Always, ui::tr(L"Always: hold the sustain key the whole song", L"Удерживать сустейн весь трек") },
        };
        static const struct { const char* vk; const wchar_t* text; } keys[] = {
            { "VK_SPACE", L"Space" }, { "VK_RETURN", L"Enter" }, { "VK_TAB", L"Tab" }, { "VK_BACK", L"Backspace" },
        };
        HMENU menu = CreatePopupMenu();
        HMENU sub = CreatePopupMenu();
        for (UINT i = 0; i < 5; ++i)
            AppendMenuW(menu, MF_STRING, 1 + i, modes[i].text);
        const int vk = input::parse_vk(h.SUSTAIN_KEY);
        int keyAt = -1;
        for (UINT i = 0; i < 4; ++i) {
            AppendMenuW(sub, MF_STRING, 100 + i, keys[i].text);
            if (input::parse_vk(keys[i].vk) == vk)
                keyAt = static_cast<int>(i);
        }
        if (keyAt < 0) {
            AppendMenuW(sub, MF_STRING, 104, widen(input::key_label(h.SUSTAIN_KEY)).c_str());
            keyAt = 4;
        }
        for (UINT i = 0; i < 5; ++i)
            if (modes[i].mode == p.sustain)
                CheckMenuRadioItem(menu, 1, 5, 1 + i, MF_BYCOMMAND);
        CheckMenuRadioItem(sub, 100, 104, 100 + static_cast<UINT>(keyAt), MF_BYCOMMAND);
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (p.sostenuto ? MF_CHECKED : 0), 6, ui::tr(L"Sostenuto pedal (CC66) holds the notes that are down", L"Состенуто (CC66) удерживает уже нажатые ноты"));
        AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), ui::tr(L"Sustain key", L"Клавиша сустейна"));
        RECT r{};
        GetWindowRect(GetDlgItem(wnd, ID_BTN_SUSTAIN), &r);
        if (!(GetWindowLongW(wnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE))
            SetForegroundWindow(wnd);
        const int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_LEFTALIGN | TPM_TOPALIGN, r.left, r.bottom, 0, wnd, nullptr);
        PostMessageW(wnd, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (cmd >= 1 && cmd <= 5)
            p.sustain = modes[cmd - 1].mode;
        else if (cmd == 6)
            p.sostenuto = !p.sostenuto;
        else if (cmd >= 100 && cmd < 104)
            h.SUSTAIN_KEY = keys[cmd - 100].vk;
        else
            return;
        SetDlgItemTextW(wnd, ID_BTN_SUSTAIN, sustain_label());
        out::reload(false);
        redraw(ID_BTN_SUSTAIN);
        save_config();
        const std::string key = input::key_label(h.SUSTAIN_KEY);
        if (cmd == 6) {
            say("[SUSTAIN] Sostenuto pedal %s", p.sostenuto ? "on, CC66 holds the notes that are down when it goes down" : "off");
            return;
        }
        switch (p.sustain) {
        case midi::SustainMode::Down: say("[SUSTAIN] The pedal holds %s (cutoff %d)", key.c_str(), p.sustainCutoff); break;
        case midi::SustainMode::Up: say("[SUSTAIN] Inverted, %s is held while the pedal is up (cutoff %d)", key.c_str(), p.sustainCutoff); break;
        case midi::SustainMode::Hold: say("[SUSTAIN] Hold notes, keys stay down while the pedal is down (cutoff %d)", p.sustainCutoff); break;
        case midi::SustainMode::Always: say("[SUSTAIN] %s is held the whole song", key.c_str()); break;
        default: say("[SUSTAIN] Off, the pedal is ignored"); break;
        }
    }

    void on_legit_apply() {
        const auto& l = cfg().legit;
        if (l.preset == midi::PerformancePreset::Manual)
            say("[LEGIT] On: timing %.0f%%, skip %.0f%%, pauses %.0f%% (%.0f-%.0f ms)", l.TIMING_VARIATION * 100, l.NOTE_SKIP_CHANCE * 100,
                l.EXTRA_DELAY_CHANCE * 100, l.EXTRA_DELAY_MIN * 1000, l.EXTRA_DELAY_MAX * 1000);
        else
            say("[Performance] %s", narrow(PerformancePresetLabel(l.preset)).c_str());
        save_config();
        redraw(ID_BTN_LEGIT);
        if (g.loading) {
            open_song(g.loadingPath, g.loadAction, g.loadingKeep);
        }
        else if (g.song) {
            int64_t pos = std::max<int64_t>(0, g.player.position());
            double frac = std::clamp(static_cast<double>(pos) / std::max<int64_t>(1, g.song->length), 0.0, 1.0);
            open_song(g.song->path, SongAction::Load, static_cast<int64_t>(frac * 1e9));
        }
    }

    void target_left() {
        if (preview_mode() && !live::active())
            return;
        HWND t = input::target();
        if (!t || !input::guard() || input::target_in_front())
            return;
        input::focus_lost();
        if (!IsWindow(t)) {
            input::set_target(nullptr);
            say("[Keys] The game window closed.");
            if (playing() || g.player.cue_playing())
                g.player.pause();
            update_focusability();
            return;
        }
        if (ours(root(GetForegroundWindow()))) {
            if (!g.awayNoted && (playing() || live::active()))
                say("[Keys] MIDI++ is in front, the song keeps going and keys resume when %s is back in front.", window_title(t).c_str());
            g.awayNoted = true;
            return;
        }
        if (playing() || g.player.cue_playing()) {
            g.player.pause();
            say("[PLAYBACK] Paused, %s is not in front. Press %s in the game to go on.", window_title(t).c_str(),
                input::key_label(cfg().hotkeys.PLAY_PAUSE_KEY).c_str());
            update_focusability();
        }
    }

    void CALLBACK on_foreground(HWINEVENTHOOK, DWORD, HWND hwnd, LONG idObject, LONG, DWORD, DWORD) {
        if (idObject != OBJID_WINDOW || !hwnd)
            return;
        HWND r = root(hwnd);
        if (!ours(r))
            g.lastExternal = r;
        target_left();
    }

    void hotkey_loop() {
        const auto& h = cfg().hotkeys;
        const int vks[4] = { input::parse_vk(h.PLAY_PAUSE_KEY), input::parse_vk(h.REWIND_KEY), input::parse_vk(h.SKIP_KEY),
            input::parse_vk(h.EMERGENCY_EXIT_KEY) };
        bool was[4] = {};
        while (!g.quit.load()) {
            for (int i = 0; i < 4; ++i) {
                bool down = vks[i] && (GetAsyncKeyState(vks[i]) & 0x8000);
                if (down && !was[i])
                    PostMessageW(g.wnd, WM_APP_HOTKEY, i, 0);
                was[i] = down;
            }
            Sleep(10);
        }
    }

    void localize_main() {
        for (const Caption& item : g.captions)
            SetWindowTextW(item.control, ui::tr(item.english, item.russian));

        const bool playingNow = playing();
        const bool preview = preview_mode();
        SetDlgItemTextW(g.wnd, ID_BTN_PLAY, play_label(playingNow && !preview));
        SetDlgItemTextW(g.wnd, ID_BTN_PREVIEW, preview_label(playingNow && preview));
        SetDlgItemTextW(g.wnd, ID_BTN_COMPACT, compact_label());
        SetDlgItemTextW(g.wnd, ID_BTN_LANGUAGE, (std::wstring(ui::languages[ui::language()].label) + L" ▾").c_str());
        SetDlgItemTextW(g.wnd, ID_BTN_TOGGLE_LOG, section_toggle_label(ID_BTN_TOGGLE_LOG));
        SetDlgItemTextW(g.wnd, ID_BTN_TOGGLE_PIANO, section_toggle_label(ID_BTN_TOGGLE_PIANO));
        SetDlgItemTextW(g.wnd, ID_BTN_STOP, stop_label().c_str());
        SetDlgItemTextW(g.wnd, ID_BTN_OUTPUT, output_label());
        SetDlgItemTextW(g.wnd, ID_BTN_SUSTAIN, sustain_label());
        SetDlgItemTextW(g.wnd, ID_BTN_IMPORT_FOLDER, g.importer.joinable()
            ? ui::tr(L"Importing...", L"Импорт…") : ui::tr(L"Import folder", L"Из папки"));
        SendMessageW(g.search, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(ui::tr(L"Find tracks or folders", L"Поиск треков и папок")));
        SetWindowTextW(g.seek.hwnd(), ui::tr(L"Playback position", L"Позиция воспроизведения"));
        SetWindowTextW(g.previewVolume.hwnd(), ui::tr(L"Preview volume", L"Громкость прослушивания"));
        SetWindowTextW(g.cutoff.hwnd(), ui::tr(L"Sustain cutoff", L"Порог сустейна"));
        SetWindowTextW(g.opacity.hwnd(), ui::tr(L"Window opacity", L"Прозрачность окна"));

        auto add = [](HWND c, const wchar_t* label) {
            SendMessageW(c, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
        };
        const auto& c = cfg();
        SendMessageW(g.sortCombo, CB_RESETCONTENT, 0, 0);
        for (const wchar_t* label : { ui::tr(L"Name (A-Z)", L"Имя (А–Я)"), ui::tr(L"Name (Z-A)", L"Имя (Я–А)"),
            ui::tr(L"Date (Old-New)", L"Сначала старые"), ui::tr(L"Date (New-Old)", L"Сначала новые") })
            add(g.sortCombo, label);
        SendMessageW(g.sortCombo, CB_SETCURSEL, c.ui.sortMode, 0);

        SendMessageW(g.batchCombo, CB_RESETCONTENT, 0, 0);
        for (int i = 0; i < static_cast<int>(std::size(kBatchMs)); ++i) {
            std::wstring label = ui::tr(L"Key batching: ", L"Группировка: ");
            if (kBatchMs[i] > 0)
                label += std::to_wstring(kBatchMs[i]) + ui::tr(L" ms", L" мс");
            else
                label += kBatchMs[i] == 0 ? ui::tr(L"off", L"выкл.") : ui::tr(L"auto", L"авто");
            add(g.batchCombo, label.c_str());
            if (c.playback.batchMs == kBatchMs[i])
                SendMessageW(g.batchCombo, CB_SETCURSEL, i, 0);
        }

        SendMessageW(g.chanCombo, CB_RESETCONTENT, 0, 0);
        add(g.chanCombo, ui::tr(L"All Channels", L"Все каналы"));
        for (int ch = 1; ch <= 16; ++ch)
            add(g.chanCombo, (ui::tr(L"Channel ", L"Канал ") + std::to_wstring(ch)).c_str());
        SendMessageW(g.chanCombo, CB_SETCURSEL, c.ui.midiChannel + 1, 0);
        fill_curves();
        if (g.devices.empty()) {
            SendMessageW(g.devCombo, CB_RESETCONTENT, 0, 0);
            add(g.devCombo, ui::tr(L"No MIDI input devices", L"Нет MIDI-устройств"));
            SendMessageW(g.devCombo, CB_SETCURSEL, 0, 0);
        }
        show_song();
        show_status();
        layout();
        RedrawWindow(g.wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        EnumThreadWindows(GetCurrentThreadId(), [](HWND w, LPARAM owner) -> BOOL {
            if (GetWindow(w, GW_OWNER) == reinterpret_cast<HWND>(owner))
                SendMessageW(w, ui::kLanguageChanged, 0, 0);
            return TRUE;
        }, reinterpret_cast<LPARAM>(g.wnd));
    }

    void language_menu() {
        HMENU menu = CreatePopupMenu();
        if (!menu)
            return;
        for (size_t i = 0; i < ui::languages.size(); ++i)
            AppendMenuW(menu, MF_STRING, i + 1, ui::languages[i].name);
        CheckMenuRadioItem(menu, 1, static_cast<UINT>(ui::languages.size()),
            static_cast<UINT>(ui::language() + 1), MF_BYCOMMAND);
        RECT button{};
        GetWindowRect(GetDlgItem(g.wnd, ID_BTN_LANGUAGE), &button);
        const int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTALIGN, button.right, button.bottom, 0, g.wnd, nullptr);
        DestroyMenu(menu);
        if (choice > 0 && static_cast<size_t>(choice) <= ui::languages.size() &&
            static_cast<size_t>(choice - 1) != ui::language()) {
            const auto index = static_cast<size_t>(choice - 1);
            ui::set_language(index);
            cfg().ui.language = ui::languages[index].code;
            localize_main();
            save_config();
        }
    }

    void create_controls(HWND wnd) {
        g.wnd = wnd;
        INITCOMMONCONTROLSEX icex{ sizeof(icex), ICC_STANDARD_CLASSES | ICC_TAB_CLASSES };
        InitCommonControlsEx(&icex);
        const auto& c = cfg();
        constexpr DWORD comboStyle = CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP;

        g.search = control(L"edit", L"", ES_AUTOHSCROLL | WS_TABSTOP, ID_SEARCH);
        g.sortCombo = control(L"combobox", nullptr, comboStyle, ID_CB_SORT);
        button(L"Refresh", L"Обновить", ID_BTN_REFRESH);
        button(L"+ MIDI", ID_BTN_IMPORT_SONG);
        button(L"+ Playlist", L"+ Плейлист", ID_BTN_NEW_PLAYLIST);
        button(L"", ID_BTN_IMPORT_FOLDER);
        g.list = control(L"listbox", nullptr,
            LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | WS_TABSTOP, ID_LB_MIDI);
        SetWindowSubclass(g.list, list_proc, 0, 0);
        button(L"Prev", L"Назад", ID_BTN_PREV);
        button(L"Next", L"Далее", ID_BTN_NEXT);
        button(L"Shuffle", L"Случайно", ID_CHK_SHUFFLE);
        button(L"Loop", L"Повтор", ID_BTN_LOOP);
        button(L"", ID_BTN_COMPACT);
        button(L"", ID_BTN_PREVIEW);
        button(L"EN / RU", ID_BTN_LANGUAGE);
        button(L"Intro", L"Вступление", ID_BTN_INTRO);
        button(L"Replay note / chord", L"Повтор ноты / аккорда", ID_BTN_REPEAT_NOTE);
        button(L"Ending", L"Финал", ID_BTN_ENDING);
        button(L"Fade out", L"Затухание", ID_BTN_FADE);

        g.lcd.create(wnd);
        button(L"Load", L"Загрузить", ID_BTN_LOAD);
        button(L"", ID_BTN_PLAY);
        button(L"Restart", L"С начала", ID_BTN_RESTART);
        button(L"-10s", L"−10 с", ID_BTN_REW);
        button(L"+10s", L"+10 с", ID_BTN_SKIP);
        g.tempoLabel = control(L"static", L"", SS_RIGHT | SS_CENTERIMAGE);
        caption(g.tempoLabel, L"Tempo", L"Темп");
        button(L"-", ID_BTN_SPEEDDN);
        g.speed = control(L"static", L"1.00x", SS_CENTER | SS_CENTERIMAGE);
        button(L"+", ID_BTN_SPEEDUP);
        g.keyLabel = control(L"static", L"", SS_RIGHT | SS_CENTERIMAGE);
        caption(g.keyLabel, L"Key", L"Тон");
        button(L"-", ID_BTN_KEYDN);
        g.keyValue = control(L"static", L"0", SS_CENTER | SS_CENTERIMAGE);
        button(L"+", ID_BTN_KEYUP);
        g.visual.create(wnd);
        g.seek.create(wnd, ID_SEEK, L"Playback position", 0, 10000, 0);
        g.previewVolumeLabel = control(L"static", L"", SS_LEFT | SS_CENTERIMAGE);
        caption(g.previewVolumeLabel, L"Preview vol.", L"Громк. аудио");
        g.previewVolume.create(wnd, ID_SLIDER_PREVIEW_VOLUME, L"Preview volume", 0,
            midi::UISettings::maxPreviewVolume, c.ui.previewVolume);
        g.previewVolumeValue = control(L"static", (std::to_wstring(c.ui.previewVolume) + L"%").c_str(), SS_CENTER | SS_CENTERIMAGE);

        button(output_label(), ID_BTN_OUTPUT);
        button(L"88-Key", L"88 клав.", ID_BTN_88KEY);
        button(L"OutRange", L"Октавы", ID_BTN_TRANSPOSEOUT);
        button(L"Velocity", L"Динамика", ID_BTN_VELOCITY);
        g.curveCombo = control(L"combobox", nullptr, comboStyle, ID_CB_VELOCITY_CURVE);
        button(L"Edit", L"Правка", ID_BTN_VLCURVE);
        button(sustain_label(), ID_BTN_SUSTAIN);
        g.cutoff.create(wnd, ID_SLIDER_SUSTAIN, L"Sustain cutoff", 0, 127, c.playback.sustainCutoff);
        g.cutoffValue = control(L"static", std::to_wstring(c.playback.sustainCutoff).c_str(), SS_CENTER | SS_CENTERIMAGE);
        button(L"AutoVol", L"Автогромк.", ID_BTN_VOLADJ);
        g.batchCombo = control(L"combobox", nullptr, comboStyle, ID_CB_BATCH);
        button(L"Style…", L"Манера…", ID_BTN_LEGIT);
        button(L"Transpose", L"Тональность", ID_BTN_TRANSPOSE);

        g.devCombo = control(L"combobox", nullptr, comboStyle, ID_CB_MIDIDEV);
        g.chanCombo = control(L"combobox", nullptr, comboStyle, ID_CB_MIDICH);
        button(L"Midi2Key", ID_BTN_MIDI2QWERTY);
        button(L"MidiConnect", ID_BTN_MIDICONNECT);
        button(L"Refresh MIDI", L"Обновить MIDI", ID_BTN_REFRESH_MIDI);
        g.latency = control(L"static", L"Live input off", SS_CENTER | SS_CENTERIMAGE);

        button(L"Game window only", L"Только окно игры", ID_CHK_GAME);
        button(L"On top", L"Поверх окон", ID_CHK_TOP);
        button(L"Dark mode", L"Тёмная тема", ID_CHK_DARK);
        g.opacityLabel = control(L"static", L"", SS_LEFT | SS_CENTERIMAGE);
        caption(g.opacityLabel, L"Opacity", L"Прозрачность");
        g.opacity.create(wnd, ID_SLIDER_OPACITY, L"Window opacity", 100, 255, c.ui.opacity);
        button(L"Open MIDI folder", L"Открыть папку MIDI", ID_BTN_FOLDER);
        button(L"", ID_BTN_STOP);

        g.tracks.Create(wnd, 0, 0, 100, 100);
        g.tracks.SetOnChange(apply_tracks);
        g.piano.create(wnd);
        g.log = control(L"edit", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, ID_EDIT_LOG);
        SendMessageW(g.log, EM_SETLIMITTEXT, 0, 0);
        button(L"Clear log", L"Очистить журнал", ID_BTN_CLEARLOG);
        g.logTip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX,
            CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, wnd, nullptr, g.inst, nullptr);
        if (g.logTip) {
            TOOLINFOW tool{ sizeof(tool) };
            tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
            tool.hwnd = wnd;
            tool.uId = reinterpret_cast<UINT_PTR>(GetDlgItem(wnd, ID_BTN_CLEARLOG));
            tool.lpszText = LPSTR_TEXTCALLBACKW;
            SendMessageW(g.logTip, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
        }
        button(L"", ID_BTN_TOGGLE_LOG);
        button(L"", ID_BTN_TOGGLE_PIANO);
        g.status.create(wnd);

        apply_fonts();
        apply_theme();
        fill_devices();
        refresh_list();
        g.libraryWatch = watch_folder(kLibrary);
        refresh_piano_keys();
        localize_main();
        show_speed();
        SetWindowPos(wnd, c.ui.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        SetLayeredWindowAttributes(wnd, 0, static_cast<BYTE>(c.ui.opacity), LWA_ALPHA);
        SetTimer(wnd, IDT_FRAME, 16, nullptr);
        SetTimer(wnd, IDT_STATS, 500, nullptr);
        SetTimer(wnd, IDT_LIBRARY, 750, nullptr);
    }

    void on_command(HWND wnd, int id, int code) {
        auto& c = cfg();
        switch (id) {
        case ID_BTN_LANGUAGE:
            language_menu();
            break;
        case ID_SEARCH:
            if (code == EN_CHANGE)
                fill_list();
            break;
        case ID_CB_SORT:
            if (code == CBN_SELCHANGE) {
                c.ui.sortMode = static_cast<int>(SendMessageW(g.sortCombo, CB_GETCURSEL, 0, 0));
                refresh_list();
                save_config();
            }
            break;
        case ID_BTN_REFRESH:
            refresh_list();
            g.sourceUpdatePending = true;
            std::erase_if(g.sourceWatches, [](const auto& watch) { return watch.second == INVALID_HANDLE_VALUE; });
            break;
        case ID_BTN_NEW_PLAYLIST:
            new_playlist(kLibrary);
            break;
        case ID_BTN_IMPORT_FOLDER:
            start_import();
            break;
        case ID_BTN_IMPORT_SONG: {
            const int index = selected();
            const fs::path folder = index < 0 ? kLibrary
                : g.items[index].folder ? g.items[index].path : g.items[index].path.parent_path();
            import_song(folder);
            break;
        }
        case ID_LB_MIDI:
            if (code == LBN_DBLCLK) {
                int sel = selected();
                if (sel < 0)
                    break;
                if (g.items[sel].folder) {
                    toggle_folder(g.items[sel].path);
                }
                else {
                    open_song(g.items[sel].path);
                }
            }
            break;
        case ID_BTN_PREV:
            step_song(-1, false);
            break;
        case ID_BTN_NEXT:
            step_song(1, false);
            break;
        case ID_CHK_SHUFFLE:
            g.shuffle = !g.shuffle;
            redraw(id);
            break;
        case ID_SEEK:
            if (code == ui::kSliderCommit && g.song) {
                g.player.seek(static_cast<int64_t>(g.seek.value() / 10000.0 * g.song->length));
                show_time(true);
            }
            else if (code == ui::kSliderChange) {
                show_time(true);
            }
            break;
        case ID_SLIDER_PREVIEW_VOLUME:
            if (code == ui::kSliderChange || code == ui::kSliderCommit || code == ui::kSliderCancel) {
                const int percent = g.previewVolume.value();
                g.player.set_preview_volume(percent);
                SetWindowTextW(g.previewVolumeValue, (std::to_wstring(percent) + L"%").c_str());
                if (code == ui::kSliderCommit) {
                    c.ui.previewVolume = percent;
                    save_config();
                }
            }
            break;
        case ID_BTN_LOAD:
            load_selected();
            break;
        case ID_BTN_PLAY:
            play_pause();
            break;
        case ID_BTN_PREVIEW:
            toggle_preview();
            break;
        case ID_BTN_INTRO:
            play_cue(SongCue::Intro);
            break;
        case ID_BTN_REPEAT_NOTE:
            play_cue(SongCue::Repeat);
            break;
        case ID_BTN_ENDING:
            play_cue(SongCue::Ending);
            break;
        case ID_BTN_FADE:
            play_cue(SongCue::Fade);
            break;
        case ID_BTN_RESTART:
            if (live_blocks() || !need_song() || g.loading)
                break;
            if (preview_mode())
                g.player.restart();
            else
                start_playing(true);
            say("[RESTART] Done.");
            break;
        case ID_BTN_SKIP:
        case ID_BTN_REW:
            if (live_blocks() || !need_song())
                break;
            g.player.skip(id == ID_BTN_SKIP ? 10'000'000'000 : -10'000'000'000);
            show_time(true);
            break;
        case ID_BTN_KEYUP:
        case ID_BTN_KEYDN: {
            g.key = std::clamp(g.key + (id == ID_BTN_KEYUP ? 1 : -1), -24, 24);
            apply_key();
            show_key();
            say("[KEY] %+d semitones", g.key);
            break;
        }
        case ID_BTN_SPEEDUP:
        case ID_BTN_SPEEDDN: {
            if (live_blocks() || !need_song())
                break;
            double s = g.player.speed() * (id == ID_BTN_SPEEDUP ? 1.1 : 1.0 / 1.1);
            s = std::clamp(s, 0.25, 2.0);
            if (std::fabs(s - 1.0) < 0.05)
                s = 1.0;
            g.player.set_speed(s);
            show_speed();
            break;
        }
        case ID_BTN_OUTPUT:
        case ID_BTN_88KEY:
        case ID_BTN_TRANSPOSEOUT:
        case ID_BTN_VELOCITY:
        case ID_BTN_VOLADJ:
            set_toggle(id);
            break;
        case ID_BTN_SUSTAIN:
            sustain_menu(wnd);
            break;
        case ID_BTN_LOOP:
            loop_menu(wnd);
            break;
        case ID_BTN_COMPACT:
            set_compact(!g.compact);
            c.ui.compact = g.compact;
            save_config();
            break;
        case ID_CB_VELOCITY_CURVE:
            if (code == CBN_DROPDOWN) {
                fill_curves();
            }
            else if (code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(g.curveCombo, CB_GETCURSEL, 0, 0));
                c.playback.velocityCurveIndex = std::max(0, sel);
                c.playback.velocityCurve = sel < 5 ? static_cast<midi::VelocityCurveType>(sel) : midi::VelocityCurveType::Custom;
                out::reload(false);
                save_config();
            }
            break;
        case ID_BTN_VLCURVE: {
            auto* editor = new VelocityCurveEditor();
            if (!editor->Create(wnd, c.playback.velocityCurveIndex, [](int index) {
                    auto& p = cfg().playback;
                    p.velocityCurveIndex = index;
                    p.velocityCurve = midi::VelocityCurveType::Custom;
                    fill_curves();
                    out::reload(false);
                    save_config();
                    say("[VELOCITY] Saved curve \"%s\", playing with it now", p.customVelocityCurves[static_cast<size_t>(index - 5)].name.c_str());
                }))
                delete editor;
            break;
        }
        case ID_CB_BATCH:
            if (code == CBN_SELCHANGE) {
                int sel = std::clamp(static_cast<int>(SendMessageW(g.batchCombo, CB_GETCURSEL, 0, 0)), 0, 6);
                c.playback.batchMs = kBatchMs[sel];
                g.player.set_batching(c.playback.batchMs);
                save_config();
                show_status();
            }
            break;
        case ID_BTN_LEGIT:
            ShowLegitWindow(wnd, nullptr, on_legit_apply);
            break;
        case ID_BTN_TRANSPOSE:
            if (!need_song())
                break;
            {
                const TransposePlan p = plan_transpose();
                wchar_t text[320];
                swprintf_s(text, ui::tr(L"Key: %hs (%.0f%%)\nSuggested transpose: [%d]\nOut of range: %d -> %d\nShift/Ctrl notes: %d -> %d\nSame-key clashes: %d -> %d",
                    L"Тональность: %hs (%.0f%%)\nПредлагаемый сдвиг: [%d]\nНоты вне диапазона: %d → %d\nНоты с Shift/Ctrl: %d → %d\nКонфликты клавиш: %d → %d"),
                    p.key.c_str(), p.keyConfidence * 100.0, p.semitones, p.unshifted.outOfRange, p.outOfRange,
                    p.unshifted.needsModifier, p.needsModifier, p.unshifted.sameKeyCollisions, p.sameKeyCollisions);
                MessageBoxW(wnd, text, ui::tr(L"Transpose Suggestion", L"Рекомендация по транспонированию"), MB_OK | MB_ICONINFORMATION);
            }
            break;
        case ID_CB_MIDIDEV:
            if (code == CBN_DROPDOWN) {
                fill_devices();
            }
            else if (code == CBN_SELCHANGE) {
                if (const live::Device* d = chosen_device()) {
                    c.ui.midiDevice = narrow(d->name);
                    save_config();
                    if (live::active())
                        start_live(live::mode());
                }
            }
            break;
        case ID_CB_MIDICH:
            if (code == CBN_SELCHANGE) {
                c.ui.midiChannel = static_cast<int>(SendMessageW(g.chanCombo, CB_GETCURSEL, 0, 0)) - 1;
                live::set_channel(c.ui.midiChannel);
                save_config();
            }
            break;
        case ID_BTN_MIDI2QWERTY:
            toggle_live(out::Mode::Keys);
            break;
        case ID_BTN_MIDICONNECT:
            toggle_live(out::Mode::MidiConnect);
            break;
        case ID_BTN_REFRESH_MIDI:
            fill_devices();
            say("[MIDI Devices] %zu input device%s", g.devices.size(), g.devices.size() == 1 ? "" : "s");
            break;
        case ID_CHK_GAME:
            c.playback.gameWindowOnly = !c.playback.gameWindowOnly;
            input::set_guard(c.playback.gameWindowOnly);
            redraw(id);
            save_config();
            say("[Keys] %s", c.playback.gameWindowOnly ? "Keys only go to the game window" : "Keys go to whatever window is in front");
            break;
        case ID_CHK_TOP:
            c.ui.alwaysOnTop = !c.ui.alwaysOnTop;
            SetWindowPos(wnd, c.ui.alwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            redraw(id);
            save_config();
            break;
        case ID_CHK_DARK:
            c.ui.darkMode = ui::dark() ? 0 : 1;
            apply_theme();
            save_config();
            break;
        case ID_SLIDER_SUSTAIN:
            c.playback.sustainCutoff = g.cutoff.value();
            SetWindowTextW(g.cutoffValue, std::to_wstring(c.playback.sustainCutoff).c_str());
            out::reload(false);
            if (code == ui::kSliderCommit)
                save_config();
            break;
        case ID_SLIDER_OPACITY:
            c.ui.opacity = std::clamp(g.opacity.value(), 100, 255);
            SetLayeredWindowAttributes(wnd, 0, static_cast<BYTE>(c.ui.opacity), LWA_ALPHA);
            if (code == ui::kSliderCommit)
                save_config();
            break;
        case ID_BTN_FOLDER: {
            std::error_code ec;
            const int sel = selected();
            const fs::path relative = sel < 0 ? kLibrary : g.items[sel].folder ? g.items[sel].path : g.items[sel].path.parent_path();
            const fs::path folder = fs::absolute(relative, ec);
            ShellExecuteW(wnd, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            break;
        }
        case ID_BTN_STOP:
            emergency_stop();
            break;
        case ID_BTN_CLEARLOG:
            SetWindowTextW(g.log, L"");
            break;
        case ID_BTN_TOGGLE_LOG:
        case ID_BTN_TOGGLE_PIANO: {
            bool& collapsed = id == ID_BTN_TOGGLE_LOG ? c.ui.logCollapsed : c.ui.pianoCollapsed;
            collapsed = !collapsed;
            SetDlgItemTextW(wnd, id, section_toggle_label(id));
            place_window(S(880), full_window_height());
            save_config();
            break;
        }
        default:
            break;
        }
    }

    LRESULT CALLBACK wnd_proc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            g.wnd = wnd;
            using DpiFn = UINT(WINAPI*)(HWND);
            auto dpiFor = reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
            if (dpiFor) {
                g.dpi = static_cast<int>(dpiFor(wnd));
            }
            else {
                HDC dc = GetDC(nullptr);
                g.dpi = GetDeviceCaps(dc, LOGPIXELSX);
                ReleaseDC(nullptr, dc);
            }
            create_controls(wnd);
            return 0;
        }
        case WM_SIZE:
            layout();
            return 0;
        case WM_GETMINMAXINFO:
            if (g.compact) {
                auto* limits = reinterpret_cast<MINMAXINFO*>(lp);
                const SIZE min = window_size_for_client(midi::UISettings::minCompactWidth, kCompactHeight);
                const SIZE max = window_size_for_client(midi::UISettings::maxCompactWidth, kCompactHeight);
                limits->ptMinTrackSize = { min.cx, min.cy };
                limits->ptMaxTrackSize = { max.cx, min.cy };
                return 0;
            }
            break;
        case WM_NCHITTEST:
            if (g.compact) {
                const LRESULT hit = DefWindowProcW(wnd, msg, wp, lp);
                switch (hit) {
                case HTTOPLEFT: case HTBOTTOMLEFT: return HTLEFT;
                case HTTOPRIGHT: case HTBOTTOMRIGHT: return HTRIGHT;
                case HTTOP: case HTBOTTOM: return HTBORDER;
                default: return hit;
                }
            }
            break;
        case WM_EXITSIZEMOVE:
            if (g.compact) {
                RECT client{};
                GetClientRect(wnd, &client);
                auto& width = cfg().ui.compactWidth;
                const int current = std::clamp(MulDiv(client.right, 96, g.dpi),
                    midi::UISettings::minCompactWidth, midi::UISettings::maxCompactWidth);
                if (width != current) {
                    width = current;
                    save_config();
                }
            }
            break;
        case WM_DPICHANGED: {
            g.dpi = HIWORD(wp);
            apply_fonts();
            const RECT* r = reinterpret_cast<const RECT*>(lp);
            SetWindowPos(wnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            layout();
            return 0;
        }
        case WM_SETTINGCHANGE:
            if (cfg().ui.darkMode < 0 && lp && !lstrcmpW(reinterpret_cast<LPCWSTR>(lp), L"ImmersiveColorSet"))
                apply_theme();
            break;
        case WM_MOUSEACTIVATE:
            if (GetWindowLongW(wnd, GWL_EXSTYLE) & WS_EX_NOACTIVATE) {
                POINT pt;
                GetCursorPos(&pt);
                ScreenToClient(wnd, &pt);
                if (ChildWindowFromPointEx(wnd, pt, CWP_SKIPINVISIBLE | CWP_SKIPTRANSPARENT) == g.search) {
                    SetForegroundWindow(wnd);
                    return MA_ACTIVATE;
                }
                return MA_NOACTIVATE;
            }
            break;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint(wnd);
            return 0;
        case WM_MEASUREITEM: {
            auto* mis = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (mis->CtlType == ODT_LISTBOX) {
                mis->itemHeight = S(20);
                return TRUE;
            }
            break;
        }
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (dis->CtlType == ODT_LISTBOX) {
                draw_list_item(dis);
                return TRUE;
            }
            if (dis->CtlType == ODT_BUTTON) {
                const int id = static_cast<int>(dis->CtlID);
                COLORREF fill = CLR_INVALID;
                if (id == ID_BTN_STOP)
                    fill = ui::pal().warn;
                else if (id == ID_BTN_OUTPUT && cfg().playback.output == midi::OutputMode::MidiConnect)
                    fill = RGB(255, 190, 90);
                else if (id == ID_BTN_OUTPUT && cfg().playback.typedKeys)
                    fill = ui::pal().solo;
                else if (id == ID_BTN_SUSTAIN && cfg().playback.sustain == midi::SustainMode::Up)
                    fill = ui::pal().solo;
                ui::ButtonIcon icon = ui::ButtonIcon::None;
                if (id == ID_BTN_TOGGLE_LOG || id == ID_BTN_TOGGLE_PIANO) {
                    const bool collapsed = id == ID_BTN_TOGGLE_LOG ? cfg().ui.logCollapsed : cfg().ui.pianoCollapsed;
                    icon = collapsed ? ui::ButtonIcon::ChevronDown : ui::ButtonIcon::ChevronUp;
                }
                else if (id == ID_BTN_CLEARLOG) {
                    icon = ui::ButtonIcon::Brush;
                }
                ui::draw_button(dis, is_on(id), g.dpi, fill, icon, g.tabFocus);
                return TRUE;
            }
            break;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            HWND ctl = reinterpret_cast<HWND>(lp);
            const ui::Palette& p = ui::pal();
            if (ctl == g.log) {
                SetBkColor(hdc, p.logBg);
                SetTextColor(hdc, p.logText);
                return reinterpret_cast<LRESULT>(g.brLog);
            }
            SetBkColor(hdc, p.panel);
            SetTextColor(hdc, ctl == g.tempoLabel || ctl == g.keyLabel || ctl == g.latency || ctl == g.opacityLabel ||
                ctl == g.previewVolumeLabel ? p.subtext : p.text);
            return reinterpret_cast<LRESULT>(g.brPanel);
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = reinterpret_cast<HDC>(wp);
            SetBkColor(hdc, ui::pal().field);
            SetTextColor(hdc, ui::pal().fieldText);
            return reinterpret_cast<LRESULT>(g.brField);
        }
        case WM_COMMAND:
            on_command(wnd, LOWORD(wp), HIWORD(wp));
            return 0;
        case WM_NOTIFY: {
            const auto* header = reinterpret_cast<const NMHDR*>(lp);
            if (header->hwndFrom == g.logTip && header->code == TTN_GETDISPINFOW) {
                auto* tip = reinterpret_cast<NMTTDISPINFOW*>(lp);
                GetWindowTextW(GetDlgItem(wnd, ID_BTN_CLEARLOG), tip->szText, static_cast<int>(std::size(tip->szText)));
                tip->lpszText = tip->szText;
                return 0;
            }
            break;
        }
        case WM_TIMER:
            if (wp == IDT_FRAME) {
                auto now = std::chrono::steady_clock::now();
                double dt = std::chrono::duration<double>(now - g.lastFrame).count();
                g.lastFrame = now;
                auto a = g.player.held(), b = live::held();
                std::array<uint64_t, 2> mask{ a[0] | b[0], a[1] | b[1] };
                g.piano.set_mask(mask);
                g.visual.step(live::active() ? live::hits() : g.player.hits(), mask, dt);
                if (g.liveRows) {
                    g.tracks.Animate(live::channels(), 16, dt);
                }
                else {
                    const Player::Tracks t = g.player.tracks();
                    g.tracks.Animate(t.live.get(), t.count, dt);
                }
                show_time();
                const bool playingToGame = (playing() || g.player.cue_playing()) && !preview_mode();
                if (playingToGame || live::active())
                    input::refresh();
                if (playingToGame && input::target() && input::guard() && !input::target_in_front()) {
                    if (++g.away > 6)
                        target_left();
                }
                else {
                    g.away = 0;
                    if (input::target_in_front())
                        g.awayNoted = false;
                }
                if (g.loading && !g.song) {
                    static int lastPct = -1;
                    int pct = g.loadProgress.load();
                    if (pct != lastPct) {
                        lastPct = pct;
                        std::wstring t = ui::tr(L"Loading ", L"Загрузка ") + g.loadingPath.filename().wstring() + L"... " + std::to_wstring(pct) + L"%";
                        g.lcd.set_text(t, ui::tr(L"Reading the file", L"Чтение файла"));
                    }
                }
            }
            else if (wp == IDT_STATS) {
                show_status();
                update_focusability();
            }
            else if (wp == IDT_LIBRARY) {
                poll_library();
            }
            else if (wp == IDT_DEVICES) {
                KillTimer(wnd, IDT_DEVICES);
                size_t before = g.devices.size();
                fill_devices();
                if (g.devices.size() != before)
                    say("[MIDI Devices] %zu input device%s", g.devices.size(), g.devices.size() == 1 ? "" : "s");
            }
            return 0;
        case WM_DEVICECHANGE:
            if (wp == DBT_DEVNODES_CHANGED || wp == DBT_DEVICEARRIVAL || wp == DBT_DEVICEREMOVECOMPLETE)
                SetTimer(wnd, IDT_DEVICES, 700, nullptr);
            return TRUE;
        case WM_APP_LOG:
            flush_log();
            return 0;
        case WM_APP_LOADED:
            on_loaded(reinterpret_cast<Loaded*>(lp));
            return 0;
        case WM_APP_IMPORTED:
            finish_import();
            return 0;
        case WM_APP_PLAYER:
            if (wp == Player::CueEnded)
                update_focusability();
            else if (wp == Player::Ended && !playing() && !g.player.cue_playing() && static_cast<out::Mode>(lp) == g.player.output()) {
                say("[PLAYBACK] Finished.");
                show_time(true);
                update_focusability();
                if (g.shuffle && !preview_mode() && !live::active() && !g.loading)
                    step_song(1, true);
            }
            return 0;
        case WM_APP_HOTKEY:
            switch (wp) {
            case HK_PLAY: play_pause(); break;
            case HK_REWIND: if (g.song && !live::active()) g.player.skip(-10'000'000'000); break;
            case HK_SKIP: if (g.song && !live::active()) g.player.skip(10'000'000'000); break;
            case HK_STOP: emergency_stop(); break;
            default: break;
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(wnd);
            return 0;
        case WM_DESTROY:
            KillTimer(wnd, IDT_FRAME);
            KillTimer(wnd, IDT_STATS);
            KillTimer(wnd, IDT_LIBRARY);
            if (g.libraryWatch != INVALID_HANDLE_VALUE)
                FindCloseChangeNotification(g.libraryWatch);
            for (const auto& watch : g.sourceWatches)
                if (watch.second != INVALID_HANDLE_VALUE)
                    FindCloseChangeNotification(watch.second);
            g.cancelLoad = true;
            g.cancelImport = true;
            if (g.loader.joinable())
                g.loader.join();
            if (g.importer.joinable())
                g.importer.join();
            stop_live(true);
            g.player.shutdown();
            out::close_preview();
            if (g.connectBegun)
                out::sink(out::Mode::MidiConnect).end();
            input::shutdown();
            save_config();
            PostQuitMessage(0);
            return 0;
        default:
            break;
        }
        return DefWindowProcW(wnd, msg, wp, lp);
    }

    void opt_out_of_throttling() {
        using Fn = BOOL(WINAPI*)(HANDLE, PROCESS_INFORMATION_CLASS, LPVOID, DWORD);
        HMODULE k = GetModuleHandleW(L"kernel32.dll");
        auto fn = k ? reinterpret_cast<Fn>(GetProcAddress(k, "SetProcessInformation")) : nullptr;
        if (!fn)
            return;
        PROCESS_POWER_THROTTLING_STATE s{};
        s.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        s.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
        s.StateMask = 0;
        if (!fn(GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof(s))) {
            s.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
            fn(GetCurrentProcess(), ProcessPowerThrottling, &s, sizeof(s));
        }
    }

    void dpi_aware() {
        using Ctx = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto set = reinterpret_cast<Ctx>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"));
        if (!set || !set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
            SetProcessDPIAware();
    }

}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    wchar_t exe[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH))
        SetCurrentDirectoryW(fs::path(exe).parent_path().c_str());

    HANDLE single = CreateMutexW(nullptr, TRUE, L"Global\\MIDI++_On_Top");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(kClass, nullptr)) {
            if (IsIconic(other))
                ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
        }
        return 0;
    }

    dpi_aware();
    const auto started = std::chrono::steady_clock::now();
    Gdiplus::GdiplusStartupInput gsi;
    ULONG_PTR gdiplus = 0;
    Gdiplus::GdiplusStartup(&gdiplus, &gsi, nullptr);

    std::error_code ec;
    fs::create_directories(L"midi", ec);
    bool fresh = !fs::exists(L"config.json", ec);
    std::vector<std::string> warnings = cfg().loadFromFile("config.json");
    if (fresh || !fs::exists(L"config.json", ec))
        save_config();
    ui::set_language(ui::language_index(cfg().ui.language));
    ui::set_dark(cfg().ui.darkMode < 0 ? system_dark() : cfg().ui.darkMode == 1);
    ShowSplashScreen(inst);
    opt_out_of_throttling();
    input::init();
    input::set_guard(cfg().playback.gameWindowOnly);
    out::reload();

    g.inst = inst;
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    wc.hIcon = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP_ICON_SMALL), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    RegisterClassExW(&wc);

    HDC screen = GetDC(nullptr);
    const int sysDpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    HWND wnd = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_LAYERED, kClass, kTitle,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(880, sysDpi, 96), MulDiv(760, sysDpi, 96), nullptr, nullptr, inst, nullptr);
    if (!wnd) {
        CloseSplashScreen();
        MessageBoxW(nullptr, ui::tr(L"Failed to create main window!", L"Не удалось открыть главное окно."), ui::tr(L"Error", L"Ошибка"), MB_ICONERROR);
        return 1;
    }

    g_player = &g.player;
    g.player.set_output(cfg().playback.output);
    g.player.set_batching(cfg().playback.batchMs);
    g.player.set_preview_volume(cfg().ui.previewVolume);
    g.player.start(wnd, WM_APP_PLAYER);
    g.hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, on_foreground, 0, 0, WINEVENT_OUTOFCONTEXT);
    g.hotkeys = std::thread(hotkey_loop);

    say(" ===== MIDI++ v1.0.6 | Developed by Zeph, Tested by Gene =====");
    say("Hotkeys: %s play/pause, %s rewind, %s skip, %s stop all keys",
        input::key_label(cfg().hotkeys.PLAY_PAUSE_KEY).c_str(), input::key_label(cfg().hotkeys.REWIND_KEY).c_str(),
        input::key_label(cfg().hotkeys.SKIP_KEY).c_str(), input::key_label(cfg().hotkeys.EMERGENCY_EXIT_KEY).c_str());
    for (const std::string& w : warnings)
        say("[Config] %s", w.c_str());

    if (cfg().ui.compact)
        set_compact(true);
    else if (cfg().ui.logCollapsed || cfg().ui.pianoCollapsed)
        place_window(S(880), full_window_height());
    layout();
    auto elapsed = std::chrono::steady_clock::now() - started;
    if (elapsed < std::chrono::milliseconds(900))
        std::this_thread::sleep_for(std::chrono::milliseconds(900) - elapsed);
    CloseSplashScreen();
    ShowWindow(wnd, SW_SHOW);
    UpdateWindow(wnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.hwnd == wnd || IsChild(wnd, msg.hwnd)) {
            if (msg.message == WM_LBUTTONDOWN || msg.message == WM_NCLBUTTONDOWN) {
                g.tabFocus = false;
                if (HWND focused = GetFocus(); IsChild(wnd, focused))
                    InvalidateRect(focused, nullptr, FALSE);
                SendMessageW(wnd, WM_CHANGEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
            }
            else if (msg.message == WM_KEYDOWN && msg.wParam == VK_TAB) {
                g.tabFocus = true;
                SendMessageW(wnd, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
                if (IsDialogMessageW(wnd, &msg))
                    continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g.quit = true;
    if (g.hotkeys.joinable())
        g.hotkeys.join();
    if (g.hook)
        UnhookWinEvent(g.hook);
    Gdiplus::GdiplusShutdown(gdiplus);
    if (single)
        CloseHandle(single);
    return static_cast<int>(msg.wParam);
}

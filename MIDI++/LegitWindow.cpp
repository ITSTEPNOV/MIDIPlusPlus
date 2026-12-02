#include "LegitWindow.hpp"
#include "Widgets.hpp"
#include "config.hpp"
#include <CommCtrl.h>
#include <algorithm>
#include <cmath>
#include <string>

namespace {

    using midi::PerformancePreset;

    enum : int { ID_PRESET = 100, ID_TIMING, ID_SKIP, ID_PAUSE, ID_PMIN, ID_PMAX, ID_APPLY, ID_CLOSE,
        ID_DESCRIPTION, ID_TIMING_LABEL, ID_SKIP_LABEL, ID_PAUSE_LABEL, ID_TIMING_UNIT, ID_SKIP_UNIT, ID_PAUSE_UNIT,
        ID_LENGTH_LABEL, ID_RANGE_LABEL, ID_MS_LABEL, ID_PRESET_LABEL, ID_MISTAKES, ID_STAGGER };

    HWND g_wnd = nullptr;
    int g_dpi = 96;
    bool g_mistakes = false;
    bool g_stagger = true;
    std::function<void()> g_apply;
    HBRUSH g_panel = nullptr, g_field = nullptr;

    int S(int v) { return MulDiv(v, g_dpi, 96); }

    HWND make(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), parent,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(ui::font(g_dpi, 12, FW_NORMAL)), TRUE);
        return c;
    }

    void set_num(HWND wnd, int id, double v) {
        SetDlgItemInt(wnd, id, static_cast<UINT>(std::lround(std::max(0.0, v))), FALSE);
    }

    int get_num(HWND wnd, int id, int lo, int hi) {
        BOOL ok = FALSE;
        int v = static_cast<int>(GetDlgItemInt(wnd, id, &ok, FALSE));
        return std::clamp(ok ? v : lo, lo, hi);
    }

    void restyle() {
        if (g_panel)
            DeleteObject(g_panel);
        if (g_field)
            DeleteObject(g_field);
        g_panel = CreateSolidBrush(ui::pal().panel);
        g_field = CreateSolidBrush(ui::pal().field);
    }

    PerformancePreset selected_preset(HWND wnd) {
        const LRESULT index = SendDlgItemMessageW(wnd, ID_PRESET, CB_GETCURSEL, 0, 0);
        return index == CB_ERR ? midi::Config::getInstance().legit.preset : static_cast<PerformancePreset>(index);
    }

    const wchar_t* preset_description(PerformancePreset preset) {
        using enum PerformancePreset;
        switch (preset) {
        case Beginner: return ui::tr(L"Audible hesitations and staggered chords. Optional skips affect inner chord notes and quick repeats.",
            L"Заметные запинки и аккорды с разбросом нажатий. Пропуски затрагивают внутренние ноты и быстрые повторы.");
        case Intermediate: return ui::tr(L"Gentle rubato and varied dynamics, with all notes preserved.",
            L"Мягкое рубато и естественные изменения динамики. Все ноты сохраняются.");
        case Maestro: return ui::tr(L"Controlled phrasing and more connected notes, with all notes preserved.",
            L"Собранная фразировка и более связные ноты. Все ноты сохраняются.");
        case Superman: return ui::tr(L"Tiny variations in attacks and releases. Keeps all notes, velocity and the score's tempo.",
            L"Едва заметные сдвиги нажатий и отпусканий. Сохраняет все ноты, динамику и темп партитуры.");
        case Manual: return ui::tr(L"Set timing variation, skipped notes and short pauses manually.",
            L"Настройте разброс тайминга, пропуски нот и короткие паузы вручную.");
        default: return ui::tr(L"Keep the original MIDI timing and dynamics. The chord setting can stagger simultaneous attacks.",
            L"Исходный тайминг и динамика MIDI. Разнос аккордов регулируется отдельно.");
        }
    }

    void update_mistakes(HWND wnd) {
        SetDlgItemTextW(wnd, ID_MISTAKES, g_mistakes
            ? ui::tr(L"Skipped notes: On", L"Пропуски нот: вкл.") : ui::tr(L"Skipped notes: Off", L"Пропуски нот: выкл."));
        InvalidateRect(GetDlgItem(wnd, ID_MISTAKES), nullptr, TRUE);
    }

    void update_stagger(HWND wnd) {
        SetDlgItemTextW(wnd, ID_STAGGER, g_stagger
            ? ui::tr(L"Stagger chords: On", L"Разнос аккордов: вкл.") : ui::tr(L"Stagger chords: Off", L"Разнос аккордов: выкл."));
        InvalidateRect(GetDlgItem(wnd, ID_STAGGER), nullptr, TRUE);
    }

    void show_preset(HWND wnd) {
        const auto preset = selected_preset(wnd);
        const bool manual = preset == PerformancePreset::Manual;
        SetDlgItemTextW(wnd, ID_DESCRIPTION, preset_description(preset));
        for (int id : { ID_TIMING, ID_SKIP, ID_PAUSE, ID_PMIN, ID_PMAX, ID_TIMING_LABEL, ID_SKIP_LABEL, ID_PAUSE_LABEL,
            ID_TIMING_UNIT, ID_SKIP_UNIT, ID_PAUSE_UNIT, ID_LENGTH_LABEL, ID_RANGE_LABEL, ID_MS_LABEL })
            ShowWindow(GetDlgItem(wnd, id), manual ? SW_SHOWNA : SW_HIDE);
        ShowWindow(GetDlgItem(wnd, ID_MISTAKES), preset == PerformancePreset::Beginner ? SW_SHOWNA : SW_HIDE);
        for (int id : { ID_APPLY, ID_CLOSE })
            SetWindowPos(GetDlgItem(wnd, id), nullptr, S(id == ID_APPLY ? 176 : 266), S(manual ? 280 : 146),
                0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        RECT size{ 0, 0, S(360), S(manual ? 322 : 189) };
        AdjustWindowRectEx(&size, WS_CAPTION | WS_SYSMENU | WS_POPUP, FALSE, WS_EX_TOOLWINDOW);
        SetWindowPos(wnd, nullptr, 0, 0, size.right - size.left, size.bottom - size.top,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(wnd, nullptr, TRUE);
    }

    void localize(HWND wnd) {
        SetWindowTextW(wnd, ui::tr(L"Legit Mode", L"Манера исполнения"));
        const auto preset = selected_preset(wnd);
        SetDlgItemTextW(wnd, ID_PRESET_LABEL, ui::tr(L"Performance preset", L"Режим мастерства"));
        SendDlgItemMessageW(wnd, ID_PRESET, CB_RESETCONTENT, 0, 0);
        for (size_t i = 0; i < midi::performancePresetIds.size(); ++i)
            SendDlgItemMessageW(wnd, ID_PRESET, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(PerformancePresetLabel(static_cast<PerformancePreset>(i))));
        SendDlgItemMessageW(wnd, ID_PRESET, CB_SETCURSEL, static_cast<WPARAM>(preset), 0);
        SetDlgItemTextW(wnd, ID_TIMING_LABEL, ui::tr(L"Timing variation", L"Разброс тайминга"));
        SetDlgItemTextW(wnd, ID_SKIP_LABEL, ui::tr(L"Skipped notes", L"Пропуски нот"));
        SetDlgItemTextW(wnd, ID_PAUSE_LABEL, ui::tr(L"Random pauses", L"Случайные паузы"));
        SetDlgItemTextW(wnd, ID_TIMING_UNIT, ui::tr(L"% off the beat", L"% от доли"));
        SetDlgItemTextW(wnd, ID_SKIP_UNIT, ui::tr(L"% of notes", L"% нот"));
        SetDlgItemTextW(wnd, ID_PAUSE_UNIT, ui::tr(L"% of chords", L"% аккордов"));
        SetDlgItemTextW(wnd, ID_LENGTH_LABEL, ui::tr(L"Pause length", L"Длина паузы"));
        SetDlgItemTextW(wnd, ID_RANGE_LABEL, ui::tr(L"to", L"до"));
        SetDlgItemTextW(wnd, ID_MS_LABEL, ui::tr(L"ms", L"мс"));
        SetDlgItemTextW(wnd, ID_APPLY, ui::tr(L"Apply", L"Применить"));
        SetDlgItemTextW(wnd, ID_CLOSE, ui::tr(L"Close", L"Закрыть"));
        update_mistakes(wnd);
        update_stagger(wnd);
        show_preset(wnd);
    }

    void fill(HWND wnd) {
        const auto& l = midi::Config::getInstance().legit;
        g_mistakes = l.beginnerMistakes;
        g_stagger = l.staggerChords;
        SendDlgItemMessageW(wnd, ID_PRESET, CB_SETCURSEL, static_cast<WPARAM>(l.preset), 0);
        update_mistakes(wnd);
        update_stagger(wnd);
        set_num(wnd, ID_TIMING, l.TIMING_VARIATION * 100.0);
        set_num(wnd, ID_SKIP, l.NOTE_SKIP_CHANCE * 100.0);
        set_num(wnd, ID_PAUSE, l.EXTRA_DELAY_CHANCE * 100.0);
        set_num(wnd, ID_PMIN, l.EXTRA_DELAY_MIN * 1000.0);
        set_num(wnd, ID_PMAX, l.EXTRA_DELAY_MAX * 1000.0);
        show_preset(wnd);
    }

    void apply(HWND wnd) {
        auto& l = midi::Config::getInstance().legit;
        l.preset = selected_preset(wnd);
        l.beginnerMistakes = g_mistakes;
        l.staggerChords = g_stagger;
        if (l.preset == PerformancePreset::Manual) {
            l.TIMING_VARIATION = get_num(wnd, ID_TIMING, 0, 100) / 100.0;
            l.NOTE_SKIP_CHANCE = get_num(wnd, ID_SKIP, 0, 100) / 100.0;
            l.EXTRA_DELAY_CHANCE = get_num(wnd, ID_PAUSE, 0, 100) / 100.0;
            int pmin = get_num(wnd, ID_PMIN, 0, 10000), pmax = get_num(wnd, ID_PMAX, 0, 10000);
            if (pmax < pmin)
                std::swap(pmin, pmax);
            l.EXTRA_DELAY_MIN = pmin / 1000.0;
            l.EXTRA_DELAY_MAX = pmax / 1000.0;
        }
        fill(wnd);
        if (g_apply)
            g_apply();
    }

    LRESULT CALLBACK proc(HWND wnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case WM_CREATE: {
            restyle();
            ui::theme_window(wnd);
            make(wnd, L"static", L"", SS_CENTERIMAGE, 14, 14, 118, 24, ID_PRESET_LABEL);
            ui::theme_control(make(wnd, L"combobox", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
                134, 14, 212, 200, ID_PRESET), L"DarkMode_CFD");
            make(wnd, L"static", L"", 0, 14, 51, 332, 58, ID_DESCRIPTION);
            make(wnd, L"button", L"", BS_OWNERDRAW | WS_TABSTOP, 14, 110, 163, 26, ID_STAGGER);
            make(wnd, L"button", L"", BS_OWNERDRAW | WS_TABSTOP, 183, 110, 163, 26, ID_MISTAKES);
            struct Row { int label; int id; int unit; };
            const Row rows[] = {
                { ID_TIMING_LABEL, ID_TIMING, ID_TIMING_UNIT },
                { ID_SKIP_LABEL, ID_SKIP, ID_SKIP_UNIT },
                { ID_PAUSE_LABEL, ID_PAUSE, ID_PAUSE_UNIT },
            };
            int y = 148;
            for (const Row& r : rows) {
                make(wnd, L"static", L"", 0, 14, y + 3, 110, 20, r.label);
                ui::theme_control(make(wnd, L"edit", L"", ES_NUMBER | ES_RIGHT | WS_BORDER | WS_TABSTOP, 128, y, 50, 22, r.id), L"DarkMode_CFD");
                make(wnd, L"static", L"", 0, 186, y + 3, 150, 20, r.unit);
                y += 30;
            }
            make(wnd, L"static", L"", 0, 14, y + 3, 110, 20, ID_LENGTH_LABEL);
            ui::theme_control(make(wnd, L"edit", L"", ES_NUMBER | ES_RIGHT | WS_BORDER | WS_TABSTOP, 128, y, 50, 22, ID_PMIN), L"DarkMode_CFD");
            make(wnd, L"static", L"", 0, 186, y + 3, 20, 20, ID_RANGE_LABEL);
            ui::theme_control(make(wnd, L"edit", L"", ES_NUMBER | ES_RIGHT | WS_BORDER | WS_TABSTOP, 208, y, 50, 22, ID_PMAX), L"DarkMode_CFD");
            make(wnd, L"static", L"", 0, 266, y + 3, 40, 20, ID_MS_LABEL);
            make(wnd, L"button", L"", BS_OWNERDRAW | WS_TABSTOP, 176, y + 42, 80, 26, ID_APPLY);
            make(wnd, L"button", L"", BS_OWNERDRAW | WS_TABSTOP, 266, y + 42, 80, 26, ID_CLOSE);
            localize(wnd);
            fill(wnd);
            return 0;
        }
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            ui::draw_button(dis, (dis->CtlID == ID_MISTAKES && g_mistakes) || (dis->CtlID == ID_STAGGER && g_stagger), g_dpi);
            return TRUE;
        }
        case WM_COMMAND:
            switch (LOWORD(wp)) {
            case ID_PRESET:
                if (HIWORD(wp) == CBN_SELCHANGE)
                    show_preset(wnd);
                break;
            case ID_MISTAKES:
                g_mistakes = !g_mistakes;
                update_mistakes(wnd);
                break;
            case ID_STAGGER:
                g_stagger = !g_stagger;
                update_stagger(wnd);
                break;
            case ID_APPLY:
            case IDOK:
                apply(wnd);
                break;
            case ID_CLOSE:
            case IDCANCEL:
                DestroyWindow(wnd);
                break;
            default:
                break;
            }
            return 0;
        case WM_ERASEBKGND: {
            RECT rc;
            GetClientRect(wnd, &rc);
            FillRect(reinterpret_cast<HDC>(wp), &rc, g_panel);
            return 1;
        }
        case WM_CTLCOLORSTATIC:
            SetTextColor(reinterpret_cast<HDC>(wp), ui::pal().text);
            SetBkColor(reinterpret_cast<HDC>(wp), ui::pal().panel);
            return reinterpret_cast<LRESULT>(g_panel);
        case WM_CTLCOLOREDIT:
            SetTextColor(reinterpret_cast<HDC>(wp), ui::pal().fieldText);
            SetBkColor(reinterpret_cast<HDC>(wp), ui::pal().field);
            return reinterpret_cast<LRESULT>(g_field);
        case ui::kLanguageChanged:
            localize(wnd);
            return 0;
        case WM_THEMECHANGED:
            restyle();
            ui::theme_window(wnd);
            for (int id : { ID_PRESET, ID_TIMING, ID_SKIP, ID_PAUSE, ID_PMIN, ID_PMAX })
                ui::theme_control(GetDlgItem(wnd, id), L"DarkMode_CFD");
            RedrawWindow(wnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
            return 0;
        case WM_CLOSE:
            DestroyWindow(wnd);
            return 0;
        case WM_DESTROY:
            g_wnd = nullptr;
            return 0;
        default:
            break;
        }
        return DefWindowProcW(wnd, msg, wp, lp);
    }

}

const wchar_t* PerformancePresetLabel(midi::PerformancePreset preset) {
    using enum midi::PerformancePreset;
    switch (preset) {
    case Beginner: return ui::tr(L"Beginner", L"Новичок");
    case Intermediate: return ui::tr(L"Intermediate", L"Средний");
    case Maestro: return ui::tr(L"Maestro", L"Маэстро");
    case Superman: return ui::tr(L"Superman", L"Супермен");
    case Manual: return ui::tr(L"Manual", L"Ручной");
    default: return ui::tr(L"Original", L"Оригинал");
    }
}

void ShowLegitWindow(HWND owner, HFONT, std::function<void()> onApply) {
    g_apply = std::move(onApply);
    if (g_wnd) {
        fill(g_wnd);
        ShowWindow(g_wnd, SW_SHOWNORMAL);
        SetForegroundWindow(g_wnd);
        return;
    }
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        WNDCLASSEXW wc{ sizeof(wc) };
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"MIDI++Legit";
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(103));
        registered = RegisterClassExW(&wc) != 0;
    }
    using DpiFn = UINT(WINAPI*)(HWND);
    auto dpiFor = reinterpret_cast<DpiFn>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    g_dpi = dpiFor ? static_cast<int>(dpiFor(owner)) : 96;
    RECT r{ 0, 0, S(360), S(308) };
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP;
    AdjustWindowRectEx(&r, style, FALSE, WS_EX_TOOLWINDOW);
    RECT o{};
    GetWindowRect(owner, &o);
    g_wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"MIDI++Legit", L"Legit Mode", style,
        o.left + S(260), o.top + S(120), r.right - r.left, r.bottom - r.top, owner, nullptr, inst, nullptr);
    ShowWindow(g_wnd, SW_SHOWNORMAL);
}

// The Switch's settings screen, in place of the desktop launcher's tabs of
// small widgets: pages (Play, Display, Controls, Sound, Arcade) of large rows
// with a panel at the right that explains the chosen row. Worked with the pad
// (D-pad or left stick to move and change, A to choose, B to go back or
// resume, L and R for the pages, + to leave) or by touch (tap a page, a row,
// its arrows, switch or button; drag to scroll). Only what works on the
// Switch: no graphics API, renderer, window, frame skipping, keyboard, wheel,
// force feedback or link play. Every change is saved at once.
#include "app/launcher.h"
#include "runtime/game_loop.h"
#include "runtime/scenery.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace app {

namespace {

enum Tab { TabPlay, TabDisplay, TabControls, TabSound, TabArcade, kTabs };
const char *const kTabNames[kTabs] = {"Play", "Display", "Controls", "Sound", "Arcade"};

constexpr ImU32 rgb(uint32_t hex, int a = 255) {
    return IM_COL32((hex >> 16) & 255, (hex >> 8) & 255, hex & 255, a);
}
const ImU32 kBg0 = rgb(0x0b1220), kBg1 = rgb(0x111a2e), kLine = rgb(0x1f2a44);
const ImU32 kWhite = rgb(0xffffff), kText = rgb(0xe5e7eb), kGrey = rgb(0x9ca3af), kSoft = rgb(0xcbd5e1);
const ImU32 kRed = rgb(0xef4444), kChip = rgb(0x1f2937), kTab = rgb(0x162036), kTabOn = rgb(0x2563eb),
            kTabEdge = rgb(0x93c5fd);
const ImU32 kSide = rgb(0x0d1526), kSection = rgb(0x60a5fa), kRow = rgb(0x172238), kRowSel = rgb(0x1e3a8a),
            kRowEdge = rgb(0x60a5fa);
const ImU32 kArrow = rgb(0x2b3a5a), kArrowHit = rgb(0x3b82f6), kBarBg = rgb(0x0b1220), kBar = rgb(0x3b82f6);
const ImU32 kToggle = rgb(0x374151), kToggleOn = rgb(0x16a34a), kKnob = rgb(0xe5e7eb);
const ImU32 kButton = rgb(0xf59e0b), kButtonText = rgb(0x111111), kAmber = rgb(0xfbbf24);
const ImU32 kResume = rgb(0x16a34a), kExit = rgb(0x374151), kDanger = rgb(0xdc2626);
const ImU32 kPadBody = rgb(0x0f172a), kPadEdge = rgb(0x334155), kKey = rgb(0x1f2937), kKeyEdge = rgb(0x4b5563),
            kStick = rgb(0x111827), kUnset = rgb(0x6b7280);

ImU32 dimmed(ImU32 c, bool dim) { return dim ? (c & 0x00ffffff) | (uint32_t((c >> 24) * 0.4f) << 24) : c; }

ImVec2 text_size(float size, const char *s) { return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0, s); }
// The Switch's font has no bold: a bold word is drawn twice, a little apart.
void text(ImDrawList *dl, float size, ImVec2 at, ImU32 col, const char *s, bool bold = false, float wrap = 0) {
    dl->AddText(ImGui::GetFont(), size, at, col, s, nullptr, wrap);
    if (bold) dl->AddText(ImGui::GetFont(), size, ImVec2(at.x + 0.8f, at.y), col, s, nullptr, wrap);
}
void text_centred(ImDrawList *dl, float size, ImVec2 centre, ImU32 col, const char *s, bool bold = false) {
    const ImVec2 ts = text_size(size, s);
    text(dl, size, ImVec2(centre.x - ts.x / 2, centre.y - ts.y / 2), col, s, bold);
}
void triangle(ImDrawList *dl, ImVec2 c, float r, int dir, ImU32 col) { // dir -1 left, +1 right
    dl->AddTriangleFilled(ImVec2(c.x + dir * r, c.y), ImVec2(c.x - dir * r * 0.7f, c.y - r),
                          ImVec2(c.x - dir * r * 0.7f, c.y + r), col);
}
bool inside(ImVec2 p, ImVec2 a, ImVec2 b) { return p.x >= a.x && p.x < b.x && p.y >= a.y && p.y < b.y; }

// The controller picture (760 x 420 units): each input, its shape, and where its label goes.
enum Shape { Trigger, Shoulder, Small, Stick, DPad, Face };
struct PadSlot {
    const char *name, *glyph;
    PadInput::Kind kind;
    int index;
    float x, y;
    Shape shape;
    float lx, ly; // the label: left-aligned at lx on the left side, right-aligned at lx on the right
    bool left;
};
// This SDL's Switch mapping is by label: SOUTH is A (right of the four), EAST B (bottom), WEST X (top), NORTH Y (left).
const PadSlot kSlots[] = {
    {"ZL", "ZL", PadInput::Axis, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 150, 62, Trigger, 40, 30, true},
    {"L", "L", PadInput::Button, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 170, 98, Shoulder, 40, 70, true},
    {"- (minus)", "-", PadInput::Button, SDL_GAMEPAD_BUTTON_BACK, 300, 150, Small, 40, 118, true},
    {"Left stick press", "", PadInput::Button, SDL_GAMEPAD_BUTTON_LEFT_STICK, 215, 190, Stick, 40, 170, true},
    {"D-pad up", "up", PadInput::Button, SDL_GAMEPAD_BUTTON_DPAD_UP, 285, 270, DPad, 40, 230, true},
    {"D-pad down", "down", PadInput::Button, SDL_GAMEPAD_BUTTON_DPAD_DOWN, 285, 322, DPad, 40, 300, true},
    {"ZR", "ZR", PadInput::Axis, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 610, 62, Trigger, 720, 30, false},
    {"R", "R", PadInput::Button, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 590, 98, Shoulder, 720, 70, false},
    {"+ (plus)", "+", PadInput::Button, SDL_GAMEPAD_BUTTON_START, 460, 150, Small, 720, 118, false},
    {"X", "X", PadInput::Button, SDL_GAMEPAD_BUTTON_WEST, 545, 150, Face, 720, 150, false},
    {"A", "A", PadInput::Button, SDL_GAMEPAD_BUTTON_SOUTH, 590, 195, Face, 720, 195, false},
    {"B", "B", PadInput::Button, SDL_GAMEPAD_BUTTON_EAST, 545, 240, Face, 720, 240, false},
    {"Y", "Y", PadInput::Button, SDL_GAMEPAD_BUTTON_NORTH, 500, 195, Face, 720, 285, false},
    {"Right stick press", "", PadInput::Button, SDL_GAMEPAD_BUTTON_RIGHT_STICK, 475, 290, Stick, 720, 340, false},
};
constexpr int kNumSlots = int(sizeof kSlots / sizeof kSlots[0]);

// What a pad button can do (steering stays on the left stick and the D-pad's left and right).
const Action kAssignable[] = {Accelerate, Brake, GearUp, GearDown, View1, View2, View3, View4,
                              Coin, Start, Test, Service, Gear1, Gear2, Gear3, Gear4};
constexpr int kNumAssignable = int(sizeof kAssignable / sizeof kAssignable[0]);

bool slot_is(const PadInput &p, const PadSlot &s) {
    return p.kind == s.kind && p.index == s.index && (s.kind != PadInput::Axis || p.dir > 0);
}
int slot_action(const Controls &c, const PadSlot &s) { // -1: none
    for (Action a : kAssignable)
        if (slot_is(c.bind[a].pad, s)) return a;
    return -1;
}
const char *action_label(int a) { return a < 0 ? "not used" : action_name(Action(a)); }
int next_action(int a, int step) { // through kAssignable and "not used"
    int k = -1;
    for (int i = 0; i < kNumAssignable; i++)
        if (kAssignable[i] == a) k = i;
    k = (k + 1 + step + kNumAssignable + 1) % (kNumAssignable + 1) - 1;
    return k < 0 ? -1 : int(kAssignable[k]);
}
// Give the input the action: the input that had it takes this one's old action.
void assign(Controls &c, const PadSlot &ps, int action) {
    const int now = slot_action(c, ps);
    if (action == now) return;
    if (action >= 0) {
        const PadInput had = c.bind[action].pad;
        if (now >= 0) c.bind[now].pad = had;
        PadInput p;
        p.kind = ps.kind, p.index = ps.index, p.dir = 1;
        c.bind[action].pad = p;
    } else if (now >= 0)
        c.bind[now].pad = PadInput{};
}

// Rows: a choice (arrows and a value), a range (arrows, a bar and a value), a switch, or a button.
enum Kind { Choice, Range, Switch, Button };
enum Preview { PreviewNone, PreviewWide, PreviewDistance, PreviewSteer, PreviewRom };

} // namespace

struct Launcher::Ui {
    int tab = TabPlay;
    int cursor[kTabs] = {};
    int last_frame = -10;
    bool plus_armed = false; // + was seen up since the screen opened (- and + open it from the game)
    int slot = 10;           // the controller picture's chosen input (A)
    bool pad_edit = false;   // choosing an action for it: left and right change, A sets, B stops
    int pending = -2;        // the action chosen for it, not yet set (-2: none)
    int confirm = -1;        // a row that asked "press again" (clear data, reset controls)
    int stick_v = 0, stick_h = 0; // left stick held up/down, left/right, and when it repeats
    double next_v = 0, next_h = 0;
    bool scroll_to_focus = false;

    // this frame
    int nav_v = 0, nav_h = 0;
    bool accept = false, back = false;
    int rows = 0;
    std::string title, desc;
    Preview preview = PreviewNone;
    int pad_row = -1; // the Controls page's picture row
    int rows_seen[kTabs] = {}; // each page's rows when last drawn
};

Launcher::Result Launcher::draw(bool game_running, const Devices &devices) {
    (void)devices;
    if (!ui_) ui_ = new Ui;
    Ui &ui = *ui_;
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad; // this screen moves its own focus
    const double now = ImGui::GetTime();
    if (ImGui::GetFrameCount() != ui.last_frame + 1) { // (re)opened: + may still be held from - and +
        ui.plus_armed = false;
        ui.confirm = -1;
        ui.pending = -2;
        ui.pad_edit = false;
    }
    ui.last_frame = ImGui::GetFrameCount();
    if (!ImGui::IsKeyDown(ImGuiKey_GamepadStart)) ui.plus_armed = true;

    // ---- the pad ----
    auto key = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, true); };
    auto analog = [&](ImGuiKey k) { return io.KeysData[k - ImGuiKey_NamedKey_BEGIN].AnalogValue; };
    auto stick = [&](ImGuiKey neg, ImGuiKey pos, int &dir, double &next) {
        const float v = analog(pos) - analog(neg);
        const int d = v > 0.5f ? 1 : v < -0.5f ? -1 : 0;
        if (d != dir) {
            dir = d, next = now + 0.35;
            return d;
        }
        if (d && now >= next) {
            next = now + 0.09;
            return d;
        }
        return 0;
    };
    ui.nav_v = (key(ImGuiKey_GamepadDpadDown) || key(ImGuiKey_DownArrow)) - (key(ImGuiKey_GamepadDpadUp) || key(ImGuiKey_UpArrow));
    ui.nav_h = (key(ImGuiKey_GamepadDpadRight) || key(ImGuiKey_RightArrow)) - (key(ImGuiKey_GamepadDpadLeft) || key(ImGuiKey_LeftArrow));
    if (const int s = stick(ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown, ui.stick_v, ui.next_v)) ui.nav_v = s;
    if (const int s = stick(ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight, ui.stick_h, ui.next_h)) ui.nav_h = s;
    ui.accept = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false) || ImGui::IsKeyPressed(ImGuiKey_Enter, false);
    ui.back = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    const bool plus = ui.plus_armed && ImGui::IsKeyPressed(ImGuiKey_GamepadStart, false);
    const int tab_step = ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) - ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false);
    if (ui.nav_v) ui.scroll_to_focus = true, ui.confirm = -1, ui.pad_edit = false, ui.pending = -2;

    Result result = Stay;
    if (plus) result = Quit;
    if (ui.back) {
        if (ui.pad_edit) ui.pad_edit = false, ui.pending = -2;
        else if (game_running) result = Resume;
        else if (ui.tab != TabPlay) ui.tab = TabPlay;
    }
    auto set_tab = [&](int t) {
        ui.tab = t;
        ui.confirm = -1;
        ui.pad_edit = false;
        ui.pending = -2;
    };
    if (tab_step) set_tab((ui.tab + tab_step + kTabs) % kTabs);

    // a tap, not the end of a drag that scrolled
    const float slop = 18.0f;
    auto tapped = [&] { return io.MouseDragMaxDistanceSqr[0] < slop * slop; };

    // ---- the window ----
    const ImGuiViewport *vp = ImGui::GetMainViewport();
    const ImVec2 o = vp->WorkPos;
    const float W = vp->WorkSize.x, H = vp->WorkSize.y;
    ImGui::SetNextWindowPos(o);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("Daytona USA", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground);
    ImDrawList *dl = ImGui::GetWindowDrawList();
    { // the background: dark blue, lighter across the middle
        const int a = game_running ? 235 : 255;
        const ImU32 c0 = (kBg0 & 0x00ffffff) | (uint32_t(a) << 24), c1 = (kBg1 & 0x00ffffff) | (uint32_t(a) << 24);
        dl->AddRectFilledMultiColor(o, ImVec2(o.x + W * 0.6f, o.y + H), c0, c1, c1, c0);
        dl->AddRectFilledMultiColor(ImVec2(o.x + W * 0.6f, o.y), ImVec2(o.x + W, o.y + H), c1, c0, c0, c1);
    }

    // ---- top: the name, L, the pages, R ----
    const float top_h = 84, foot_h = 90, side_w = 330;
    dl->AddRectFilled(ImVec2(o.x, o.y + top_h - 2), ImVec2(o.x + W, o.y + top_h), kLine);
    {
        float x = o.x + 24;
        const float cy = o.y + top_h / 2;
        text(dl, 30, ImVec2(x, cy - 16), kWhite, "DAYTONA", true);
        x += text_size(30, "DAYTONA").x + 10;
        text(dl, 30, ImVec2(x, cy - 16), kRed, "USA", true);
        x += text_size(30, "USA").x + 28;
        auto chip = [&](const char *s) {
            const ImVec2 ts = text_size(20, s);
            dl->AddRectFilled(ImVec2(x, cy - 19), ImVec2(x + ts.x + 28, cy + 19), kChip, 10);
            text(dl, 20, ImVec2(x + 14, cy - ts.y / 2), kGrey, s, true);
            x += ts.x + 28 + 10;
        };
        chip("L");
        for (int t = 0; t < kTabs; t++) {
            const ImVec2 ts = text_size(24, kTabNames[t]);
            const ImVec2 a(x, cy - 28), b(x + ts.x + 52, cy + 28);
            ImGui::SetCursorScreenPos(a);
            ImGui::PushID(t);
            if (ImGui::InvisibleButton("tab", ImVec2(b.x - a.x, b.y - a.y)) && tapped()) set_tab(t);
            ImGui::PopID();
            const bool on = ui.tab == t;
            dl->AddRectFilled(a, b, on ? kTabOn : kTab, 14);
            if (on) dl->AddRect(ImVec2(a.x + 1.5f, a.y + 1.5f), ImVec2(b.x - 1.5f, b.y - 1.5f), kTabEdge, 13.0f, 0, 3.0f);
            text(dl, 24, ImVec2(x + 26, cy - ts.y / 2), on ? kWhite : kGrey, kTabNames[t], true);
            x = b.x + 10;
        }
        chip("R");
    }

    // ---- bottom: the keys, Resume or Start, Exit ----
    const float fy = o.y + H - foot_h;
    dl->AddRectFilled(ImVec2(o.x, fy), ImVec2(o.x + W, fy + 2), kLine);
    {
        float x = o.x + 24;
        const float cy = fy + foot_h / 2;
        auto keycap = [&](const char *k, bool arrows = false) {
            const float w = arrows ? 52 : 34;
            dl->AddRectFilled(ImVec2(x, cy - 17), ImVec2(x + w, cy + 17), kText, 17);
            if (arrows) {
                triangle(dl, ImVec2(x + 16, cy), 8, -1, kButtonText);
                triangle(dl, ImVec2(x + 36, cy), 8, 1, kButtonText);
            } else
                text_centred(dl, 20, ImVec2(x + w / 2, cy), kButtonText, k, true);
            x += w + 6;
        };
        auto label = [&](const char *s) {
            text(dl, 20, ImVec2(x, cy - 11), kGrey, s);
            x += text_size(20, s).x + 22;
        };
        keycap("A"), label("Select");
        keycap("B"), label(game_running ? "Resume" : "Back");
        keycap("", true), label("Change");
        keycap("L"), keycap("R"), label("Pages");

        float bx = o.x + W - 24;
        auto big = [&](const char *id, const char *s, ImU32 col, int arrow) {
            const ImVec2 ts = text_size(22, s);
            const float w = ts.x + 52 + (arrow ? 24 : 0);
            const ImVec2 a(bx - w, cy - 28), b(bx, cy + 28);
            ImGui::SetCursorScreenPos(a);
            const bool hit = ImGui::InvisibleButton(id, ImVec2(w, 56)) && tapped();
            dl->AddRectFilled(a, b, ImGui::IsItemActive() ? kArrowHit : col, 14);
            float tx = a.x + 26;
            if (arrow) triangle(dl, ImVec2(tx + 6, cy), 9, 1, kWhite), tx += 24;
            text(dl, 22, ImVec2(tx, cy - ts.y / 2), kWhite, s, true);
            bx = a.x - 12;
            return hit;
        };
        if (big("exit", "EXIT  +", kExit, 0)) result = Quit;
        if (game_running) {
            if (big("resume", "RESUME", kResume, 1)) result = Resume;
        } else if (rom_ok_ && big("start", "START", kResume, 1))
            result = StartGame;
    }

    // ---- the rows ----
    const float body_y = o.y + top_h + 2, body_h = fy - body_y;
    const float list_w = W - side_w - 2;
    int &cur = ui.cursor[ui.tab];
    if (ui.nav_v && ui.rows_seen[ui.tab] > 0) cur = std::clamp(cur + ui.nav_v, 0, ui.rows_seen[ui.tab] - 1);
    ui.rows = 0;
    ui.title.clear(), ui.desc.clear();
    ui.preview = PreviewNone;
    ui.pad_row = -1;
    bool compact = false;

    struct RowOut {
        int change = 0;     // -1 / +1: an arrow (or left / right)
        bool press = false; // A, or a tap on the switch or the button
    };
    // One row at the cursor, the column's width.
    auto row = [&](const char *name, Kind kind, const char *value, float bar, bool on, const char *button,
                   const char *desc, bool enabled = true, Preview preview = PreviewNone, bool danger = false) {
        RowOut out;
        const int i = ui.rows++;
        const bool focus = i == cur;
        const float h = compact ? 64 : 72, gap = compact ? 6 : 8, padx = compact ? 12 : 18, fs = compact ? 21 : 24;
        const float ar_w = compact ? 48 : 60, ar_h = compact ? 48 : 56, v_w = compact ? 128 : 200;
        const float tog_w = compact ? 84 : 96, tog_h = compact ? 44 : 48;
        ImGui::Dummy(ImVec2(0, gap));
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        const ImVec2 b(a.x + w, a.y + h);
        const float cy = a.y + h / 2;
        // the parts, right to left
        const ImVec2 r1(b.x - padx - ar_w, cy - ar_h / 2), r2(b.x - padx, cy + ar_h / 2);           // right arrow
        const ImVec2 l1(r1.x - 10 - v_w - 10 - ar_w, r1.y), l2(r1.x - 10 - v_w - 10, r2.y);           // left arrow
        const ImVec2 t1(b.x - padx - tog_w, cy - tog_h / 2), t2(b.x - padx, cy + tog_h / 2);         // switch
        const ImVec2 bs = button ? text_size(22, button) : ImVec2();
        const ImVec2 k1(b.x - padx - bs.x - 52, cy - bs.y / 2 - 12), k2(b.x - padx, cy + bs.y / 2 + 12); // button
        ImGui::PushID(i);
        const bool hit = ImGui::InvisibleButton("row", ImVec2(w, h)) && tapped();
        const bool held = ImGui::IsItemActive();
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, gap));
        if (hit) {
            if (cur != i) ui.pad_edit = false, ui.pending = -2;
            cur = i;
            const ImVec2 m = io.MousePos;
            if (enabled) {
                if ((kind == Choice || kind == Range) && inside(m, l1, l2)) out.change = -1;
                else if ((kind == Choice || kind == Range) && inside(m, r1, r2)) out.change = 1;
                else if (kind == Switch && inside(m, ImVec2(t1.x - 20, a.y), b)) out.press = true;
                else if (kind == Button && inside(m, ImVec2(k1.x - 10, a.y), b)) out.press = true;
            }
        }
        if (focus) {
            if (ui.scroll_to_focus) { // keep it in view
                const float top = ImGui::GetWindowPos().y, bottom = top + ImGui::GetWindowHeight();
                if (a.y - gap < top) ImGui::SetScrollY(ImGui::GetScrollY() - (top - (a.y - gap)));
                else if (b.y + gap > bottom) ImGui::SetScrollY(ImGui::GetScrollY() + (b.y + gap - bottom));
                ui.scroll_to_focus = false;
            }
            if (enabled) {
                if (kind == Choice || kind == Range) out.change = out.change ? out.change : ui.nav_h;
                if ((kind == Switch || kind == Button) && ui.accept) out.press = true;
                if (kind == Switch && ui.nav_h) out.press = (ui.nav_h > 0) != on;
            }
            ui.title = name, ui.desc = desc, ui.preview = preview;
        }
        dl = ImGui::GetWindowDrawList();
        const bool dim = !enabled;
        dl->AddRectFilled(a, b, dimmed(focus ? kRowSel : kRow, dim), 14);
        if (focus) dl->AddRect(ImVec2(a.x + 1.5f, a.y + 1.5f), ImVec2(b.x - 1.5f, b.y - 1.5f), dimmed(kRowEdge, dim), 13.0f, 0, 3.0f);
        text(dl, fs, ImVec2(a.x + padx, cy - fs * 0.6f), dimmed(kText, dim), name);
        if (kind == Choice || kind == Range) {
            const bool lh = held && inside(io.MousePos, l1, l2), rh = held && inside(io.MousePos, r1, r2);
            dl->AddRectFilled(l1, l2, dimmed(lh ? kArrowHit : kArrow, dim), 12);
            dl->AddRectFilled(r1, r2, dimmed(rh ? kArrowHit : kArrow, dim), 12);
            triangle(dl, ImVec2((l1.x + l2.x) / 2, cy), ar_h * 0.2f, -1, dimmed(kText, dim));
            triangle(dl, ImVec2((r1.x + r2.x) / 2, cy), ar_h * 0.2f, 1, dimmed(kText, dim));
            const float vx = (l2.x + r1.x) / 2, vfs = compact ? 19 : 24;
            if (kind == Range) {
                const ImVec2 q1(vx - 100, cy - 18), q2(vx + 100, cy - 4);
                dl->AddRectFilled(q1, q2, dimmed(kBarBg, dim), 7);
                if (bar > 0) dl->AddRectFilled(q1, ImVec2(q1.x + 200 * std::clamp(bar, 0.f, 1.f), q2.y), dimmed(kBar, dim), 7);
                text_centred(dl, 22, ImVec2(vx, cy + 14), dimmed(kWhite, dim), value, true);
            } else
                text_centred(dl, vfs, ImVec2(vx, cy), dimmed(kWhite, dim), value, true);
        } else if (kind == Switch) {
            const float r = tog_h / 2;
            dl->AddRectFilled(t1, t2, dimmed(on ? kToggleOn : kToggle, dim), r);
            const float kr = compact ? 17 : 19;
            dl->AddCircleFilled(ImVec2(on ? t2.x - r : t1.x + r, cy), kr, dimmed(kKnob, dim));
        } else if (kind == Button) {
            dl->AddRectFilled(k1, k2, dimmed(danger ? kDanger : kButton, dim), 12);
            text_centred(dl, 22, ImVec2((k1.x + k2.x) / 2, cy), dimmed(danger ? kWhite : kButtonText, dim), button, true);
        }
        return out;
    };
    auto section = [&](const char *s) {
        const ImVec2 a = ImGui::GetCursorScreenPos();
        const float top = compact ? 6 : 14, h = 22;
        text(ImGui::GetWindowDrawList(), 18, ImVec2(a.x + 4, a.y + top), kSection, s, true);
        ImGui::Dummy(ImVec2(0, top + h + (compact ? 0 : 2)));
    };
    auto save = [&] { cfg_.save(); };
    auto toggle = [&](const char *name, bool &v, const char *desc, bool enabled = true, Preview p = PreviewNone) {
        if (!row(name, Switch, nullptr, 0, v, nullptr, desc, enabled, p).press) return false;
        v = !v;
        save();
        return true;
    };
    auto choice = [&](const char *name, int &v, const char *const *names, int n, const char *desc, bool enabled = true,
                      Preview p = PreviewNone) {
        const int d = row(name, Choice, names[std::clamp(v, 0, n - 1)], 0, false, nullptr, desc, enabled, p).change;
        if (!d) return false;
        v = (std::clamp(v, 0, n - 1) + d + n) % n;
        save();
        return true;
    };
    auto range = [&](const char *name, float &v, float lo, float hi, float step, const char *fmt, float shown_scale,
                     const char *desc, bool enabled = true, Preview p = PreviewNone) {
        char s[32];
        std::snprintf(s, sizeof s, fmt, double(v * shown_scale));
        const int d = row(name, Range, s, (v - lo) / (hi - lo), false, nullptr, desc, enabled, p).change;
        if (!d) return false;
        v = std::clamp(lo + std::round((v - lo) / step + d) * step, lo, hi);
        save();
        return true;
    };
    // A scrolling list: a finger drags it.
    auto begin_list = [&](const char *id, ImVec2 at, ImVec2 size) {
        ImGui::SetCursorScreenPos(at);
        ImGui::BeginChild(id, size, ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
            ImGui::IsMouseDragging(ImGuiMouseButton_Left, slop))
            ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseDelta.y);
    };
    auto end_list = [&] {
        ImGui::Dummy(ImVec2(0, 8));
        ImGui::EndChild();
        dl = ImGui::GetWindowDrawList();
    };
    const ImVec2 list_at(o.x + 22, body_y + 6), list_size(list_w - 44, body_h - 12);

    switch (ui.tab) {
    case TabPlay: {
        begin_list("play", list_at, list_size);
        section("THE GAME");
        if (game_running) {
            if (row("Back to the race", Button, nullptr, 0, false, "Resume",
                    "Back to the game where it stopped (or press B).", true, PreviewRom).press)
                result = Resume;
            if (row("Reset the game", Button, nullptr, 0, false, "Reset",
                    "Restarts the arcade board, as switching the cabinet off and on. Best times and credits stay.",
                    true, PreviewRom).press)
                result = Reset;
        } else if (row("Start the game", Button, nullptr, 0, false, "Start",
                       "The arcade board powers on, then the attract demo. Insert a coin with - to race.",
                       rom_ok_, PreviewRom).press)
            result = StartGame;
        if (!rom_ok_ && row("Look for the ROM set again", Button, nullptr, 0, false, "Check",
                            "After copying " M2_ROMSET ".zip to sdmc:/switch/daytona/ on the SD card.", true,
                            PreviewRom).press) {
            cfg_.rom_path = "sdmc:/switch/daytona/" M2_ROMSET ".zip";
            check_rom();
        }
        section("THE APP");
        if (row("Exit to the Homebrew menu", Button, nullptr, 0, false, "Exit",
                "Closes Daytona USA (or press +). The board's data is saved.")
                .press)
            result = Quit;
        end_list();
        break;
    }

    case TabDisplay: {
        compact = true;
        const float gap = 16, cw = (list_size.x - gap) / 2;
        static const char *const aspects[] = {"4:3", "16:10", "16:9", "Ultra-wide"};
        static const char *const aspect_ids[] = {"", "16:10", "16:9", "21:9"};
        begin_list("display1", list_at, ImVec2(cw, list_size.y));
        section("SCREEN");
        int aspect = 0;
        for (int i = 0; i < 4; i++)
            if (cfg_.aspect == aspect_ids[i]) aspect = i;
        if (choice("Widescreen", aspect, aspects, 4,
                   "Shows more of the scene at the sides. The Switch's screen is 16:9; Ultra-wide adds bars above "
                   "and below.",
                   true, PreviewWide))
            cfg_.aspect = aspect_ids[aspect], save();
        const bool wide = !cfg_.aspect.empty();
        toggle("HUD at the edges", cfg_.hud_edges,
               "Lap time, position and maps move out to the screen edges. Only with widescreen.", wide);
        toggle("Sky at the sides", cfg_.stretch_backdrop,
               "The game's sky picture stretched beside the 4:3 picture, not plain blue. Only with widescreen.", wide);
        section("SPEED");
        toggle("60 frames/s", cfg_.pace_sync_display,
               "Perfectly smooth, but the game runs about 4% faster than the arcade (57.52/s).");
        toggle("Speed line", cfg_.speed_line, "Frame rate and time per frame in the top-left corner.");
        end_list();

        begin_list("display2", ImVec2(list_at.x + cw + gap, list_at.y), ImVec2(cw, list_size.y));
        section("DETAIL");
        static const char *const distances[] = {"Shortest", "Shorter", "Original", "Further", "Furthest"};
        int dd = std::clamp(cfg_.draw_distance, -2, 2) + 2;
        if (choice("Draw distance", dd, distances, 5,
                   "Scenery around the course. Further adds trees and buildings, not road.", true, PreviewDistance))
            cfg_.draw_distance = dd - 2, save();
        {
            static const char *const budgets[] = {"Automatic", "Original"};
            int v = cfg_.draw_budget == rt::kSceneryBudget ? 1 : 0; // a custom value from the file shows as Automatic
            if (choice("Polygons", v, budgets, 2,
                       "How many polygons a frame may draw. Automatic scales with the wider view and the draw "
                       "distance; Original is the arcade's."))
                cfg_.draw_budget = v ? rt::kSceneryBudget : 0, save();
        }
        bool sharper = cfg_.supersampling >= 2;
        if (toggle("Sharper (2x)", sharper,
                   "The 3D at twice the resolution, scaled down: smoother edges. Heavy: the game can slow down."))
            cfg_.supersampling = sharper ? 2 : 1, save();
        end_list();
        break;
    }

    case TabControls: {
        Controls &c = cfg_.controls;
        begin_list("controls", list_at, list_size);
        section("BUTTONS  -  touch a button to change what it does");
        { // the controller picture: one row
            const int i = ui.rows++;
            ui.pad_row = i;
            const bool focus = i == cur;
            const ImVec2 a0 = ImGui::GetCursorScreenPos();
            const float pw = ImGui::GetContentRegionAvail().x;
            const ImVec2 a(a0.x + (pw - 760) / 2, a0.y + 4);
            auto P = [&](float x, float y) { return ImVec2(a.x + x, a.y + y); };
            ImDrawList *d = ImGui::GetWindowDrawList();
            if (focus) {
                d->AddRectFilled(ImVec2(a0.x, a0.y), ImVec2(a0.x + pw, a0.y + 428), rgb(0x1e3a8a, 70), 14);
                d->AddRect(ImVec2(a0.x + 1.5f, a0.y + 1.5f), ImVec2(a0.x + pw - 1.5f, a0.y + 426.5f), kRowEdge, 13.0f, 0, 3.0f);
                if (ui.scroll_to_focus) {
                    const float top = ImGui::GetWindowPos().y;
                    if (a0.y < top) ImGui::SetScrollY(ImGui::GetScrollY() - (top - a0.y));
                    ui.scroll_to_focus = false;
                }
            }
            // the body
            d->PathLineTo(P(200, 110));
            d->PathBezierQuadraticCurveTo(P(380, 90), P(560, 110));
            d->PathBezierQuadraticCurveTo(P(660, 120), P(690, 230));
            d->PathBezierQuadraticCurveTo(P(720, 360), P(650, 390));
            d->PathBezierQuadraticCurveTo(P(600, 405), P(560, 340));
            d->PathBezierQuadraticCurveTo(P(520, 300), P(380, 300));
            d->PathBezierQuadraticCurveTo(P(240, 300), P(200, 340));
            d->PathBezierQuadraticCurveTo(P(160, 405), P(110, 390));
            d->PathBezierQuadraticCurveTo(P(40, 360), P(70, 230));
            d->PathBezierQuadraticCurveTo(P(100, 120), P(200, 110));
            ImVector<ImVec2> outline = d->_Path;
            d->PathFillConcave(kPadBody);
            d->AddPolyline(outline.Data, outline.Size, kPadEdge, ImDrawFlags_Closed, 4.0f);
            d->AddCircleFilled(P(285, 296), 62, kStick);
            text_centred(d, 14, P(285, 372), kGrey, "D-pad left / right: steer");
            text_centred(d, 15, P(215, 242), kSection, "Steer", true);
            // the inputs, their lines and labels
            for (int s = 0; s < kNumSlots; s++) {
                const PadSlot &ps = kSlots[s];
                const bool sel = focus && ui.slot == s;
                const ImU32 edge = sel ? kRowEdge : kKeyEdge;
                const float ew = sel ? 5 : 3;
                const ImVec2 p = P(ps.x, ps.y);
                switch (ps.shape) {
                case Trigger:
                    d->AddRectFilled(ImVec2(p.x - 55, p.y - 18), ImVec2(p.x + 55, p.y + 12), kKey, 14);
                    d->AddRect(ImVec2(p.x - 55, p.y - 18), ImVec2(p.x + 55, p.y + 12), edge, 14, 0, ew);
                    text_centred(d, 16, ImVec2(p.x, p.y - 3), kGrey, ps.glyph, true);
                    break;
                case Shoulder:
                    d->AddRectFilled(ImVec2(p.x - 60, p.y - 14), ImVec2(p.x + 60, p.y + 10), kKey, 10);
                    d->AddRect(ImVec2(p.x - 60, p.y - 14), ImVec2(p.x + 60, p.y + 10), edge, 10, 0, ew);
                    text_centred(d, 15, ImVec2(p.x, p.y - 2), kGrey, ps.glyph, true);
                    break;
                case Small:
                    d->AddCircleFilled(p, 15, kKey);
                    d->AddCircle(p, 15, edge, 0, ew);
                    text_centred(d, 20, p, kText, ps.glyph, true);
                    break;
                case Stick:
                    d->AddCircleFilled(p, 38, kStick);
                    d->AddCircle(p, 38, edge, 0, ew);
                    d->AddCircleFilled(p, 24, kKey);
                    break;
                case DPad:
                    d->AddCircleFilled(p, 18, kKey);
                    d->AddCircle(p, 18, edge, 0, ew);
                    if (ps.index == SDL_GAMEPAD_BUTTON_DPAD_UP)
                        d->AddTriangleFilled(ImVec2(p.x, p.y - 7), ImVec2(p.x - 7, p.y + 5), ImVec2(p.x + 7, p.y + 5), kGrey);
                    else
                        d->AddTriangleFilled(ImVec2(p.x, p.y + 7), ImVec2(p.x - 7, p.y - 5), ImVec2(p.x + 7, p.y - 5), kGrey);
                    break;
                case Face:
                    d->AddCircleFilled(p, 21, kKey);
                    d->AddCircle(p, 21, edge, 0, ew);
                    text_centred(d, 20, p, kText, ps.glyph, true);
                    break;
                }
                const int act = slot_action(c, ps);
                // the labels sit out past the picture's sides, in the room the list has beside it
                const float spread = std::min(70.0f, (pw - 760) / 2);
                const ImVec2 lp = P(ps.left ? ps.lx - spread : ps.lx + spread, ps.ly);
                const char *lab = action_label(act);
                const ImVec2 ls = text_size(19, lab);
                const ImVec2 lt(ps.left ? lp.x : lp.x - ls.x, lp.y - ls.y + 4);
                d->AddLine(ImVec2(p.x + (ps.left ? -20 : 20), p.y),
                           ImVec2(ps.left ? lt.x + ls.x + 8 : lt.x - 8, lt.y + ls.y / 2), kPadEdge, 2);
                text(d, 19, lt, sel ? kAmber : act < 0 ? kUnset : kText, lab, act >= 0);
                // tap the input or its label
                ImGui::PushID(s);
                ImGui::SetCursorScreenPos(ImVec2(p.x - 32, p.y - 26));
                const bool hit1 = ImGui::InvisibleButton("in", ImVec2(64, 52)) && tapped();
                ImGui::SetCursorScreenPos(ImVec2(lt.x - 6, lt.y - 8));
                const bool hit2 = ImGui::InvisibleButton("lab", ImVec2(ls.x + 12, ls.y + 16)) && tapped();
                ImGui::PopID();
                if (hit1 || hit2) cur = i, ui.slot = s, ui.pad_edit = true, ui.pending = -2;
            }
            ImGui::SetCursorScreenPos(a0);
            ImGui::Dummy(ImVec2(pw, 430));
            const PadSlot &ps = kSlots[ui.slot];
            const int now_act = slot_action(c, ps);
            if (focus) {
                if (!ui.pad_edit) { // left and right: the input; A: change it
                    if (ui.nav_h) ui.slot = (ui.slot + ui.nav_h + kNumSlots) % kNumSlots;
                    if (ui.accept) ui.pad_edit = true, ui.pending = -2;
                } else { // left and right: the action; A: set it
                    if (ui.nav_h) ui.pending = next_action(ui.pending == -2 ? now_act : ui.pending, ui.nav_h);
                    else if (ui.accept && ui.pending != -2) {
                        assign(c, ps, ui.pending);
                        ui.pending = -2;
                        save();
                    }
                }
            }
        }
        section("STEERING (left stick and D-pad left / right)");
        toggle("Steering help", c.gamepad_fix,
               "The stick feels like the arcade wheel: small pushes turn a little. Off: the stick position is the "
               "wheel position (very quick).",
               true, PreviewSteer);
        range("Stick range", c.stick_range, 0.4f, 1.0f, 0.05f, "%.0f%%", 100,
              "How much of the full lock normal stick travel reaches; the last 15% of the travel opens up to full "
              "lock.",
              c.gamepad_fix, PreviewSteer);
        range("Stick response", c.stick_expo, 1.0f, 4.0f, 0.2f, "%.1f", 1,
              "1.0 = straight. Higher = small pushes turn less.", c.gamepad_fix, PreviewSteer);
        range("D-pad turn-in speed", c.wheel_turnin, 0.02f, 0.2f, 0.01f, "%.2f", 1,
              "How fast the wheel turns while the D-pad is held.", c.gamepad_fix);
        range("D-pad return speed", c.wheel_return, 0.02f, 0.3f, 0.01f, "%.2f", 1,
              "How fast the wheel comes back when let go.", c.gamepad_fix);
        range("Dead zone", c.deadzone, 0.0f, 0.4f, 0.02f, "%.0f%%", 100, "Stick and trigger travel ignored around rest.");
        toggle("Invert steering", c.steer_invert, "Left and right swapped.");
        toggle("Menus with the pad", c.gamepad_menu, "Circuit and transmission select: one push moves one choice.");
        section("PEDALS (as far as the stick is pushed; ZR and ZL still work)");
        toggle("Left stick forward accelerates", c.stick_up_accel,
               "Push the steering stick forward to accelerate. Forward at an angle while turning hard still gives "
               "full throttle.");
        toggle("Right stick pedals", c.right_stick_pedals,
               "Right stick forward accelerates, back brakes. The left stick only steers.");
        {
            const bool asking = ui.confirm == ui.rows;
            if (row("Reset to defaults", Button, nullptr, 0, false, asking ? "Press again" : "Reset",
                    "Every button and steering setting back to the Switch defaults.", true, PreviewNone, asking)
                    .press) {
                if (!asking) ui.confirm = ui.rows - 1;
                else {
                    Controls d;
                    d.set_defaults();
                    for (int a = 0; a < kNumActions; a++) c.bind[a].pad = d.bind[a].pad;
                    c.gamepad_fix = d.gamepad_fix, c.gamepad_menu = d.gamepad_menu;
                    c.stick_range = d.stick_range, c.stick_expo = d.stick_expo;
                    c.wheel_turnin = d.wheel_turnin, c.wheel_return = d.wheel_return, c.wheel_weight = d.wheel_weight;
                    c.deadzone = d.deadzone, c.steer_invert = d.steer_invert;
                    c.stick_up_accel = d.stick_up_accel, c.right_stick_pedals = d.right_stick_pedals;
                    ui.confirm = -1;
                    save();
                }
            }
        }
        end_list();
        break;
    }

    case TabSound: {
        begin_list("sound", list_at, list_size);
        section("VOLUME");
        range("Volume", cfg_.volume, 0, 1, 0.05f, "%.0f%%", 100, "Everything.", !cfg_.mute);
        range("Music", cfg_.music_volume, 0, 1, 0.05f, "%.0f%%", 100, "The race music.", !cfg_.mute);
        range("Effects", cfg_.effects_volume, 0, 1, 0.05f, "%.0f%%", 100, "Engines, tyres, voices.", !cfg_.mute);
        toggle("Mute", cfg_.mute, "No sound; the volumes are kept.");
        end_list();
        break;
    }

    case TabArcade: {
        begin_list("arcade", list_at, list_size);
        section("THE ARCADE BOARD");
        {
            static const char *const games[] = {"Revision A"};
            int g = 0;
            choice("Game", g, games, 1,
                   "Which Daytona USA this app runs: Revision A (1994). Deluxe '93 is its own app, not made yet.",
                   false);
        }
        if (row("Open the test menu", Button, nullptr, 0, false, "Open",
                "The board's own settings: difficulty, coins, link ID, cabinet. Y up, A down, + select. (In the "
                "game the left stick press is the Test button too.)",
                rom_ok_)
                .press) {
            cfg_.hold_test = true;
            result = game_running ? Resume : StartGame;
        }
        toggle("Start game at launch", cfg_.skip_launcher,
               "Opening the app goes straight into the game; - and + together open this screen.");
        section("SAVED DATA");
        {
            const bool asking = ui.confirm == ui.rows;
            if (row("Clear the board's saved data", Button, nullptr, 0, false, asking ? "Press again" : "Clear",
                    "What the arcade board keeps when it is off: best times, credits, the test menu's settings. "
                    "Cleared, it starts as a new board: its settings screen, then the attract demo.",
                    true, PreviewNone, asking)
                    .press) {
                if (!asking) ui.confirm = ui.rows - 1;
                else ui.confirm = -1, result = ClearSaved;
            }
        }
        end_list();
        break;
    }
    }

    // keep the focus on a row of this page
    ui.rows_seen[ui.tab] = ui.rows;
    if (cur >= ui.rows) cur = std::max(0, ui.rows - 1);

    // ---- the panel at the right: the chosen row, explained ----
    {
        const ImVec2 a(o.x + W - side_w, body_y), b(o.x + W, fy);
        dl->AddRectFilled(a, b, kSide);
        dl->AddRectFilled(ImVec2(a.x - 2, a.y), ImVec2(a.x, b.y), kLine);
        const float x = a.x + 22, w = side_w - 44;
        float y = a.y + 18;
        auto para = [&](float size, ImU32 col, const std::string &s, bool bold = false) {
            text(dl, size, ImVec2(x, y), col, s.c_str(), bold, w);
            y += ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, w, s.c_str()).y + 8;
        };
        Controls &c = cfg_.controls;
        if (ui.tab == TabControls && cur == ui.pad_row) {
            const PadSlot &ps = kSlots[ui.slot];
            const int now_act = slot_action(c, ps), shown = ui.pending == -2 ? now_act : ui.pending;
            para(22, kWhite, ps.name, true);
            para(18, kSoft, ui.pad_edit ? "Change what it does with left / right, then press A. B: leave it as it is."
                                        : "What this button does in the game. Left / right: another button. A: "
                                          "change it. Steering stays on the left stick and the D-pad left / right.");
            y += 6;
            // the chooser
            const float ah = 56, aw = 60;
            const ImVec2 l1(x, y), l2(x + aw, y + ah), r1(x + w - aw, y), r2(x + w, y + ah);
            ImGui::SetCursorScreenPos(l1);
            if (ImGui::InvisibleButton("act-", ImVec2(aw, ah)) && tapped())
                ui.pad_edit = true, ui.pending = next_action(shown, -1);
            ImGui::SetCursorScreenPos(r1);
            if (ImGui::InvisibleButton("act+", ImVec2(aw, ah)) && tapped())
                ui.pad_edit = true, ui.pending = next_action(shown, 1);
            dl->AddRectFilled(l1, l2, ui.pad_edit ? kArrowHit : kArrow, 12);
            dl->AddRectFilled(r1, r2, ui.pad_edit ? kArrowHit : kArrow, 12);
            triangle(dl, ImVec2(x + aw / 2, y + ah / 2), 11, -1, kText);
            triangle(dl, ImVec2(r1.x + aw / 2, y + ah / 2), 11, 1, kText);
            text_centred(dl, 20, ImVec2(x + w / 2, y + ah / 2), shown < 0 ? kUnset : kWhite, action_label(shown), true);
            y += ah + 14;
            if (shown != now_act) { // tap Set, or A
                const ImVec2 s1(x, y), s2(x + w, y + 50);
                ImGui::SetCursorScreenPos(s1);
                if (ImGui::InvisibleButton("set", ImVec2(w, 50)) && tapped()) {
                    assign(c, ps, shown);
                    ui.pending = -2;
                    save();
                }
                dl->AddRectFilled(s1, s2, kButton, 12);
                text_centred(dl, 20, ImVec2(x + w / 2, y + 25), kButtonText, "Set  (A)", true);
                y += 62;
                if (shown >= 0) para(15, kGrey, "The button that has it now takes this one's.");
            }
            Controls d;
            d.set_defaults();
            const int def_act = slot_action(d, ps);
            if (now_act != def_act) para(15, kAmber, std::string("Default: ") + action_label(def_act));
        } else {
            para(22, kWhite, ui.title, true);
            para(18, kSoft, ui.desc);
            y += 10;
            // the preview
            const ImVec2 p1(x, y), p2(x + w, y + 170);
            if (ui.preview != PreviewNone) dl->AddRectFilled(p1, p2, kBarBg, 12);
            if (ui.preview == PreviewWide) { // the picture's shape, the arcade's 4:3 dashed
                float r = 4.f / 3;
                if (cfg_.aspect == "16:10") r = 16.f / 10;
                else if (cfg_.aspect == "16:9") r = 16.f / 9;
                else if (cfg_.aspect == "21:9") r = 21.f / 9;
                const float pw = std::min(w, 170 * r), ph = pw / r;
                const ImVec2 q1(x + (w - pw) / 2, y + (170 - ph) / 2), q2(q1.x + pw, q1.y + ph);
                const float hz = q1.y + ph * 0.55f;
                dl->AddRectFilledMultiColor(q1, ImVec2(q2.x, hz), rgb(0x60a5fa), rgb(0x60a5fa), rgb(0x93c5fd), rgb(0x93c5fd));
                dl->AddRectFilled(ImVec2(q1.x, hz), q2, rgb(0x4b5563));
                const float cw = ph * 4 / 3, cx = x + w / 2;
                for (float yy = q1.y; yy < q2.y; yy += 8) { // dashed
                    dl->AddLine(ImVec2(cx - cw / 2, yy), ImVec2(cx - cw / 2, std::min(yy + 4, q2.y)), kAmber, 2);
                    dl->AddLine(ImVec2(cx + cw / 2, yy), ImVec2(cx + cw / 2, std::min(yy + 4, q2.y)), kAmber, 2);
                }
            } else if (ui.preview == PreviewDistance) { // more trees, further away
                dl->AddRectFilled(ImVec2(x, y + 130), p2, rgb(0x4b5563), 12, ImDrawFlags_RoundCornersBottom);
                const int n = std::clamp(cfg_.draw_distance, -2, 2) + 3;
                for (int k = 0; k < n; k++) {
                    const float tx = x + 20 + k * 48, base = y + 130 - k * 14, th = 30.f - k * 3;
                    dl->AddRectFilled(ImVec2(tx, base - th), ImVec2(tx + 10, base), rgb(0x16a34a), 5,
                                      ImDrawFlags_RoundCornersTop);
                }
            } else if (ui.preview == PreviewSteer) { // the stick's travel against the wheel's lock (at a standstill)
                const ImVec2 g0(x + 20, y + 150);
                const float gw = w - 40, gh = 130;
                dl->AddLine(g0, ImVec2(g0.x + gw, g0.y), kToggle, 1);
                dl->AddLine(g0, ImVec2(g0.x, g0.y - gh), kToggle, 1);
                ImVec2 pts[41];
                for (int k = 0; k <= 40; k++) {
                    const float s = k / 40.f;
                    float v = s;
                    if (c.gamepad_fix) {
                        const float u = std::clamp((s - 0.85f) / 0.15f, 0.f, 1.f);
                        v = c.stick_range * std::pow(s, c.stick_expo) + (1.f - c.stick_range) * u * u * (3.f - 2.f * u);
                    }
                    pts[k] = ImVec2(g0.x + s * gw, g0.y - std::clamp(v, 0.f, 1.f) * gh);
                }
                dl->AddPolyline(pts, 41, kBar, ImDrawFlags_None, 3.0f);
                text(dl, 13, ImVec2(x + w / 2 - 12, y + 152), kGrey, "stick");
                text(dl, 13, ImVec2(x + 24, y + 4), kGrey, "wheel");
            } else if (ui.preview == PreviewRom) { // the ROM set
                float yy = y + 14;
                auto line = [&](float size, ImU32 col, const std::string &s) {
                    text(dl, size, ImVec2(x + 14, yy), col, s.c_str(), false, w - 28);
                    yy += ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, w - 28, s.c_str()).y + 6;
                };
                line(17, kWhite, std::string("Daytona USA, ") + set_label(M2_ROMSET));
                line(15, rom_ok_ ? rgb(0x4ade80) : rgb(0xfb923c), rom_message_);
                if (!error_.empty()) line(15, rgb(0xf87171), error_);
                line(13, kGrey, cfg_.rom_path);
            }
        }
    }

    ImGui::End();
    ImGui::PopStyleVar(3);
    return result;
}

} // namespace app

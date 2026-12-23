// The port's debug window (stage A4 M4). See debug_window.h.

#include "debug_window.h"

#include <algorithm>
#include <imgui.h>
#include <cstdio>
#include <cfloat>
#include "ship/window/gui/GuiWindow.h"
#include "ship/window/Window.h"
#include "port/contpak.h"
#include "port/port_log.h"
#include "port/script.h"
#include "port/screenshot.h"
#include "port/tex_cache.h"
#include "port/audio_out.h"
#include "port/libaudio.h"
#include "port/image2d.h"
#include "port/picture.h"
#include "port/sprint.h"
#include "port/enhance.h"
#include "port/report.h"
#include "port/mouse_menu.h"   // (U64) the side button and Escape on menus
#include "port/record_steps.h"   // (M20, from Eternal Chaos)
#include "port/tools.h"
#include "port/mods.h"
#include "port/controls_help.h"   // (U83) the pad's connection note
#include <sstream>
#include "ship/config/ConsoleVariable.h"
#include "engine/crash.h"
#include "engine/graphics.h"
#include "globals.h"

void selectResMode(u8 mode);   // src/ui/menus/options/OptionsConfigControl.cpp

namespace {

PortDebugFrame gFrame = {};
std::shared_ptr<Ship::ConsoleVariable> gCvars;   // for the 2D filter settings (stage F)
std::weak_ptr<Ship::Window> gWindow;   // Alt+Enter toggles its full screen (Q46)

const char* AppStateName(int s) {
    switch (s) {
    case 0: return "intro";
    case 1: return "game";
    case 2: return "Controller Pak menu";
    case 3: return "Controller Pak check";
    case 4: return "no controller";
    case 5: return "region check";
    }
    return "?";
}
const char* GameStateName(int s) {
    switch (s) {
    case 0: return "(none)";
    case 1: return "walking";
    case 2: return "combat";
    case 3: return "pause";
    case 5: case 6: case 7: return "menu (trainer/shop)";
    case 8: return "pause menu";   // Start while walking (A5 G6: GameTrek's menu branch, default case)
    case 9: return "walking (9)";
    case 10: return "game state mod";
    case 12: return "dialogue";
    case 14: return "cinematic";
    case 15: return "title";
    case 17: return "Controller Pak";
    case 19: return "credits";
    }
    return "?";
}
const char* TitleMenuName(int s) {
    switch (s) {
    case -1: return "(no menu)";
    case 0: return "press Start";
    case 1: return "start menu";
    case 2: return "name entry";
    case 3: return "load menu";
    case 4: return "options";
    case 6: return "new game";
    case 11: return "load game";
    }
    return "?";
}

// The N64 buttons held, by name.
void ButtonsText(u32 b, char* out, size_t len) {
    static const struct { u32 bit; const char* name; } kNames[] = {
        {0x8000, "A"},  {0x4000, "B"},     {0x2000, "Z"},     {0x1000, "Start"}, {0x0800, "DUp"},
        {0x0400, "DDown"}, {0x0200, "DLeft"}, {0x0100, "DRight"}, {0x0020, "L"},  {0x0010, "R"},
        {0x0008, "CUp"}, {0x0004, "CDown"}, {0x0002, "CLeft"}, {0x0001, "CRight"},
    };
    out[0] = 0;
    for (auto& n : kNames)
        if (b & n.bit) {
            if (out[0]) strncat(out, " ", len - strlen(out) - 1);
            strncat(out, n.name, len - strlen(out) - 1);
        }
    if (b & 0x000F0000) {   // the game's stick "buttons" (ANA_*)
        if (out[0]) strncat(out, " ", len - strlen(out) - 1);
        strncat(out, "stick", len - strlen(out) - 1);
    }
    if (!out[0]) snprintf(out, len, "-");
}

class DebugWindow : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;

  private:
    char mNoteText[1024] = "";   // (U75: 240 cut Jeremy's note of 2026-11-28-123554)
    int mNoteTag = 0, mNoteWeight = 2;
    bool mNoteFocus = true;
    void DrawNoteBox() {
        static const char* const kTags[6] = { "bug", "feel", "ui", "art", "text", "idea" };
        static const char* const kTagNames[6] = { "Bug", "Feel", "UI", "Art", "Text", "Idea" };
        static const char* const kWeights[3] = { "1: polish", "2: a player would complain", "3: blocks play" };
        ImGuiIO& io = ImGui::GetIO();
        // (U62, Jeremy 2026-11-27: "very small"): sized to the window, its text too (twice ImGui's at 1440 high)
        float scale = io.DisplaySize.y / 720.0f;
        if (scale < 1.0f) scale = 1.0f;
        float width = io.DisplaySize.x * 0.5f;
        if (width < 460.0f * scale) width = 460.0f * scale;
        if (width > io.DisplaySize.x * 0.9f) width = io.DisplaySize.x * 0.9f;
        // (ImGui counts from the desktop's corner here, not the game window's: its windows may leave the game's)
        const ImGuiViewport* game = ImGui::GetMainViewport();
        ImGui::SetNextWindowViewport(game->ID);
        ImGui::SetNextWindowPos(ImVec2(game->Pos.x + io.DisplaySize.x * 0.5f, game->Pos.y + io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
        ImGui::SetNextWindowFocus();
        bool done = false, skip = false;
        if (ImGui::Begin("Bug report: what happened?", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                                                                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
            ImGui::SetWindowFontScale(scale);
            ImGui::TextWrapped("The report is saved (its screenshot and save too). A few words make it much easier to fix.");
            ImGui::Spacing();
            for (int i = 0; i < 6; i++) {
                if (i) ImGui::SameLine();
                ImGui::RadioButton(kTagNames[i], &mNoteTag, i);
            }
            for (int i = 0; i < 3; i++) {
                if (i) ImGui::SameLine();
                ImGui::RadioButton(kWeights[i], &mNoteWeight, i + 1);
            }
            ImGui::Spacing();
            if (mNoteFocus) {
                ImGui::SetKeyboardFocusHere();
                mNoteFocus = false;
            }
            ImGui::SetNextItemWidth(-1.0f);
            if (ImGui::InputTextWithHint("##whathappened", "What happened? (Enter: add it, Escape: skip)", mNoteText,
                                         sizeof mNoteText, ImGuiInputTextFlags_EnterReturnsTrue))
                done = true;
            ImGui::Spacing();
            ImVec2 button(ImGui::GetFontSize() * 9.0f, ImGui::GetFrameHeight() * 1.4f);
            if (ImGui::Button("Add note (Enter)", button)) done = true;
            ImGui::SameLine();
            if (ImGui::Button("Skip (Esc)", button) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) skip = true;
        }
        ImGui::End();
        if (done || skip) {
            Port_ReportNoteBoxDone(skip ? nullptr : kTags[mNoteTag], mNoteWeight, mNoteText);
            mNoteText[0] = '\0';
            mNoteTag = 0;
            mNoteWeight = 2;
            mNoteFocus = true;
        }
    }

  protected:
    // The developer's keys (port/tools.h: Port_ToolsDevKeys)
    void DevKeys() {
        // F2 shows or hides the panel
        if (ImGui::IsKeyPressed(ImGuiKey_F2, false)) ToggleVisibility();
        // F9 / F10: quick save / quick load (port/tools.h, stage T5)
        if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) Port_ToolsRequestSave("quick");
        if (ImGui::IsKeyPressed(ImGuiKey_F10, false)) Port_ToolsRequestLoad("quick");
        // F4: record a story step by playing: start, and stop (port/record_steps.h, M20)
        if (ImGui::IsKeyPressed(ImGuiKey_F4, false)) Port_RecordStepsToggle();
        // F7: win the battle; Shift+F7: lose it (port/tools.h, stage T3)
        if (ImGui::IsKeyPressed(ImGuiKey_F7, false))
            Port_ToolsRequestBattle(!(ImGui::IsKeyDown(ImGuiKey_LeftShift) || ImGui::IsKeyDown(ImGuiKey_RightShift)));
        // F6 held: skip (port/tools.h, stage T2)
        {
            static bool held = false;
            bool now = ImGui::IsKeyDown(ImGuiKey_F6);
            if (now != held) Port_ToolsSetSkip(now);
            held = now;
        }
        // F5 held: turbo (port/tools.h, stage T1); a script's `turbo` stays as set
        {
            static bool held = false;
            bool now = ImGui::IsKeyDown(ImGuiKey_F5);
            if (now && !held) Port_ToolsSetTurbo(4);
            if (!now && held) Port_ToolsSetTurbo(1);
            held = now;
        }
    }
    void UpdateElement() override {
        // runs every frame, shown or not. A player has F11, F12, Tab and Alt+Enter; the rest are the developer's (port/tools.h)
        if (Port_ToolsDevKeys()) DevKeys();
        // F12: a screenshot of the game's picture (port/screenshot.h), saved to screens/ next to the exe
        if (ImGui::IsKeyPressed(ImGuiKey_F12, false)) Port_ScreenshotRequest("");
        // F11: a bug report with a screenshot (port/report.h, stage J)
        if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) Port_ReportRequest();
        // the F11 notice (report.h): a dark box at the top centre over every screen, sized to the window
        if (const char* notice = Port_ReportNoticeText()) {
            ImGuiIO& io = ImGui::GetIO();
            ImFont* font = ImGui::GetFont();
            float size = io.DisplaySize.y / 36.0f;
            if (size < 14.0f) size = 14.0f;
            ImVec2 text = font->CalcTextSizeA(size, FLT_MAX, 0.0f, notice);
            float pad = size * 0.6f;
            const ImVec2 at = ImGui::GetMainViewport()->Pos;   // (the game window's corner on the desktop)
            ImVec2 pos(at.x + (io.DisplaySize.x - text.x) * 0.5f, at.y + io.DisplaySize.y * 0.06f);
            ImDrawList* dl = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
            dl->AddRectFilled(ImVec2(pos.x - pad, pos.y - pad), ImVec2(pos.x + text.x + pad, pos.y + text.y + pad),
                              IM_COL32(16, 16, 16, 230), size * 0.3f);   // (U63: grey and white, was purple)
            dl->AddRect(ImVec2(pos.x - pad, pos.y - pad), ImVec2(pos.x + text.x + pad, pos.y + text.y + pad),
                        IM_COL32(225, 225, 225, 255), size * 0.3f, 0, 2.0f);
            dl->AddText(font, size, pos, IM_COL32(255, 255, 255, 255), notice);
        }
        // U83: a pad connecting or going: a small note at the bottom centre for 3 seconds (port/controls_help.h)
        if (const char* pad = Port_ControlsPadNoticeText()) {
            ImGuiIO& io = ImGui::GetIO();
            ImFont* font = ImGui::GetFont();
            float size = io.DisplaySize.y / 40.0f;
            if (size < 13.0f) size = 13.0f;
            ImVec2 text = font->CalcTextSizeA(size, FLT_MAX, 0.0f, pad);
            float padX = size * 0.6f;
            const ImVec2 at = ImGui::GetMainViewport()->Pos;
            ImVec2 pos(at.x + (io.DisplaySize.x - text.x) * 0.5f, at.y + io.DisplaySize.y * 0.86f);
            ImDrawList* dl = ImGui::GetForegroundDrawList(ImGui::GetMainViewport());
            dl->AddRectFilled(ImVec2(pos.x - padX, pos.y - padX), ImVec2(pos.x + text.x + padX, pos.y + text.y + padX),
                              IM_COL32(16, 16, 16, 220), size * 0.3f);
            dl->AddText(font, size, pos, IM_COL32(255, 255, 255, 255), pad);
        }
        // U59 (Jeremy, 2026-11-26): after F11, "what happened?": the type, how bad, a line of words; Enter adds it to the
        // report, Escape skips (port/report.h). The pointer is up meanwhile (port/main.cpp) and the game gets no input.
        if (Port_ReportNoteBoxOpen()) DrawNoteBox();
        // U64 (Jeremy 2026-11-27): on a menu with BACK showing, the mouse's side button (back) and Escape press B
        else if (Port_MouseBackShown() && !Port_ScriptActive() &&
                 (ImGui::IsKeyPressed(ImGuiKey_Escape, false) || ImGui::IsMouseClicked(ImGuiMouseButton(3), false)))
            Port_MousePressButton(0x4000);
        // Alt+Enter: full screen or a window (Q46; libultraship's F11 for it is moved off, port/main.cpp)
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) && (ImGui::IsKeyDown(ImGuiKey_LeftAlt) || ImGui::IsKeyDown(ImGuiKey_RightAlt)))
            if (auto w = gWindow.lock()) w->ToggleFullscreen();
    }
    void DrawElement() override {
        const Port_GameStatus& s = gFrame.status;
        ImGui::Text("Retrace %u  (%.1f a second)", gFrame.retraces, gFrame.rate);
        ImGui::Separator();
        ImGui::Text("App state:   %d  %s", s.appState, AppStateName(s.appState));
        if (s.appState == 1) ImGui::Text("Game state:  %d  %s", s.gameState, GameStateName(s.gameState));
        if (s.titleMenu >= 0) ImGui::Text("Title menu:  %d  %s", s.titleMenu, TitleMenuName(s.titleMenu));
        if (s.pauseSection >= 0) ImGui::Text("Pause page:  %d, options page %d", s.pauseSection, s.optionsPage);
        if (s.walking) ImGui::Text("Player at:   %.1f, %.1f (walk-to)", s.playerX, s.playerZ);
        if (s.combatState >= 0) ImGui::Text("Combat state: %d", s.combatState);
        ImGui::Text("Ticker %u, delta %.0f, tasks %u", s.ticker, s.delta, gFrame.tasks);
        ImGui::Text("Frames drawn %u, dropped %u, GUI only %u", gFrame.drawn, gFrame.dropped, gFrame.guiOnly);
        ImGui::Text("Heap: %u KB used, %u KB free", s.heapUsed / 1024, s.heapFree / 1024);
        char buttons[128];
        ButtonsText(s.buttons, buttons, sizeof(buttons));
        ImGui::Text("Port 1: %s", buttons);
        ImGui::Separator();
        if (Port_ContPakPresent()) ImGui::Text("Controller Pak: in (%d writes)", Port_ContPakWrites());
        else ImGui::Text("Controller Pak: none");
        if (Port_ScriptActive()) ImGui::Text("Script: line %d, %d failure(s)", Port_ScriptLine(), Port_ScriptFailures());
        ImGui::Separator();
        // sound (A6 S3, port/audio_out.h): the queue and the output change every frame, so the lines are made twice
        // a second, with the queue's and the output's ranges over that half second
        {
            static char lines[4][160];
            static double nextAt = 0;
            static int32_t qMin = 1 << 30, qMax = -1, bMin = 1 << 30, bMax = -1;
            const Port_AudioOutStats* ao = Port_AudioOutGetStats();
            const Port_AudioStats* syn = Port_AudioGetStats();
            qMin = ao->queued < qMin ? ao->queued : qMin;
            qMax = ao->queued > qMax ? ao->queued : qMax;
            bMin = ao->buffered < bMin ? ao->buffered : bMin;
            bMax = ao->buffered > bMax ? ao->buffered : bMax;
            double now = ImGui::GetTime();
            if (now >= nextAt) {
                nextAt = now + 0.5;
                snprintf(lines[0], sizeof lines[0], "Sound: peak %.1f, RMS %.1f dBFS (last 10 s); voices playing %d",
                         ao->peakDb, ao->rmsDb, syn->voicesPlaying);
                snprintf(lines[1], sizeof lines[1], "Queue %d-%d samples (%s), output holds %d-%d", qMin, qMax,
                         ao->fixedClock ? "fixed clock" : "paced by the output", bMin, bMax);
                snprintf(lines[2], sizeof lines[2], "Underruns %u, clipped %u, dropped changes %u, refused %u",
                         ao->underruns, syn->clipped, syn->eventsDropped, syn->badSamples + syn->badReads);
                snprintf(lines[3], sizeof lines[3], "Music %.2f, effects %.2f (the options' volumes)", gGlobals.VolBGM,
                         gGlobals.VolSFX);
                qMin = bMin = 1 << 30;
                qMax = bMax = -1;
            }
            for (auto& l : lines) ImGui::TextUnformatted(l);
        }
        ImGui::Separator();
        // the texture cache (port/tex_cache.h): what Fast3D was told to forget, and the test switch
        Port_TexCounts tex = Port_TexGetCounts();
        ImGui::Text("Textures dropped %llu (frees %llu, in place %llu)", (unsigned long long)tex.dropped,
                    (unsigned long long)tex.freed, (unsigned long long)tex.changed);
        bool clearCache = Port_TexClearEveryFrame();
        if (ImGui::Checkbox("Clear the texture cache every frame (test)", &clearCache)) {
            Port_TexSetClearEveryFrame(clearCache);
            Port_Log("debug window: clear the texture cache every frame %s", clearCache ? "on" : "off");
        }
        // the video mode (A5 G7): the options menu offers Normal and High Resolution only (its Right goes no further
        // than High), so 32 Bit Color is reached from here; the same switch the menu makes (selectResMode)
        ImGui::Text("Screen %ux%u, %u-bit", Graphics::GetHRes(), Graphics::GetVRes(), Graphics::GetColorDepth());
        int mode = gGlobals.scene.ResolutionSelect;
        if (ImGui::Combo("Video mode (test)", &mode, res_mode_string, 3) && mode != gGlobals.scene.ResolutionSelect) {
            selectResMode((u8)mode);
            Port_Log("debug window: video mode %d, %s", mode, res_mode_string[mode]);
        }
        // the 2D texture filter (stage F; port/image2d.h): the saved setting (upscaled, crisp or smooth; sharp only shows while
        // the config has it), and a per-kind override (not saved) for judging each kind by eye
        {
            static const char* const kChoices[] = {"Upscaled (4x by a filter)", "Crisp (pixel art)",
                                                   "Smooth (the N64 filter stretched)", "Sharp (CVar only)"};
            static const Port_Image2DFilter kChoiceFilters[] = {PORT_2D_UPSCALED, PORT_2D_CRISP, PORT_2D_SMOOTH, PORT_2D_SHARP};
            static const char* const kOverrides[] = {"(the setting)", "smooth", "sharp", "crisp", "upscaled"};
            Port_Image2DFilter cur = Port_Image2DGetSetting();
            int choice = cur == PORT_2D_UPSCALED ? 0 : cur == PORT_2D_CRISP ? 1 : cur == PORT_2D_SMOOTH ? 2 : 3;
            if (ImGui::Combo("2D filter", &choice, kChoices, cur == PORT_2D_SHARP ? 4 : 3)) {
                Port_Image2DSetSetting(kChoiceFilters[choice]);
                if (gCvars) { gCvars->SetInteger("gAmann2DFilter", kChoiceFilters[choice]); gCvars->Save(); }
                Port_Log("debug window: 2D filter %s", Port_Image2DFilterName(kChoiceFilters[choice]));
            }
            Port_Image2DSharpStats sh = Port_Image2DSharpGetStats();
            ImGui::Text("Sharp copies %u (%llu KB); made %u, dropped %u", sh.copies, (unsigned long long)(sh.bytes / 1024),
                        sh.made, sh.dropped);
            if (ImGui::TreeNode("2d kinds", "2D kinds (override, test)")) {
                // (a widget's ImGui identity is its label: it must not carry the changing counts, or an open
                // dropdown loses itself and ImGui asserts; the counts are plain text beside it)
                for (int k = PORT_2D_TEXT; k < PORT_2D_KINDS; k++) {
                    int o = Port_Image2DGetOverride((Port_Image2DKind)k) + 1;
                    u32 draws = 0;
                    for (int i = 0; i < PORT_2D_FILTERS; i++)
                        draws += Port_Image2DDrawCount((Port_Image2DKind)k, (Port_Image2DFilter)i);
                    ImGui::PushID(k);
                    ImGui::SetNextItemWidth(120);
                    if (ImGui::Combo("##override", &o, kOverrides, 5)) {
                        Port_Image2DSetOverride((Port_Image2DKind)k, o - 1);
                        Port_Log("debug window: 2D kind %s override %s", Port_Image2DKindName((Port_Image2DKind)k),
                                 kOverrides[o]);
                    }
                    ImGui::SameLine();
                    ImGui::Text("%s (%u draws)", Port_Image2DKindName((Port_Image2DKind)k), draws);
                    ImGui::PopID();
                }
                ImGui::TextDisabled("draws since the log's last 2D line; untagged (the sky) stays vanilla");
                ImGui::TreePop();
            }
        }
        // sprinting (port/sprint.h, stage I0): the toggle's state and the pace
        {
            bool on = Port_SprintOn();
            if (ImGui::Checkbox("Sprint (Shift / the left stick's click)", &on)) Port_SprintSet(on);
            ImGui::SameLine();
            ImGui::Text("pace %.2f", Port_SprintFactor());
        }
        // the enhancements (port/enhance.h, stage L0): each row's setting, for this run (the options page saves)
        if (ImGui::TreeNode("Enhancements")) {
            for (u8 i = 0; i < PORT_ENH_COUNT; i++) {
                const PortEnhanceDef* row = Port_EnhanceDef(i);
                int level = Port_EnhanceLevel(i);
                ImGui::PushID(i);
                ImGui::SetNextItemWidth(120);
                if (ImGui::Combo("##setting", &level, row->settingNames, row->settings))
                    Port_EnhanceSet(i, (u8)level, false);
                ImGui::SameLine();
                ImGui::Text("%s %s (%s)", row->id, row->label, row->name);
                ImGui::PopID();
            }
            ImGui::TextDisabled("for this run; the options page's ENHANCEMENTS group saves them");
            ImGui::TreePop();
        }
        // the mods loaded (port/mods.h, stage M4): what each replaces, what the game has loaded, conflicts
        {
            const std::vector<Port_Mod>& mods = Port_Mods();
            if (ImGui::TreeNode("mods", "Mods (%d)", (int)mods.size())) {
                if (!Port_ModsOn()) {
                    ImGui::TextDisabled("Mods are off (a script or the data check).");
                } else if (mods.empty()) {
                    ImGui::TextDisabled("None in %s", Port_ModsFolder().c_str());
                }
                if (!mods.empty())
                    ImGui::TextDisabled("Loaded first to last: a later mod wins a file both replace.");
                // M5: the order for the next start (Up / Down write mods/load-order.txt)
                const std::vector<std::string>& next = Port_ModNextOrder();
                for (int i = 0; i < (int)mods.size(); i++) {
                    const Port_Mod& m = mods[i];
                    ImGui::PushID(i);
                    int at = (int)(std::find(next.begin(), next.end(), m.file) - next.begin());
                    ImGui::BeginDisabled(at <= 0);
                    if (ImGui::SmallButton("Up")) Port_ModMove(m.file, -1);
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    ImGui::BeginDisabled(at >= (int)next.size() - 1);
                    if (ImGui::SmallButton("Down")) Port_ModMove(m.file, +1);
                    ImGui::EndDisabled();
                    ImGui::SameLine();
                    if (!m.opened) {
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "%d. %s: could not be opened (not a readable .o2r)",
                                           i + 1, m.file.c_str());
                        ImGui::PopID();
                        continue;
                    }
                    ImGui::Text("%d. %s %s by %s", i + 1, m.name.c_str(), m.version.c_str(), m.author.c_str());
                    ImGui::TextDisabled("  %s", m.path.c_str());
                    if (!m.description.empty()) ImGui::TextWrapped("  %s", m.description.c_str());
                    if (!Port_ModForThisGame(m)) {   // T0c: listed, not loaded
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "  Made for %s, not loaded (%s)",
                                           Port_ModGameName(m).c_str(), Port_ModFileKinds(m).c_str());
                        ImGui::PopID();
                        continue;
                    }
                    if (!Port_ModMatchesRom(m))
                        ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.35f, 1.0f), "  Made for another ROM (%s)", m.romSha1.c_str());
                    ImGui::Text("  %s; the game has loaded %u so far", Port_ModFileKinds(m).c_str(), m.loaded);
                    if (!m.files.empty() && ImGui::TreeNode("files", "Its files (%d)", (int)m.files.size())) {
                        for (const Port_ModFile& f : m.files)
                            ImGui::Text("%s %d%s", Port_BorgKindName(f.type), (int)f.borg, f.used ? "" : "  (another mod's is used)");
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (Port_ModOrderChanged()) {
                    ImGui::Separator();
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "The next start's order (saved in %s):", kPortModOrderFile);
                    for (int i = 0; i < (int)next.size(); i++) ImGui::Text("  %d. %s", i + 1, next[i].c_str());
                }
                std::vector<Port_ModConflict> conflicts = Port_ModConflicts();
                if (!conflicts.empty()) {
                    ImGui::Separator();
                    ImGui::TextColored(ImVec4(1.0f, 0.8f, 0.4f, 1.0f), "Files more than one mod replaces (%d):", (int)conflicts.size());
                    for (const Port_ModConflict& c : conflicts) {
                        std::string who;
                        for (int k : c.mods) who += (who.empty() ? "" : ", ") + mods[k].name;
                        ImGui::Text("  %s %d: %s; %s's is used", Port_BorgKindName(c.type), (int)c.borg, who.c_str(),
                                    c.used >= 0 ? mods[c.used].name.c_str() : "?");
                    }
                }
                ImGui::TreePop();
            }
        }
        // cheats, god mode, time and weather, noclip (port/tools.h, stages T8-T11)
        if (ImGui::TreeNode("Cheats and the world")) {
            {
                bool god = Port_ToolsGod();
                if (ImGui::Checkbox("God mode (the party takes no damage)", &god)) Port_ToolsSetGod(god);
                bool noclip = Port_ToolsNoclip();
                if (ImGui::Checkbox("Noclip (through walls, height kept)", &noclip)) Port_ToolsSetNoclip(noclip);
            }
            ImGui::TextUnformatted("The game's cheats:");
            for (int i = 0; i < Port_ToolsCheatCount(); i++) {
                if (i % 4) ImGui::SameLine();
                if (ImGui::SmallButton(Port_ToolsCheatName(i))) Port_ToolsCheat(Port_ToolsCheatName(i), 0);
            }
            int hour = 0, minute = 0, kind = 0;
            if (Port_ToolsWorldStatus(&hour, &minute, &kind)) {
                ImGui::Text("Now %02d:%02d, %s", hour, minute, Port_ToolsWeatherName(kind));
                static int setHour = 12, setMinute = 0;
                ImGui::SetNextItemWidth(80);
                ImGui::InputInt("hour", &setHour, 1);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(80);
                ImGui::InputInt("minute", &setMinute, 5);
                ImGui::SameLine();
                if (ImGui::Button("Set time")) Port_ToolsSetTime(setHour, setMinute);
                for (int k = 0; k < 4; k++) {
                    if (k) ImGui::SameLine();
                    if (ImGui::SmallButton(Port_ToolsWeatherName(k))) Port_ToolsSetWeather(k, -1.0f);
                }
            } else ImGui::TextDisabled("(no world)");
            ImGui::TreePop();
        }
        // an encounter (port/tools.h, stage T7): enemies by name, a battle here
        if (ImGui::TreeNode("Encounter")) {
            static char enemies[128] = "GiantRat";
            ImGui::SetNextItemWidth(260);
            ImGui::InputText("enemies (names, spaces)", enemies, sizeof(enemies));
            if (ImGui::Button("Fight")) {
                int ents[12];
                int n = 0;
                std::string word;
                std::istringstream in(enemies);
                while (n < 12 && in >> word) {
                    int e = Port_ToolsEntityFind(word.c_str());
                    if (e >= 0) ents[n++] = e;
                    else Port_Log("debug window: no entity named %s", word.c_str());
                }
                if (n) Port_ToolsRequestEncounter(ents, n);
            }
            static char find[32] = "";
            ImGui::SetNextItemWidth(160);
            ImGui::InputText("find a name", find, sizeof(find));
            if (find[0]) {
                int shown = 0;
                std::string f = find;
                for (auto& ch : f) ch = (char)tolower((unsigned char)ch);
                for (int i = 0; i < Port_ToolsEntityCount() && shown < 20; i++) {
                    std::string lower = Port_ToolsEntityName(i);
                    for (auto& ch : lower) ch = (char)tolower((unsigned char)ch);
                    if (lower.find(f) == std::string::npos) continue;
                    ImGui::SameLine();
                    ImGui::TextUnformatted(Port_ToolsEntityName(i));
                    shown++;
                }
            }
            ImGui::TreePop();
        }
        // flags and party (port/tools.h, stage T6)
        if (ImGui::TreeNode("Party and flags")) {
            for (int m = 0; m < Port_ToolsPartyCount(); m++) {
                if (!*Port_ToolsPartyName(m)) continue;
                ImGui::PushID(m);
                ImGui::Text("%d: %s", m, Port_ToolsPartyName(m));
                for (int st = 0; st < 7; st++) {
                    ImGui::SameLine();
                    ImGui::PushID(st);
                    int v = Port_ToolsPartyStat(m, st, true);
                    ImGui::SetNextItemWidth(44);
                    if (ImGui::InputInt(Port_ToolsStatName(st), &v, 0)) Port_ToolsPartySetStat(m, st, v);
                    ImGui::PopID();
                }
                ImGui::PopID();
            }
            static int recruit = 0;
            ImGui::SetNextItemWidth(120);
            if (ImGui::BeginCombo("recruit", Port_ToolsRecruitName(recruit))) {
                for (int i = 0; i < Port_ToolsRecruitCount(); i++)
                    if (ImGui::Selectable(Port_ToolsRecruitName(i), i == recruit)) recruit = i;
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ImGui::Button("Join")) Port_ToolsRecruit(Port_ToolsRecruitName(recruit));
            static char filter[32] = "";
            ImGui::SetNextItemWidth(160);
            ImGui::InputText("flag filter", filter, sizeof(filter));
            static int number = 0;
            ImGui::SetNextItemWidth(80);
            ImGui::InputInt("flag #", &number, 0);
            ImGui::SameLine();
            if (ImGui::Button("on")) Port_ToolsFlagSet(number, true);
            ImGui::SameLine();
            if (ImGui::Button("off")) Port_ToolsFlagSet(number, false);
            ImGui::BeginChild("flags", ImVec2(0, 160), true);
            for (int i = 0; i < Port_ToolsFlagCount(); i++) {
                const char* name = Port_ToolsFlagName(i);
                if (filter[0]) {
                    std::string lower = name, f = filter;
                    for (auto& ch : lower) ch = (char)tolower((unsigned char)ch);
                    for (auto& ch : f) ch = (char)tolower((unsigned char)ch);
                    if (lower.find(f) == std::string::npos) continue;
                }
                ImGui::PushID(i);
                bool on = Port_ToolsFlagGet(Port_ToolsFlagNumber(i));
                if (ImGui::Checkbox(name, &on)) Port_ToolsFlagSet(Port_ToolsFlagNumber(i), on);
                ImGui::SameLine();
                ImGui::TextDisabled("%d", Port_ToolsFlagNumber(i));
                ImGui::PopID();
            }
            ImGui::EndChild();
            ImGui::TreePop();
        }
        // the warp (port/tools.h, stage T4): the map, the cell, the position; the current map's cells as a grid
        if (ImGui::TreeNode("Warp (verification only: the walk's story flags are skipped)")) {
            const Port_GameStatus& st = gFrame.status;
            ImGui::Text("now: map %d, cell (%d, %d), at (%.1f, %.1f) in the cell", st.map, st.cellX, st.cellY, st.cellPosX, st.cellPosZ);
            static int map = 0, cx = 1, cy = 1;
            static float wx = -1.0f, wz = -1.0f;
            ImGui::SetNextItemWidth(60); ImGui::InputInt("map", &map, 0);
            ImGui::SameLine(); ImGui::SetNextItemWidth(60); ImGui::InputInt("cell x", &cx, 0);
            ImGui::SameLine(); ImGui::SetNextItemWidth(60); ImGui::InputInt("cell y", &cy, 0);
            ImGui::SetNextItemWidth(60); ImGui::InputFloat("x", &wx, 0, 0, "%.1f");
            ImGui::SameLine(); ImGui::SetNextItemWidth(60); ImGui::InputFloat("z", &wz, 0, 0, "%.1f");
            ImGui::SameLine(); ImGui::TextDisabled("(-1: the cell's centre)");
            if (ImGui::Button("Warp")) Port_ToolsRequestWarp(map, cx, cy, wx, wz);
            ImGui::TextDisabled("this map's cells (click one: its centre)");
            for (int y = 1; y <= 29; y++) {
                bool any = false;
                for (int x = 1; x <= 21; x++) any |= Port_ToolsCellExists(x, y);
                if (!any) continue;
                for (int x = 1; x <= 21; x++) {
                    ImGui::PushID(y * 32 + x);
                    bool here = st.cellX == x && st.cellY == y;
                    if (Port_ToolsCellExists(x, y)) {
                        if (ImGui::SmallButton(here ? "@" : ".")) Port_ToolsRequestWarp(st.map, x, y, -1.0f, -1.0f);
                    } else ImGui::TextDisabled(" ");
                    ImGui::PopID();
                    if (x < 21) ImGui::SameLine(0, 2);
                }
            }
            ImGui::TreePop();
        }
        // the save library (port/tools.h, stage T5): a name, Save / Load, the files
        if (ImGui::TreeNode("Save library (F9 quick save, F10 quick load)")) {
            static char name[32] = "quick";
            ImGui::SetNextItemWidth(160);
            ImGui::InputText("name", name, sizeof(name));
            ImGui::SameLine();
            if (ImGui::Button("Save")) Port_ToolsRequestSave(name);
            ImGui::SameLine();
            if (ImGui::Button("Load")) Port_ToolsRequestLoad(name);
            int n = Port_ToolsSaveCount();
            for (int i = 0; i < n; i++) {
                ImGui::PushID(i);
                if (ImGui::SmallButton("load")) Port_ToolsRequestLoad(Port_ToolsSaveName(i));
                ImGui::SameLine();
                ImGui::TextUnformatted(Port_ToolsSaveName(i));
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        // the splash skip (port/boot.h): saved; takes effect at the next start
        {
            bool skip = gCvars ? gCvars->GetInteger("gAmannSkipSplash", 0) != 0 : Port_SkipSplash();
            if (ImGui::Checkbox("Skip the splash screens (next start)", &skip)) {
                if (gCvars) { gCvars->SetInteger("gAmannSkipSplash", skip ? 1 : 0); gCvars->Save(); }   // (saved at once)
                Port_SetSkipSplash(skip);
                Port_Log("debug window: skip splash %s", skip ? "on" : "off");
            }
        }
        // (Q46b) a real access violation, to see the crash box and the report as a tester would; Ctrl must be held
        if (ImGui::Button("Test the crash box (hold Ctrl)") && ImGui::GetIO().KeyCtrl) {
            Port_Log("debug window: a test crash");
            volatile int* nowhere = nullptr;
            *nowhere = 1;
        }
        ImGui::SameLine();   // (and the game's own CRASH, which goes another way there)
        if (ImGui::Button("Test the game's own stop (hold Ctrl)") && ImGui::GetIO().KeyCtrl)
            Port_GameCrash("debug window", "a test of the game's own stop");
        // (M23, from Eternal Chaos) a bug report with a note (port/report.h): F11 takes the note typed here too
        {
            static char note[160] = "";
            ImGui::SetNextItemWidth(360);
            if (ImGui::InputTextWithHint("##reportnote", "a note for the next bug report", note, sizeof(note))) Port_ReportSetNote(note);
            ImGui::SameLine();
            if (ImGui::Button("Report (F11)")) {
                Port_ReportSetNote(note);
                Port_ReportRequest();
                note[0] = 0;
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("reports/<date-time>/: a screenshot, the game's state, the set flags, and a save of this moment\n"
                                  "(also in the Save library as report-<date-time>).");
        }
        int stubs = Port_StubCount();
        if (ImGui::TreeNode("stubs", "Stubs reached: %d", stubs)) {
            for (int i = 0; i < stubs; i++) ImGui::BulletText("%s", Port_StubName(i));
            ImGui::TreePop();
        }
        ImGui::TextDisabled("F2: hide   F12: screenshot   F11: bug report   F4: record a story step   F5 (hold): turbo x4   F6 (hold): skip   F7: win the battle (Shift: lose)   F9/F10: quick save/load");
    }
};

} // namespace

void Port_DebugSetFrame(const PortDebugFrame& frame) { gFrame = frame; }

std::shared_ptr<Ship::GuiWindow> Port_MakeDebugWindow(std::shared_ptr<Ship::ConsoleVariable> cvars,
                                                      std::shared_ptr<Ship::Window> window) {
    gCvars = cvars;
    gWindow = window;
    // U55 (Jeremy, 2026-11-26: "I would like the F2 menu not to open by default anymore"): hidden at every start, F2
    // shows it. Its CVar is cleared first: closing it with its X left the CVar at 1 (ImGui sets the window's flag, not
    // the CVar), so it came back open each time.
    cvars->ClearVariable("gWindows.AmannDebug");
    return std::make_shared<DebugWindow>(cvars, window, "gWindows.AmannDebug", false, "Ship Of Amann",
                                         ImVec2(340, 300), 0);
}

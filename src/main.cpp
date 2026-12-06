#include "imgui.h"
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"

#include <SDL.h>
#include <SDL_opengl.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;

constexpr ImVec4 BG{0.047f, 0.055f, 0.078f, 1.0f};
constexpr ImVec4 PANEL{0.075f, 0.086f, 0.118f, 1.0f};
constexpr ImVec4 PANEL_ALT{0.095f, 0.102f, 0.139f, 1.0f};
constexpr ImVec4 PINK{0.94f, 0.47f, 0.68f, 1.0f};
constexpr ImVec4 PINK_BRIGHT{1.0f, 0.56f, 0.75f, 1.0f};
constexpr ImVec4 TEXT{0.91f, 0.90f, 0.94f, 1.0f};
constexpr ImVec4 MUTED{0.55f, 0.57f, 0.65f, 1.0f};
constexpr ImVec4 GREEN{0.45f, 0.84f, 0.67f, 1.0f};
constexpr ImVec4 GOLD{0.95f, 0.72f, 0.43f, 1.0f};

struct Petal {
    float x, y, speed, size, sway, phase, rotation;
};
struct RunState {
    bool active = false;
    bool complete = false;
    int seconds = 20;
    int product = 0;
    Clock::time_point started{};
};

enum class Page { Home, Products, Spoofer, Activity, Settings, Account };

std::filesystem::path preferencesPath() {
    const char* home = std::getenv("HOME");
#ifdef _WIN32
    if (const char* profile = std::getenv("USERPROFILE")) home = profile;
#endif
    return std::filesystem::path(home ? home : ".") / ".config" / "sapru" / "preferences.ini";
}

std::string loadSavedUsername() {
    std::ifstream file(preferencesPath());
    std::string value;
    std::getline(file, value);
    return value;
}

void saveRememberedUsername(bool remember, const std::string& username) {
    std::error_code ec;
    const auto path = preferencesPath();
    if (!remember) {
        std::filesystem::remove(path, ec);
        return;
    }
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::trunc);
    if (file) file << username << '\n';
}

ImU32 color32(ImVec4 c, int alpha = -1) {
    if (alpha >= 0) c.w = static_cast<float>(alpha) / 255.0f;
    return ImGui::ColorConvertFloat4ToU32(c);
}

void drawPetalMark(ImDrawList* draw, ImVec2 center, float size, float t, float alpha = 1.0f) {
    const ImU32 pink = IM_COL32(246, 139, 180, static_cast<int>(205 * alpha));
    const ImU32 light = IM_COL32(255, 202, 219, static_cast<int>(210 * alpha));
    const float r = size * (0.26f + 0.025f * std::sin(t * 2.0f));
    for (int i = 0; i < 5; ++i) {
        const float a = -1.5708f + i * 1.25664f;
        const ImVec2 p(center.x + std::cos(a) * size * 0.37f,
                       center.y + std::sin(a) * size * 0.37f);
        draw->AddCircleFilled(p, r, i == 0 ? light : pink, 16);
    }
    draw->AddCircleFilled(center, size * 0.105f, IM_COL32(255, 229, 214, static_cast<int>(235 * alpha)), 12);
}

void drawPetals(std::vector<Petal>& petals, float dt, ImVec2 screen, float t) {
    auto* draw = ImGui::GetBackgroundDrawList();
    draw->AddRectFilled(ImVec2(0, 0), screen, color32(BG));
    // A few soft ambient halos create depth without external textures.
    draw->AddCircleFilled(ImVec2(screen.x * 0.82f, screen.y * 0.12f), screen.y * 0.34f,
                          IM_COL32(112, 51, 91, 12), 64);
    draw->AddCircleFilled(ImVec2(screen.x * 0.14f, screen.y * 0.91f), screen.y * 0.31f,
                          IM_COL32(61, 74, 118, 13), 64);
    for (auto& p : petals) {
        p.y += p.speed * dt;
        p.x += (std::sin(t * 0.72f + p.phase) * p.sway + std::cos(t * 0.34f + p.phase) * 10.0f) * dt;
        p.rotation += dt * 1.2f;
        if (p.y > screen.y + 18.0f) {
            p.y = -12.0f;
            p.x = std::fmod(p.x + 137.0f, std::max(1.0f, screen.x));
        }
        const float fade = 0.35f + 0.4f * (0.5f + 0.5f * std::sin(p.phase + t));
        const ImVec2 c(p.x, p.y);
        const float r = p.size;
        const ImVec2 a(c.x + std::cos(p.rotation) * r, c.y + std::sin(p.rotation) * r * 0.54f);
        const ImVec2 b(c.x - std::sin(p.rotation) * r * 0.56f, c.y + std::cos(p.rotation) * r * 0.32f);
        const ImU32 col = IM_COL32(249, 151, 190, static_cast<int>(80 * fade));
        draw->AddTriangleFilled(c, a, b, col);
        draw->AddTriangleFilled(c, ImVec2(2*c.x-a.x, 2*c.y-a.y), ImVec2(2*c.x-b.x, 2*c.y-b.y), col);
    }
}

void setTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 16.0f;
    s.ChildRounding = 13.0f;
    s.FrameRounding = 8.0f;
    s.PopupRounding = 9.0f;
    s.ScrollbarRounding = 10.0f;
    s.GrabRounding = 8.0f;
    s.TabRounding = 8.0f;
    s.WindowPadding = ImVec2(20, 18);
    s.FramePadding = ImVec2(12, 10);
    s.ItemSpacing = ImVec2(10, 10);
    s.ItemInnerSpacing = ImVec2(8, 6);
    s.Colors[ImGuiCol_Text] = TEXT;
    s.Colors[ImGuiCol_TextDisabled] = MUTED;
    s.Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    s.Colors[ImGuiCol_ChildBg] = PANEL;
    s.Colors[ImGuiCol_PopupBg] = PANEL_ALT;
    s.Colors[ImGuiCol_Border] = ImVec4(0.24f, 0.24f, 0.31f, 0.55f);
    s.Colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.13f, 0.18f, 1.0f);
    s.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.17f, 0.15f, 0.21f, 1.0f);
    s.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.20f, 0.16f, 0.23f, 1.0f);
    s.Colors[ImGuiCol_Button] = ImVec4(0.72f, 0.31f, 0.49f, 1.0f);
    s.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.85f, 0.39f, 0.57f, 1.0f);
    s.Colors[ImGuiCol_ButtonActive] = ImVec4(0.67f, 0.27f, 0.44f, 1.0f);
    s.Colors[ImGuiCol_Header] = ImVec4(0.68f, 0.29f, 0.46f, 0.33f);
    s.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.78f, 0.34f, 0.52f, 0.43f);
    s.Colors[ImGuiCol_HeaderActive] = ImVec4(0.76f, 0.32f, 0.49f, 0.56f);
    s.Colors[ImGuiCol_CheckMark] = PINK_BRIGHT;
    s.Colors[ImGuiCol_SliderGrab] = PINK;
    s.Colors[ImGuiCol_SliderGrabActive] = PINK_BRIGHT;
    s.Colors[ImGuiCol_Separator] = ImVec4(0.28f, 0.27f, 0.34f, 0.65f);
    s.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0.12f);
    s.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.36f, 0.33f, 0.42f, 0.7f);
}

void sectionTitle(const char* title, const char* subtitle = nullptr) {
    ImGui::TextColored(TEXT, "%s", title);
    if (subtitle) {
        ImGui::SameLine();
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2.0f);
        ImGui::TextColored(MUTED, "%s", subtitle);
    }
}

void statusPill(const char* label, ImVec4 color) {
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(color.x, color.y, color.z, 0.15f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(color.x, color.y, color.z, 0.20f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(color.x, color.y, color.z, 0.20f));
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::SmallButton(label);
    ImGui::PopStyleColor(4);
}

const char* pageTitle(Page p) {
    switch (p) {
        case Page::Home: return "Overview";
        case Page::Products: return "Products";
        case Page::Spoofer: return "Spoofer";
        case Page::Activity: return "Activity";
        case Page::Settings: return "Settings";
        case Page::Account: return "Account";
    }
    return "Overview";
}

const char* gameNames[] = {"VALORANT", "COUNTER-STRIKE 2", "GRAND THEFT AUTO V"};
const char* expiries[] = {"Never", "1 year", "NULL"};
const char* shortNames[] = {"VAL", "CS2", "GTA V"};
const ImU32 gameColors[] = {IM_COL32(206, 74, 104, 255), IM_COL32(228, 147, 77, 255), IM_COL32(93, 160, 129, 255)};

void drawGameCard(int index, float width, RunState& run, int& toastProduct) {
    const bool upcoming = index == 2;
    ImGui::PushID(index);
    ImGui::BeginChild("product_card", ImVec2(width, 318), true, ImGuiWindowFlags_NoScrollbar);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float coverH = 128.0f;
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 coverEnd(p.x + width - 26.0f, p.y + coverH);
    d->AddRectFilled(p, coverEnd, IM_COL32(23, 25, 36, 255), 10.0f);
    d->AddRectFilledMultiColor(p, coverEnd,
        gameColors[index], IM_COL32(69, 49, 78, 255), IM_COL32(29, 34, 51, 255), gameColors[index]);
    // Abstract in-house cover art; no third-party game assets are bundled.
    d->AddCircleFilled(ImVec2(coverEnd.x - 36, p.y + 30), 42, IM_COL32(255, 255, 255, 13), 40);
    d->AddCircle(ImVec2(coverEnd.x - 36, p.y + 30), 57, IM_COL32(255, 255, 255, 22), 48, 1.2f);
    d->AddText(ImVec2(p.x + 15, p.y + 23), IM_COL32(255,255,255,235), shortNames[index]);
    d->AddText(ImVec2(p.x + 15, p.y + 52), IM_COL32(255,255,255,145), index == 0 ? "TACTICAL / 5v5" : index == 1 ? "COMPETITIVE / FPS" : "OPEN WORLD / ACTION");
    ImGui::Dummy(ImVec2(1, coverH + 8));
    ImGui::TextColored(TEXT, "%s", gameNames[index]);
    ImGui::Spacing();
    ImGui::TextColored(MUTED, "ACCESS EXPIRY");
    ImGui::SameLine(width - 111);
    ImGui::TextColored(upcoming ? GOLD : GREEN, "%s", expiries[index]);
    ImGui::Spacing();
    if (upcoming) {
        ImGui::BeginDisabled();
        ImGui::Button("Coming soon", ImVec2(-1, 38));
        ImGui::EndDisabled();
    } else {
        const bool running = run.active && run.product == index;
        if (running) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.19f, 0.16f, 0.22f, 1));
            ImGui::Button("Preview running...", ImVec2(-1, 38));
            ImGui::PopStyleColor();
        } else if (ImGui::Button("Launch preview", ImVec2(-1, 38))) {
            run.active = true;
            run.complete = false;
            run.seconds = 20;
            run.product = index;
            run.started = Clock::now();
            toastProduct = index;
        }
    }
    ImGui::EndChild();
    ImGui::PopID();
}

float runProgress(const RunState& run) {
    if (!run.active) return run.complete ? 1.0f : 0.0f;
    const float elapsed = std::chrono::duration<float>(Clock::now() - run.started).count();
    return std::clamp(elapsed / static_cast<float>(run.seconds), 0.0f, 1.0f);
}

const char* productStep(float p) {
    if (p < 0.18f) return "Preparing product preview";
    if (p < 0.38f) return "Verifying local interface state";
    if (p < 0.61f) return "Building visual session";
    if (p < 0.84f) return "Finishing animated preview";
    return "Finalizing preview";
}

const char* spoofStep(float p) {
    if (p < 0.16f) return "Preparing local preview session...";
    if (p < 0.34f) return "Spoofing HWID... (visual simulation)";
    if (p < 0.52f) return "Spoofing components... (visual simulation)";
    if (p < 0.72f) return "Refreshing device profile... (visual simulation)";
    if (p < 0.90f) return "Verifying simulated changes...";
    return "Completing visual sequence...";
}

void updateRun(RunState& run) {
    if (run.active) {
        const float elapsed = std::chrono::duration<float>(Clock::now() - run.started).count();
        if (elapsed >= run.seconds) {
            run.active = false;
            run.complete = true;
        }
    }
}

void renderProducts(RunState& productRun, int& toastProduct) {
    sectionTitle("Your library", "  /  3 products");
    ImGui::TextColored(MUTED, "A curated collection, ready when you are.");
    ImGui::Spacing();
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float cardWidth = (ImGui::GetContentRegionAvail().x - gap * 2.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine(0, gap);
        drawGameCard(i, cardWidth, productRun, toastProduct);
    }
    if (productRun.active && productRun.seconds == 20) {
        const float p = runProgress(productRun);
        ImGui::Spacing();
        ImGui::TextColored(PINK_BRIGHT, "%s", productStep(p));
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 52);
        ImGui::TextColored(MUTED, "%02d:%02d", std::max(0, 20 - static_cast<int>(p * 20)) / 60,
                           std::max(0, 20 - static_cast<int>(p * 20)) % 60);
        ImGui::ProgressBar(p, ImVec2(-1, 8), "");
    } else if (productRun.complete && productRun.seconds == 20) {
        ImGui::Spacing();
        ImGui::TextColored(GREEN, "Preview complete  ·  no game files were changed.");
    }
}

void renderSpoofer(RunState& spoofRun) {
    sectionTitle("Spoofer", "  /  30 second sequence");
    ImGui::TextColored(MUTED, "Expiry  "); ImGui::SameLine(); ImGui::TextColored(GREEN, "Never");
    ImGui::Spacing();
    ImGui::BeginChild("spoofer_panel", ImVec2(-1, 380), true);
    const ImVec2 panel = ImGui::GetWindowPos();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    drawPetalMark(draw, ImVec2(panel.x + 48, panel.y + 55), 38.0f, static_cast<float>(ImGui::GetTime()), 0.78f);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 8);
    ImGui::TextColored(TEXT, "Hardware profile preview");
    ImGui::TextColored(MUTED, "A timed, on-screen sequence for the portfolio UI.");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if (!spoofRun.active && !spoofRun.complete) {
        ImGui::TextColored(MUTED, "The sequence is purely visual. It does not inspect or change your device.");
        ImGui::Spacing();
        if (ImGui::Button("Start 30-second sequence", ImVec2(260, 44))) {
            spoofRun.active = true;
            spoofRun.complete = false;
            spoofRun.seconds = 30;
            spoofRun.started = Clock::now();
        }
    } else {
        const float p = runProgress(spoofRun);
        if (spoofRun.active) {
            ImGui::TextColored(PINK_BRIGHT, "%s", spoofStep(p));
            ImGui::Spacing();
            ImGui::ProgressBar(p, ImVec2(-1, 12), "");
            ImGui::Spacing();
            ImGui::TextColored(MUTED, "%d seconds remaining", std::max(0, 30 - static_cast<int>(p * 30)));
        } else {
            ImGui::TextColored(GREEN, "Sequence complete");
            ImGui::TextColored(MUTED, "No device or system changes were made.");
            ImGui::Spacing();
            if (ImGui::Button("Run again", ImVec2(150, 40))) {
                spoofRun.active = true;
                spoofRun.complete = false;
                spoofRun.started = Clock::now();
            }
        }
    }
    ImGui::EndChild();
}

void renderHome(RunState& productRun, int& toastProduct, Page& page) {
    ImGui::TextColored(MUTED, "MONDAY  ·  YOUR PERSONAL DASHBOARD");
    ImGui::Spacing();
    ImGui::PushFont(ImGui::GetFont());
    ImGui::TextColored(TEXT, "Welcome back.");
    ImGui::PopFont();
    ImGui::TextColored(MUTED, "Your Sakura library is looking good today.");
    ImGui::Spacing();
    ImGui::BeginChild("hero", ImVec2(-1, 158), true);
    const ImVec2 pos = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + size.x - 55, pos.y + 12), 105,
                                                 IM_COL32(214, 103, 154, 26), 60);
    drawPetalMark(ImGui::GetWindowDrawList(), ImVec2(pos.x + size.x - 83, pos.y + 75), 43, static_cast<float>(ImGui::GetTime()), 0.92f);
    ImGui::TextColored(PINK_BRIGHT, "SAPRU  /  MEMBERSHIP");
    ImGui::Spacing();
    ImGui::TextColored(TEXT, "A little calm in the chaos.");
    ImGui::TextColored(MUTED, "Your products and account, all in one place.");
    ImGui::SetCursorPosY(108);
    if (ImGui::Button("Browse products  →", ImVec2(180, 34))) page = Page::Products;
    ImGui::EndChild();
    ImGui::Spacing();
    ImGui::BeginChild("stats_row", ImVec2(-1, 96), false);
    const float w = (ImGui::GetContentRegionAvail().x - 20) / 3.0f;
    const char* labels[] = {"PRODUCTS", "ACCOUNT STATUS", "SPOOFER EXPIRY"};
    const char* values[] = {"02 active", "In good standing", "Never"};
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        ImGui::BeginChild(labels[i], ImVec2(w, 80), true);
        ImGui::TextColored(MUTED, "%s", labels[i]);
        ImGui::Spacing();
        ImGui::TextColored(i == 1 ? GREEN : TEXT, "%s", values[i]);
        ImGui::EndChild();
    }
    ImGui::EndChild();
    ImGui::Spacing();
    sectionTitle("Recently added", "  /  2 available");
    ImGui::Spacing();
    const float cardWidth = (ImGui::GetContentRegionAvail().x - 12) / 2.0f;
    drawGameCard(0, cardWidth, productRun, toastProduct);
    ImGui::SameLine();
    drawGameCard(1, cardWidth, productRun, toastProduct);
}

void renderActivity() {
    sectionTitle("Recent activity", "  /  4 entries");
    ImGui::TextColored(MUTED, "A quiet little record of your sessions.");
    ImGui::Spacing();
    const char* titles[] = {"Welcome to Sapru", "CS2 added to your library", "Sakura theme enabled", "Account created"};
    const char* details[] = {"Your interface is ready to explore.", "Expiry: 1 year", "Your visual theme is set.", "Today  ·  Local profile"};
    for (int i = 0; i < 4; ++i) {
        ImGui::BeginChild((std::string("activity_") + std::to_string(i)).c_str(), ImVec2(-1, 74), true);
        ImGui::BulletText("%s", titles[i]);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 23);
        ImGui::TextColored(MUTED, "%s", details[i]);
        ImGui::EndChild();
        ImGui::Spacing();
    }
}

void renderSettings(bool& reduceMotion, bool& compactMode) {
    sectionTitle("Preferences");
    ImGui::TextColored(MUTED, "Make the interface feel like yours.");
    ImGui::Spacing();
    ImGui::BeginChild("settings_panel", ImVec2(-1, 290), true);
    ImGui::TextColored(TEXT, "Appearance");
    ImGui::Spacing();
    ImGui::Text("Reduce motion"); ImGui::SameLine(270); ImGui::Checkbox("##motion", &reduceMotion);
    ImGui::TextColored(MUTED, "Turn this on to pause the floating petals.");
    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::Text("Compact navigation"); ImGui::SameLine(270); ImGui::Checkbox("##compact", &compactMode);
    ImGui::TextColored(MUTED, "Use tighter spacing in the sidebar.");
    ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
    ImGui::TextColored(TEXT, "About Sapru");
    ImGui::TextColored(MUTED, "Sapru is an ImGui portfolio interface. Product and spoofer actions are timed visual simulations only.");
    ImGui::EndChild();
}

void renderAccount(const std::string& username, bool& loggedIn) {
    sectionTitle("Account", "  /  local profile");
    ImGui::Spacing();
    ImGui::BeginChild("account_panel", ImVec2(-1, 220), true);
    ImGui::TextColored(MUTED, "SIGNED IN AS");
    ImGui::Spacing();
    ImGui::TextColored(TEXT, "%s", username.c_str());
    ImGui::Spacing();
    ImGui::TextColored(MUTED, "Credentials are not sent to a server or saved by Sapru.");
    ImGui::Spacing();
    if (ImGui::Button("Sign out", ImVec2(140, 40))) loggedIn = false;
    ImGui::EndChild();
}

bool navButton(const char* label, const char* hint, Page page, Page& current, bool compact) {
    ImGui::PushID(label);
    const bool selected = current == page;
    ImGui::PushStyleColor(ImGuiCol_Button, selected ? ImVec4(0.72f, 0.31f, 0.49f, 0.24f) : ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.72f, 0.31f, 0.49f, 0.18f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.72f, 0.31f, 0.49f, 0.31f));
    const std::string text = compact ? label : std::string(label) + "\n" + hint;
    const bool clicked = ImGui::Button(text.c_str(), ImVec2(-1, compact ? 40 : 54));
    ImGui::PopStyleColor(3);
    if (selected) {
        const ImVec2 a = ImGui::GetItemRectMin();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(a.x, a.y + 8), ImVec2(a.x + 3, a.y + (compact ? 32 : 46)), color32(PINK), 2.0f);
    }
    if (clicked) current = page;
    ImGui::PopID();
    return clicked;
}

void renderLogin(bool& loggedIn, std::array<char, 128>& username, std::array<char, 128>& password,
                 bool& remember, std::string& error, float t) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const ImVec2 size(420, 510);
    const ImVec2 origin(std::max(22.0f, (display.x - size.x) * 0.5f), std::max(22.0f, (display.y - size.y) * 0.5f));
    ImGui::SetNextWindowPos(origin, ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32, 30));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 18.0f);
    ImGui::Begin("login_card", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetWindowPos();
    draw->AddRect(draw->GetClipRectMin(), draw->GetClipRectMax(), IM_COL32(250, 148, 188, 34), 18.0f, 0, 1.0f);
    drawPetalMark(draw, ImVec2(p.x + 50, p.y + 49), 36, t);
    ImGui::SetCursorPos(ImVec2(78, 31));
    ImGui::TextColored(TEXT, "SAPRU");
    ImGui::SetCursorPos(ImVec2(78, 54));
    ImGui::TextColored(MUTED, "SAKURA MEMBERSHIP");
    ImGui::SetCursorPosY(105);
    ImGui::TextColored(TEXT, "Sign in to continue");
    ImGui::TextColored(MUTED, "Your personal library is waiting.");
    ImGui::Spacing();
    ImGui::TextColored(MUTED, "USERNAME");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##username", username.data(), username.size());
    ImGui::Spacing();
    ImGui::TextColored(MUTED, "PASSWORD");
    ImGui::SetNextItemWidth(-1);
    const bool passwordSubmitted = ImGui::InputText("##password", password.data(), password.size(), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::Spacing();
    ImGui::Checkbox("Remember my username", &remember);
    ImGui::Spacing();
    const bool submit = ImGui::Button("Sign in  →", ImVec2(-1, 44));
    if (submit || passwordSubmitted) {
        if (username[0] == '\0' || password[0] == '\0') {
            error = "Enter any username and password to continue.";
        } else {
            saveRememberedUsername(remember, username.data());
            loggedIn = true;
            password[0] = '\0';
            error.clear();
        }
    }
    if (!error.empty()) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(1.0f, 0.57f, 0.65f, 1.0f), "%s", error.c_str());
    }
    ImGui::SetCursorPosY(442);
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextColored(MUTED, "LOCAL PORTFOLIO INTERFACE  ·  NO GAME CHANGES");
    ImGui::End();
    ImGui::PopStyleVar(2);
}

} // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) return 1;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    SDL_Window* window = SDL_CreateWindow("Sapru  ·  Sakura Interface", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          1180, 790, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) { SDL_Quit(); return 1; }
    SDL_GLContext glContext = SDL_GL_CreateContext(window);
    if (!glContext) { SDL_DestroyWindow(window); SDL_Quit(); return 1; }
    SDL_GL_MakeCurrent(window, glContext);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    setTheme();
    ImGui_ImplSDL2_InitForOpenGL(window, glContext);
    ImGui_ImplOpenGL3_Init("#version 130");

    std::vector<Petal> petals;
    std::mt19937 rng(12);
    std::uniform_real_distribution<float> xdist(0.0f, 1180.0f), ydist(0.0f, 790.0f), speed(18.0f, 56.0f), sz(2.2f, 5.2f), phase(0.0f, 6.28f);
    for (int i = 0; i < 34; ++i) petals.push_back({xdist(rng), ydist(rng), speed(rng), sz(rng), 15.0f + speed(rng), phase(rng), phase(rng)});

    std::array<char, 128> username{};
    std::array<char, 128> password{};
    const std::string remembered = loadSavedUsername();
    std::copy_n(remembered.data(), std::min(remembered.size(), username.size() - 1), username.data());
    bool remember = !remembered.empty();
    bool loggedIn = false;
    bool reduceMotion = false, compactMode = false;
    std::string loginError;
    Page page = Page::Home;
    RunState productRun, spoofRun;
    int toastProduct = -1;
    bool running = true;
    auto last = Clock::now();

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE && event.window.windowID == SDL_GetWindowID(window)) running = false;
        }
        const auto now = Clock::now();
        const float dt = std::min(0.05f, std::chrono::duration<float>(now - last).count());
        last = now;
        updateRun(productRun);
        updateRun(spoofRun);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        const ImVec2 display = io.DisplaySize;
        if (!reduceMotion) drawPetals(petals, dt, display, static_cast<float>(ImGui::GetTime()));
        else ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0,0), display, color32(BG));

        if (!loggedIn) {
            renderLogin(loggedIn, username, password, remember, loginError, static_cast<float>(ImGui::GetTime()));
        } else {
            const ImGuiWindowFlags rootFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings;
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(display);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18, 16));
            ImGui::Begin("SapruRoot", nullptr, rootFlags);
            const float sidebarW = compactMode ? 190.0f : 224.0f;
            ImGui::BeginChild("sidebar", ImVec2(sidebarW, 0), true, ImGuiWindowFlags_NoScrollbar);
            ImDrawList* sideDraw = ImGui::GetWindowDrawList();
            ImVec2 brand = ImGui::GetCursorScreenPos();
            drawPetalMark(sideDraw, ImVec2(brand.x + 19, brand.y + 18), 24, static_cast<float>(ImGui::GetTime()));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 48);
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 5);
            ImGui::TextColored(TEXT, "SAPRU");
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 48);
            ImGui::TextColored(MUTED, "SAKURA INTERFACE");
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
            ImGui::TextColored(MUTED, "  MENU");
            navButton("⌂  Overview", "Your dashboard", Page::Home, page, compactMode);
            navButton("▦  Products", "Your game library", Page::Products, page, compactMode);
            navButton("✿  Spoofer", "Expiry · Never", Page::Spoofer, page, compactMode);
            navButton("◷  Activity", "Recent events", Page::Activity, page, compactMode);
            ImGui::Spacing();
            ImGui::TextColored(MUTED, "  PERSONAL");
            navButton("⚙  Settings", "Appearance", Page::Settings, page, compactMode);
            navButton("◉  Account", "Local profile", Page::Account, page, compactMode);
            const float bottom = ImGui::GetWindowHeight() - 84;
            if (ImGui::GetCursorPosY() < bottom) ImGui::SetCursorPosY(bottom);
            ImGui::Separator();
            ImGui::TextColored(PINK_BRIGHT, "●"); ImGui::SameLine(); ImGui::TextColored(TEXT, "%s", username.data());
            ImGui::TextColored(MUTED, "  MEMBERSHIP ACTIVE");
            ImGui::EndChild();
            ImGui::SameLine(0, 14);
            ImGui::BeginChild("main_content", ImVec2(0, 0), false);
            ImGui::TextColored(TEXT, "%s", pageTitle(page));
            ImGui::SameLine(ImGui::GetContentRegionAvail().x - 132);
            statusPill("●  ONLINE", GREEN);
            ImGui::Separator(); ImGui::Spacing();
            switch (page) {
                case Page::Home: renderHome(productRun, toastProduct, page); break;
                case Page::Products: renderProducts(productRun, toastProduct); break;
                case Page::Spoofer: renderSpoofer(spoofRun); break;
                case Page::Activity: renderActivity(); break;
                case Page::Settings: renderSettings(reduceMotion, compactMode); break;
                case Page::Account: renderAccount(username.data(), loggedIn); break;
            }
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(MUTED.x, MUTED.y, MUTED.z, 0.75f), "SAPRU  ·  PORTFOLIO INTERFACE  ·  PRODUCT ACTIONS ARE VISUAL ONLY");
            ImGui::EndChild();
            ImGui::End();
            ImGui::PopStyleVar();
        }

        ImGui::Render();
        int w, h;
        SDL_GL_GetDrawableSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(BG.x, BG.y, BG.z, BG.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(glContext);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

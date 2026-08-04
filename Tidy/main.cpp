#include "organizer.h"

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#endif

#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

// ---- Accent color presets ----
struct Accent { const char *name; ImVec4 col; };
static const Accent kAccents[] = {
    {"Blue",   ImVec4(0.20f, 0.45f, 0.90f, 1.0f)},
    {"Green",  ImVec4(0.20f, 0.60f, 0.35f, 1.0f)},
    {"Purple", ImVec4(0.52f, 0.35f, 0.85f, 1.0f)},
    {"Orange", ImVec4(0.90f, 0.50f, 0.18f, 1.0f)},
    {"Teal",   ImVec4(0.15f, 0.65f, 0.65f, 1.0f)},
};

static void applyTheme(ImVec4 a) {
    ImGuiStyle &s = ImGui::GetStyle();
    s.WindowRounding = 8; s.FrameRounding = 6; s.GrabRounding = 6;
    s.TabRounding = 6; s.ScrollbarRounding = 8;
    s.FramePadding = ImVec2(8, 6); s.ItemSpacing = ImVec2(10, 8);
    s.WindowPadding = ImVec2(16, 16);
    ImVec4 aH(a.x*1.15f, a.y*1.15f, a.z*1.15f, 1.0f);
    ImVec4 aD(a.x*0.85f, a.y*0.85f, a.z*0.85f, 1.0f);
    ImVec4 *c = s.Colors;
    c[ImGuiCol_WindowBg]       = ImVec4(0.09f,0.10f,0.13f,1);
    c[ImGuiCol_ChildBg]        = ImVec4(0.12f,0.13f,0.17f,1);
    c[ImGuiCol_PopupBg]        = ImVec4(0.11f,0.12f,0.16f,1);
    c[ImGuiCol_FrameBg]        = ImVec4(0.17f,0.19f,0.24f,1);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.22f,0.25f,0.31f,1);
    c[ImGuiCol_TitleBgActive]  = ImVec4(0.12f,0.13f,0.17f,1);
    c[ImGuiCol_Button]         = a;
    c[ImGuiCol_ButtonHovered]  = aH;
    c[ImGuiCol_ButtonActive]   = aD;
    c[ImGuiCol_Header]         = ImVec4(a.x,a.y,a.z,0.55f);
    c[ImGuiCol_HeaderHovered]  = ImVec4(a.x,a.y,a.z,0.80f);
    c[ImGuiCol_Tab]            = ImVec4(0.15f,0.17f,0.22f,1);
    c[ImGuiCol_TabHovered]     = aH;
    c[ImGuiCol_TabActive]      = a;
    c[ImGuiCol_CheckMark]      = ImVec4(0.35f,0.80f,0.55f,1);
    c[ImGuiCol_TableHeaderBg]  = ImVec4(0.17f,0.19f,0.24f,1);
    c[ImGuiCol_TableRowBg]     = ImVec4(0.12f,0.13f,0.17f,1);
    c[ImGuiCol_TableRowBgAlt]  = ImVec4(0.14f,0.15f,0.20f,1);
}

static std::string humanSize(uintmax_t b) {
    const char *u[] = {"B","KB","MB","GB","TB"};
    double v = (double)b; int i = 0;
    while (v >= 1024.0 && i < 4) { v /= 1024.0; ++i; }
    char o[32]; std::snprintf(o, sizeof(o), "%.1f %s", v, u[i]); return o;
}

#ifdef _WIN32
static std::string browseFolder() {
    std::string result;
    BROWSEINFOA bi{};
    bi.lpszTitle = "Select a folder to organize";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pidl = SHBrowseForFolderA(&bi);
    if (pidl) {
        char path[MAX_PATH];
        if (SHGetPathFromIDListA(pidl, path)) result = path;
        CoTaskMemFree(pidl);
    }
    return result;
}
#else
static std::string browseFolder() { return ""; }
#endif

int main() {
    if (!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow *win = glfwCreateWindow(1040, 720, "Tidy - File Organizer", nullptr, nullptr);
    if (!win) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(win);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    int accentIdx = 0;
    applyTheme(kAccents[accentIdx].col);
    ImGui_ImplGlfw_InitForOpenGL(win, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    char pathBuf[1024] = "";
    bool recurse = false, scanned = false;
    int sortMode = 0;  // 0 = type, 1 = date
    std::set<std::string> enabled(tidy::kCategories.begin(), tidy::kCategories.end());
    std::vector<tidy::FileEntry> files;
    std::vector<tidy::DupGroup> dups;
    std::string status = "Pick a folder (Browse) or paste a path, then Scan.";

    auto doScan = [&]() {
        tidy::SortMode m = sortMode == 0 ? tidy::SortMode::ByType : tidy::SortMode::ByDate;
        files = tidy::scan(pathBuf, recurse, m, enabled);
        dups = tidy::duplicates(files);
        scanned = true;
        status = files.empty()
            ? "No files found (or invalid folder). Check the path."
            : "Scanned " + std::to_string(files.size()) + " file(s), " +
              std::to_string(dups.size()) + " duplicate group(s).";
    };

    while (!glfwWindowShouldClose(win)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        const ImGuiViewport *vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("##root", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);

        // Header
        ImGui::PushStyleColor(ImGuiCol_Text, kAccents[accentIdx].col);
        ImGui::SetWindowFontScale(1.6f);
        ImGui::TextUnformatted("Tidy");
        ImGui::SetWindowFontScale(1.0f);
        ImGui::PopStyleColor();
        ImGui::SameLine();
        ImGui::TextDisabled("File Organizer + Duplicate Finder");
        ImGui::Separator();
        ImGui::Spacing();

        // Path row + Browse
        ImGui::TextUnformatted("Folder:");
        ImGui::SetNextItemWidth(-260);
        ImGui::InputTextWithHint("##path", "e.g. C:\\Users\\beldadtc\\Downloads",
                                 pathBuf, sizeof(pathBuf));
        ImGui::SameLine();
        if (ImGui::Button("Browse", ImVec2(110, 0))) {
            std::string picked = browseFolder();
            if (!picked.empty()) {
                std::snprintf(pathBuf, sizeof(pathBuf), "%s", picked.c_str());
                doScan();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Scan", ImVec2(120, 0))) doScan();

        // Options row
        ImGui::Checkbox("Include subfolders", &recurse);
        ImGui::SameLine(0, 24);
        ImGui::TextUnformatted("Sort by:");
        ImGui::SameLine();
        ImGui::RadioButton("Type", &sortMode, 0); ImGui::SameLine();
        ImGui::RadioButton("Date (YYYY/MM)", &sortMode, 1);
        ImGui::SameLine(0, 24);
        bool canUndo = tidy::hasUndo(pathBuf);
        if (!canUndo) ImGui::BeginDisabled();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f,0.35f,0.15f,1));
        if (ImGui::Button("Undo last organize")) ImGui::OpenPopup("Confirm undo");
        ImGui::PopStyleColor();
        if (!canUndo) ImGui::EndDisabled();

        // Undo modal
        ImVec2 ctr = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(ctr, ImGuiCond_Appearing, ImVec2(0.5f,0.5f));
        if (ImGui::BeginPopupModal("Confirm undo", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Restore all files from the last organize");
            ImGui::TextUnformatted("back to their original names and locations?");
            ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
            if (ImGui::Button("Yes, undo", ImVec2(140,0))) {
                auto r = tidy::undo(pathBuf);
                status = "Undo: restored " + std::to_string(r.moved) +
                         " file(s). Failed: " + std::to_string(r.failed) + ".";
                doScan();
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(120,0))) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }

        ImGui::Spacing();

        if (ImGui::BeginTabBar("tabs")) {
            // ---------- Organize ----------
            if (ImGui::BeginTabItem("Organize")) {
                if (!scanned) {
                    ImGui::TextDisabled("Scan a folder to see the plan.");
                } else {
                    int sel = 0; for (auto &f : files) sel += f.selected;
                    ImGui::Text("%d of %zu selected", sel, files.size());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("All"))  for (auto &f : files) f.selected = true;
                    ImGui::SameLine();
                    if (ImGui::SmallButton("None")) for (auto &f : files) f.selected = false;

                    ImVec2 av = ImGui::GetContentRegionAvail();
                    ImGuiTableFlags tf = ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders |
                                         ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable;
                    if (ImGui::BeginTable("plan", 4, tf, ImVec2(0, av.y - 60))) {
                        ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 30);
                        ImGui::TableSetupColumn("File", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 90);
                        ImGui::TableSetupColumn("Moves to", ImGuiTableColumnFlags_WidthStretch);
                        ImGui::TableSetupScrollFreeze(0, 1);
                        ImGui::TableHeadersRow();
                        for (size_t i = 0; i < files.size(); ++i) {
                            ImGui::TableNextRow();
                            ImGui::TableSetColumnIndex(0);
                            ImGui::PushID((int)i);
                            ImGui::Checkbox("##c", &files[i].selected);
                            ImGui::PopID();
                            ImGui::TableSetColumnIndex(1);
                            ImGui::TextUnformatted(files[i].name.c_str());
                            ImGui::TableSetColumnIndex(2);
                            ImGui::TextDisabled("%s", humanSize(files[i].size).c_str());
                            ImGui::TableSetColumnIndex(3);
                            ImGui::TextColored(ImVec4(0.45f,0.80f,0.60f,1), "%s/", files[i].category.c_str());
                        }
                        ImGui::EndTable();
                    }

                    ImGui::Spacing();
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.20f,0.60f,0.35f,1));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.26f,0.70f,0.42f,1));
                    bool any = sel > 0;
                    if (!any) ImGui::BeginDisabled();
                    if (ImGui::Button("Organize selected files", ImVec2(240,34)))
                        ImGui::OpenPopup("Confirm organize");
                    if (!any) ImGui::EndDisabled();
                    ImGui::PopStyleColor(2);

                    ImGui::SetNextWindowPos(ctr, ImGuiCond_Appearing, ImVec2(0.5f,0.5f));
                    if (ImGui::BeginPopupModal("Confirm organize", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                        ImGui::Text("Move %d selected file(s)?", sel);
                        ImGui::TextDisabled("Nothing is overwritten. You can Undo afterwards.");
                        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
                        if (ImGui::Button("Yes, organize", ImVec2(150,0))) {
                            auto r = tidy::organize(pathBuf, files);
                            status = "Moved " + std::to_string(r.moved) +
                                     " file(s). Failed: " + std::to_string(r.failed) + ".";
                            doScan();
                            ImGui::CloseCurrentPopup();
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Cancel", ImVec2(120,0))) ImGui::CloseCurrentPopup();
                        ImGui::EndPopup();
                    }
                }
                ImGui::EndTabItem();
            }

            // ---------- Duplicates ----------
            if (ImGui::BeginTabItem("Duplicates")) {
                if (!scanned) {
                    ImGui::TextDisabled("Scan a folder to detect duplicates.");
                } else if (dups.empty()) {
                    ImGui::TextColored(ImVec4(0.45f,0.80f,0.60f,1), "No duplicates found. You're clean!");
                } else {
                    uintmax_t wasted = 0;
                    for (auto &g : dups) wasted += g.size * (g.files.size() - 1);
                    ImGui::Text("%zu group(s). Reclaimable: %s", dups.size(), humanSize(wasted).c_str());
                    ImGui::SameLine(0, 20);
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f,0.25f,0.25f,1));
                    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.82f,0.32f,0.32f,1));
                    if (ImGui::Button("Delete duplicates (keep 1 each)"))
                        ImGui::OpenPopup("Confirm delete");
                    ImGui::PopStyleColor(2);

                    ImGui::SetNextWindowPos(ctr, ImGuiCond_Appearing, ImVec2(0.5f,0.5f));
                    if (ImGui::BeginPopupModal("Confirm delete", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                        int toDel = 0; for (auto &g : dups) toDel += (int)g.files.size() - 1;
                        ImGui::Text("Permanently delete %d duplicate file(s)?", toDel);
                        ImGui::TextColored(ImVec4(0.90f,0.55f,0.30f,1),
                            "This is NOT undoable. One copy of each is kept.");
                        ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();
                        if (ImGui::Button("Yes, delete", ImVec2(140,0))) {
                            auto r = tidy::deleteDuplicates(dups);
                            status = "Deleted " + std::to_string(r.moved) + " duplicate(s).";
                            doScan();
                            ImGui::CloseCurrentPopup();
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Cancel", ImVec2(120,0))) ImGui::CloseCurrentPopup();
                        ImGui::EndPopup();
                    }

                    ImGui::Spacing();
                    ImGui::BeginChild("dupscroll", ImVec2(0,0), true);
                    for (size_t i = 0; i < dups.size(); ++i) {
                        ImGui::PushID((int)i);
                        char hdr[160];
                        std::snprintf(hdr, sizeof(hdr), "Group %zu  -  %zu copies, %s each",
                                      i+1, dups[i].files.size(), humanSize(dups[i].size).c_str());
                        if (ImGui::CollapsingHeader(hdr, ImGuiTreeNodeFlags_DefaultOpen)) {
                            for (size_t j = 0; j < dups[i].files.size(); ++j) {
                                if (j == 0)
                                    ImGui::TextColored(ImVec4(0.45f,0.80f,0.60f,1),
                                        "  [KEEP] %s", dups[i].files[j].string().c_str());
                                else
                                    ImGui::TextColored(ImVec4(0.85f,0.45f,0.45f,1),
                                        "  [del]  %s", dups[i].files[j].string().c_str());
                            }
                        }
                        ImGui::PopID();
                    }
                    ImGui::EndChild();
                }
                ImGui::EndTabItem();
            }

            // ---------- Settings ----------
            if (ImGui::BeginTabItem("Settings")) {
                ImGui::TextUnformatted("Accent color");
                for (int i = 0; i < (int)(sizeof(kAccents)/sizeof(kAccents[0])); ++i) {
                    ImGui::PushID(i);
                    ImGui::PushStyleColor(ImGuiCol_Button, kAccents[i].col);
                    if (ImGui::Button(kAccents[i].name, ImVec2(90, 0))) {
                        accentIdx = i; applyTheme(kAccents[i].col);
                    }
                    ImGui::PopStyleColor();
                    ImGui::PopID();
                    if (i < 4) ImGui::SameLine();
                }
                ImGui::Spacing(); ImGui::Separator(); ImGui::Spacing();

                ImGui::TextUnformatted("Active categories (Type mode only)");
                ImGui::TextDisabled("Unticked types are left untouched during organize.");
                ImGui::Spacing();
                int col = 0;
                for (auto &cat : tidy::kCategories) {
                    bool on = enabled.count(cat) > 0;
                    if (ImGui::Checkbox(cat.c_str(), &on)) {
                        if (on) enabled.insert(cat); else enabled.erase(cat);
                    }
                    if (++col % 4 != 0) ImGui::SameLine(0, 30); else ImGui::NewLine();
                }
                ImGui::NewLine();
                ImGui::Spacing();
                if (ImGui::SmallButton("Enable all"))
                    enabled = std::set<std::string>(tidy::kCategories.begin(), tidy::kCategories.end());
                ImGui::SameLine();
                if (ImGui::SmallButton("Disable all")) enabled.clear();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::SetCursorPosY(ImGui::GetWindowHeight() - 34);
        ImGui::Separator();
        ImGui::TextDisabled("%s", status.c_str());
        ImGui::End();

        ImGui::Render();
        int w, h; glfwGetFramebufferSize(win, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.06f, 0.07f, 0.09f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(win);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(win);
    glfwTerminate();
    return 0;
}

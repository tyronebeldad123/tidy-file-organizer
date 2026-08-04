#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace tidy {

inline const std::vector<std::string> kCategories = {
    "Images", "Videos", "Audio", "Documents", "Spreadsheets",
    "Presentations", "PDFs", "Archives", "Code", "Installers",
    "Fonts", "Data", "Disc-Images", "3D-CAD", "Ebooks", "Other"};

enum class SortMode { ByType, ByDate };

struct FileEntry {
    fs::path path;
    std::string name;
    std::string category;   // destination subfolder (type name or date path)
    uintmax_t size = 0;
    bool selected = true;
};

struct DupGroup {
    uintmax_t size = 0;
    std::vector<fs::path> files;
};

struct ApplyResult {
    int moved = 0;
    int failed = 0;
    std::vector<std::string> errors;
};

inline std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::tolower(c); });
    return s;
}

inline std::map<std::string, std::string> extMap() {
    static const std::map<std::string, std::vector<std::string>> g = {
        {"Images", {"jpg","jpeg","png","gif","bmp","tiff","tif","webp","svg","heic","ico","raw","psd"}},
        {"Videos", {"mp4","mkv","mov","avi","wmv","flv","webm","m4v","mpg","mpeg","3gp"}},
        {"Audio", {"mp3","wav","flac","aac","ogg","m4a","wma","opus","mid","midi"}},
        {"Documents", {"doc","docx","txt","rtf","odt","md","tex","pages","wpd"}},
        {"Spreadsheets", {"xls","xlsx","csv","tsv","ods","numbers"}},
        {"Presentations", {"ppt","pptx","odp","key"}},
        {"PDFs", {"pdf"}},
        {"Archives", {"zip","rar","7z","tar","gz","bz2","xz","tgz","zst"}},
        {"Code", {"c","cpp","cc","h","hpp","cs","java","py","js","ts","html","css","json","xml","yml","yaml","sh","bat","ps1","go","rs","rb","php","sql","lua","pl","kt","swift","cmake"}},
        {"Installers", {"exe","msi","deb","rpm","dmg","pkg","apk","appimage"}},
        {"Fonts", {"ttf","otf","woff","woff2","fon"}},
        {"Data", {"db","sqlite","dat","log","bak","bin","cfg","ini","conf"}},
        {"Disc-Images", {"iso","img","cso","nrg","vhd","vmdk"}},
        {"3D-CAD", {"stl","obj","fbx","step","stp","dwg","dxf","3mf","blend"}},
        {"Ebooks", {"epub","mobi","azw","azw3","fb2"}},
    };
    std::map<std::string, std::string> m;
    for (auto &kv : g)
        for (auto &e : kv.second) m[e] = kv.first;
    return m;
}

inline std::string typeCategory(const fs::path &p) {
    static auto m = extMap();
    std::string ext = toLower(p.extension().string());
    if (!ext.empty() && ext[0] == '.') ext.erase(0, 1);
    auto it = m.find(ext);
    return it == m.end() ? "Other" : it->second;
}

inline std::string dateCategory(const fs::path &p) {
    std::error_code ec;
    auto ftime = fs::last_write_time(p, ec);
    std::time_t tt;
    if (ec) {
        tt = std::time(nullptr);
    } else {
        auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
            ftime - fs::file_time_type::clock::now() +
            std::chrono::system_clock::now());
        tt = std::chrono::system_clock::to_time_t(sctp);
    }
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d/%02d", tmv.tm_year + 1900, tmv.tm_mon + 1);
    return buf;
}

inline uint64_t fileHash(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return 0;
    uint64_t h = 1469598103934665603ULL;
    char buf[65536];
    while (f) {
        f.read(buf, sizeof(buf));
        std::streamsize n = f.gcount();
        for (std::streamsize i = 0; i < n; ++i) {
            h ^= static_cast<unsigned char>(buf[i]);
            h *= 1099511628211ULL;
        }
    }
    return h;
}

inline fs::path uniqueTarget(const fs::path &dir, const fs::path &name) {
    fs::path target = dir / name;
    if (!fs::exists(target)) return target;
    std::string stem = name.stem().string();
    std::string ext = name.extension().string();
    for (int i = 1;; ++i) {
        fs::path cand = dir / (stem + "_" + std::to_string(i) + ext);
        if (!fs::exists(cand)) return cand;
    }
}

inline bool isCategoryFolder(const std::string &name) {
    return std::find(kCategories.begin(), kCategories.end(), name) != kCategories.end();
}

inline std::vector<FileEntry> scan(const std::string &root, bool recurse,
                                   SortMode mode,
                                   const std::set<std::string> &enabledCats) {
    std::vector<FileEntry> out;
    if (!fs::exists(root) || !fs::is_directory(root)) return out;
    auto handle = [&](const fs::directory_entry &e) {
        if (!e.is_regular_file()) return;
        if (e.path().filename() == ".tidy_log") return;
        std::string parent = e.path().parent_path().filename().string();
        if (isCategoryFolder(parent)) return;  // already sorted by type
        FileEntry fe;
        fe.path = e.path();
        fe.name = e.path().filename().string();
        if (mode == SortMode::ByType) {
            fe.category = typeCategory(e.path());
            if (!enabledCats.empty() && enabledCats.count(fe.category) == 0)
                return;  // category disabled -> skip
        } else {
            fe.category = dateCategory(e.path());
        }
        std::error_code ec;
        fe.size = fs::file_size(e.path(), ec);
        out.push_back(std::move(fe));
    };
    if (recurse)
        for (auto &e : fs::recursive_directory_iterator(root)) handle(e);
    else
        for (auto &e : fs::directory_iterator(root)) handle(e);
    return out;
}

inline std::vector<DupGroup> duplicates(const std::vector<FileEntry> &files) {
    std::map<uintmax_t, std::vector<fs::path>> bySize;
    for (auto &f : files) bySize[f.size].push_back(f.path);
    std::vector<DupGroup> groups;
    for (auto &kv : bySize) {
        if (kv.second.size() < 2) continue;
        std::map<uint64_t, std::vector<fs::path>> byHash;
        for (auto &p : kv.second) byHash[fileHash(p)].push_back(p);
        for (auto &hk : byHash) {
            if (hk.second.size() < 2) continue;
            groups.push_back({kv.first, hk.second});
        }
    }
    return groups;
}

// -------- Undo log --------
// Each line: <source-absolute> \t <destination-absolute>
inline fs::path logPath(const std::string &root) {
    return fs::path(root) / ".tidy_log";
}

inline ApplyResult organize(const std::string &root,
                            const std::vector<FileEntry> &files) {
    ApplyResult r;
    std::ofstream log(logPath(root).string(), std::ios::trunc);
    for (auto &f : files) {
        if (!f.selected) continue;
        fs::path dest = fs::path(root) / f.category;
        std::error_code ec;
        fs::create_directories(dest, ec);
        fs::path target = uniqueTarget(dest, f.path.filename());
        fs::rename(f.path, target, ec);
        if (ec) {
            std::error_code ec2;
            fs::copy(f.path, target, fs::copy_options::overwrite_existing, ec2);
            if (!ec2) fs::remove(f.path, ec2);
            if (ec2) {
                r.failed++;
                r.errors.push_back(f.name + ": " + ec2.message());
                continue;
            }
        }
        if (log) log << fs::absolute(f.path).string() << "\t"
                     << fs::absolute(target).string() << "\n";
        r.moved++;
    }
    return r;
}

inline bool hasUndo(const std::string &root) {
    return fs::exists(logPath(root));
}

inline ApplyResult undo(const std::string &root) {
    ApplyResult r;
    fs::path lp = logPath(root);
    if (!fs::exists(lp)) return r;
    std::ifstream in(lp.string());
    std::vector<std::pair<std::string, std::string>> moves;  // src, dest
    std::string line;
    while (std::getline(in, line)) {
        auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        moves.push_back({line.substr(0, tab), line.substr(tab + 1)});
    }
    in.close();
    std::set<fs::path> touchedDirs;
    for (auto it = moves.rbegin(); it != moves.rend(); ++it) {
        fs::path src(it->first);    // original location
        fs::path dest(it->second);  // where tidy put it
        if (!fs::exists(dest)) { r.failed++; continue; }
        std::error_code ec;
        fs::create_directories(src.parent_path(), ec);
        fs::path back = uniqueTarget(src.parent_path(), src.filename());
        fs::rename(dest, back, ec);
        if (ec) {
            std::error_code ec2;
            fs::copy(dest, back, fs::copy_options::overwrite_existing, ec2);
            if (!ec2) fs::remove(dest, ec2);
            if (ec2) { r.failed++; r.errors.push_back(dest.filename().string()); continue; }
        }
        touchedDirs.insert(dest.parent_path());
        r.moved++;
    }
    // remove now-empty category folders
    for (auto &d : touchedDirs) {
        std::error_code ec;
        if (fs::exists(d) && fs::is_empty(d, ec) && !ec) fs::remove(d, ec);
    }
    std::error_code ec;
    fs::remove(lp, ec);  // consume the log
    return r;
}

// -------- Delete duplicates (keep first copy of each group) --------
inline ApplyResult deleteDuplicates(const std::vector<DupGroup> &groups) {
    ApplyResult r;
    for (auto &g : groups) {
        for (size_t i = 1; i < g.files.size(); ++i) {  // keep [0], delete rest
            std::error_code ec;
            fs::remove(g.files[i], ec);
            if (ec) { r.failed++; r.errors.push_back(g.files[i].filename().string()); }
            else r.moved++;
        }
    }
    return r;
}

}  // namespace tidy

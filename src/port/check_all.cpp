// PORT (M18): check everything (see include/port/check_all.h and docs/CHECK_EVERYTHING.md).

#include "port/check_all.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#include "port/rom.h"

namespace {

namespace fs = std::filesystem;

struct Row {
    std::string kind, name, sha1;   // data | script | story | sound
    std::string status = "-";       // - (waiting), running, ok, FAILED
    double seconds = -1;
    std::string summary;
    std::vector<std::string> details;   // the log's FAILED lines, a story report's line...
    int failedLines = 0;                // the run's FAILED lines
    int changedShots = 0;               // its screenshots CHANGED from their approved copies (M25)
};

std::string Now() {
    time_t t = time(nullptr);
    char b[32];
    strftime(b, sizeof b, "%Y-%m-%d %H:%M:%S", localtime(&t));
    return b;
}
std::string Trimmed(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n')) s.pop_back();
    size_t a = s.find_first_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a);
}
std::vector<std::string> Lines(const fs::path& file) {
    std::vector<std::string> out;
    std::ifstream in(file);
    std::string l;
    while (std::getline(in, l)) out.push_back(Trimmed(l));
    return out;
}
std::string LastLine(const fs::path& file) {
    std::string last;
    for (const std::string& l : Lines(file))
        if (!l.empty()) last = l;
    return last;
}

// The list (tools/port/check/<name>.txt): where the game runs from (the repo's root, or the Linux check's folder with
// its tools link), else beside the exe, else the repo's root above build/dev44. *root: the folder its `tools` is in.
bool FindList(const std::string& exeDir, const std::string& name, fs::path* list, fs::path* root) {
    std::error_code ec;
    for (const fs::path& r : {fs::path("."), fs::path(exeDir), fs::path(exeDir) / ".." / ".."}) {
        fs::path p = r / "tools" / "port" / "check" / (name + ".txt");
        if (fs::exists(p, ec)) {
            *list = p;
            *root = r;
            return true;
        }
    }
    return false;
}

bool ReadList(const fs::path& file, std::vector<Row>* rows, std::string* why) {
    std::ifstream in(file);
    if (!in) {
        *why = "can't read " + file.string();
        return false;
    }
    std::string raw;
    int n = 0;
    while (std::getline(in, raw)) {
        n++;
        size_t hash = raw.find('#');
        if (hash != std::string::npos) raw.erase(hash);
        std::istringstream w(raw);
        Row r;
        std::string extra;
        if (!(w >> r.kind)) continue;
        bool ok = false;
        if (r.kind == "data" || r.kind == "story") ok = !(w >> extra);
        else if (r.kind == "script") ok = (bool)(w >> r.name) && !(w >> extra);
        else if (r.kind == "sound") ok = (bool)(w >> r.name >> r.sha1) && r.sha1.size() == 40 && !(w >> extra);
        for (char c : r.name)   // (a name goes into file names)
            if (!isalnum((unsigned char)c) && c != '-' && c != '_') ok = false;
        if (!ok) {
            *why = file.string() + " line " + std::to_string(n) + ": `data`, `script <name>`, `story` or `sound <name> <SHA-1>`";
            return false;
        }
        for (char& c : r.sha1) c = (char)tolower((unsigned char)c);
        rows->push_back(r);
    }
    if (rows->empty()) {
        *why = file.string() + " lists nothing";
        return false;
    }
    return true;
}

std::string Label(const Row& r) {
    return r.name.empty() ? r.kind : r.kind + " " + r.name;
}

// The report: a head (when, the state, the result once done), then a line per row, tab-separated (status, what, time,
// summary), its details under it, indented. Written whole each time (to a .part file, then renamed: never half read).
void WriteReport(const fs::path& file, const std::string& started, const std::vector<Row>& rows, bool done, double total) {
    int failed = 0, ran = 0;
    std::string running;
    for (const Row& r : rows) {
        if (r.status == "FAILED") failed++;
        if (r.status == "ok" || r.status == "FAILED") ran++;
        if (r.status == "running") running = Label(r);
    }
    fs::path part = file;
    part += ".part";
    {
        std::ofstream f(part, std::ios::trunc);
        char b[160];
        f << "Check everything, " << started << "\n";
        if (!done) f << "state: running " << running << " (" << ran + 1 << " of " << rows.size() << ")\n";
        else {
            snprintf(b, sizeof b, "state: done in %.0f s\n", total);
            f << b;
            if (failed) f << "result: FAILED (" << failed << " of " << rows.size() << ")\n";
            else f << "result: PASSED (" << rows.size() << ")\n";
        }
        for (const Row& r : rows) {
            if (r.seconds >= 0) snprintf(b, sizeof b, "%.1f s", r.seconds);
            else b[0] = 0;
            f << r.status << "\t" << Label(r) << "\t" << b << "\t" << r.summary << "\n";
            for (const std::string& d : r.details) f << "    " << d << "\n";
        }
    }
    std::error_code ec;
    fs::rename(part, file, ec);
    if (ec) {   // (Windows: a reader has it open; next time)
        fs::copy_file(part, file, fs::copy_options::overwrite_existing, ec);
    }
}

// A finished game run's log: kept under the run's name; its FAILED lines (the script's own last line apart), and its
// screenshots CHANGED from their approved copies (M25: flagged, not a failure; listed since the test audit, so a
// changed shot is seen: B65's test is `throw-target`'s shot)
void KeepLog(const fs::path& logs, const std::string& name, Row* r) {
    fs::path log = logs / "ship-of-amann-port.txt";
    std::error_code ec;
    fs::copy_file(log, logs / "check-everything" / (name + ".txt"), fs::copy_options::overwrite_existing, ec);
    int more = 0;
    for (const std::string& l : Lines(log)) {
        bool failed = l.find("FAILED") != std::string::npos && l != "script FAILED";
        bool changed = l.rfind("screenshot ", 0) == 0 && l.find(": CHANGED from its approved copy") != std::string::npos;
        if (!failed && !changed) continue;
        if (failed) r->failedLines++;
        else r->changedShots++;
        if (r->details.size() < 12) r->details.push_back(l.size() > 300 ? l.substr(0, 300) + "..." : l);
        else more++;
    }
    if (more) r->details.push_back("(and " + std::to_string(more) + " more: logs/check-everything/" + name + ".txt)");
}

std::string ExitWords(int code) {
    if (code == -1) return "the game couldn't be started";
    if (code == -2) return "stopped: it ran too long";
    return "exit code " + std::to_string(code) + (code == 1 ? "" : " (a crash?)");
}

}   // namespace

int Port_CheckEverything(const std::string& exeDir, const PortCheckAllHost& host, std::string* why,
                         const std::string& listName) {
    fs::path list, root;
    bool nameOk = !listName.empty();
    for (char c : listName)   // (it goes into a path)
        if (!isalnum((unsigned char)c) && c != '-' && c != '_') nameOk = false;
    if (!nameOk) {
        *why = "the list's name \"" + listName + "\": letters, digits, - and _ (tools/port/check/<name>.txt)";
        return 2;
    }
    if (!FindList(exeDir, listName, &list, &root)) {
        *why = "no tools/port/check/" + listName + ".txt in the working folder, beside the exe or two folders up";
        return 2;
    }
    std::vector<Row> rows;
    if (!ReadList(list, &rows, why)) return 2;
    std::error_code ec;
    // everything from here on is by full path: the working folder becomes the list's root (the scripts name their
    // files from there)
    const fs::path logs = fs::absolute(fs::path(exeDir) / "logs", ec);
    const fs::path audio = fs::absolute(fs::path(exeDir) / "audio", ec);
    const fs::path report = logs / "check-everything.txt";
    fs::create_directories(logs / "check-everything", ec);
    // another one running: its report says so and was written in the last minutes (a run that died leaves "running" too)
    {
        std::vector<std::string> old = Lines(report);
        if (old.size() > 1 && old[1].rfind("state: running", 0) == 0) {
            auto age = fs::file_time_type::clock::now() - fs::last_write_time(report, ec);
            if (!ec && age < std::chrono::minutes(40)) {
                *why = "a check is running already (" + report.string() + "); if it isn't, delete that file";
                return 2;
            }
        }
    }
    fs::current_path(root, ec);
    // (the quick list says so after the time: the editor's report reader takes the head's words after the comma)
    const std::string started = Now() + (listName == "everything" ? "" : " (the " + listName + " list)");
    const auto fileStart = fs::file_time_type::clock::now();
    const auto t0 = std::chrono::steady_clock::now();
    auto since = [](std::chrono::steady_clock::time_point t) {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
    };
    for (Row& r : rows) {
        if (r.kind == "sound") continue;
        r.status = "running";
        WriteReport(report, started, rows, false, 0);
        const auto t = std::chrono::steady_clock::now();
        int code = 0;
        if (r.kind == "data") {
            fs::remove(logs / "check-data.txt", ec);
            code = host.run("data", "", 20 * 60);
            r.summary = LastLine(logs / "check-data.txt");   // "478 passed, 0 failed (31.6 s)"
            if (r.summary.empty()) r.summary = "no logs/check-data.txt";
            for (const std::string& l : Lines(logs / "check-data.txt"))
                if (l.rfind("[FAIL]", 0) == 0 && r.details.size() < 12) r.details.push_back(l.substr(0, 300));
            if (code) r.summary += "; " + ExitWords(code);
        } else if (r.kind == "script") {
            fs::path script = fs::path("tools") / "port" / "scripts" / (r.name + ".txt");
            if (!fs::exists(script, ec)) {
                code = 1;
                r.summary = "no " + script.generic_string();
            } else {
                fs::remove(logs / "ship-of-amann-port.txt", ec);
                code = host.run("script", script.generic_string(), 30 * 60);
                KeepLog(logs, r.name, &r);
                r.summary = code == 0 ? "passed" : r.failedLines == 0 ? ExitWords(code)
                          : std::to_string(r.failedLines) + " FAILED line(s)" + (code == 1 ? "" : "; " + ExitWords(code));
                if (r.changedShots)   // (still ok when it passed: flagged, not a failure)
                    r.summary += "; " + std::to_string(r.changedShots) + " screenshot(s) CHANGED from the approved copies";
            }
        } else {   // the story run
            fs::remove(logs / "story-run.txt", ec);
            fs::remove(logs / "ship-of-amann-port.txt", ec);
            code = host.run("story", "", 60 * 60);
            KeepLog(logs, "story", &r);
            std::vector<std::string> run = Lines(logs / "story-run.txt");
            r.summary = run.size() > 1 ? run.back() : "no logs/story-run.txt";   // "3 step(s) passed in 220 s"
            for (size_t i = 1; i + 1 < run.size(); i++)   // each step's line: the first words (the flags are in the file)
                if (run[i].find(" FAILED") != std::string::npos) r.details.insert(r.details.begin(), run[i].substr(0, 300));
            if (code) r.summary += "; " + ExitWords(code);
        }
        r.seconds = since(t);
        r.status = code == 0 ? "ok" : "FAILED";
    }
    // the sounds: each file made by this run, with the list's SHA-1
    for (Row& r : rows) {
        if (r.kind != "sound") continue;
        fs::path wav = audio / (r.name + ".wav");
        std::ifstream in(wav, std::ios::binary);
        std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto written = fs::last_write_time(wav, ec);
        if (!in || bytes.empty()) {
            r.status = "FAILED";
            r.summary = "no audio/" + r.name + ".wav (the script that records it isn't on the list, or it stopped early)";
        } else if (!ec && written < fileStart - std::chrono::seconds(2)) {
            r.status = "FAILED";
            r.summary = "audio/" + r.name + ".wav is from an earlier run (the script that records it isn't on the list, or it stopped early)";
        } else {
            std::string got = Rom::Sha1Of(bytes.data(), bytes.size());
            r.status = got == r.sha1 ? "ok" : "FAILED";
            r.summary = got == r.sha1 ? got : "is " + got + ", the list has " + r.sha1;
        }
    }
    WriteReport(report, started, rows, true, since(t0));
    for (const Row& r : rows)
        if (r.status != "ok") return 1;
    return 0;
}

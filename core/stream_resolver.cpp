#include "stream_resolver.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

std::string to_lower_str(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

std::string trim_cr(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n')) s.pop_back();
    return s;
}

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring res(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &res[0], len);
    return res;
}

std::string wide_to_utf8(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string res(static_cast<size_t>(len - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &res[0], len, nullptr, nullptr);
    return res;
}

bool run_process_capture(const std::wstring& cmd_line, std::string& output, DWORD& exit_code) {
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE read_pipe = nullptr;
    HANDLE write_pipe = nullptr;
    if (!CreatePipe(&read_pipe, &write_pipe, &sa, 0)) return false;
    SetHandleInformation(read_pipe, HANDLE_FLAG_INHERIT, 0);

    // Force Python/yt-dlp a emettre en UTF-8 propre sous Windows
    SetEnvironmentVariableW(L"PYTHONUTF8", L"1");

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = write_pipe;
    si.hStdError = write_pipe;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi = {};
    std::vector<wchar_t> mutable_cmd(cmd_line.begin(), cmd_line.end());
    mutable_cmd.push_back(L'\0');

    BOOL ok = CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(write_pipe);
    if (!ok) {
        CloseHandle(read_pipe);
        return false;
    }

    char buf[4096];
    DWORD bytes_read = 0;
    while (ReadFile(read_pipe, buf, sizeof(buf), &bytes_read, nullptr) && bytes_read > 0) {
        output.append(buf, bytes_read);
    }

    WaitForSingleObject(pi.hProcess, 30000);
    exit_code = 1;
    GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(read_pipe);
    return true;
}
#endif

} // namespace

std::string find_ytdlp_executable() {
#ifdef _WIN32
    wchar_t exe_path[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exe_path, MAX_PATH) > 0) {
        std::wstring dir(exe_path);
        size_t pos = dir.find_last_of(L"\\/");
        if (pos != std::wstring::npos) {
            std::wstring local_yt = dir.substr(0, pos + 1) + L"yt-dlp.exe";
            if (GetFileAttributesW(local_yt.c_str()) != INVALID_FILE_ATTRIBUTES) {
                return wide_to_utf8(local_yt);
            }
        }
    }
    wchar_t found[MAX_PATH] = {};
    if (SearchPathW(nullptr, L"yt-dlp.exe", nullptr, MAX_PATH, found, nullptr) > 0) {
        return wide_to_utf8(found);
    }
    return "";
#else
    FILE* p = popen("command -v yt-dlp 2>/dev/null", "r");
    if (!p) return "";
    char buf[512] = {};
    std::string res;
    if (fgets(buf, sizeof(buf), p)) res = trim_cr(buf);
    pclose(p);
    return res;
#endif
}

ResolvedStream resolve_stream_with_ytdlp(const std::string& page_url, bool audio_only) {
    ResolvedStream res;
    res.canonical_url = page_url;
    std::string lower_url = to_lower_str(page_url);
    res.source_type = (lower_url.find("youtube.com") != std::string::npos ||
                       lower_url.find("youtu.be") != std::string::npos)
                          ? "youtube"
                          : "stream";

    std::string ytdlp = find_ytdlp_executable();
    if (ytdlp.empty()) {
        res.ytdlp_missing = true;
        res.error_message = "yt-dlp est introuvable.";
        return res;
    }

    std::string fmt = audio_only ? "ba[ext=m4a]/ba/b" : "b[ext=mp4]/b";
    std::string raw_out;

#ifdef _WIN32
    std::wstring cmd = L"\"" + utf8_to_wide(ytdlp) + L"\" "
                       L"--no-playlist --no-warnings -f \"" + utf8_to_wide(fmt) + L"\" "
                       L"--print \"%(title)s\" --print \"%(uploader)s\" "
                       L"--print \"%(duration)s\" --print \"%(url)s\" "
                       L"\"" + utf8_to_wide(page_url) + L"\"";
    DWORD exit_code = 0;
    if (!run_process_capture(cmd, raw_out, exit_code)) {
        res.error_message = "Impossible de lancer yt-dlp.";
        return res;
    }
#else
    std::string cmd = "'" + ytdlp + "' --no-playlist --no-warnings -f '" + fmt + "' "
                      "--print '%(title)s' --print '%(uploader)s' "
                      "--print '%(duration)s' --print '%(url)s' '" + page_url + "' 2>&1";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        res.error_message = "Impossible de lancer yt-dlp.";
        return res;
    }
    char buf[4096];
    while (fgets(buf, sizeof(buf), pipe)) raw_out += buf;
    int exit_code = pclose(pipe);
#endif

    std::vector<std::string> lines;
    std::istringstream iss(raw_out);
    std::string line;
    while (std::getline(iss, line)) {
        std::string cleaned = trim_cr(line);
        if (!cleaned.empty()) lines.push_back(cleaned);
    }

    if (exit_code != 0 || lines.size() < 4) {
        res.error_message = raw_out.empty()
            ? "yt-dlp n'a pas pu extraire le flux."
            : raw_out.substr(0, 350);
        return res;
    }

    // Les 4 dernieres lignes correspondent aux 4 --print
    size_t n = lines.size();
    res.title = lines[n - 4];
    res.artist = lines[n - 3];
    std::string dur_str = lines[n - 2];
    res.stream_url = lines[n - 1];

    if (res.stream_url.compare(0, 4, "http") != 0) {
        res.error_message = "URL de flux invalide renvoyee par yt-dlp.";
        return res;
    }

    if (res.artist == "NA") res.artist.clear();
    if (res.title == "NA") res.title = page_url;
    if (dur_str != "NA") {
        double sec = std::atof(dur_str.c_str());
        if (sec > 0.0) res.duration_ms = static_cast<int64_t>(sec * 1000.0);
    }

    res.success = true;
    return res;
}
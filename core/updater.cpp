#include "updater.h"
#include "version.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <winhttp.h>
#endif

namespace {

struct ParsedVersion {
    int stage_rank = 3; // 0=alpha, 1=beta, 2=rc, 3=stable
    int major = 0;
    int phase = 0;
    int revision = 0;
    bool valid = false;
};

ParsedVersion parse_version(const std::string& raw) {
    ParsedVersion v;
    std::string s = raw;
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    if (i < s.size() && s[i] == 'v') ++i;

    if (s.compare(i, 5, "alpha") == 0) { v.stage_rank = 0; i += 5; }
    else if (s.compare(i, 4, "beta") == 0) { v.stage_rank = 1; i += 4; }
    else if (s.compare(i, 2, "rc") == 0) { v.stage_rank = 2; i += 2; }
    else if (i < s.size() && s[i] == 'a') { v.stage_rank = 0; ++i; }
    else if (i < s.size() && s[i] == 'b') { v.stage_rank = 1; ++i; }
    else if (i < s.size() && s[i] == 'r') { v.stage_rank = 3; ++i; }

    while (i < s.size() && (s[i] == '-' || s[i] == '_' || s[i] == ' ')) ++i;

    int parts[3] = {0, 0, 0};
    int count = 0;
    while (i < s.size() && count < 3) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) break;
        int val = 0;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
            val = val * 10 + (s[i] - '0');
            ++i;
        }
        parts[count++] = val;
        if (i < s.size() && s[i] == '.') ++i;
    }

    if (count > 0) {
        v.major = parts[0];
        v.phase = parts[1];
        v.revision = parts[2];
        v.valid = true;
    }
    return v;
}

std::string to_lower_copy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

// Extrait une valeur chaine JSON associee a une cle (gere les echappements \n, \r, \", \\)
std::string extract_json_string(const std::string& json, const std::string& key, size_t start_pos = 0, size_t* end_pos = nullptr) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle, start_pos);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return "";
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (pos >= json.size() || json[pos] != '"') return "";
    ++pos;

    std::string out;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '"') {
            if (end_pos) *end_pos = pos;
            return out;
        }
        if (c == '\\' && pos < json.size()) {
            char esc = json[pos++];
            switch (esc) {
                case 'n':  out.push_back('\n'); break;
                case 'r':  break;
                case 't':  out.push_back('\t'); break;
                case '"':  out.push_back('"');  break;
                case '\\': out.push_back('\\'); break;
                case '/':  out.push_back('/');  break;
                default:   out.push_back(esc);  break;
            }
        } else {
            out.push_back(c);
        }
    }
    return out;
}

struct AssetEntry {
    std::string name;
    std::string url;
};

std::vector<AssetEntry> extract_release_assets(const std::string& json) {
    std::vector<AssetEntry> assets;
    size_t pos = json.find("\"assets\"");
    if (pos == std::string::npos) return assets;

    while (true) {
        size_t next_pos = std::string::npos;
        std::string url = extract_json_string(json, "browser_download_url", pos, &next_pos);
        if (url.empty() || next_pos == std::string::npos) break;
        size_t slash = url.find_last_of('/');
        std::string fname = (slash != std::string::npos) ? url.substr(slash + 1) : "VsLop_update.bin";
        assets.push_back({fname, url});
        pos = next_pos;
    }
    return assets;
}

int score_asset_for_platform(const std::string& name) {
    std::string lower = to_lower_copy(name);
    int score = 0;
#if defined(_WIN32)
    if (lower.find("win") != std::string::npos) score += 20;
    if (lower.find(".exe") != std::string::npos || lower.find(".msi") != std::string::npos) score += 15;
    if (lower.find(".zip") != std::string::npos || lower.find(".7z") != std::string::npos) score += 10;
    if (sizeof(void*) == 8) {
        if (lower.find("64") != std::string::npos || lower.find("x64") != std::string::npos) score += 10;
        if (lower.find("32") != std::string::npos || lower.find("x86") != std::string::npos) score -= 5;
    } else {
        if (lower.find("32") != std::string::npos || lower.find("x86") != std::string::npos) score += 10;
    }
#elif defined(__APPLE__)
    if (lower.find("mac") != std::string::npos || lower.find("osx") != std::string::npos ||
        lower.find(".dmg") != std::string::npos) score += 25;
#else
    if (lower.find("linux") != std::string::npos || lower.find(".appimage") != std::string::npos ||
        lower.find(".tar") != std::string::npos) score += 25;
#endif
    return score;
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

bool winhttp_request(const std::string& url,
                     std::string* body_out,
                     const std::string* file_out_path,
                     DownloadProgressCallback on_progress,
                     int& http_status,
                     std::string& error_out) {
    http_status = 0;
    std::wstring wurl = utf8_to_wide(url);

    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {};
    wchar_t path[2048] = {};
    uc.lpszHostName = host;
    uc.dwHostNameLength = static_cast<DWORD>(sizeof(host) / sizeof(host[0]));
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));

    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) {
        error_out = "URL invalide.";
        return false;
    }

    std::wstring ua = utf8_to_wide(std::string("VsLop/") + VSLOP_VERSION_STRING);
    HINTERNET hSession = WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        error_out = "Impossible d'initialiser WinHTTP.";
        return false;
    }

    WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 30000);

    HINTERNET hConnect = WinHttpConnect(hSession, uc.lpszHostName, uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        error_out = "Impossible de se connecter au serveur GitHub.";
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", uc.lpszUrlPath, nullptr,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        error_out = "Impossible de creer la requete HTTP.";
        return false;
    }

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\n";
    BOOL sent = WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1L),
                                   WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
    if (!sent || !WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD err = GetLastError();
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        std::ostringstream oss;
        oss << "Echec reseau/TLS (code WinHTTP " << err << "). Verifiez votre connexion Internet.";
        error_out = oss.str();
        return false;
    }

    DWORD status_code = 0;
    DWORD status_size = sizeof(status_code);
    WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_size, WINHTTP_NO_HEADER_INDEX);
    http_status = static_cast<int>(status_code);

    if (http_status != 200) {
        WinHttpCloseHandle(hRequest);
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        std::ostringstream oss;
        oss << "Reponse HTTP " << http_status;
        error_out = oss.str();
        return false;
    }

    wchar_t cl_buf[64] = {};
    DWORD cl_size = sizeof(cl_buf);
    int64_t total_bytes = -1;
    if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH,
                            WINHTTP_HEADER_NAME_BY_INDEX, cl_buf, &cl_size, WINHTTP_NO_HEADER_INDEX)) {
        total_bytes = _wcstoi64(cl_buf, nullptr, 10);
    }

    std::ofstream file;
    if (file_out_path) {
        file.open(utf8_to_wide(*file_out_path).c_str(), std::ios::binary | std::ios::trunc);
        if (!file.is_open()) {
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            error_out = "Impossible de creer le fichier de destination.";
            return false;
        }
    }

    char buffer[16384];
    int64_t downloaded = 0;
    bool cancelled = false;
    while (true) {
        DWORD bytes_read = 0;
        if (!WinHttpReadData(hRequest, buffer, sizeof(buffer), &bytes_read)) {
            error_out = "Erreur pendant la reception des donnees.";
            WinHttpCloseHandle(hRequest);
            WinHttpCloseHandle(hConnect);
            WinHttpCloseHandle(hSession);
            return false;
        }
        if (bytes_read == 0) break;

        if (file_out_path) file.write(buffer, static_cast<std::streamsize>(bytes_read));
        if (body_out) body_out->append(buffer, bytes_read);

        downloaded += static_cast<int64_t>(bytes_read);
        if (on_progress && !on_progress(downloaded, total_bytes)) {
            cancelled = true;
            break;
        }
    }

    if (file_out_path) file.close();
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (cancelled) {
        if (file_out_path) DeleteFileW(utf8_to_wide(*file_out_path).c_str());
        error_out = "Telechargement annule.";
        return false;
    }
    return true;
}
#endif

} // namespace

bool is_version_newer(const std::string& candidate, const std::string& current) {
    ParsedVersion a = parse_version(candidate);
    ParsedVersion b = parse_version(current);
    if (!a.valid || !b.valid) return candidate != current;
    if (a.major != b.major) return a.major > b.major;
    if (a.stage_rank != b.stage_rank) return a.stage_rank > b.stage_rank;
    if (a.phase != b.phase) return a.phase > b.phase;
    return a.revision > b.revision;
}

UpdateCheckResult check_github_updates(const std::string& owner,
                                       const std::string& repo,
                                       const std::string& current_version) {
    UpdateCheckResult res;
    res.current_version = current_version;
    std::string api_url = "https://api.github.com/repos/" + owner + "/" + repo + "/releases/latest";

    std::string json;
    int http_status = 0;

#ifdef _WIN32
    if (!winhttp_request(api_url, &json, nullptr, nullptr, http_status, res.error_message)) {
        if (http_status == 404) {
            res.success = true;
            res.no_releases_yet = true;
            res.error_message.clear();
        }
        return res;
    }
#else
    std::string cmd = "curl -sL -H 'User-Agent: VsLop-Updater' -H 'Accept: application/vnd.github+json' '" + api_url + "'";
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        res.error_message = "Impossible d'executer curl.";
        return res;
    }
    char buf[4096];
    while (fgets(buf, sizeof(buf), pipe)) json += buf;
    pclose(pipe);
    if (json.find("\"Not Found\"") != std::string::npos) {
        res.success = true;
        res.no_releases_yet = true;
        return res;
    }
#endif

    res.latest_version = extract_json_string(json, "tag_name");
    res.release_url = extract_json_string(json, "html_url");
    res.release_notes = extract_json_string(json, "body");

    if (res.latest_version.empty()) {
        res.error_message = "Reponse GitHub inattendue (tag_name introuvable).";
        return res;
    }

    auto assets = extract_release_assets(json);
    if (!assets.empty()) {
        const AssetEntry* best = &assets[0];
        int best_score = score_asset_for_platform(best->name);
        for (size_t i = 1; i < assets.size(); ++i) {
            int s = score_asset_for_platform(assets[i].name);
            if (s > best_score) {
                best_score = s;
                best = &assets[i];
            }
        }
        res.asset_name = best->name;
        res.download_url = best->url;
    }

    res.success = true;
    res.update_available = is_version_newer(res.latest_version, current_version);
    return res;
}

bool download_update_file(const std::string& url,
                          const std::string& dest_path,
                          DownloadProgressCallback on_progress,
                          std::string& error_out) {
#ifdef _WIN32
    int status = 0;
    return winhttp_request(url, nullptr, &dest_path, on_progress, status, error_out);
#else
    (void)on_progress;
    std::string cmd = "curl -fSL -o '" + dest_path + "' '" + url + "'";
    int rc = std::system(cmd.c_str());
    if (rc != 0) {
        error_out = "Echec du telechargement via curl.";
        return false;
    }
    return true;
#endif
}
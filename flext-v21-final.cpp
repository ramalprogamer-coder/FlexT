#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <filesystem>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <thread>
#include <chrono>
#include <fstream>
#include <regex>
#include <ctime>

namespace fs = std::filesystem;

static std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static std::string toLower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

static std::string shellSingleQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') {
            out += "'\\''";
        } else {
            out += c;
        }
    }
    out += "'";
    return out;
}

static std::string execCapture(const std::string& cmd) {
    std::string result;
    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) return "";
    char buffer[512];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        result += buffer;
    }
    pclose(pipe);
    return trim(result);
}

static std::string extractJsonString(const std::string& json, const std::string& key) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return "";

    size_t colon = json.find(':', pos + pattern.size());
    if (colon == std::string::npos) return "";

    size_t firstQuote = json.find('"', colon + 1);
    if (firstQuote == std::string::npos) return "";

    size_t endQuote = firstQuote + 1;
    while (endQuote < json.size()) {
        if (json[endQuote] == '\\' && endQuote + 1 < json.size()) {
            endQuote += 2;
            continue;
        }
        if (json[endQuote] == '"') {
            break;
        }
        ++endQuote;
    }
    if (endQuote >= json.size()) return "";
    return json.substr(firstQuote + 1, endQuote - firstQuote - 1);
}

static std::string extractMetaContent(const std::string& html, const std::string& propName) {
    std::string key1 = "property=\"" + propName + "\"";
    std::string key2 = "name=\"" + propName + "\"";
    size_t pos = html.find(key1);
    if (pos == std::string::npos) {
        pos = html.find(key2);
    }
    if (pos == std::string::npos) return "";

    size_t contentPos = html.find("content=\"", pos);
    if (contentPos == std::string::npos) return "";
    contentPos += 9;

    size_t endPos = html.find("\"", contentPos);
    if (endPos == std::string::npos) return "";

    std::string val = html.substr(contentPos, endPos - contentPos);
    size_t amp = val.find("&amp;");
    while (amp != std::string::npos) {
        val.replace(amp, 5, "&");
        amp = val.find("&amp;", amp + 1);
    }
    size_t quot = val.find("&quot;");
    while (quot != std::string::npos) {
        val.replace(quot, 6, "\"");
        quot = val.find("&quot;", quot + 1);
    }
    return val;
}

static void showBanner() {
    std::cout << "\033[40m\033[37m\033[2J\033[1;1H";
    std::cout << "Welcome to FlexT!\n\n"
              << "Docs:       https://flext.dev/docs\n"
              << "Donate:     https://flext.dev/donate\n"
              << "Community:  https://flext.dev/community\n\n"
              << "\033[34m"
              << R"FLEXT_ART( _____ _            _____ 
|  ___| | __ _ __ _|_   _|
| |_  | |/ _ \ \/ /  | |  
|  _| | |  __/>  <   | |  
|_|   |_|\___/_/\_\  |_|)FLEXT_ART"
              << "\033[37m\n\n"
              << "Commands:\n"
              << " - fx-ph.ab              (Icazeli cihaz ve yaddas melumatlari)\n"
              << " - fx.chf                (Fayllari yoxla: Safe / Dangerous/Risk)\n"
              << " - lookhtml |N| domain   (HTML kodunun ilk N setri, mes: |30|, |40|)\n"
              << " - fx-chya.s <url>       (YouTube kanal melumatlarini getir)\n"
              << " - fx.area/!             (Texmini Country, City ve IP melumati)\n"
              << " - fin.wdevices          (nmap ile yerli sebekedeki cihazlar ve IP-ler)\n"
              << " - f/server              (Olkedeki sebeke/server/ASN melumatlari)\n"
              << " - time/+                (Cihazdaki cari saat, tarix ve vaxt zonasi)\n"
              << " - about/+               (FlexT haqqinda melumatlar)\n"
              << " - ping! <unvan>         (Gecikme ve paket itkisi yoxlamasi)\n"
              << " - fx.mes - <mesaj>      (Telefona bildiris gonder)\n"
              << " - fx.netchk             (Internet, yerli IP ve gecikme yoxlamasi)\n"
              << " - fx.sysmon             (Uptime, yaddas ve sistem yuku)\n"
              << " - clear / exit          (Ekran / Cixis)\n\n"
              << "Accomplish the things you want ✔\n\n"
              << std::flush;
}

static void runPhoneInfo() {
    std::cout << "\n\033[36m=== FlexT Device & Storage Info ===\033[37m\n";

    std::string model = execCapture("getprop ro.product.model 2>/dev/null");
    std::string brand = execCapture("getprop ro.product.brand 2>/dev/null");
    std::string androidVer = execCapture("getprop ro.build.version.release 2>/dev/null");
    std::string kernel = execCapture("uname -sr 2>/dev/null");

    std::cout << "Model:   " << (!model.empty() ? model : "Bilinmir (Termux/Linux)") << "\n";
    if (!brand.empty()) {
        std::cout << "Brand:   " << brand << "\n";
    }
    if (!androidVer.empty()) {
        std::cout << "Android: " << androidVer << "\n";
    }
    if (!kernel.empty()) {
        std::cout << "Kernel:  " << kernel << "\n";
    }

    std::cout << "\nStorage:\n";
    std::string dfOut;
    if (fs::exists("/sdcard")) {
        dfOut = execCapture("df -h . /sdcard 2>/dev/null");
    } else {
        dfOut = execCapture("df -h . 2>/dev/null");
    }
    std::cout << (!dfOut.empty() ? dfOut : "Yaddas melumati alinmadi") << "\n\n";
}

static bool isRiskyExtension(const std::string& pathStr) {
    std::string lower = toLower(pathStr);
    static const std::vector<std::string> riskyExts = {
        ".apk", ".exe", ".sh", ".bat", ".cmd", ".vbs", ".ps1", ".scr", ".elf", ".bin"
    };
    for (const auto& ext : riskyExts) {
        if (lower.size() >= ext.size() &&
            lower.compare(lower.size() - ext.size(), ext.size(), ext) == 0) {
            return true;
        }
    }
    return false;
}

static void scanDirectory(const fs::path& root, int& safeCount, int& riskCount, int maxItems) {
    std::error_code ec;
    if (!fs::exists(root, ec)) return;

    fs::recursive_directory_iterator it(
        root,
        fs::directory_options::skip_permission_denied,
        ec
    );
    fs::recursive_directory_iterator end;

    int shown = 0;
    for (; it != end; it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        if (shown >= maxItems) {
            std::cout << "\033[33m[i] Limit (" << maxItems << " fayl) catdi.\033[37m\n";
            break;
        }

        fs::path p = it->path();
        if (fs::is_regular_file(p, ec)) {
            ++shown;
            if (isRiskyExtension(p.string())) {
                ++riskCount;
                std::cout << p.string() << "  ->  \033[31mDangerous/Risk\033[37m\n";
            } else {
                ++safeCount;
                std::cout << p.string() << "  ->  \033[32mSafe\033[37m\n";
            }
        }
    }
}

static void runFileCheck() {
    std::cout << "\n\033[36m=== FlexT File Checker (fx.chf) ===\033[37m\n";
    int safeCount = 0;
    int riskCount = 0;

    fs::path cwd = fs::current_path();
    std::cout << "Yoxlanilir: " << cwd.string() << "\n";
    scanDirectory(cwd, safeCount, riskCount, 200);

    if (fs::exists("/sdcard")) {
        std::cout << "Yoxlanilir: /sdcard\n";
        scanDirectory("/sdcard", safeCount, riskCount, 200);
    }

    std::cout << "\nNetice -> \033[32mSafe: " << safeCount
              << "\033[37m | \033[31mDangerous/Risk: " << riskCount
              << "\033[37m\n\n";
}

static void runLookHtml(const std::string& restRaw) {
    std::string rest = trim(restRaw);
    int lineCount = 30;
    std::string target;

    size_t firstBar = rest.find('|');
    if (firstBar != std::string::npos) {
        size_t secondBar = rest.find('|', firstBar + 1);
        if (secondBar != std::string::npos) {
            std::string numStr = trim(rest.substr(firstBar + 1, secondBar - firstBar - 1));
            try {
                int parsed = std::stoi(numStr);
                if (parsed > 0) {
                    lineCount = parsed;
                }
            } catch (...) {
                lineCount = 30;
            }
            target = trim(rest.substr(secondBar + 1));
        }
    } else {
        target = rest;
    }

    if (target.empty()) {
        std::cout << "\033[31mIstifade: lookhtml |30| example.com\033[37m\n";
        return;
    }

    if (target.find("http://") != 0 && target.find("https://") != 0) {
        target = "https://" + target;
    }

    std::cout << "\n\033[36m=== HTML (" << lineCount << " setir): " << target << " ===\033[37m\n";
    std::string cmd = "curl -sL --max-time 10 " + shellSingleQuote(target) + " | head -n " + std::to_string(lineCount);
    int rc = std::system(cmd.c_str());
    (void)rc;
    std::cout << "\n";
}

static void runChannelSearch(const std::string& restRaw) {
    std::string url = trim(restRaw);
    if (url.empty()) {
        std::cout << "\033[31mIstifade: fx-chya.s https://youtube.com/@kanal\033[37m\n";
        return;
    }

    if (url.find("http://") != 0 && url.find("https://") != 0) {
        url = "https://" + url;
    }

    std::cout << "\n\033[36m=== FlexT YouTube Channel Info (fx-chya.s) ===\033[37m\n";
    std::cout << "URL: " << url << "\n";

    std::string fetchCmd = "curl -sL -A 'Mozilla/5.0' --max-time 12 " + shellSingleQuote(url);
    std::string html = execCapture(fetchCmd);

    if (html.empty()) {
        std::cout << "\033[31mKanal sehifesi yuklenmedi (internet ve ya curl yoxlayin).\033[37m\n\n";
        return;
    }

    std::string title = extractMetaContent(html, "og:title");
    std::string desc = extractMetaContent(html, "og:description");
    std::string ogUrl = extractMetaContent(html, "og:url");

    std::string handle;
    size_t atPos = url.find('@');
    if (atPos != std::string::npos) {
        size_t endAt = url.find_first_of("/?&", atPos);
        handle = (endAt == std::string::npos) ? url.substr(atPos) : url.substr(atPos, endAt - atPos);
    }

    std::string channelId;
    size_t ucPos = html.find("\"channelId\":\"UC");
    if (ucPos != std::string::npos) {
        ucPos += 13;
        size_t ucEnd = html.find("\"", ucPos);
        if (ucEnd != std::string::npos) {
            channelId = html.substr(ucPos, ucEnd - ucPos);
        }
    }

    std::string subInfo;
    size_t subPos = html.find("subscriberCountText");
    if (subPos != std::string::npos) {
        size_t simplePos = html.find("\"simpleText\":\"", subPos);
        if (simplePos != std::string::npos && simplePos - subPos < 400) {
            simplePos += 14;
            size_t simpleEnd = html.find("\"", simplePos);
            if (simpleEnd != std::string::npos) {
                subInfo = html.substr(simplePos, simpleEnd - simplePos);
            }
        }
    }

    std::cout << "Kanal Adi:    " << (!title.empty() ? title : "Tapilmadi") << "\n";
    if (!handle.empty()) {
        std::cout << "Handle:       " << handle << "\n";
    }
    if (!channelId.empty()) {
        std::cout << "Channel ID:   " << channelId << "\n";
    }
    if (!subInfo.empty()) {
        std::cout << "Abuneci:      " << subInfo << "\n";
    }
    if (!ogUrl.empty()) {
        std::cout << "Kanal Linki:  " << ogUrl << "\n";
    }
    if (!desc.empty()) {
        std::cout << "Tesvir:       " << desc << "\n";
    }
    std::cout << "\n";
}

static void runAreaInfo() {
    std::cout << "\n\033[36m=== FlexT Area / IP Info (fx.area/!) ===\033[37m\n";

    std::string resp = execCapture("curl -sL --max-time 10 https://ipwho.is/ 2>/dev/null");
    std::string ip = extractJsonString(resp, "ip");
    std::string country = extractJsonString(resp, "country");
    std::string city = extractJsonString(resp, "city");

    if (ip.empty() || country.empty() || city.empty()) {
        std::string resp2 = execCapture("curl -sL --max-time 10 https://ipinfo.io/json 2>/dev/null");
        if (ip.empty()) ip = extractJsonString(resp2, "ip");
        if (country.empty()) country = extractJsonString(resp2, "country");
        if (city.empty()) city = extractJsonString(resp2, "city");
    }

    if (ip.empty() || country.empty() || city.empty()) {
        std::string resp3 = execCapture("curl -sL --max-time 10 http://ip-api.com/json/ 2>/dev/null");
        if (ip.empty()) ip = extractJsonString(resp3, "query");
        if (country.empty()) country = extractJsonString(resp3, "country");
        if (city.empty()) city = extractJsonString(resp3, "city");
    }

    if (ip.empty() && country.empty() && city.empty()) {
        std::cout << "\033[31mMelumat alina bilmedi (internet ve ya curl yoxlayin).\033[37m\n\n";
        return;
    }

    std::cout << "Country: " << (!country.empty() ? country : "Bilinmir") << "\n";
    std::cout << "City:    " << (!city.empty() ? city : "Bilinmir") << "\n";
    std::cout << "IP:      " << (!ip.empty() ? ip : "Bilinmir") << "\n\n";
}

static std::string detectLocalSubnetCidr() {
    std::string raw = execCapture("ifconfig 2>/dev/null || ip addr 2>/dev/null");
    std::regex inetRegex(R"(inet\s+(?:addr:)?((?:192\.168\.[0-9]{1,3}|10\.[0-9]{1,3}\.[0-9]{1,3}|172\.(?:1[6-9]|2[0-9]|3[0-1])\.[0-9]{1,3}))\.[0-9]{1,3})");
    std::smatch m;
    if (std::regex_search(raw, m, inetRegex) && m.size() >= 2) {
        return m[1].str() + ".0/24";
    }
    return "";
}

static void runNetworkDevices() {
    std::cout << "\n";
    static const std::vector<std::string> scanningFrames = {
        "Hacking.",
        "Hacking..",
        "Hacking..."
    };
    for (size_t i = 0; i < scanningFrames.size(); ++i) {
        std::cout << "\r\033[32m" << scanningFrames[i] << "   \033[37m" << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(1666));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));

    std::cout << "\r\033[32mFound.      \033[37m" << std::flush;
    std::this_thread::sleep_for(std::chrono::milliseconds(1666));
    std::cout << "\r\033[32mFound..     \033[37m" << std::flush;
    std::this_thread::sleep_for(std::chrono::milliseconds(1666));
    std::cout << "\r\033[32mFound...    \033[37m" << std::flush;
    std::this_thread::sleep_for(std::chrono::milliseconds(1668));
    std::cout << "\n\n";

    std::string hasNmap = execCapture("command -v nmap 2>/dev/null");
    if (hasNmap.empty()) {
        std::cout << "\033[31mTermux-da 'nmap' tapilmadi. Qurasdirmaq ucun: pkg install nmap -y\033[37m\n\n";
        return;
    }

    std::string cidr = detectLocalSubnetCidr();
    if (cidr.empty()) {
        std::cout << "\033[33mYerli sebeke alt-sebekesi (CIDR) tapilmadi. Wi-Fi/hotspot baglantisini yoxlayin.\033[37m\n\n";
        return;
    }

    std::cout << "\033[36m=== Nmap Yerli Sebeke Cihazlari (" << cidr << ") ===\033[37m\n";
    std::string nmapCmd = "nmap -sn " + cidr + " 2>&1";
    std::string nmapOut = execCapture(nmapCmd);

    if (nmapOut.empty()) {
        std::cout << "\033[33mNmap netice qaytarmadi.\033[37m\n\n";
        return;
    }

    std::istringstream iss(nmapOut);
    std::string line;
    bool anyIp = false;
    while (std::getline(iss, line)) {
        std::string t = trim(line);
        if (t.rfind("Nmap scan report for ", 0) == 0) {
            anyIp = true;
            std::cout << "\033[32m[+]\033[37m " << t.substr(std::string("Nmap scan report for ").size()) << "\n";
        }
    }

    if (!anyIp) {
        std::cout << nmapOut << "\n";
    }
    std::cout << "\n";
}

static void runCountryServers() {
    std::cout << "\n\033[36m=== FlexT Olke Server ve Sebeke Melumatlari (f/server) ===\033[37m\n";

    std::string resp = execCapture("curl -sL --max-time 10 https://ipwho.is/ 2>/dev/null");
    if (resp.empty()) {
        resp = execCapture("curl -sL --max-time 10 http://ip-api.com/json/ 2>/dev/null");
    }

    std::string ip = extractJsonString(resp, "ip");
    if (ip.empty()) ip = extractJsonString(resp, "query");

    std::string country = extractJsonString(resp, "country");
    std::string countryCode = extractJsonString(resp, "country_code");
    if (countryCode.empty()) countryCode = extractJsonString(resp, "countryCode");

    std::string city = extractJsonString(resp, "city");
    std::string region = extractJsonString(resp, "region");
    if (region.empty()) region = extractJsonString(resp, "regionName");

    std::string isp = extractJsonString(resp, "isp");
    if (isp.empty()) isp = extractJsonString(resp, "org");

    std::string asn;
    size_t asnPos = resp.find("\"asn\"");
    if (asnPos != std::string::npos) {
        size_t colon = resp.find(':', asnPos);
        if (colon != std::string::npos) {
            size_t start = resp.find_first_not_of(" \t\r\n\"", colon + 1);
            if (start != std::string::npos) {
                size_t end = resp.find_first_of(",}\"\r\n", start);
                if (end != std::string::npos) {
                    asn = trim(resp.substr(start, end - start));
                }
            }
        }
    }
    if (asn.empty()) {
        asn = extractJsonString(resp, "as");
    }

    if (ip.empty() && country.empty() && city.empty() && isp.empty()) {
        std::cout << "\033[31mServer/sebeke melumatlari alina bilmedi (internet ve ya curl yoxlayin).\033[37m\n\n";
        return;
    }

    std::cout << "\033[32m[Cari Baglanti / Cixis Serveri]\033[37m\n";
    std::cout << "  Olke:      " << (!country.empty() ? country : "Bilinmir")
              << (!countryCode.empty() ? (" (" + countryCode + ")") : "") << "\n";
    std::cout << "  Seher:     " << (!city.empty() ? city : "Bilinmir") << "\n";
    if (!region.empty()) {
        std::cout << "  Bolge:     " << region << "\n";
    }
    std::cout << "  IP Unvani: " << (!ip.empty() ? ip : "Bilinmir") << "\n";
    std::cout << "  Provayder: " << (!isp.empty() ? isp : "Bilinmir") << "\n";
    if (!asn.empty()) {
        std::cout << "  ASN:       " << asn << "\n";
    }

    std::vector<std::string> sampleHosts;
    if (toLower(countryCode) == "az" || toLower(country).find("azerbaijan") != std::string::npos) {
        sampleHosts = {
            "az.wikipedia.org",
            "president.az",
            "minjust.gov.az",
            "edu.gov.az"
        };
    } else {
        sampleHosts = {
            "example.com",
            "cloudflare.com",
            "dns.google"
        };
    }

    std::cout << "\n\033[32m[Olke / Aciq Xidmet Hostlari ve IP Unvanlari]\033[37m\n";
    for (const auto& host : sampleHosts) {
        std::string resolvedIp = execCapture("getent ahosts " + shellSingleQuote(host) + " 2>/dev/null | awk '{print $1}' | grep -E '^[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+$' | head -n 1");
        if (resolvedIp.empty()) {
            resolvedIp = execCapture("ping -c 1 -W 2 " + shellSingleQuote(host) + " 2>/dev/null | grep -oE '[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+' | head -n 1");
        }
        std::cout << "  Server/Host: " << host
                  << "  |  IP: " << (!resolvedIp.empty() ? resolvedIp : "Hellenmedi")
                  << "  |  Yer: " << (!country.empty() ? country : "Olke")
                  << (!city.empty() ? (" / " + city) : "") << "\n";
    }
    std::cout << "\n";
}

static void runTimeInfo() {
    std::cout << "\n\033[36m=== FlexT Saat ve Tarix (time/+) ===\033[37m\n";

    std::time_t now = std::time(nullptr);
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &now);
#else
    localtime_r(&now, &localTm);
#endif

    char dateBuf[64];
    char timeBuf[64];
    char dayBuf[32];
    char tzBuf[32];

    std::strftime(dateBuf, sizeof(dateBuf), "%Y-%m-%d", &localTm);
    std::strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &localTm);
    std::strftime(dayBuf, sizeof(dayBuf), "%A", &localTm);
    std::strftime(tzBuf, sizeof(tzBuf), "%Z (%z)", &localTm);

    std::string propTz = execCapture("getprop persist.sys.timezone 2>/dev/null");

    std::cout << "Tarix:     " << dateBuf << "\n";
    std::cout << "Hefte gunu:" << " " << dayBuf << "\n";
    std::cout << "Saat:      " << timeBuf << "\n";
    std::cout << "Saat qurs:" << " " << tzBuf;
    if (!propTz.empty()) {
        std::cout << " [" << propTz << "]";
    }
    std::cout << "\n\n";
}

static void runAboutInfo() {
    std::cout << "\n\033[36m=== FlexT Haqqinda (about/+) ===\033[37m\n";
    std::cout << "Ad:        FlexT Terminal (C++ CLI)\n";
    std::cout << "Muhit:     Termux / C++17\n";
    std::cout << "Rejim:     Birbasa fx/xususi emrli konsol (menyu esasli deyil)\n";
    std::cout << "Emrler:    fx-ph.ab, fx.chf, lookhtml, fx-chya.s, fx.area/!, fin.wdevices, f/server, time/+, about/+, ping!, fx.mes, fx.netchk, fx.sysmon\n";
    std::cout << "Meqsed:    Cihaz, fayl, veb, sebeke, sistem ve vaxt melumatlarini suretli idare etmek\n\n";
}

static void runPingBang(const std::string& restRaw) {
    std::string host = trim(restRaw);
    if (host.empty()) {
        host = "8.8.8.8";
    }

    std::cout << "\n\033[36m=== FlexT Ping Test (ping!) : " << host << " ===\033[37m\n";
    std::string cmd = "ping -c 4 -W 2 " + shellSingleQuote(host) + " 2>&1";
    std::string out = execCapture(cmd);

    if (out.empty()) {
        std::cout << "\033[31mPing neticesi alinamadi.\033[37m\n\n";
        return;
    }

    std::string lossStr = "Bilinmir";
    std::regex lossRegex(R"(([0-9]+(?:\.[0-9]+)?)%\s*packet loss)");
    std::smatch mLoss;
    if (std::regex_search(out, mLoss, lossRegex) && mLoss.size() >= 2) {
        lossStr = mLoss[1].str() + "%";
    }

    std::string avgStr = "Bilinmir";
    std::regex rttRegex(R"(rtt\s+min/avg/max(?:/mdev)?\s*=\s*[0-9.]+/([0-9.]+)/)");
    std::smatch mRtt;
    if (std::regex_search(out, mRtt, rttRegex) && mRtt.size() >= 2) {
        avgStr = mRtt[1].str() + " ms";
    }

    std::cout << "Unvan:         " << host << "\n";
    std::cout << "Paket itkisi:  " << lossStr << "\n";
    std::cout << "Orta gecikme:  " << avgStr << "\n\n";
}

static void runLocalNotification(const std::string& restRaw) {
    std::string msg = trim(restRaw);
    if (!msg.empty() && msg[0] == '-') {
        msg = trim(msg.substr(1));
    }

    if (msg.size() >= 2 && msg.front() == '(' && msg.back() == ')') {
        msg = trim(msg.substr(1, msg.size() - 2));
    }

    if (msg.empty()) {
        std::cout << "\033[31mIstifade: fx.mes - Salam dunya\033[37m\n\n";
        return;
    }

    std::string hasNotif = execCapture("command -v termux-notification 2>/dev/null");
    if (hasNotif.empty()) {
        std::cout << "\033[31m'termux-notification' tapilmadi.\033[37m\n";
        std::cout << "Telefona bildiris gondermek ucun:\n";
        std::cout << "  1) Termux:API tetbiqini qurasdirin\n";
        std::cout << "  2) pkg install termux-api -y\n\n";
        return;
    }

    std::string cmd = "termux-notification --title " + shellSingleQuote("FlexT") +
                      " --content " + shellSingleQuote(msg) + " 2>&1";
    int rc = std::system(cmd.c_str());
    if (rc == 0) {
        std::cout << "\033[32mBildiris gonderildi -> " << msg << "\033[37m\n\n";
    } else {
        std::cout << "\033[31mBildiris gonderile bilmedi (Termux:API icazelerini yoxlayin).\033[37m\n\n";
    }
}

static void runNetCheck() {
    std::cout << "\n\033[36m=== FlexT Sebeke Yoxlamasi (fx.netchk) ===\033[37m\n";

    std::string ifaceRaw = execCapture("ifconfig 2>/dev/null || ip addr 2>/dev/null");
    std::string localIp = "Tapilmadi";
    std::regex ipRegex(R"(inet\s+(?:addr:)?([0-9]{1,3}(?:\.[0-9]{1,3}){3}))");
    std::smatch mIp;
    std::string::const_iterator searchStart(ifaceRaw.cbegin());
    while (std::regex_search(searchStart, ifaceRaw.cend(), mIp, ipRegex)) {
        std::string cand = mIp[1].str();
        if (cand != "127.0.0.1") {
            localIp = cand;
            break;
        }
        searchStart = mIp.suffix().first;
    }
    std::cout << "Yerli IP:       " << localIp << "\n";

    std::string pingOut = execCapture("ping -c 2 -W 2 8.8.8.8 2>&1");
    std::string avgRtt = "Cavab yoxdur";
    std::string loss = "100%";

    std::regex lossRegex(R"(([0-9]+(?:\.[0-9]+)?)%\s*packet loss)");
    std::smatch mLoss;
    if (std::regex_search(pingOut, mLoss, lossRegex) && mLoss.size() >= 2) {
        loss = mLoss[1].str() + "%";
    }

    std::regex rttRegex(R"(rtt\s+min/avg/max(?:/mdev)?\s*=\s*[0-9.]+/([0-9.]+)/)");
    std::smatch mRtt;
    if (std::regex_search(pingOut, mRtt, rttRegex) && mRtt.size() >= 2) {
        avgRtt = mRtt[1].str() + " ms";
    }

    bool online = (loss != "100%" && avgRtt != "Cavab yoxdur");
    std::cout << "Internet:       " << (online ? "\033[32mAktiv\033[37m" : "\033[31mZeif / Yoxdur\033[37m") << "\n";
    std::cout << "8.8.8.8 Ping:   " << avgRtt << " (Paket itkisi: " << loss << ")\n";

    std::string dnsTest = execCapture("getent ahosts example.com 2>/dev/null | head -n 1");
    if (dnsTest.empty()) {
        dnsTest = execCapture("ping -c 1 -W 2 example.com 2>/dev/null | grep -oE '[0-9]+\\.[0-9]+\\.[0-9]+\\.[0-9]+' | head -n 1");
    }
    std::cout << "DNS (example.com): " << (!dnsTest.empty() ? "\033[32mIsleyir\033[37m" : "\033[33mYoxlanila bilmedi\033[37m") << "\n\n";
}

static void runSysMon() {
    std::cout << "\n\033[36m=== FlexT Sistem Monitoru (fx.sysmon) ===\033[37m\n";

    std::string uptimeOut = execCapture("uptime -p 2>/dev/null || uptime 2>/dev/null");
    std::cout << "Isleme muddeti: " << (!uptimeOut.empty() ? uptimeOut : "Bilinmir") << "\n";

    std::string loadOut = execCapture("cat /proc/loadavg 2>/dev/null");
    if (!loadOut.empty()) {
        std::cout << "Sistem yuku:    " << loadOut << "\n";
    }

    std::string memOut = execCapture("free -h 2>/dev/null | grep -E 'Mem:|Swap:'");
    if (!memOut.empty()) {
        std::cout << "\nRAM / Yaddas:\n" << memOut << "\n";
    }

    std::string dfOut = execCapture("df -h . 2>/dev/null | tail -n 1");
    if (!dfOut.empty()) {
        std::cout << "\nDisk (cari qovluq):\n" << dfOut << "\n";
    }
    std::cout << "\n";
}

int main() {
    showBanner();

    std::string line;
    while (true) {
        std::cout << "\033[40m\033[32mFlexT\033[37m> " << std::flush;
        if (!std::getline(std::cin, line)) {
            break;
        }

        std::string trimmed = trim(line);
        if (trimmed.empty()) {
            continue;
        }
        if (trimmed == "exit" || trimmed == "fxexit") {
            break;
        }
        if (trimmed == "clear" || trimmed == "fxclear") {
            showBanner();
            continue;
        }
        if (trimmed == "fx-ph.ab") {
            runPhoneInfo();
            continue;
        }
        if (trimmed == "fx.chf") {
            runFileCheck();
            continue;
        }
        if (trimmed.rfind("lookhtml", 0) == 0) {
            runLookHtml(trimmed.substr(std::string("lookhtml").size()));
            continue;
        }
        if (trimmed.rfind("fx-chya.s", 0) == 0) {
            runChannelSearch(trimmed.substr(std::string("fx-chya.s").size()));
            continue;
        }
        if (trimmed == "fx.area/!") {
            runAreaInfo();
            continue;
        }
        if (trimmed == "fin.wdevices") {
            runNetworkDevices();
            continue;
        }
        if (trimmed == "f/server") {
            runCountryServers();
            continue;
        }
        if (trimmed == "time/+") {
            runTimeInfo();
            continue;
        }
        if (trimmed == "about/+") {
            runAboutInfo();
            continue;
        }
        if (trimmed == "ping!" || trimmed.rfind("ping! ", 0) == 0) {
            std::string arg = (trimmed.size() > 5) ? trimmed.substr(5) : "";
            runPingBang(arg);
            continue;
        }
        if (trimmed == "fx.mes" || trimmed.rfind("fx.mes ", 0) == 0) {
            std::string arg = (trimmed.size() > 6) ? trimmed.substr(6) : "";
            runLocalNotification(arg);
            continue;
        }
        if (trimmed == "fx.netchk") {
            runNetCheck();
            continue;
        }
        if (trimmed == "fx.sysmon") {
            runSysMon();
            continue;
        }

        int rc = std::system(trimmed.c_str());
        (void)rc;
    }

    std::cout << "\033[0m\n";
    return 0;
}

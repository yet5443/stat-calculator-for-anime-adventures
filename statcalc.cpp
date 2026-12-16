// ============================================================================
//  statcalc.cpp - Roblox Anime Adventures: калькулятор статов юнита
//
//  Что делает:
//    * ищет страницу юнита по имени (prefixsearch + search, с фильтром
//      похожести названия, чтобы не показывать посторонние страницы);
//    * читает базовые статы Lvl 1 из HTML (блок Stats-Box-OFF), а если их
//      нет - из параметров инфобокса в викитексте;
//    * парсит Damage, Range, SPA, Radius, DPS и тип башни;
//    * считает разницу и процент по урону/Range/SPA с учётом проклятия,
//      выдаёт ранг ролла и предупреждения о подозрительных значениях.
//
//  Один exe, только WinHTTP + стандартная библиотека.
//  Сборка (MSVC, статический CRT):
//      cl /nologo /utf-8 /std:c++17 /O2 /MT /EHsc statcalc.cpp
// ============================================================================

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#pragma comment(lib, "winhttp.lib")

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

// ============================================================================
//  UTF-8 / строковые утилиты
// ============================================================================

static std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && static_cast<unsigned char>(s[a]) <= ' ') ++a;
    while (b > a && static_cast<unsigned char>(s[b - 1]) <= ' ') --b;
    return s.substr(a, b - a);
}

static std::string ToLowerAscii(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return r;
}

// ============================================================================
//  Похожесть названий страниц (фильтр результатов поиска)
// ============================================================================

// "Chuuni (Delusion)" -> "chuuni delusion"; лишние символы становятся пробелами.
static std::string NormalizeTitle(const std::string& s) {
    std::string out;
    bool space = true;
    for (char ch : s) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (c < 0x80) {
            if (isalnum(c)) {
                out += static_cast<char>(tolower(c));
                space = false;
                continue;
            }
            if (c == ' ' || c == '_' || c == '-' || c == '\t' || c == '.') {
                if (!space) { out += ' '; space = true; }
                continue;
            }
        }
        if (!space) { out += ' '; space = true; }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// "Chuuni (Delusion)" -> "Chuuni": уточнение в скобках в конце названия.
static std::string BaseTitle(const std::string& s) {
    std::string t = Trim(s);
    if (t.empty() || t.back() != ')') return t;
    size_t open = t.find_last_of('(');
    if (open == std::string::npos || open == 0) return t;
    return Trim(t.substr(0, open));
}

static std::vector<std::string> SplitTokens(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ' ') {
            if (!cur.empty()) { out.push_back(cur); cur.clear(); }
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

static size_t EditDistance(const std::string& a, const std::string& b) {
    std::vector<size_t> prev(b.size() + 1), cur(b.size() + 1);
    for (size_t j = 0; j <= b.size(); ++j) prev[j] = j;
    for (size_t i = 1; i <= a.size(); ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= b.size(); ++j) {
            size_t cost = (a[i - 1] == b[j - 1]) ? 0 : 1;
            cur[j] = (std::min)((std::min)(prev[j] + 1, cur[j - 1] + 1),
                                prev[j - 1] + cost);
        }
        prev.swap(cur);
    }
    return prev[b.size()];
}

// Порог: всё, что ниже, считается "совсем другим названием".
static const int kMinTitleScore = 500;

// Насколько название страницы похоже на запрос. 0 - не похоже.
static int TitleMatchScore(const std::string& title, const std::string& rawQuery) {
    std::string t = NormalizeTitle(title);
    std::string q = NormalizeTitle(rawQuery);
    if (t.empty() || q.empty()) return 0;

    std::string tb = NormalizeTitle(BaseTitle(title));
    std::string qb = NormalizeTitle(BaseTitle(rawQuery));
    if (tb.empty()) tb = t;
    if (qb.empty()) qb = q;

    if (t == q) return 1000;                 // точное совпадение
    if (tb == qb) return 900;                // "Chuuni" == "Chuuni (Delusion)" без скобок
    if (qb.size() >= 2 && tb.rfind(qb, 0) == 0)  // запрос - начало названия
        return 800 - static_cast<int>((std::min)(static_cast<size_t>(100),
                                                 tb.size() - qb.size()));
    if (qb.size() >= 3) {                    // запрос - отдельное слово/кусок названия
        std::string padded = " " + tb + " ";
        if (padded.find(" " + qb + " ") != std::string::npos) return 700;
        if (tb.find(qb) != std::string::npos) return 700;
    }

    std::vector<std::string> qt = SplitTokens(q);
    std::vector<std::string> tt = SplitTokens(t);
    if (qt.empty() || tt.empty()) return 0;

    bool allExact = true, allPrefix = true;
    for (const std::string& x : qt) {
        bool eq = false, pre = false;
        for (const std::string& y : tt) {
            if (x == y) eq = true;
            if (y.rfind(x, 0) == 0 || x.rfind(y, 0) == 0) pre = true;
        }
        allExact = allExact && eq;
        allPrefix = allPrefix && pre;
    }
    if (allExact) return 650;   // все слова запроса есть в названии
    if (allPrefix) return 620;  // все слова запроса - начала слов названия

    // Опечатки: "naruto" -> "Noruto" (одна буква), "chuuny" -> "Chuuni".
    bool fuzzy = true;
    for (const std::string& x : qt) {
        if (x.size() < 4) { fuzzy = false; break; }
        double best = 0.0;
        for (const std::string& y : tt) {
            size_t len = (std::max)(x.size(), y.size());
            if (len == 0) continue;
            double sim = 1.0 - static_cast<double>(EditDistance(x, y)) /
                                   static_cast<double>(len);
            if (sim > best) best = sim;
        }
        if (best < 0.72) { fuzzy = false; break; }
    }
    if (fuzzy) return 500;
    return 0;
}

// ============================================================================
//  Локализация интерфейса (RU / EN)
// ============================================================================

enum class Lang { RU, EN };
static Lang g_lang = Lang::RU;

// T(русский, английский) - выбор строки по текущему языку.
static const char* T(const char* ru, const char* en) {
    return g_lang == Lang::EN ? en : ru;
}

static bool SetLangFromCode(const std::string& code) {
    std::string c = ToLowerAscii(code);
    if (c == "ru" || c == "rus" || c == "russian" || c == "ru-ru") {
        g_lang = Lang::RU;
        return true;
    }
    if (c == "en" || c == "eng" || c == "english" || c == "en-us" || c == "en-gb") {
        g_lang = Lang::EN;
        return true;
    }
    return false;
}

static Lang DetectSystemLang() {
    LANGID id = GetUserDefaultUILanguage();
    return PRIMARYLANGID(id) == LANG_RUSSIAN ? Lang::RU : Lang::EN;
}

static std::wstring Widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

static std::string Narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                                nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()),
                        &s[0], n, nullptr, nullptr);
    return s;
}

// ============================================================================
//  URL-кодирование
// ============================================================================

static std::string UrlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    out.reserve(s.size() * 3);
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

static std::string UrlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '+') {
            out += ' ';
        } else if (c == '%' && i + 2 < s.size() &&
                   isxdigit(static_cast<unsigned char>(s[i + 1])) &&
                   isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            auto hv = [](char ch) -> int {
                if (ch >= '0' && ch <= '9') return ch - '0';
                if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
                return ch - 'A' + 10;
            };
            out += static_cast<char>((hv(s[i + 1]) << 4) | hv(s[i + 2]));
            i += 2;
        } else {
            out += c;
        }
    }
    return out;
}

// ============================================================================
//  Мини-JSON (только чтение)
// ============================================================================

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue>> fields;

    const JsonValue* Get(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        for (const auto& kv : fields)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    const JsonValue* Get(const char* key) const { return Get(std::string(key)); }

    const JsonValue* At(size_t i) const {
        if (type != Type::Array || i >= items.size()) return nullptr;
        return &items[i];
    }
    std::string AsString(const std::string& def = std::string()) const {
        return type == Type::String ? text : def;
    }
};

static void AppendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// Нижний регистр для ASCII и кириллицы (команды меню можно вводить
// как "Все", "Урон", "РАДИУС" и т.п.).
static std::string ToLowerText(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out += static_cast<char>(tolower(c));
            ++i;
            continue;
        }
        if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            unsigned cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
            if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;   // А-Я -> а-я
            else if (cp == 0x401) cp = 0x451;             // Ё -> ё
            AppendUtf8(out, cp);
            i += 2;
            continue;
        }
        out += s[i++];
    }
    return out;
}

class JsonParser {
public:
    explicit JsonParser(const std::string& src) : s_(src) {}

    bool Parse(JsonValue& out) {
        SkipWs();
        if (!ParseValue(out, 0)) return false;
        SkipWs();
        return true;  // хвост игнорируем
    }
    const std::string& Error() const { return err_; }

private:
    const std::string& s_;
    size_t pos_ = 0;
    std::string err_;

    bool Fail(const char* msg) {
        if (err_.empty()) err_ = msg;
        return false;
    }

    void SkipWs() {
        while (pos_ < s_.size() && (s_[pos_] == ' ' || s_[pos_] == '\t' ||
                                    s_[pos_] == '\n' || s_[pos_] == '\r'))
            ++pos_;
    }

    bool Lit(const char* lit) {
        size_t n = strlen(lit);
        if (s_.compare(pos_, n, lit) != 0) return Fail("invalid literal");
        pos_ += n;
        return true;
    }

    bool Hex4(unsigned& cp) {
        if (pos_ + 4 > s_.size()) return Fail("truncated \\u escape");
        cp = 0;
        for (int i = 0; i < 4; ++i) {
            char c = s_[pos_++];
            int v;
            if (c >= '0' && c <= '9') v = c - '0';
            else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
            else return Fail("invalid \\u escape");
            cp = (cp << 4) | static_cast<unsigned>(v);
        }
        return true;
    }

    bool ParseString(std::string& out) {
        out.clear();
        if (pos_ >= s_.size() || s_[pos_] != '"') return Fail("expected a string");
        ++pos_;
        while (pos_ < s_.size()) {
            unsigned char c = static_cast<unsigned char>(s_[pos_++]);
            if (c == '"') return true;
            if (c != '\\') {
                out += static_cast<char>(c);
                continue;
            }
            if (pos_ >= s_.size()) return Fail("truncated escape");
            char e = s_[pos_++];
            switch (e) {
            case '"':  out += '"';  break;
            case '\\': out += '\\'; break;
            case '/':  out += '/';  break;
            case 'b':  out += '\b'; break;
            case 'f':  out += '\f'; break;
            case 'n':  out += '\n'; break;
            case 'r':  out += '\r'; break;
            case 't':  out += '\t'; break;
            case 'u': {
                unsigned cp;
                if (!Hex4(cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (pos_ + 1 < s_.size() && s_[pos_] == '\\' && s_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        unsigned lo;
                        if (!Hex4(lo)) return false;
                        if (lo >= 0xDC00 && lo <= 0xDFFF)
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        else
                            cp = 0xFFFD;
                    } else {
                        cp = 0xFFFD;
                    }
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    cp = 0xFFFD;
                }
                AppendUtf8(out, cp);
                break;
            }
            default:
                return Fail("unknown escape");
            }
        }
        return Fail("unterminated string");
    }

    bool ParseNumber(JsonValue& v) {
        size_t start = pos_;
        if (pos_ < s_.size() && (s_[pos_] == '-' || s_[pos_] == '+')) ++pos_;
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (isdigit(static_cast<unsigned char>(c)) || c == '.' || c == 'e' ||
                c == 'E' || c == '-' || c == '+')
                ++pos_;
            else
                break;
        }
        if (pos_ == start) return Fail("unexpected character");
        std::string t = s_.substr(start, pos_ - start);
        char* endp = nullptr;
        double d = strtod(t.c_str(), &endp);
        if (endp == t.c_str()) return Fail("invalid number");
        v.type = JsonValue::Type::Number;
        v.number = d;
        return true;
    }

    bool ParseArray(JsonValue& v, int depth) {
        v.type = JsonValue::Type::Array;
        ++pos_;  // '['
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
        for (;;) {
            JsonValue item;
            if (!ParseValue(item, depth + 1)) return false;
            v.items.push_back(std::move(item));
            SkipWs();
            if (pos_ >= s_.size()) return Fail("unterminated array");
            if (s_[pos_] == ',') { ++pos_; continue; }
            if (s_[pos_] == ']') { ++pos_; return true; }
            return Fail("expected ',' or ']'");
        }
    }

    bool ParseObject(JsonValue& v, int depth) {
        v.type = JsonValue::Type::Object;
        ++pos_;  // '{'
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
        for (;;) {
            SkipWs();
            std::string key;
            if (!ParseString(key)) return false;
            SkipWs();
            if (pos_ >= s_.size() || s_[pos_] != ':') return Fail("expected ':'");
            ++pos_;
            JsonValue val;
            if (!ParseValue(val, depth + 1)) return false;
            v.fields.emplace_back(std::move(key), std::move(val));
            SkipWs();
            if (pos_ >= s_.size()) return Fail("unterminated object");
            if (s_[pos_] == ',') { ++pos_; continue; }
            if (s_[pos_] == '}') { ++pos_; return true; }
            return Fail("expected ',' or '}'");
        }
    }

    bool ParseValue(JsonValue& v, int depth) {
        if (depth > 200) return Fail("nesting too deep");
        SkipWs();
        if (pos_ >= s_.size()) return Fail("unexpected end of data");
        char c = s_[pos_];
        switch (c) {
        case '{': return ParseObject(v, depth);
        case '[': return ParseArray(v, depth);
        case '"':
            v.type = JsonValue::Type::String;
            return ParseString(v.text);
        case 't':
            if (!Lit("true")) return false;
            v.type = JsonValue::Type::Bool;
            v.boolean = true;
            return true;
        case 'f':
            if (!Lit("false")) return false;
            v.type = JsonValue::Type::Bool;
            v.boolean = false;
            return true;
        case 'n':
            if (!Lit("null")) return false;
            v.type = JsonValue::Type::Null;
            return true;
        default:
            return ParseNumber(v);
        }
    }
};

// ============================================================================
//  HTTP через WinHTTP
// ============================================================================

class HttpClient {
public:
    HttpClient() {
        session_ = WinHttpOpen(L"AAStatCalc/1.0 (Windows; WinHTTP)",
                               WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session_) {
            session_ = WinHttpOpen(L"AAStatCalc/1.0 (Windows; WinHTTP)",
                                   WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                   WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        }
        if (session_) {
            WinHttpSetTimeouts(session_, 10000, 10000, 15000, 30000);

            DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
            protocols |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
            WinHttpSetOption(session_, WINHTTP_OPTION_SECURE_PROTOCOLS,
                             &protocols, sizeof(protocols));

#ifdef WINHTTP_OPTION_DECOMPRESSION
            DWORD decomp = WINHTTP_DECOMPRESSION_FLAG_ALL;
            WinHttpSetOption(session_, WINHTTP_OPTION_DECOMPRESSION,
                             &decomp, sizeof(decomp));
#endif
        }
    }

    ~HttpClient() {
        if (session_) WinHttpCloseHandle(session_);
    }

    bool Ok() const { return session_ != nullptr; }

    bool Get(const std::wstring& host, const std::wstring& path,
             std::string& body, DWORD& status, std::string& err) {
        body.clear();
        status = 0;
        if (!session_) {
            err = T("WinHTTP не инициализирован", "WinHTTP is not initialized");
            return false;
        }

        HINTERNET conn = WinHttpConnect(session_, host.c_str(),
                                        INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (!conn) {
            err = Win32Error("WinHttpConnect");
            return false;
        }

        HINTERNET req = WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr,
                                           WINHTTP_NO_REFERER,
                                           WINHTTP_DEFAULT_ACCEPT_TYPES,
                                           WINHTTP_FLAG_SECURE);
        if (!req) {
            err = Win32Error("WinHttpOpenRequest");
            WinHttpCloseHandle(conn);
            return false;
        }

        DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
        WinHttpSetOption(req, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));

        const wchar_t* headers =
            L"Accept: application/json\r\n"
            L"Accept-Language: en-US,en;q=0.9\r\n";
        BOOL ok = WinHttpSendRequest(req, headers, static_cast<DWORD>(-1),
                                     WINHTTP_NO_REQUEST_DATA, 0, 0, 0);
        if (ok) ok = WinHttpReceiveResponse(req, nullptr);
        if (!ok) {
            err = Win32Error("HTTP request");
            WinHttpCloseHandle(req);
            WinHttpCloseHandle(conn);
            return false;
        }

        DWORD code = 0, codeLen = sizeof(code);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &code, &codeLen,
                            WINHTTP_NO_HEADER_INDEX);
        status = code;

        const size_t kMaxBody = 32u * 1024u * 1024u;
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(req, &avail)) {
                err = Win32Error("WinHttpQueryDataAvailable");
                break;
            }
            if (avail == 0) break;
            if (body.size() + avail > kMaxBody) {
                err = T("ответ слишком большой", "response is too large");
                break;
            }
            size_t oldSize = body.size();
            body.resize(oldSize + avail);
            DWORD read = 0;
            if (!WinHttpReadData(req, &body[oldSize], avail, &read)) {
                err = Win32Error("WinHttpReadData");
                body.resize(oldSize);
                break;
            }
            body.resize(oldSize + read);
        }

        WinHttpCloseHandle(req);
        WinHttpCloseHandle(conn);

        if (err.empty() && status != 200) {
            err = "HTTP " + std::to_string(status);
        }
        return err.empty();
    }

private:
    HINTERNET session_ = nullptr;

    static std::string Win32Error(const char* where) {
        DWORD code = GetLastError();
        return std::string(where) + T(" (код WinHTTP/Windows: ",
                                         " (WinHTTP/Windows error ") +
               std::to_string(code) + ")";
    }
};

// ============================================================================
//  Wiki API
// ============================================================================

static const wchar_t* kDefaultHost = L"animeadventures.fandom.com";
static const char* kDefaultHostUtf8 = "animeadventures.fandom.com";

// Один список заголовков из API (query.listKey[*].title).
static bool FetchTitleList(HttpClient& http, const std::wstring& host,
                           const std::string& path, const char* listKey,
                           std::vector<std::string>& out, std::string& err) {
    std::string body;
    DWORD status = 0;
    if (!http.Get(host, Widen(path), body, status, err)) return false;

    JsonValue root;
    JsonParser parser(body);
    if (!parser.Parse(root)) {
        err = std::string(T("разбор JSON: ", "JSON parse: ")) + parser.Error();
        return false;
    }

    const JsonValue* q = root.Get("query");
    const JsonValue* arr = q ? q->Get(listKey) : nullptr;
    if (!arr || arr->type != JsonValue::Type::Array) return true;  // пустой список

    for (const JsonValue& item : arr->items) {
        const JsonValue* t = item.Get("title");
        if (t && t->type == JsonValue::Type::String) out.push_back(t->text);
    }
    return true;
}

struct SearchHit {
    std::string title;
    int score = 0;
};

// Ищет страницы и оставляет только те, чьё название действительно похоже
// на запрос. prefixsearch даёт страницы "с начала названия", search - по словам.
static bool ApiSearch(HttpClient& http, const std::wstring& host,
                      const std::string& query,
                      std::vector<SearchHit>& hits, bool& fallback,
                      std::string& err) {
    hits.clear();
    fallback = false;
    err.clear();

    const std::string enc = UrlEncode(query);
    std::vector<std::string> raw;

    std::string e1, e2;
    bool okPrefix = FetchTitleList(
        http, host,
        "/api.php?action=query&list=prefixsearch&pssearch=" + enc +
            "&pslimit=10&format=json&formatversion=2",
        "prefixsearch", raw, e1);
    bool okSearch = FetchTitleList(
        http, host,
        "/api.php?action=query&list=search&srsearch=" + enc +
            "&srlimit=10&srnamespace=0&format=json&formatversion=2",
        "search", raw, e2);

    if (!okPrefix && !okSearch) {
        err = !e1.empty() ? e1 : e2;
        if (err.empty()) err = T("ошибка запроса", "request failed");
        return false;
    }
    if (raw.empty()) {
        err = T("ничего не найдено", "nothing found");
        return false;
    }

    // Убираем дубли (регистр не важен) и считаем похожесть названий.
    std::vector<SearchHit> all;
    for (const std::string& title : raw) {
        std::string low = ToLowerAscii(title);
        bool dup = false;
        for (const SearchHit& h : all) {
            if (ToLowerAscii(h.title) == low) { dup = true; break; }
        }
        if (dup) continue;
        all.push_back(SearchHit{title, TitleMatchScore(title, query)});
    }

    std::vector<SearchHit> good;
    for (const SearchHit& h : all)
        if (h.score >= kMinTitleScore) good.push_back(h);

    std::stable_sort(good.begin(), good.end(),
                     [](const SearchHit& a, const SearchHit& b) {
                         if (a.score != b.score) return a.score > b.score;
                         return a.title.size() < b.title.size();
                     });

    if (good.empty()) {
        // Ни одного близкого названия - покажем сырые результаты,
        // но пользователь уже увидит предупреждение.
        fallback = true;
        hits = all;
    } else {
        hits = good;
    }
    return true;
}


static void FetchWikiPage(HttpClient& http, const std::wstring& host,
                          const std::string& title, std::string& html,
                          std::string& wikitext, bool& htmlOk, bool& wikitextOk,
                          std::string& htmlErr, std::string& wikitextErr) {
    html.clear();
    wikitext.clear();
    std::string path = "/api.php?action=parse&page=" + UrlEncode(title) +
                       "&prop=text%7Cwikitext&format=json";

    std::string body;
    DWORD status = 0;
    std::string err;
    htmlOk = false;
    wikitextOk = false;
    if (!http.Get(host, Widen(path), body, status, err)) {
        htmlErr = err;
        wikitextErr = err;
        return;
    }

    JsonValue root;
    JsonParser parser(body);
    if (!parser.Parse(root)) {
        err = std::string(T("разбор JSON: ", "JSON parse: ")) + parser.Error();
        htmlErr = err;
        wikitextErr = err;
        return;
    }

    const JsonValue* parse = root.Get("parse");
    auto readField = [parse](const char* field, std::string& value) {
        const JsonValue* member = parse ? parse->Get(field) : nullptr;
        const JsonValue* star = member ? member->Get("*") : nullptr;
        if (!star || star->type != JsonValue::Type::String) return false;
        value = star->text;
        return true;
    };

    htmlOk = readField("text", html);
    wikitextOk = readField("wikitext", wikitext);
    const JsonValue* e = root.Get("error");
    const JsonValue* info = e ? e->Get("info") : nullptr;
    std::string apiError = info ? info->AsString() : std::string();
    if (!htmlOk) {
        htmlErr = apiError.empty() ? T("нет поля parse.text.*", "missing parse.text.*")
                                   : apiError;
    }
    if (!wikitextOk) {
        wikitextErr = apiError.empty()
                          ? T("нет поля parse.wikitext.*", "missing parse.wikitext.*")
                          : apiError;
    }
}

// ============================================================================
//  Разбор урона
// ============================================================================

// Первое число, начиная с позиции from. Запятые считаются разделителями тысяч.
static bool FindFirstNumber(const std::string& text, size_t from,
                            double& value, std::string& raw) {
    size_t i = from;
    while (i < text.size() && !isdigit(static_cast<unsigned char>(text[i]))) ++i;
    if (i >= text.size()) return false;

    size_t start = i;
    while (i < text.size()) {
        char c = text[i];
        if (isdigit(static_cast<unsigned char>(c)) || c == ',' || c == '.')
            ++i;
        else
            break;
    }

    std::string tok = text.substr(start, i - start);
    while (!tok.empty() && (tok.back() == ',' || tok.back() == '.')) tok.pop_back();
    if (tok.empty()) return false;

    std::string norm;
    norm.reserve(tok.size());
    for (char c : tok)
        if (c != ',') norm += c;

    char* endp = nullptr;
    double v = strtod(norm.c_str(), &endp);
    if (endp == norm.c_str() || !(v > 0.0)) return false;

    value = v;
    raw = tok;
    return true;
}

static std::string RemoveIgnoredWikitext(const std::string& wikitext) {
    std::string cleaned = wikitext;
    std::string lower = ToLowerAscii(wikitext);
    auto blank = [&cleaned](size_t begin, size_t end) {
        for (size_t i = begin; i < end; ++i)
            if (cleaned[i] != '\n' && cleaned[i] != '\r') cleaned[i] = ' ';
    };

    for (size_t i = 0; i < lower.size();) {
        if (lower.compare(i, 4, "<!--") == 0) {
            size_t close = lower.find("-->", i + 4);
            size_t end = close == std::string::npos ? lower.size() : close + 3;
            blank(i, end);
            i = end;
            continue;
        }

        if (lower.compare(i, 4, "<ref") == 0 &&
            (i + 4 == lower.size() ||
             isspace(static_cast<unsigned char>(lower[i + 4])) ||
             lower[i + 4] == '>' || lower[i + 4] == '/')) {
            size_t openEnd = lower.find('>', i + 4);
            if (openEnd == std::string::npos) {
                blank(i, lower.size());
                break;
            }
            size_t beforeEnd = openEnd;
            while (beforeEnd > i &&
                   isspace(static_cast<unsigned char>(lower[beforeEnd - 1])))
                --beforeEnd;
            size_t end = openEnd + 1;
            if (beforeEnd == i || lower[beforeEnd - 1] != '/') {
                size_t close = lower.find("</ref", end);
                if (close == std::string::npos) {
                    end = lower.size();
                } else {
                    size_t closeEnd = lower.find('>', close + 5);
                    end = closeEnd == std::string::npos ? lower.size() : closeEnd + 1;
                }
            }
            blank(i, end);
            i = end;
            continue;
        }
        ++i;
    }
    return cleaned;
}

// Ищет параметр инфобокса в викитексте: |damage = 500, |range = 22 ...
// params - список допустимых имён (в нижнем регистре).
static bool FindWikitextParam(const std::string& wikitext,
                              const std::vector<std::string>& params,
                              double& value, std::string& raw) {
    const std::string searchable = RemoveIgnoredWikitext(wikitext);
    for (size_t i = 0; i < searchable.size(); ++i) {
        if (searchable[i] != '|') continue;

        // Ключ параметра: от '|' до '=' без служебных символов и переводов строк.
        size_t j = i + 1;
        size_t keyStart = j;
        bool validKey = true;
        while (j < searchable.size()) {
            char c = searchable[j];
            if (c == '=') break;
            if (c == '|' || c == '{' || c == '}' || c == '[' || c == ']' ||
                c == '\n' || c == '\r' || j - keyStart > 40) {
                validKey = false;
                break;
            }
            ++j;
        }
        if (!validKey || j >= searchable.size() || searchable[j] != '=') continue;

        std::string key = ToLowerAscii(Trim(searchable.substr(keyStart, j - keyStart)));
        bool match = false;
        for (const std::string& p : params)
            if (key == p) { match = true; break; }
        if (!match) continue;

        // Значение: до '|' или '}' на верхнем уровне вложенности шаблонов/ссылок.
        size_t vs = j + 1;
        int tpl = 0, link = 0;
        size_t ve = searchable.size();
        for (size_t k = vs; k < searchable.size(); ++k) {
            if (k + 1 < searchable.size() && searchable[k] == '{' && searchable[k + 1] == '{') {
                ++tpl; ++k; continue;
            }
            if (k + 1 < searchable.size() && searchable[k] == '}' && searchable[k + 1] == '}') {
                if (tpl == 0) { ve = k; break; }
                --tpl; ++k; continue;
            }
            if (k + 1 < searchable.size() && searchable[k] == '[' && searchable[k + 1] == '[') {
                ++link; ++k; continue;
            }
            if (k + 1 < searchable.size() && searchable[k] == ']' && searchable[k + 1] == ']') {
                if (link > 0) --link; ++k; continue;
            }
            if (tpl == 0 && link == 0 && (searchable[k] == '|' || searchable[k] == '\n')) {
                ve = k;
                break;
            }
        }

        std::string val = searchable.substr(vs, ve - vs);
        if (FindFirstNumber(val, 0, value, raw)) return true;
    }
    return false;
}


// Декодирование базовых HTML-сущностей (для чисел достаточно этих).
static std::string DecodeEntities(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '&') { out += in[i]; continue; }

        size_t semi = in.find(';', i + 1);
        if (semi == std::string::npos || semi - i > 10) { out += in[i]; continue; }

        std::string ent = in.substr(i + 1, semi - i - 1);
        if (ent == "amp")       { out += '&';  i = semi; }
        else if (ent == "lt")   { out += '<';  i = semi; }
        else if (ent == "gt")   { out += '>';  i = semi; }
        else if (ent == "quot") { out += '"';  i = semi; }
        else if (ent == "apos") { out += '\''; i = semi; }
        else if (ent == "nbsp") { out += ' ';  i = semi; }
        else if (!ent.empty() && ent[0] == '#') {
            unsigned cp = 0;
            bool ok = false;
            if (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')) {
                char* endp = nullptr;
                cp = static_cast<unsigned>(strtoul(ent.c_str() + 2, &endp, 16));
                ok = endp && *endp == '\0';
            } else if (ent.size() > 1) {
                char* endp = nullptr;
                cp = static_cast<unsigned>(strtoul(ent.c_str() + 1, &endp, 10));
                ok = endp && *endp == '\0';
            }
            if (ok && cp > 0 && cp <= 0x10FFFF) {
                AppendUtf8(out, cp);
                i = semi;
            } else {
                out += in[i];
            }
        } else {
            out += in[i];
        }
    }
    return out;
}

static std::string HtmlToText(const std::string& html) {
    std::string out;
    out.reserve(html.size());
    bool inTag = false;
    for (char c : html) {
        if (c == '<') { inTag = true; continue; }
        if (c == '>') { inTag = false; continue; }
        if (!inTag) out += c;
    }
    return DecodeEntities(out);
}

// Базовые статы из отрендеренной страницы: блок "Level 1" (Stats-Box-OFF).
struct UnitStats {
    bool hasDamage = false;
    bool hasRange = false;
    bool hasSpa = false;
    bool hasRadius = false;
    bool hasDps = false;
    double damage = 0.0;
    double range = 0.0;
    double spa = 0.0;
    double radius = 0.0;
    double dps = 0.0;
    std::string damageRaw;
    std::string rangeRaw;
    std::string spaRaw;
    std::string radiusRaw;
    std::string dpsRaw;
    std::string towerType;
    std::string source = "HTML";
    bool extraFromHtml = false;  // range/spa/radius добиты из HTML, а не из викитекста
};

// Удаляет содержимое скрытых элементов (display:none, mw-collapsed, hidden).
// Нужно, чтобы "22</span><span hidden>26.4" не превращалось в "2226.4".
static bool TagStartsHidden(const std::string& low) {
    if (low.find("display:none") != std::string::npos) return true;
    if (low.find("display: none") != std::string::npos) return true;
    if (low.find("mw-collapsed") != std::string::npos) return true;
    if (low.find("hidden=") != std::string::npos) return true;
    size_t p = low.find(" hidden");
    if (p != std::string::npos) {
        char c = (p + 7 < low.size()) ? low[p + 7] : ' ';
        if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_')
            return true;
    }
    return false;
}

static std::string RemoveHiddenSpans(const std::string& html) {
    struct OpenTag {
        std::string name;
        bool hidden;
    };
    std::vector<OpenTag> stack;
    std::string out;
    out.reserve(html.size());

    auto hiddenNow = [&stack]() {
        for (const OpenTag& t : stack)
            if (t.hidden) return true;
        return false;
    };

    size_t i = 0;
    while (i < html.size()) {
        if (html[i] != '<') {
            if (!hiddenNow()) out += html[i];
            ++i;
            continue;
        }
        size_t end = html.find('>', i);
        if (end == std::string::npos) break;

        std::string raw = html.substr(i + 1, end - i - 1);
        std::string low = ToLowerAscii(raw);
        bool closing = !low.empty() && low[0] == '/';

        size_t nameStart = closing ? 1 : 0;
        size_t nameLen = 0;
        while (nameStart + nameLen < low.size() &&
               (isalnum(static_cast<unsigned char>(low[nameStart + nameLen])) ||
                low[nameStart + nameLen] == '-'))
            ++nameLen;
        std::string name = low.substr(nameStart, nameLen);

        static const char* kVoid[] = {"br", "hr", "img", "meta", "link",
                                      "input", "wbr", "source"};
        bool isVoid = name.empty();
        for (const char* v : kVoid)
            if (name == v) { isVoid = true; break; }
        bool selfClosing = !low.empty() && low.back() == '/';

        if (closing) {
            for (size_t k = stack.size(); k-- > 0;) {
                if (stack[k].name == name) { stack.resize(k); break; }
            }
        } else if (!isVoid && !selfClosing) {
            stack.push_back(OpenTag{name, TagStartsHidden(low)});
        }
        i = end + 1;
    }
    return out;
}

// Первое число после метки (например "range:") внутри одного <li>.
static bool FindStatAfterLabel(const std::string& region, const std::string& lower,
                               const char* label, double& value, std::string& raw) {
    size_t labelLen = strlen(label);
    size_t from = 0;
    while (from < lower.size()) {
        size_t d = lower.find(label, from);
        if (d == std::string::npos) return false;

        bool boundary = (d == 0) ||
                        !(isalnum(static_cast<unsigned char>(lower[d - 1])) ||
                          lower[d - 1] == '_');
        if (boundary) {
            size_t liEnd = region.find("</li>", d);
            size_t len = (liEnd == std::string::npos) ? 600 : (liEnd - d);
            std::string window = region.substr(d, len);
            std::string text = HtmlToText(RemoveHiddenSpans(window));
            if (FindFirstNumber(text, 0, value, raw)) return true;
        }
        from = d + labelLen;
    }
    return false;
}

static void FindHtmlStats(const std::string& html, UnitStats& stats) {
    std::string region = html;
    std::string label = "HTML";

    size_t box = html.find("Stats-Box-OFF");
    if (box != std::string::npos) {
        size_t end = html.find("Stats-Box-ON", box + 14);
        if (end == std::string::npos) end = std::min(html.size(), box + 60000);
        region = html.substr(box, end - box);
        label = "HTML Level 1";
    }

    // 1) Основной путь: пункты списка "<li>Метка: значение</li>".
    //    Так мы не цепляем "Damage" из баффов и таблиц прокачки ниже.
    size_t pos = 0;
    while ((pos = region.find("<li", pos)) != std::string::npos) {
        size_t afterTagName = pos + 3;
        if (afterTagName < region.size() && region[afterTagName] != '>' &&
            region[afterTagName] != '/' &&
            !isspace(static_cast<unsigned char>(region[afterTagName]))) {
            pos = afterTagName;
            continue;
        }
        size_t gt = region.find('>', pos);
        if (gt == std::string::npos) break;
        size_t liEnd = region.find("</li>", gt);
        if (liEnd == std::string::npos) liEnd = (std::min)(region.size(), gt + 1500);

        std::string text = HtmlToText(RemoveHiddenSpans(region.substr(gt + 1, liEnd - gt - 1)));
        pos = liEnd + 5;

        size_t colon = text.find(':');
        if (colon == std::string::npos) continue;

        std::string key = ToLowerAscii(Trim(text.substr(0, colon)));
        std::string val = text.substr(colon + 1);

        auto take = [&val](bool& has, double& dst, std::string& raw) {
            if (has) return;
            double v = 0.0;
            std::string r;
            if (FindFirstNumber(val, 0, v, r)) {
                has = true;
                dst = v;
                raw = r;
            }
        };

        if (key == "damage" || key == "dmg" || key == "base damage") {
            take(stats.hasDamage, stats.damage, stats.damageRaw);
        } else if (key == "range" || key == "attack range") {
            take(stats.hasRange, stats.range, stats.rangeRaw);
        } else if (key == "spa" || key == "attack speed" || key == "cooldown" ||
                   key == "attack cooldown" || key == "attack speed (spa)") {
            take(stats.hasSpa, stats.spa, stats.spaRaw);
        } else if (key == "dps") {
            take(stats.hasDps, stats.dps, stats.dpsRaw);
        } else if (key == "radius" || key == "aoe radius") {
            take(stats.hasRadius, stats.radius, stats.radiusRaw);
        } else if (key == "tower type" || key == "type") {
            // "Hybrid, AoE (Circle) - radius: 12"
            std::string typeText = Trim(val);
            size_t dash = typeText.find(" - ");
            if (dash != std::string::npos) typeText = Trim(typeText.substr(0, dash));
            if (!typeText.empty()) stats.towerType = typeText;

            std::string lv = ToLowerAscii(val);
            size_t r = lv.find("radius");
            while (r != std::string::npos && !stats.hasRadius) {
                char prev = (r == 0) ? ' ' : lv[r - 1];
                if (!isalnum(static_cast<unsigned char>(prev)) && prev != '_') {
                    double v = 0.0;
                    std::string raw;
                    if (FindFirstNumber(val, r, v, raw)) {
                        stats.hasRadius = true;
                        stats.radius = v;
                        stats.radiusRaw = raw;
                    }
                }
                r = lv.find("radius", r + 6);
            }
        }
    }

    // 2) Резервный путь: ищем метку в тексте блока (если вёрстка не через <li>).
    if (!stats.hasDamage || !stats.hasRange || !stats.hasSpa) {
        std::string lower = ToLowerAscii(region);
        double v = 0.0;
        std::string raw;

        if (!stats.hasDamage && FindStatAfterLabel(region, lower, "damage:", v, raw)) {
            stats.hasDamage = true;
            stats.damage = v;
            stats.damageRaw = raw;
        }
        if (!stats.hasRange && FindStatAfterLabel(region, lower, "range:", v, raw)) {
            stats.hasRange = true;
            stats.range = v;
            stats.rangeRaw = raw;
        }
        if (!stats.hasSpa && FindStatAfterLabel(region, lower, "spa:", v, raw)) {
            stats.hasSpa = true;
            stats.spa = v;
            stats.spaRaw = raw;
        }
    }

    stats.source = label;
}

// ============================================================================
//  Ввод чисел и форматирование
// ============================================================================

static bool ParseUserNumber(const std::string& input, double& out) {
    std::string s = Trim(input);
    std::string clean;
    for (char c : s) {
        if (c == ' ' || c == '\t') continue;
        clean += c;
    }
    if (clean.empty()) return false;

    size_t commas = static_cast<size_t>(std::count(clean.begin(), clean.end(), ','));
    size_t dots = static_cast<size_t>(std::count(clean.begin(), clean.end(), '.'));

    std::string norm;
    if (dots > 0) {
        for (char c : clean)
            if (c != ',') norm += c;  // запятые - тысячи, точка - десятичная
    } else if (commas == 1) {
        size_t pos = clean.find(',');
        std::string before = clean.substr(0, pos);
        std::string after = clean.substr(pos + 1);
        bool thousands = !before.empty() && after.size() == 3 &&
                         std::all_of(before.begin(), before.end(),
                                     [](char c) { return isdigit(static_cast<unsigned char>(c)); });
        if (thousands) {
            for (char c : clean)
                if (c != ',') norm += c;
        } else {
            norm = clean;
            norm[pos] = '.';
        }
    } else {
        for (char c : clean)
            if (c != ',') norm += c;
    }

    char* endp = nullptr;
    double v = strtod(norm.c_str(), &endp);
    if (endp == norm.c_str() || *endp != '\0') return false;
    if (!std::isfinite(v)) return false;
    out = v;
    return true;
}

// Разрешаем ввод процентов со знаком "%" в конце: "10%", "-5.5%".
static bool HasTrailingPercent(const std::string& s) {
    std::string t = Trim(s);
    return !t.empty() && t.back() == '%';
}

static std::string StripPercentSign(const std::string& s) {
    std::string t = Trim(s);
    if (!t.empty() && t.back() == '%') t = Trim(t.substr(0, t.size() - 1));
    return t;
}

static std::string FormatNumber(double v, int maxDecimals = 1) {
    if (!std::isfinite(v)) return "n/a";

    // Оставляем максимум десятые, лишние знаки отбрасываем (не округляем вверх):
    // 17.968 -> 17.9, -17.968 -> -17.9.
    double scale = std::pow(10.0, maxDecimals);
    double scaled = v * scale;
    scaled = std::trunc(scaled + (scaled >= 0.0 ? 1e-9 : -1e-9));
    double truncated = scaled / scale;
    if (truncated == 0.0) truncated = 0.0;

    std::ostringstream os;
    os << std::fixed << std::setprecision(maxDecimals) << truncated;
    std::string s = os.str();
    if (s.find('.') != std::string::npos) {
        while (!s.empty() && s.back() == '0') s.pop_back();
        if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    return s;
}

static std::string FormatSigned(double v, int maxDecimals = 1) {
    std::string s = FormatNumber(v, maxDecimals);
    if (v > 0) return "+" + s;
    return s;
}

// ============================================================================
//  Ранг стата урона (по округлённому до десятых проценту)
// ============================================================================

struct RankInfo {
    std::string label;
    std::string note;
    double rounded = 0.0;
};

static RankInfo RankForPercent(double percent) {
    RankInfo r;
    r.rounded = std::round(percent * 10.0) / 10.0;
    long long t = std::llround(percent * 10.0);  // процент в десятых, без ошибок double

    if (t >= 280) {
        r.label = "SSS";
        if (t == 280)
            r.note = T("(пограничное значение — в игре может быть реальный SS ~27.95%, округлённый до 28.0%)",
                       "(borderline value — the real in-game roll may be SS ~27.95%, rounded to 28.0%)");
        else if (t >= 290 && t <= 300)
            r.note = T("(High SSS — близко к максимальному капу ~30%)",
                       "(High SSS — close to the ~30% max cap)");
    } else if (t >= 200) r.label = "SS";
    else if (t >= 185) r.label = "S+";
    else if (t >= 178) r.label = "S";
    else if (t >= 170) r.label = "S-";
    else if (t >= 148) r.label = "A+";
    else if (t >= 125) r.label = "A";
    else if (t >= 100) r.label = "A-";
    else r.label = T("Ниже A-", "Below A-");

    return r;
}

// SSS rank starts at 10%; the separate maximum-roll cap is about 13%.
// Do not treat the cap as the rank boundary.
// Для SPA меньше — лучше (ранг по модулю процента),
// для Range/Radius больше — лучше (отрицательный процент = ниже A-).
static RankInfo RankForSecondary(double percent, bool lowerIsBetter) {
    RankInfo r;
    double a = lowerIsBetter ? std::fabs(percent) : percent;
    r.rounded = std::round(a * 10.0) / 10.0;
    long long t = std::llround(a * 10.0);

    if (t >= 100) {
        r.label = "SSS";
        if (t == 100)
            r.note = T("(пограничное значение — в игре возможен реальный SS ~9.95%, округлённый до 10.0%)",
                       "(borderline value — the real in-game roll may be SS ~9.95%, rounded to 10.0%)");
        else if (t >= 120 && t <= 130)
            r.note = T("(High SSS — близко к максимальному капу ~13%)",
                       "(High SSS — close to the ~13% max cap)");
    } else if (t >= 96) r.label = "SS";
    else if (t >= 93) r.label = "S+";
    else if (t >= 89) r.label = "S";
    else if (t >= 85) r.label = "S-";
    else if (t >= 73) r.label = "A+";
    else if (t >= 62) r.label = "A";
    else if (t >= 50) r.label = "A-";
    else r.label = T("Ниже A-", "Below A-");

    return r;
}

// ============================================================================
//  TUI: ANSI-цвета, Unicode-рамки, карточка результата
// ============================================================================

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif

static bool g_ansi = false;

#define ANSI_RESET "\x1b[0m"
#define ANSI_TEAL  "\x1b[96m"
#define ANSI_GOLD  "\x1b[93m"
#define ANSI_GREEN "\x1b[92m"
#define ANSI_RED   "\x1b[91m"
#define ANSI_DIM   "\x1b[90m"
#define ANSI_BOLD  "\x1b[1m"

static void EnableAnsi() {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode) &&
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
        g_ansi = true;
    }
}

static const char* C(const char* code) {
    return g_ansi ? code : "";
}

static std::string Repeat(const char* s, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) out += s;
    return out;
}

static unsigned DecodeUtf8(const std::string& s, size_t pos, size_t& length) {
    const unsigned char first = static_cast<unsigned char>(s[pos]);
    length = 1;
    if (first < 0x80) return first;

    size_t expected = 0;
    unsigned cp = 0;
    if (first >= 0xC2 && first <= 0xDF) {
        expected = 2;
        cp = first & 0x1F;
    } else if (first >= 0xE0 && first <= 0xEF) {
        expected = 3;
        cp = first & 0x0F;
    } else if (first >= 0xF0 && first <= 0xF4) {
        expected = 4;
        cp = first & 0x07;
    } else {
        return first;
    }

    if (pos + expected > s.size()) return first;
    for (size_t i = 1; i < expected; ++i) {
        unsigned char next = static_cast<unsigned char>(s[pos + i]);
        if ((next & 0xC0) != 0x80) return first;
        cp = (cp << 6) | (next & 0x3F);
    }
    length = expected;
    return cp;
}

static bool IsZeroWidthCodepoint(unsigned cp) {
    return cp == 0x200D || cp == 0xFE0E || cp == 0xFE0F ||
           (cp >= 0x0300 && cp <= 0x036F) ||
           (cp >= 0x1AB0 && cp <= 0x1AFF) ||
           (cp >= 0x1DC0 && cp <= 0x1DFF) ||
           (cp >= 0x20D0 && cp <= 0x20FF) ||
           (cp >= 0xFE20 && cp <= 0xFE2F) ||
           (cp >= 0x1F3FB && cp <= 0x1F3FF) ||
           (cp >= 0xE0100 && cp <= 0xE01EF);
}

static size_t CodepointWidth(unsigned cp) {
    if (IsZeroWidthCodepoint(cp) ||
        cp < 0x0020 ||
        (cp >= 0x007F && cp < 0x00A0))
        return 0;
    if ((cp >= 0x1100 && cp <= 0x115F) || cp == 0x2329 || cp == 0x232A ||
         (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
         (cp >= 0xAC00 && cp <= 0xD7A3) ||
         (cp >= 0xF900 && cp <= 0xFAFF) ||
         (cp >= 0xFE10 && cp <= 0xFE19) ||
         (cp >= 0xFE30 && cp <= 0xFE6F) ||
         (cp >= 0xFF00 && cp <= 0xFF60) ||
         (cp >= 0xFFE0 && cp <= 0xFFE6) ||
         (cp >= 0x1F000 && cp <= 0x1FAFF) ||
         (cp >= 0x20000 && cp <= 0x3FFFD))
        return 2;
    return 1;
}

static size_t DisplayWidthIncrement(unsigned cp, bool& joinNext,
                                    bool& regionalPending, size_t& previousWidth) {
    if (cp == 0x200D) {
        joinNext = true;
        return 0;
    }
    if ((cp == 0xFE0F || cp == 0x20E3) && previousWidth == 1) {
        previousWidth = 2;
        return 1;
    }
    if (IsZeroWidthCodepoint(cp)) return 0;

    if (cp >= 0x1F1E6 && cp <= 0x1F1FF) {
        if (regionalPending) {
            regionalPending = false;
            previousWidth = 0;
            return 0;
        }
        regionalPending = true;
    } else {
        regionalPending = false;
    }

    size_t width = CodepointWidth(cp);
    if (joinNext) {
        joinNext = false;
        previousWidth = width;
        return 0;
    }
    previousWidth = width;
    return width;
}

// Approximate terminal columns for UTF-8, including wide CJK and emoji glyphs.
static size_t DisplayWidth(const std::string& s) {
    size_t w = 0;
    bool joinNext = false;
    bool regionalPending = false;
    size_t previousWidth = 0;
    for (size_t i = 0; i < s.size();) {
        size_t length = 1;
        unsigned cp = DecodeUtf8(s, i, length);
        w += DisplayWidthIncrement(cp, joinNext, regionalPending, previousWidth);
        i += length;
    }
    return w;
}

static std::string TruncateDisplay(const std::string& s, size_t width) {
    if (DisplayWidth(s) <= width) return s;
    if (width <= 1) return std::string();
    std::string out;
    size_t w = 0;
    bool joinNext = false;
    bool regionalPending = false;
    size_t previousWidth = 0;
    for (size_t i = 0; i < s.size();) {
        size_t length = 1;
        unsigned cp = DecodeUtf8(s, i, length);
        size_t increment = DisplayWidthIncrement(cp, joinNext, regionalPending,
                                                 previousWidth);
        if (w + increment >= width) break;
        out.append(s, i, length);
        i += length;
        w += increment;
    }
    out += "…";
    return out;
}

static std::string PadRight(const std::string& s, size_t width) {
    std::string t = TruncateDisplay(s, width);
    size_t w = DisplayWidth(t);
    if (w < width) t += std::string(width - w, ' ');
    return t;
}

static void PrintError(const std::string& text) {
    std::cout << C(ANSI_RED) << C(ANSI_BOLD) << text << C(ANSI_RESET) << "\n";
}

static void PrintWarning(const std::string& text) {
    std::cout << "\n" << C(ANSI_RED) << C(ANSI_BOLD)
              << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n"
              << text << "\n"
              << "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n"
              << C(ANSI_RESET);
}

static void PrintRule() {
    std::cout << C(ANSI_DIM)
              << Repeat("─", 73)
              << C(ANSI_RESET) << "\n";
}

static void PrintSection(const std::string& title) {
    std::cout << "\n" << C(ANSI_TEAL) << C(ANSI_BOLD) << "▌ "
              << title << C(ANSI_RESET) << "\n";
}

// ============================================================================
//  Выбор проверяемых статов
// ============================================================================

// Range и Radius — один и тот же стат: отдельной проверки Radius нет,
// Range берёт base из range, а если его нет на странице — из radius.
enum class StatKind { Damage, Range, Spa };

struct StatCheck {
    StatKind kind = StatKind::Damage;
    std::string name;
    double base = 0.0;
    double target = 0.0;
    double curse = 0.0;
    double clean = 0.0;
    double percent = 0.0;
    std::string rank;
    std::string note;
    bool gold = false;
    bool fromPercent = false;  // значение введено как заявленный %, а не стат из игры
};

static const std::vector<StatKind>& AllStatKinds() {
    static const std::vector<StatKind> kinds = {
        StatKind::Damage, StatKind::Spa, StatKind::Range};
    return kinds;
}

static std::string StatName(StatKind kind) {
    switch (kind) {
    case StatKind::Damage: return T("Урон", "Damage");
    case StatKind::Range:  return "Range";
    case StatKind::Spa:    return "SPA";
    }
    return "?";
}

static bool StatAvailable(const UnitStats& stats, StatKind kind) {
    switch (kind) {
    case StatKind::Damage: return stats.hasDamage && stats.damage > 0.0;
    case StatKind::Range:
        return (stats.hasRange && stats.range > 0.0) ||
               (stats.hasRadius && stats.radius > 0.0);
    case StatKind::Spa:    return stats.hasSpa && stats.spa > 0.0;
    }
    return false;
}

static double StatBaseValue(const UnitStats& stats, StatKind kind) {
    switch (kind) {
    case StatKind::Damage: return stats.damage;
    case StatKind::Range:
        if (stats.hasRange && stats.range > 0.0) return stats.range;
        return stats.radius;
    case StatKind::Spa:    return stats.spa;
    }
    return 0.0;
}

static void ApplyRank(StatCheck& out) {
    RankInfo ri = (out.kind == StatKind::Damage)
                      ? RankForPercent(out.percent)
                      : RankForSecondary(out.percent, out.kind == StatKind::Spa);
    out.rank = ri.label;
    out.note = ri.note;
    out.gold = !out.rank.empty() && out.rank[0] == 'S';
}

// Обычный режим: из игры введено значение стата, считаем процент.
static bool MakeStatCheck(StatKind kind, double base, double target,
                          double curse, StatCheck& out) {
    out = StatCheck{};
    out.kind = kind;
    out.name = StatName(kind);
    out.base = base;
    out.target = target;
    out.curse = curse;

    double mult = 1.0 + curse / 100.0;
    if (!(mult > 0.0) || !(base > 0.0)) return false;

    out.clean = target / mult;
    out.percent = ((out.clean - base) / base) * 100.0;
    if (!std::isfinite(out.percent)) return false;

    ApplyRank(out);
    return true;
}

// Режим калькулятора: введён заявленный процент, считаем ожидаемый стат
// в игре с учётом проклятия и "чистое" значение без проклятия.
static bool MakeStatCheckFromPercent(StatKind kind, double base,
                                     double promisedPercent, double curse,
                                     StatCheck& out) {
    out = StatCheck{};
    out.kind = kind;
    out.name = StatName(kind);
    out.base = base;
    out.curse = curse;
    out.percent = promisedPercent;

    double cleanMult = 1.0 + promisedPercent / 100.0;
    double curseMult = 1.0 + curse / 100.0;
    if (!(base > 0.0) || !(cleanMult > 0.0) || !(curseMult > 0.0)) return false;

    out.clean = base * cleanMult;
    out.target = out.clean * curseMult;
    if (!std::isfinite(out.clean) || !std::isfinite(out.target)) return false;

    out.fromPercent = true;
    ApplyRank(out);
    return true;
}

static bool IsQuitLine(const std::string& line) {
    std::string low = ToLowerText(Trim(line));
    return low == "q" || low == "quit" || low == "exit" || low == "выход";
}

// Меню "что проверяем": номера, названия статов или all/все.
static bool AskStatsToCheck(const UnitStats& stats, std::vector<StatKind>& selected,
                            bool allowManualMissing = false) {
    std::vector<StatKind> available;
    for (StatKind kind : AllStatKinds()) {
        if (allowManualMissing || StatAvailable(stats, kind))
            available.push_back(kind);
    }

    if (available.empty()) return false;

    if (available.size() == 1 && !allowManualMissing) {
        selected = available;
        return true;
    }

    PrintSection(T("Что проверяем", "What to check"));
    if (allowManualMissing) {
        std::cout << C(ANSI_DIM)
                  << T("Не удалось получить все базовые статы с вики. "
                       "Для выбранных статов без базы её можно ввести вручную.\n",
                       "Could not get all base stats from the wiki. "
                       "You can enter missing base values for selected stats manually.\n")
                  << C(ANSI_RESET);
    }
    std::cout << "  ";
    bool first = true;
    for (size_t i = 0; i < AllStatKinds().size(); ++i) {
        StatKind kind = AllStatKinds()[i];
        if (!allowManualMissing && !StatAvailable(stats, kind)) continue;
        if (!first) std::cout << "   ";
        first = false;
        std::cout << C(ANSI_TEAL) << (i + 1) << ")" << C(ANSI_RESET) << " "
                  << StatName(kind);
    }
    std::cout << C(ANSI_DIM)
              << T("     Enter = всё, или номера через запятую (1,3)",
                   "     Enter = all, or comma-separated numbers (1,3)")
              << C(ANSI_RESET) << "\n";

    for (;;) {
        std::cout << T("Выбор [Enter = всё]: ", "Select [Enter = all]: ");
        std::string line;
        if (!std::getline(std::cin, line)) return false;
        line = Trim(line);
        if (line.empty()) {
            selected = available;
            return true;
        }
        if (IsQuitLine(line)) return false;

        std::string norm = line;
        for (char& c : norm)
            if (c == ',' || c == ';' || c == '/' || c == '|') c = ' ';

        std::vector<StatKind> picked;
        bool bad = false;

        for (const std::string& rawToken : SplitTokens(norm)) {
            std::string token = ToLowerText(rawToken);
            if (token.empty()) continue;

            if (token == "all" || token == "все" || token == "всё" ||
                token == "*" || token == "a") {
                picked = available;
                continue;
            }

            StatKind kind;
            bool known = true;
            if (token == "1" || token == "damage" || token == "dmg" ||
                token == "d" || token == "урон") {
                kind = StatKind::Damage;
            } else if (token == "2" || token == "spa" || token == "s" ||
                       token == "скорость" || token == "аспид") {
                kind = StatKind::Spa;
            } else if (token == "3" || token == "range" || token == "r" ||
                       token == "рейндж" || token == "рэндж" ||
                       token == "дальность" || token == "radius" ||
                       token == "rad" || token == "радиус" || token == "4") {
                // Range и радиус — одно и то же.
                kind = StatKind::Range;
            } else {
                known = false;
            }

            if (!known) {
                PrintError(T("Неизвестный пункт: ", "Unknown item: ") + rawToken);
                bad = true;
                continue;
            }
            if (!allowManualMissing && !StatAvailable(stats, kind)) {
                PrintError(StatName(kind) + T(" — нет базового значения на странице.",
                                              " — there is no base value on the page."));
                bad = true;
                continue;
            }
            if (std::find(picked.begin(), picked.end(), kind) == picked.end())
                picked.push_back(kind);
        }

        if (!bad && !picked.empty()) {
            // Сохраняем привычный порядок: Урон, SPA, Range.
            selected.clear();
            for (StatKind kind : AllStatKinds())
                if (std::find(picked.begin(), picked.end(), kind) != picked.end())
                    selected.push_back(kind);
            return true;
        }
        if (picked.empty() && !bad)
            PrintError(T("Ничего не выбрано.", "Nothing selected."));
    }
}

struct CardRow {
    std::string name;
    std::string base;
    std::string input;
    std::string clean;
    std::string percent;
    std::string rank;
    std::string note;
    bool gold = false;
    bool fromPercent = false;
};

static void PrintStatsCard(const std::string& title, const std::vector<CardRow>& rows,
                           const std::string& footnote,
                           const std::string& inputHeader = std::string()) {
    static const size_t W[6] = {8, 10, 10, 12, 12, 19};
    const size_t cols = W[0] + W[1] + W[2] + W[3] + W[4] + W[5];  // 71
    const size_t width = cols + 2;                                // 73

    auto cell = [](const std::string& text, size_t w, const char* color) -> std::string {
        std::string p = PadRight(text, w);
        if (!g_ansi || color == nullptr) return p;
        return std::string(color) + p + ANSI_RESET;
    };

    std::string name = TruncateDisplay(title, width - 6);
    std::string titleText = " " + name + " ";
    size_t tw = DisplayWidth(titleText);
    size_t left = (width > tw) ? (width - tw) / 2 : 0;
    size_t right = (width > tw) ? width - tw - left : 0;

    std::cout << C(ANSI_TEAL) << "╭" << Repeat("─", left)
              << C(ANSI_BOLD) << titleText << C(ANSI_RESET)
              << C(ANSI_TEAL) << Repeat("─", right) << "╮"
              << C(ANSI_RESET) << "\n";

    auto borderLine = [&](const char* l, const char* r) {
        std::cout << C(ANSI_TEAL) << l << Repeat("─", width) << r
                  << C(ANSI_RESET) << "\n";
    };
    auto contentLine = [&](const std::string& content) {
        std::cout << C(ANSI_TEAL) << "│" << C(ANSI_RESET) << content
                  << C(ANSI_TEAL) << "│" << C(ANSI_RESET) << "\n";
    };

    std::string head[6] = {
        T("Стат", "Stat"), T("База", "Base"),
        inputHeader.empty() ? std::string(T("В игре", "Input")) : inputHeader,
        T("Чистый", "Clean"), "%", T("Ранг", "Rank")
    };
    std::string h = " ";
    for (int i = 0; i < 6; ++i) h += cell(head[i], W[i], ANSI_DIM);
    h += " ";
    contentLine(h);

    borderLine("├", "┤");

    for (const CardRow& r : rows) {
        std::string line = " ";
        line += cell(r.name, W[0], nullptr);
        line += cell(r.base, W[1], nullptr);
        line += cell(r.input, W[2], nullptr);
        line += cell(r.clean, W[3], nullptr);
        line += cell(r.percent, W[4], ANSI_GREEN);
        line += cell(r.rank, W[5], r.gold ? ANSI_GOLD : nullptr);
        line += " ";
        contentLine(line);
    }

    if (!footnote.empty()) {
        borderLine("├", "┤");
        contentLine(" " + PadRight(footnote, cols) + " ");
    }

    borderLine("╰", "╯");

    for (const CardRow& r : rows)
        if (!r.note.empty())
            std::cout << C(ANSI_DIM) << "  * " << r.name << ": " << r.note
                      << C(ANSI_RESET) << "\n";
}

// ============================================================================
//  Ввод необязательных статов и проклятий
// ============================================================================

enum class AskResult { Value, Skipped, Eof };

static bool AskManualBaseStat(const std::string& name, double& base) {
    for (;;) {
        std::cout << C(ANSI_TEAL) << name << C(ANSI_RESET)
                  << T(" — базовое значение Level 1 (введите число, q — выход): ",
                       " — Level 1 base value (enter a number, q — quit): ");
        std::string line;
        if (!std::getline(std::cin, line)) return false;
        line = Trim(line);
        if (IsQuitLine(line)) return false;

        double value = 0.0;
        if (ParseUserNumber(line, value) && value > 0.0 &&
            std::isfinite(value)) {
            base = value;
            return true;
        }
        PrintError(T("Введите положительное число для базового стата.",
                     "Enter a positive number for the base stat."));
    }
}

static void SetStatBase(UnitStats& stats, StatKind kind, double base) {
    switch (kind) {
    case StatKind::Damage:
        stats.hasDamage = true;
        stats.damage = base;
        break;
    case StatKind::Spa:
        stats.hasSpa = true;
        stats.spa = base;
        break;
    case StatKind::Range:
        stats.hasRange = true;
        stats.range = base;
        break;
    }
}

// Один вопрос на стат: можно ввести значение из игры (522.5)
// или заявленный процент со знаком % (10%) - режим определится сам.
static AskResult AskStatInput(StatKind kind, const std::string& name,
                              double base, double& out, bool& fromPercent) {
    const char* example = (kind == StatKind::Spa)
                              ? T("например 6.5 или -7%", "e.g. 6.5 or -7%")
                              : T("например 522.5 или 10%", "e.g. 522.5 or 10%");

    for (;;) {
        std::cout << C(ANSI_TEAL) << name << C(ANSI_RESET)
                  << C(ANSI_DIM) << " (" << T("база ", "base ")
                  << FormatNumber(base, 1) << ")" << C(ANSI_RESET)
                  << T(" — значение или % ", " — value or % ")
                  << C(ANSI_DIM) << example << C(ANSI_RESET)
                  << T(" [Enter — пропустить]: ", " [Enter — skip]: ");

        std::string line;
        if (!std::getline(std::cin, line)) return AskResult::Eof;
        line = Trim(line);
        if (line.empty()) return AskResult::Skipped;
        if (IsQuitLine(line)) return AskResult::Eof;

        double v = 0.0;

        if (HasTrailingPercent(line)) {
            std::string num = StripPercentSign(line);
            if (ParseUserNumber(num, v)) {
                if (!(1.0 + v / 100.0 > 0.0)) {
                    PrintError(T("Процент не может быть -100% или меньше.",
                                 "Percent cannot be -100% or less."));
                    continue;
                }
                out = v;
                fromPercent = true;
                return AskResult::Value;
            }
            PrintError(T("Не понял процент, попробуйте ещё раз (например 10%).",
                         "Couldn't parse the percent, try again (e.g. 10%)."));
            continue;
        }

        if (ParseUserNumber(line, v)) {
            if (!(v > 0.0)) {
                PrintError(T("Значение должно быть больше нуля.",
                             "The value must be greater than zero."));
                continue;
            }
            out = v;
            fromPercent = false;
            return AskResult::Value;
        }
        PrintError(T("Не понял число, попробуйте ещё раз.",
                     "Couldn't parse the number, try again."));
    }
}

static bool AskCurseFor(StatKind kind, const std::string& name, double& out) {
    const char* hint = T("(+ увеличивает, - уменьшает)",
                         "(+ increases, - decreases)");
    if (kind == StatKind::Damage)
        hint = T("(-5.5 если режет, 8 если даёт)",
                 "(-5.5 if it reduces, 8 if it boosts)");
    else if (kind == StatKind::Spa)
        hint = T("(SPA больше — медленнее; - уменьшает SPA)",
                 "(higher SPA = slower; - reduces SPA)");
    else if (kind == StatKind::Range)
        hint = T("(+ увеличивает, - уменьшает; Range = радиус)",
                 "(+ increases, - decreases; Range = radius)");

    for (;;) {
        std::cout << T("Проклятие на ", "Curse on ")
                  << C(ANSI_TEAL) << name << C(ANSI_RESET)
                  << T(" в % ", " in % ") << C(ANSI_DIM) << hint << C(ANSI_RESET)
                  << T(" [Enter = 0, q - выход]: ", " [Enter = 0, q - quit]: ");
        std::string line;
        if (!std::getline(std::cin, line)) return false;
        line = Trim(line);
        if (line.empty()) {
            out = 0.0;
            return true;
        }
        if (IsQuitLine(line)) return false;

        double cp = 0.0;
        if (!ParseUserNumber(StripPercentSign(line), cp)) {
            PrintError(T("Не понял число, попробуйте ещё раз (можно писать, например, -5.5%).",
                         "Couldn't parse the number, try again (you can write e.g. -5.5%)."));
            continue;
        }
        if (1.0 + cp / 100.0 <= 0.0) {
            PrintError(T("Проклятие не может быть -100% или меньше: множитель <= 0.",
                         "Curse cannot be -100% or less: multiplier <= 0."));
            continue;
        }
        out = cp;
        return true;
    }
}

// ============================================================================
//  Ссылки на вики
// ============================================================================

static bool LooksLikeUrl(const std::string& s) {
    std::string l = ToLowerAscii(s);
    return l.rfind("http://", 0) == 0 || l.rfind("https://", 0) == 0 ||
           l.rfind("www.", 0) == 0 || l.find(".fandom.com") != std::string::npos;
}

static bool ParseWikiLink(const std::string& link, std::wstring& host,
                          std::string& title) {
    std::string url = Trim(link);
    std::string lower = ToLowerAscii(url);
    if (lower.rfind("http://", 0) != 0 && lower.rfind("https://", 0) != 0)
        url = "https://" + url;

    std::wstring wurl = Widen(url);
    if (wurl.empty()) return false;

    URL_COMPONENTS uc;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);

    wchar_t hostBuf[256] = {};
    wchar_t pathBuf[4096] = {};
    wchar_t extraBuf[4096] = {};
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = 255;
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = 4095;
    uc.lpszExtraInfo = extraBuf;
    uc.dwExtraInfoLength = 4095;

    if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) return false;

    host.assign(hostBuf, uc.dwHostNameLength);
    std::string path = Narrow(std::wstring(pathBuf, uc.dwUrlPathLength));
    std::string extra = Narrow(std::wstring(extraBuf, uc.dwExtraInfoLength));

    std::string page;
    size_t wiki = path.find("/wiki/");
    if (wiki != std::string::npos) {
        page = path.substr(wiki + 6);
    } else {
        size_t t = extra.find("title=");
        if (t != std::string::npos) {
            page = extra.substr(t + 6);
            size_t amp = page.find('&');
            if (amp != std::string::npos) page = page.substr(0, amp);
        } else {
            size_t slash = path.find_last_of('/');
            page = (slash == std::string::npos) ? path : path.substr(slash + 1);
        }
    }

    page = UrlDecode(page);
    std::replace(page.begin(), page.end(), '_', ' ');
    title = Trim(page);
    return !title.empty();
}

// ============================================================================
//  main
// ============================================================================

static void PrintBanner() {
    std::string title = T("Roblox Anime Adventures — проверка статов юнита (WinHTTP)",
                          "Roblox Anime Adventures — unit stat checker (WinHTTP)");
    size_t inner = DisplayWidth(title) + 4;
    if (inner < 50) inner = 50;
    std::string bar = Repeat("─", inner);

    std::cout << C(ANSI_TEAL) << "╭" << bar << "╮" << C(ANSI_RESET) << "\n";

    size_t right = inner - DisplayWidth(title) - 2;
    std::cout << C(ANSI_TEAL) << "│" << C(ANSI_RESET) << "  "
              << C(ANSI_TEAL) << C(ANSI_BOLD) << title << C(ANSI_RESET)
              << std::string(right, ' ')
              << C(ANSI_TEAL) << "│" << C(ANSI_RESET) << "\n";

    std::cout << C(ANSI_TEAL) << "╰" << bar << "╯" << C(ANSI_RESET) << "\n";
}

static void PrintHelp() {
    std::cout << T(
        "Использование: statcalc.exe [--lang ru|en] [юнит или ссылка]\n"
        "\n"
        "  -l, --lang <ru|en>  язык интерфейса (по умолчанию - язык Windows)\n"
        "  --color             принудительно включить ANSI-цвета\n"
        "  --no-color          отключить ANSI-цвета\n"
        "  -h, --help          эта справка\n"
        "\n"
        "Команды в приглашении:\n"
        "  lang                переключить язык (RU <-> EN)\n"
        "  q                   выход\n",
        "Usage: statcalc.exe [--lang ru|en] [unit name or wiki link]\n"
        "\n"
        "  -l, --lang <ru|en>  interface language (default: Windows UI language)\n"
        "  --color             force ANSI colors on\n"
        "  --no-color          disable ANSI colors\n"
        "  -h, --help          show this help\n"
        "\n"
        "Prompt commands:\n"
        "  lang                switch language (RU <-> EN)\n"
        "  q                   quit\n");
}

static std::string LocalizeSource(const std::string& source) {
    if (source == "wikitext") return T("викитекст", "wikitext");
    if (source == "HTML Level 1") return T("HTML, блок Level 1", "HTML, Level 1 box");
    return source;
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    EnableAnsi();
    g_lang = DetectSystemLang();

    std::string pending;
    bool wantHelp = false;
    bool colorForce = false;
    bool colorOff = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        std::string low = ToLowerAscii(arg);

        if (low == "-l" || low == "--lang") {
            if (i + 1 >= argc) {
                std::cout << T("Опция ", "Option ") << arg
                          << T(" требует значение ru|en.\n", " requires a value ru|en.\n");
                return 1;
            }
            if (!SetLangFromCode(argv[++i])) {
                std::cout << T("Неизвестный язык: ", "Unknown language: ") << argv[i] << "\n";
                return 1;
            }
        } else if (low.rfind("--lang=", 0) == 0) {
            if (!SetLangFromCode(arg.substr(7))) {
                std::cout << T("Неизвестный язык: ", "Unknown language: ") << arg.substr(7) << "\n";
                return 1;
            }
        } else if (low == "-h" || low == "--help" || low == "/?") {
            wantHelp = true;
        } else if (low == "--color" || low == "--ansi") {
            colorForce = true;
        } else if (low == "--no-color" || low == "--no-ansi") {
            colorOff = true;
        } else if (!arg.empty() && (arg[0] == '-' || arg[0] == '/')) {
            std::cout << T("Неизвестная опция: ", "Unknown option: ") << arg << "\n";
            return 1;
        } else if (pending.empty()) {
            pending = arg;
        }
    }

    if (colorOff)
        g_ansi = false;
    else if (colorForce)
        g_ansi = true;

    if (wantHelp) {
        PrintHelp();
        return 0;
    }

    std::cout << std::unitbuf;
    PrintBanner();

    HttpClient http;
    if (!http.Ok()) {
        std::cout << T("Ошибка: не удалось инициализировать WinHTTP.\n",
                       "Error: could not initialize WinHTTP.\n");
        return 1;
    }

    for (;;) {
        std::string query;
        if (!pending.empty()) {
            query = pending;
            pending.clear();
            std::cout << "\n" << T("Юнит/ссылка: ", "Unit/link: ") << query << "\n";
        } else {
            std::cout << T(
                "\nВведите имя юнита (например, chuuni) или ссылку на вики\n"
                "(q - выход, lang - English)\n> ",
                "\nEnter a unit name (e.g. chuuni) or a wiki link\n"
                "(q - quit, lang - Русский)\n> ");
            if (!std::getline(std::cin, query)) break;
        }

        query = Trim(query);
        if (query.empty()) {
            std::cout << T("Пустой ввод, выход.\n", "Empty input, exiting.\n");
            break;
        }
        std::string qlower = ToLowerText(query);
        if (qlower == "q" || qlower == "quit" || qlower == "exit" ||
            qlower == "выход")
            break;

        if (qlower == "lang" || qlower == "language" || qlower == "язык") {
            g_lang = (g_lang == Lang::RU) ? Lang::EN : Lang::RU;
            std::cout << "\n" << T("Язык интерфейса: русский.\n",
                                   "Interface language: English.\n");
            PrintBanner();
            continue;
        }

        std::wstring host = kDefaultHost;
        std::string title;

        if (LooksLikeUrl(query)) {
            if (!ParseWikiLink(query, host, title)) {
                std::cout << T("Не удалось разобрать ссылку.\n",
                               "Could not parse the link.\n");
                continue;
            }
            std::cout << T("Ссылка распознана. Хост: ", "Link parsed. Host: ")
                      << Narrow(host) << T(", страница: ", ", page: ") << title << "\n";
        } else {
            std::string searchName = query;
            bool haveTitle = false;
            bool cancelled = false;

            while (!haveTitle && !cancelled) {
                std::cout << T("Ищу «", "Searching \"") << searchName
                          << T("» на ", "\" on ") << kDefaultHostUtf8 << " ...\n";

                std::vector<SearchHit> hits;
                bool fallback = false;
                std::string searchErr;
                if (!ApiSearch(http, host, searchName, hits, fallback, searchErr)) {
                    std::cout << T("Поиск не удался: ", "Search failed: ")
                              << searchErr << "\n";
                    break;
                }

                if (fallback) {
                    std::cout << T(
                        "Похожих по названию страниц нет — показываю всё, что нашла вики.\n"
                        "Возможно, на вики юнит называется иначе; выберите страницу вручную.\n",
                        "No close title matches — showing everything the wiki found.\n"
                        "The wiki page may use a different name; pick one manually.\n");
                } else {
                    std::cout << T("Найдено страниц: ", "Pages found: ")
                              << hits.size() << "\n";
                }

                for (size_t i = 0; i < hits.size(); ++i)
                    std::cout << "  " << (i + 1) << ") " << hits[i].title << "\n";

                // Единственное похожее название - берём без лишнего вопроса.
                if (!fallback && hits.size() == 1) {
                    title = hits[0].title;
                    std::cout << T("Это единственное совпадение — беру его.\n",
                                   "The only match — using it.\n");
                    haveTitle = true;
                    break;
                }

                // Ввод номера. При неверном вводе переспрашиваем, а не ищем заново.
                for (;;) {
                    std::cout << T("Выберите номер [1-", "Choose a number [1-")
                              << hits.size()
                              << T("], 0 - другое название, Enter/q - отмена: ",
                                   "], 0 - another name, Enter/q - cancel: ");
                    std::string line;
                    if (!std::getline(std::cin, line)) return 0;
                    line = Trim(line);
                    std::string low = ToLowerAscii(line);

                    if (line.empty() || low == "q" || low == "quit" || low == "exit") {
                        cancelled = true;
                        break;
                    }

                    if (line == "0") {
                        std::cout << T("Введите новое название: ", "Enter another name: ");
                        std::string again;
                        if (!std::getline(std::cin, again)) return 0;
                        again = Trim(again);
                        std::string alow = ToLowerAscii(again);
                        if (again.empty() || alow == "q" || alow == "quit" ||
                            alow == "exit") {
                            cancelled = true;
                            break;
                        }
                        searchName = again;
                        break;  // новое имя - вернёмся к поиску
                    }

                    if (line.find_first_not_of("0123456789") == std::string::npos) {
                        long v = strtol(line.c_str(), nullptr, 10);
                        if (v >= 1 && v <= static_cast<long>(hits.size())) {
                            title = hits[static_cast<size_t>(v - 1)].title;
                            haveTitle = true;
                            break;
                        }
                    }
                    std::cout << T("Нужно число от 0 до ", "Enter a number from 0 to ")
                              << hits.size() << ".\n";
                }
            }

            if (!haveTitle) continue;
        }

        std::cout << "\n" << T("Загружаю страницу «", "Loading page \"") << title
                  << T("» ...\n", "\" ...\n");

        UnitStats stats;
        std::string html, err;
        std::string wikitext;
        std::string wtErr;
        bool htmlOk = false;
        bool wtOk = false;
        FetchWikiPage(http, host, title, html, wikitext, htmlOk, wtOk, err, wtErr);

        // HTML (блок Level 1) - основной источник: там именно базовые статы.
        UnitStats hs;
        if (htmlOk) FindHtmlStats(html, hs);

        // Викитекст инфобокса - запасной источник (для других вики/старых страниц).
        UnitStats ws;
        if (wtOk) {
            double v = 0.0;
            std::string raw;

            if (FindWikitextParam(wikitext, {"damage", "dmg", "base damage"}, v, raw)) {
                ws.hasDamage = true;
                ws.damage = v;
                ws.damageRaw = raw;
            }
            if (FindWikitextParam(wikitext, {"range", "attack range"}, v, raw)) {
                ws.hasRange = true;
                ws.range = v;
                ws.rangeRaw = raw;
            }
            if (FindWikitextParam(wikitext, {"spa", "attack speed", "cooldown"}, v, raw)) {
                ws.hasSpa = true;
                ws.spa = v;
                ws.spaRaw = raw;
            }
            if (FindWikitextParam(wikitext, {"radius", "aoe radius"}, v, raw)) {
                ws.hasRadius = true;
                ws.radius = v;
                ws.radiusRaw = raw;
            }
            if (FindWikitextParam(wikitext, {"dps"}, v, raw)) {
                ws.hasDps = true;
                ws.dps = v;
                ws.dpsRaw = raw;
            }
        }

        // Слияние: HTML выигрывает, викитекст закрывает пропуски.
        stats.towerType = hs.towerType;
        stats.source = hs.hasDamage ? hs.source : (ws.hasDamage ? "wikitext" : "HTML");

        auto pick = [](bool aHas, double aVal, const std::string& aRaw,
                       bool bHas, double bVal, const std::string& bRaw,
                       bool& has, double& val, std::string& raw) {
            if (aHas) {
                has = true;
                val = aVal;
                raw = aRaw;
            } else if (bHas) {
                has = true;
                val = bVal;
                raw = bRaw;
            }
        };

        pick(hs.hasDamage, hs.damage, hs.damageRaw,
             ws.hasDamage, ws.damage, ws.damageRaw,
             stats.hasDamage, stats.damage, stats.damageRaw);
        pick(hs.hasRange, hs.range, hs.rangeRaw,
             ws.hasRange, ws.range, ws.rangeRaw,
             stats.hasRange, stats.range, stats.rangeRaw);
        pick(hs.hasSpa, hs.spa, hs.spaRaw,
             ws.hasSpa, ws.spa, ws.spaRaw,
             stats.hasSpa, stats.spa, stats.spaRaw);
        pick(hs.hasRadius, hs.radius, hs.radiusRaw,
             ws.hasRadius, ws.radius, ws.radiusRaw,
             stats.hasRadius, stats.radius, stats.radiusRaw);
        pick(hs.hasDps, hs.dps, hs.dpsRaw,
             ws.hasDps, ws.dps, ws.dpsRaw,
             stats.hasDps, stats.dps, stats.dpsRaw);

        if (stats.source == "wikitext")
            stats.extraFromHtml = hs.hasRange || hs.hasSpa || hs.hasRadius;

        bool anyBase = StatAvailable(stats, StatKind::Damage) ||
                       StatAvailable(stats, StatKind::Range) ||
                       StatAvailable(stats, StatKind::Spa);
        bool allBases = StatAvailable(stats, StatKind::Damage) &&
                        StatAvailable(stats, StatKind::Range) &&
                        StatAvailable(stats, StatKind::Spa);
        bool allowManualMissing = !allBases;

        if (!anyBase) {
            bool hasStatsBox = htmlOk && html.find("Stats-Box") != std::string::npos;
            bool boxHasNumbers = false;
            if (hasStatsBox) {
                size_t b = html.find("Stats-Box-OFF");
                std::string region = (b == std::string::npos)
                                         ? html
                                         : html.substr(b, 30000);
                std::string text = HtmlToText(RemoveHiddenSpans(region));
                boxHasNumbers = text.find_first_of("0123456789") != std::string::npos;
            }

            std::string reason;
            if (!htmlOk) {
                reason = err;
            } else if (!hasStatsBox) {
                reason = T("на странице нет блока статистики юнита (Stats-Box) — "
                           "похоже, это не страница юнита",
                           "the page has no unit stats block (Stats-Box) — "
                           "this does not look like a unit page");
            } else if (!boxHasNumbers) {
                reason = T("блок статистики на странице пустой — числа на вики "
                           "не заполнены",
                           "the stats block on the page is empty — the wiki has "
                           "no numbers filled in");
            } else {
                reason = T("в блоке Level 1 не найдены Damage / Range / SPA",
                           "no Damage / Range / SPA found in the Level 1 box");
            }
            std::cout << T("Не удалось получить базовые статы. ",
                           "Could not get the base stats. ")
                      << reason << "\n";
        }

        if (!StatAvailable(stats, StatKind::Damage)) {
            std::cout << C(ANSI_DIM)
                      << T("Урон на странице не найден — его базу можно ввести вручную.\n",
                           "Damage not found on the page — you can enter its base manually.\n")
                      << C(ANSI_RESET);
        }

        PrintSection(T("Базовые статы (Lvl 1)", "Base stats (Lvl 1)"));
        std::cout << "  " << C(ANSI_TEAL) << T("Урон ", "Damage ") << C(ANSI_RESET)
                  << (stats.hasDamage ? FormatNumber(stats.damage) : "—");
        std::cout << "  ·  " << C(ANSI_TEAL) << "Range " << C(ANSI_RESET)
                  << (StatAvailable(stats, StatKind::Range)
                          ? FormatNumber(StatBaseValue(stats, StatKind::Range))
                          : "—");
        std::cout << "  ·  " << C(ANSI_TEAL) << "SPA " << C(ANSI_RESET)
                  << (stats.hasSpa ? FormatNumber(stats.spa) : "—");
        if (stats.hasDps)
            std::cout << "  ·  " << C(ANSI_TEAL) << "DPS " << C(ANSI_RESET)
                      << FormatNumber(stats.dps);
        std::cout << "\n";

        if (!stats.towerType.empty())
            std::cout << C(ANSI_DIM) << T("тип башни: ", "tower type: ")
                      << stats.towerType << C(ANSI_RESET) << "\n";

        std::string srcLabel;
        if (allowManualMissing) {
            srcLabel = T("вики: не все базовые статы найдены",
                         "wiki: not all base stats found");
        } else if (stats.source == "wikitext") {
            bool htmlExtra = stats.extraFromHtml &&
                            (stats.hasRange || stats.hasSpa || stats.hasRadius);
            srcLabel = htmlExtra ? T("викитекст (урон) + HTML Level 1",
                                     "wikitext (damage) + HTML Level 1")
                                 : T("викитекст", "wikitext");
        } else {
            srcLabel = LocalizeSource(stats.source);
        }
        std::cout << C(ANSI_DIM) << T("источник: ", "source: ") << srcLabel
                  << C(ANSI_RESET) << "\n";

        // ---- Выбор статов для проверки ----
        std::vector<StatKind> selected;
        if (!AskStatsToCheck(stats, selected, allowManualMissing)) {
            std::cout << T("Выбор отменён.\n", "Selection cancelled.\n");
            continue;
        }

        std::cout << "\n";
        std::vector<StatCheck> checks;
        for (StatKind kind : selected) {
            double base = StatBaseValue(stats, kind);
            std::string name = StatName(kind);
            if (!StatAvailable(stats, kind)) {
                if (!AskManualBaseStat(name, base)) return 0;
                SetStatBase(stats, kind, base);
            }

            double inputValue = 0.0;
            bool fromPercent = false;
            AskResult ar = AskStatInput(kind, name, base, inputValue, fromPercent);
            if (ar == AskResult::Eof) return 0;
            if (ar == AskResult::Skipped) {
                std::cout << C(ANSI_DIM) << T("  Пропущено.\n", "  Skipped.\n")
                          << C(ANSI_RESET);
                continue;
            }

            double curse = 0.0;
            if (!AskCurseFor(kind, name, curse)) return 0;

            StatCheck c;
            bool ok = fromPercent
                          ? MakeStatCheckFromPercent(kind, base, inputValue, curse, c)
                          : MakeStatCheck(kind, base, inputValue, curse, c);
            if (!ok) {
                PrintError(name + T(": не удалось посчитать (проверьте процент и проклятие).",
                                    ": could not compute (check the percent and curse)."));
                continue;
            }
            checks.push_back(c);
        }

        if (checks.empty()) {
            std::cout << C(ANSI_DIM)
                      << T("Нет данных для расчёта — попробуйте снова.\n",
                           "Nothing to calculate — try again.\n")
                      << C(ANSI_RESET);
            continue;
        }

        // ---- Карточка результатов ----
        bool anyPercent = false, allPercent = true;
        for (const StatCheck& c : checks) {
            anyPercent = anyPercent || c.fromPercent;
            allPercent = allPercent && c.fromPercent;
        }

        std::vector<CardRow> rows;
        for (const StatCheck& c : checks) {
            CardRow r;
            r.name = c.name;
            r.base = FormatNumber(c.base, 1);
            r.input = FormatNumber(c.target, 1);
            if (anyPercent && !allPercent && c.fromPercent) r.input += "*";
            r.clean = FormatNumber(c.clean, 1);
            r.percent = FormatSigned(std::round(c.percent * 10.0) / 10.0) + "%";
            r.rank = c.rank;
            r.note = c.note;
            r.gold = c.gold;
            r.fromPercent = c.fromPercent;
            rows.push_back(r);
        }

        std::string footnote;
        for (const StatCheck& c : checks) {
            if (c.curse == 0.0) continue;
            if (!footnote.empty()) footnote += "  ·  ";
            footnote += c.name + " " + FormatSigned(c.curse) + "%";
        }
        if (!footnote.empty())
            footnote = T("Проклятие: ", "Curse: ") + footnote;
        if (anyPercent && !allPercent) {
            if (!footnote.empty()) footnote += "  ·  ";
            footnote += T("* — по заявленному %", "* — by promised %");
        }

        PrintSection(T("Результат", "Result"));
        PrintStatsCard(title, rows, footnote,
                       allPercent ? std::string(T("Ожидается", "Expected"))
                                  : std::string());

        // ---- Антискам-диагностика ----
        const StatCheck* dmg = nullptr;
        for (const StatCheck& c : checks)
            if (c.kind == StatKind::Damage) dmg = &c;

        if (dmg && dmg->percent > 30.05) {
            PrintWarning(T(
                "[ВНИМАНИЕ] Урон выше чистого капа SSS (~30%) для 1-го уровня! "
                "Возможные причины: 1) Скриншот сделан вне окна трейда "
                "(юнит прокачан по уровню или с трейтом — при трейде уровень и трейт СЛЕТЯТ); "
                "2) Неверно указано проклятие (Curse); "
                "3) Выбрана не та эволюция юнита.",
                "[WARNING] Damage is above the clean SSS cap (~30%) for level 1! "
                "Possible reasons: 1) The screenshot was taken outside the trade window "
                "(the unit is leveled or has a trait — level and trait are RESET on trade); "
                "2) The curse (Curse) percentage is wrong; "
                "3) The wrong unit evolution is selected."));
        }

        if (dmg && dmg->percent < -15.0) {
            PrintWarning(T(
                "[ВНИМАНИЕ] Урон ниже минимального ролла (percent < -15%)! "
                "Проверьте: 1) правильно ли выбрана форма/эволюция юнита; "
                "2) знак у проклятия (режет — минус, даёт — плюс); "
                "3) не перепутан ли базовый юнит.",
                "[WARNING] Damage is below the minimum roll (percent < -15%)! "
                "Check: 1) the selected unit form/evolution is correct; "
                "2) the curse sign (reduces — minus, boosts — plus); "
                "3) the correct base unit is selected."));
        }

        for (const StatCheck& c : checks) {
            if (c.kind == StatKind::Damage) continue;

            bool suspicious = std::fabs(c.percent) > 13.05;
            if (c.kind == StatKind::Range && c.percent < 0.0 && c.curse >= 0.0)
                suspicious = true;
            if (c.kind == StatKind::Spa && c.percent > 0.0 && c.curse <= 0.0)
                suspicious = true;
            if (!suspicious) continue;

            std::string hint;
            if (c.kind == StatKind::Spa)
                hint = T("Скорее всего, не учтён трейт Nimble, бафф скорости "
                         "или ошибка в проклятии на SPA.",
                         "Most likely the Nimble trait, a speed buff, or a wrong "
                         "SPA curse value is unaccounted for.");
            else
                hint = T("Скорее всего, не учтён трейт Range, бафф в бою "
                         "или ошибка в проклятии на Range/радиус.",
                         "Most likely the Range trait, an in-battle buff, or a wrong "
                         "Range/radius curse value is unaccounted for.");

            PrintWarning(std::string(T("[ВНИМАНИЕ] ", "[WARNING] ")) + c.name +
                         T(": значение вне нормы (|%| > 13.05% или знак не сходится с проклятием). ",
                           ": value is out of range (|%| > 13.05% or the sign does not match the curse). ") +
                         hint);
        }

        std::cout << "\n";
        PrintRule();
        std::cout << T("Enter - новый расчёт, q - выход: ",
                       "Enter - new calculation, q - quit: ");
        std::string again;
        if (!std::getline(std::cin, again)) break;
        again = ToLowerText(Trim(again));
        if (again == "q" || again == "quit" || again == "exit") break;
        if (again == "lang" || again == "language" || again == "язык") {
            g_lang = (g_lang == Lang::RU) ? Lang::EN : Lang::RU;
            std::cout << "\n" << T("Язык интерфейса: русский.\n",
                                   "Interface language: English.\n");
            PrintBanner();
        }
    }

    std::cout << T("Готово.\n", "Done.\n");
    return 0;
}

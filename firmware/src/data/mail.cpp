#include "data/mail.h"

#include "core/journal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

// --- servers ---------------------------------------------------------------

static const struct { const char *domain, *server; } SERVERS[] = {
    {"gmail.com", "imap.gmail.com"}, {"googlemail.com", "imap.gmail.com"},
    {"icloud.com", "imap.mail.me.com"}, {"me.com", "imap.mail.me.com"}, {"mac.com", "imap.mail.me.com"},
    {"yahoo.com", "imap.mail.yahoo.com"}, {"aol.com", "imap.aol.com"}, {"fastmail.com", "imap.fastmail.com"},
    {"gmx.de", "imap.gmx.net"}, {"gmx.net", "imap.gmx.net"}, {"web.de", "imap.web.de"}, {"zoho.com", "imap.zoho.com"},
    {"yandex.ru", "imap.yandex.ru"}, {"yandex.com", "imap.yandex.com"}, {"ya.ru", "imap.yandex.ru"},
    {"mail.ru", "imap.mail.ru"}, {"bk.ru", "imap.mail.ru"}, {"inbox.ru", "imap.mail.ru"}, {"list.ru", "imap.mail.ru"}};

static std::string lower(std::string s) {
    for (char &c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}

static std::string domainOf(const std::string &address) {
    size_t at = address.rfind('@');
    return at == std::string::npos ? "" : lower(address.substr(at + 1));
}

std::string mailServer(const std::string &address) {
    std::string domain = domainOf(address);
    for (const auto &s : SERVERS) if (domain == s.domain) return s.server;
    return "";
}

const char *mailDomains() {
    static std::string all;
    if (all.empty()) for (const auto &s : SERVERS) all += std::string(all.empty() ? "" : " ") + s.domain;
    return all.c_str();
}

std::string mailRefuses(const std::string &address) {
    std::string domain = domainOf(address), name = domain.substr(0, domain.find('.'));
    if (domain.find('.') == std::string::npos || address.find('@') == 0) return "Enter the whole mail address";
    if (name == "outlook" || name == "hotmail" || name == "live" || name == "msn") return "Microsoft does not let such devices read mail. Use Home Assistant for it";
    if (name == "proton" || name == "protonmail" || domain == "pm.me") return "Proton Mail cannot be read without a computer that runs its Bridge";
    return "";
}

// --- text ------------------------------------------------------------------

static void putCode(std::string &out, uint32_t c) {
    if (c < 0x80) out += (char)c;
    else if (c < 0x800) out += {(char)(0xC0 | c >> 6), (char)(0x80 | (c & 63))};
    else out += {(char)(0xE0 | c >> 12), (char)(0x80 | (c >> 6 & 63)), (char)(0x80 | (c & 63))};
}

// The old alphabets that are still around. Others lose what is not ASCII.
static std::string toUtf8(const std::string &charset, const std::string &in) {
    if (charset == "utf-8" || charset == "utf8" || charset == "us-ascii") return in;
    static const uint16_t KOI8[] = {
        0x44E, 0x430, 0x431, 0x446, 0x434, 0x435, 0x444, 0x433, 0x445, 0x438, 0x439, 0x43A, 0x43B, 0x43C, 0x43D, 0x43E,
        0x43F, 0x44F, 0x440, 0x441, 0x442, 0x443, 0x436, 0x432, 0x44C, 0x44B, 0x437, 0x448, 0x44D, 0x449, 0x447, 0x44A};
    const bool cp1251 = charset == "windows-1251" || charset == "cp1251", koi8 = charset.compare(0, 4, "koi8") == 0;
    const bool latin = charset == "iso-8859-1" || charset == "iso-8859-15" || charset == "windows-1252";
    std::string out;
    for (char ch : in) {
        uint8_t c = ch;
        if (c < 0x80) out += ch;
        else if (cp1251 && c >= 0xC0) putCode(out, 0x410 + c - 0xC0);
        else if (cp1251 && (c == 0xA8 || c == 0xB8)) putCode(out, c == 0xA8 ? 0x401 : 0x451);
        else if (koi8 && c >= 0xC0) putCode(out, KOI8[c & 31] - (c >= 0xE0 ? 32 : 0));
        else if (koi8 && (c == 0xA3 || c == 0xB3)) putCode(out, c == 0xB3 ? 0x401 : 0x451);
        else if (latin && c >= 0xA0) putCode(out, c);
        else if ((cp1251 || latin) && (c == 0x96 || c == 0x97)) out += "–";
        else if ((cp1251 || latin) && c >= 0x91 && c <= 0x94) out += c < 0x93 ? "'" : "\"";
    }
    return out;
}

static int hexDigit(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static std::string fromQ(const std::string &in) {
    std::string out;
    for (size_t i = 0; i < in.size(); i++) {
        if (in[i] == '=' && i + 2 < in.size() && hexDigit(in[i + 1]) >= 0 && hexDigit(in[i + 2]) >= 0) {
            out += (char)(hexDigit(in[i + 1]) << 4 | hexDigit(in[i + 2]));
            i += 2;
        } else {
            out += in[i] == '_' ? ' ' : in[i];
        }
    }
    return out;
}

static std::string fromBase64(const std::string &in) {
    static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    uint32_t bits = 0;
    int count = 0;
    for (char c : in) {
        const char *at = c ? strchr(ALPHABET, c) : nullptr;
        if (!at) continue;
        bits = bits << 6 | (at - ALPHABET);
        if ((count += 6) >= 8) out += (char)(bits >> (count -= 8));
    }
    return out;
}

std::string decodeHeader(const std::string &raw) {
    std::string out, charset, bytes;        // of neighbours, a letter may be split between two
    auto flush = [&] {
        out += toUtf8(charset, bytes);
        bytes.clear();
    };
    size_t i = 0;
    while (i < raw.size()) {
        size_t open = raw.find("=?", i), a = std::string::npos, b = a, close = a;
        if (open != a) a = raw.find('?', open + 2);
        if (a != std::string::npos) b = raw.find('?', a + 1);
        if (b != std::string::npos) close = raw.find("?=", b + 1);
        if (close == std::string::npos) break;
        std::string between = raw.substr(i, open - i);
        if (bytes.empty() || between.find_first_not_of(" \t") != std::string::npos) {
            flush();
            out += between;
        }
        std::string name = lower(raw.substr(open + 2, a - open - 2)), body = raw.substr(b + 1, close - b - 1);
        name = name.substr(0, name.find('*'));
        if (name != charset) flush();
        charset = name;
        bytes += b == a + 2 && (raw[a + 1] | 32) == 'b' ? fromBase64(body) : fromQ(body);
        i = close + 2;
    }
    flush();
    out += raw.substr(i);
    std::string clean;
    for (char c : out) {
        if ((uint8_t)c < 32 || c == 127) c = ' ';
        if (c != ' ' || (!clean.empty() && clean.back() != ' ')) clean += c;
    }
    while (!clean.empty() && clean.back() == ' ') clean.pop_back();
    return clean;
}

// Long headers go on in lines that begin with a space.
static std::string header(const std::string &all, const char *name) {
    const size_t length = strlen(name);
    std::string value;
    bool inside = false;
    for (size_t from = 0; from < all.size();) {
        size_t end = std::min(all.find('\n', from), all.size());
        std::string line = all.substr(from, end - from);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        from = end + 1;
        if (line.empty()) continue;
        if (line[0] == ' ' || line[0] == '\t') {
            if (inside) value += line;
        } else {
            inside = line.size() > length && line[length] == ':' && lower(line.substr(0, length)) == name;
            if (inside) value = line.substr(length + 1);
        }
    }
    return value;
}

// "Anna Petrova" <anna@example.org>
static std::string sender(const std::string &from) {
    size_t open = from.rfind('<');
    std::string name = from.substr(0, open), out;
    bool escaped = false;
    for (char c : name) {
        if (!escaped && (c == '"' || c == '\\')) {
            escaped = c == '\\';
            continue;
        }
        escaped = false;
        out += c;
    }
    out = decodeHeader(out);
    if (out.empty() && open != std::string::npos) out = decodeHeader(from.substr(open + 1, from.find('>', open) - open - 1));
    return out;
}

// Cuts between characters, not inside one.
static void copy(char *to, size_t size, const std::string &from) {
    size_t n = std::min(size - 1, from.size());
    if (n < from.size()) while (n && ((uint8_t)from[n] & 0xC0) == 0x80) n--;
    memcpy(to, from.data(), n);
    to[n] = 0;
}

// "25-Dec-2026 14:05:01 +0200" as seconds since 1970, 0 if it is something else.
static uint32_t internalDate(const char *text) {
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    int day, year, hour, minute, second, zone;
    char month[4], sign;
    if (sscanf(text, "%2d-%3s-%4d %2d:%2d:%2d %c%4d", &day, month, &year, &hour, &minute, &second, &sign, &zone) != 8) return 0;
    const char *found = strstr(MONTHS, month);
    if (!found || year < 1970 || year > 2100) return 0;
    int m = (found - MONTHS) / 3 + 1, y = m < 3 ? year - 1 : year, age = m < 3 ? m + 9 : m - 3;
    int64_t days = 365LL * y + y / 4 - y / 100 + y / 400 + (153 * age + 2) / 5 + day - 1 - 719468;
    int offset = (zone / 100 * 60 + zone % 100) * 60;
    return days * 86400 + hour * 3600 + minute * 60 + second - (sign == '-' ? -offset : offset);
}

bool Letters::looksLike(const Letters &other) const {
    if (count != other.count || memcmp(unread, other.unread, sizeof(unread))) return false;
    for (int i = 0; i < count; i++) {
        const Letter &a = letters[i], &b = other.letters[i];
        if (a.at != b.at || a.box != b.box || strcmp(a.from, b.from) || strcmp(a.subject, b.subject)) return false;
    }
    return true;
}

void Letters::add(const Letter &letter) {
    int i = 0;
    while (i < count && letters[i].at >= letter.at) i++;
    if (i >= COUNT) return;
    if (count < COUNT) count++;
    for (int k = count - 1; k > i; k--) letters[k] = letters[k - 1];
    letters[i] = letter;
}

const char WRONG_PASSWORD[] = "the app password was refused";

// What failed, and why if the server says so: its code in brackets, never its
// words. If the connection has gone, that is the cause of everything else.
static std::string failure(const char *what, const std::string &answer) {
    if (answer.compare(0, 10, "the server") == 0) return answer;
    const int code = mailCode(answer);
    if (!code) return what;
    const size_t open = answer.find('['), end = answer.find_first_of(" ]", open);
    return std::string(what) + " " + answer.substr(open, end - open) + "]";
}

// It was not the password: that may be right and work the next time.
static bool notNow(const std::string &answer) {
    for (const char *code : {"UNAVAILABLE", "INUSE", "SERVERBUG", "LIMIT", "THROTTLED"}) {
        if (answer.find(std::string("[") + code) != std::string::npos) return true;
    }
    return false;
}

// --- protocol --------------------------------------------------------------

namespace {
class Imap {
public:
    explicit Imap(const MailLink &link) : link(link) {}
    std::vector<uint32_t> newest;           // numbers of the last messages found
    int found = 0;
    std::vector<std::string> fetched;       // the line with the date, then the headers, by turns

    // Reads up to the answer to the command. "" if that is OK, or its words.
    std::string answer(const std::string &tag) {
        for (int lines = 0; lines < 2000; lines++) {
            std::string line = next();
            if (lost) return "the server broke off";
            // A piece of text of a given length follows, then the rest of the line.
            size_t open = line.rfind('{');
            if (!line.empty() && line.back() == '}' && open != std::string::npos) {
                std::string text = literal(strtoul(line.c_str() + open + 1, nullptr, 10));
                line += next();
                if (line.find(" FETCH ") != std::string::npos) {
                    fetched.push_back(line);
                    fetched.push_back(text);
                }
                continue;
            }
            if (tag == "*" && line.compare(0, 4, "* OK") == 0) return "";
            if (line.compare(0, 5, "* BYE") == 0) return "the server refused: " + line.substr(5, 60);
            if (tag != "*" && line.compare(0, tag.size() + 1, tag + " ") == 0) {
                std::string words = line.substr(tag.size() + 1);
                return words.compare(0, 2, "OK") == 0 ? "" : words.substr(0, 60);
            }
        }
        return "the server talks too much";
    }

    std::string ask(const std::string &command) {
        std::string tag = "a" + std::to_string(++count);
        return link.write(tag + " " + command + "\r\n") ? answer(tag) : "the server broke off";
    }

private:
    const MailLink &link;
    char buffer[512];
    int size = 0, at = 0, count = 0;
    bool lost = false;

    int byte() {
        if (at == size) {
            size = lost ? 0 : link.read(buffer, sizeof(buffer));
            at = 0;
            if (size <= 0) {
                size = 0;
                lost = true;
                return -1;
            }
        }
        return (uint8_t)buffer[at++];
    }

    // One line, cut if it is very long. The list of a full inbox is counted on the way.
    std::string next() {
        static const std::string SEARCH = "* SEARCH";
        std::string line;
        uint32_t number = 0;
        for (int c; (c = byte()) >= 0;) {
            if (line == SEARCH) {
                if (c >= '0' && c <= '9') {
                    number = number * 10 + c - '0';
                } else if (number) {
                    found++;
                    if (newest.size() == Letters::COUNT) newest.erase(newest.begin());
                    newest.push_back(number);
                    number = 0;
                }
            }
            if (c == '\n') break;
            if (c != '\r' && line.size() < 1000 && line != SEARCH) line += (char)c;
        }
        return line;
    }

    std::string literal(size_t length) {
        std::string out;
        for (; length && !lost; length--) {
            int c = byte();
            if (c >= 0 && out.size() < 4000) out += (char)c;
        }
        return out;
    }
};
}

static bool quoted(const std::string &text, std::string &out) {
    out = "\"";
    for (char c : text) {
        if (c < 32 || c == 127) return false;       // also everything that is not ASCII
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    out += '"';
    return true;
}

std::string readInbox(const MailLink &link, const std::string &user, const std::string &password, bool quiet,
                      bool titles, uint8_t box, Letters &out) {
    Imap imap(link);
    std::string name, secret, error = imap.answer("*");
    if (!error.empty()) return error;
    if (!quoted(user, name) || !quoted(password, secret)) return "only Latin letters in the password";
    // What the server says about a failed login may repeat the name: leave it out.
    error = imap.ask("LOGIN " + name + " " + secret);
    if (!error.empty()) return error.compare(0, 2, "NO") == 0 && !notNow(error) ? WRONG_PASSWORD : failure("cannot sign in", error);
    error = imap.ask("EXAMINE INBOX");                      // unlike SELECT, changes nothing
    if (!error.empty()) return failure("no inbox", error);
    error = imap.ask(std::string("UID SEARCH UNSEEN UNDELETED") + (quiet ? " X-GM-RAW \"-category:promotions -category:social\"" : ""));
    if (!error.empty()) return failure("cannot search the inbox", error);

    if (titles && !imap.newest.empty()) {
        std::string list;
        for (uint32_t id : imap.newest) list += (list.empty() ? "" : ",") + std::to_string(id);
        error = imap.ask("UID FETCH " + list + " (INTERNALDATE BODY.PEEK[HEADER.FIELDS (FROM SUBJECT)])");
        if (!error.empty()) return failure("cannot read the messages", error);
        for (size_t i = 0; i + 1 < imap.fetched.size(); i += 2) {
            size_t date = imap.fetched[i].find("INTERNALDATE \"");
            Letters::Letter letter;
            letter.at = date == std::string::npos ? 0 : internalDate(imap.fetched[i].c_str() + date + 14);
            letter.box = box;
            copy(letter.from, sizeof(letter.from), sender(header(imap.fetched[i + 1], "from")));
            copy(letter.subject, sizeof(letter.subject), decodeHeader(header(imap.fetched[i + 1], "subject")));
            out.add(letter);
        }
    }
    imap.ask("LOGOUT");
    out.unread[box] = std::min(imap.found, 9999);
    return "";
}

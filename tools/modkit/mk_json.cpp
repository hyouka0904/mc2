// SPDX-License-Identifier: GPL-3.0-only
#include "mk_json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace mc2mk {

static const Json kNull;

const Json& Json::operator[](size_t i) const
{
    return type_ == Array && i < a_.size() ? a_[i] : kNull;
}

Json& Json::push(const Json& v)
{
    if (type_ != Array) {
        *this = array();
    }
    a_.push_back(v);
    return a_.back();
}

const Json& Json::operator[](const std::string& key) const
{
    if (type_ == Object)
        for (const auto& m : o_)
            if (m.first == key)
                return m.second;
    return kNull;
}

Json& Json::set(const std::string& key, const Json& v)
{
    if (type_ != Object)
        *this = object();
    for (auto& m : o_)
        if (m.first == key) {
            m.second = v;
            return m.second;
        }
    o_.push_back(std::make_pair(key, v));
    return o_.back().second;
}

bool Json::has(const std::string& key) const
{
    for (const auto& m : o_)
        if (m.first == key)
            return true;
    return false;
}

static void writeString(std::string& out, const std::string& s)
{
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                snprintf(buf, sizeof(buf), "\\u%04x", c);
                out += buf;
            } else {
                out += char(c);
            }
        }
    }
    out += '"';
}

void Json::write(std::string& out, bool pretty, int indent) const
{
    const std::string nl = pretty ? "\n" + std::string(size_t(indent + 1) * 2, ' ') : "";
    const std::string end = pretty ? "\n" + std::string(size_t(indent) * 2, ' ') : "";
    switch (type_) {
    case Null: out += "null"; break;
    case Bool: out += b_ ? "true" : "false"; break;
    case Number: {
        char buf[32];
        if (std::isfinite(n_) && n_ == std::floor(n_) && std::fabs(n_) < 1e15)
            snprintf(buf, sizeof(buf), "%.0f", n_);
        else if (std::isfinite(n_))
            snprintf(buf, sizeof(buf), "%.9g", n_); // exact for float data
        else
            snprintf(buf, sizeof(buf), "0");
        out += buf;
        break;
    }
    case String: writeString(out, s_); break;
    case Array:
        out += '[';
        for (size_t i = 0; i < a_.size(); ++i) {
            if (i)
                out += ',';
            // numbers stay on one line to keep files readable
            if (pretty && !a_[i].isNumber())
                out += nl;
            a_[i].write(out, pretty, indent + 1);
        }
        if (pretty && !a_.empty() && !a_[0].isNumber())
            out += end;
        out += ']';
        break;
    case Object:
        out += '{';
        for (size_t i = 0; i < o_.size(); ++i) {
            if (i)
                out += ',';
            out += nl;
            writeString(out, o_[i].first);
            out += pretty ? ": " : ":";
            o_[i].second.write(out, pretty, indent + 1);
        }
        if (!o_.empty())
            out += end;
        out += '}';
        break;
    }
}

std::string Json::dump(bool pretty) const
{
    std::string out;
    write(out, pretty, 0);
    return out;
}

namespace {
struct Parser {
    const std::string& t;
    size_t p = 0;
    std::string err;
    explicit Parser(const std::string& text) : t(text) {}

    void ws()
    {
        while (p < t.size() && (t[p] == ' ' || t[p] == '\n' || t[p] == '\r' || t[p] == '\t'))
            ++p;
    }
    bool fail(const char* why)
    {
        if (err.empty())
            err = std::string(why) + " at offset " + std::to_string(p);
        return false;
    }
    static void utf8(std::string& out, unsigned cp)
    {
        if (cp < 0x80) {
            out += char(cp);
        } else if (cp < 0x800) {
            out += char(0xC0 | (cp >> 6));
            out += char(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += char(0xE0 | (cp >> 12));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
        } else {
            out += char(0xF0 | (cp >> 18));
            out += char(0x80 | ((cp >> 12) & 0x3F));
            out += char(0x80 | ((cp >> 6) & 0x3F));
            out += char(0x80 | (cp & 0x3F));
        }
    }
    bool string(std::string& out)
    {
        ++p; // "
        while (p < t.size() && t[p] != '"') {
            char c = t[p++];
            if (c != '\\') {
                out += c;
                continue;
            }
            if (p >= t.size())
                return fail("bad escape");
            c = t[p++];
            switch (c) {
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 'r': out += '\r'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                if (p + 4 > t.size())
                    return fail("bad \\u escape");
                unsigned cp = (unsigned)strtoul(t.substr(p, 4).c_str(), nullptr, 16);
                p += 4;
                if (cp >= 0xD800 && cp < 0xDC00 && p + 6 <= t.size() && t[p] == '\\' && t[p + 1] == 'u') {
                    const unsigned lo = (unsigned)strtoul(t.substr(p + 2, 4).c_str(), nullptr, 16);
                    p += 6;
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                }
                utf8(out, cp);
                break;
            }
            default: out += c;
            }
        }
        if (p >= t.size())
            return fail("unterminated string");
        ++p;
        return true;
    }
    bool value(Json& out, int depth)
    {
        if (depth > 200)
            return fail("nesting too deep");
        ws();
        if (p >= t.size())
            return fail("unexpected end");
        const char c = t[p];
        if (c == '{') {
            ++p;
            out = Json::object();
            ws();
            if (p < t.size() && t[p] == '}') {
                ++p;
                return true;
            }
            for (;;) {
                ws();
                if (p >= t.size() || t[p] != '"')
                    return fail("expected a key");
                std::string key;
                if (!string(key))
                    return false;
                ws();
                if (p >= t.size() || t[p] != ':')
                    return fail("expected ':'");
                ++p;
                Json v;
                if (!value(v, depth + 1))
                    return false;
                out.set(key, v);
                ws();
                if (p < t.size() && t[p] == ',') {
                    ++p;
                    continue;
                }
                if (p < t.size() && t[p] == '}') {
                    ++p;
                    return true;
                }
                return fail("expected ',' or '}'");
            }
        }
        if (c == '[') {
            ++p;
            out = Json::array();
            ws();
            if (p < t.size() && t[p] == ']') {
                ++p;
                return true;
            }
            for (;;) {
                Json v;
                if (!value(v, depth + 1))
                    return false;
                out.push(v);
                ws();
                if (p < t.size() && t[p] == ',') {
                    ++p;
                    continue;
                }
                if (p < t.size() && t[p] == ']') {
                    ++p;
                    return true;
                }
                return fail("expected ',' or ']'");
            }
        }
        if (c == '"') {
            std::string s;
            if (!string(s))
                return false;
            out = Json(s);
            return true;
        }
        if (t.compare(p, 4, "true") == 0) {
            p += 4;
            out = Json(true);
            return true;
        }
        if (t.compare(p, 5, "false") == 0) {
            p += 5;
            out = Json(false);
            return true;
        }
        if (t.compare(p, 4, "null") == 0) {
            p += 4;
            out = Json();
            return true;
        }
        const char* start = t.c_str() + p;
        char* end = nullptr;
        const double v = strtod(start, &end);
        if (end == start)
            return fail("unexpected character");
        p += size_t(end - start);
        out = Json(v);
        return true;
    }
};
} // namespace

bool Json::parse(const std::string& text, Json* out, std::string* error)
{
    Parser ps(text);
    if (!ps.value(*out, 0)) {
        if (error)
            *error = "JSON: " + ps.err;
        return false;
    }
    ps.ws();
    if (ps.p != text.size()) {
        if (error)
            *error = "JSON: trailing data";
        return false;
    }
    return true;
}

} // namespace mc2mk

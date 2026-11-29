// SPDX-License-Identifier: GPL-3.0-only
#ifndef MC2_MK_JSON_H
#define MC2_MK_JSON_H

// A small JSON value with a parser and a writer, enough for glTF files and
// the studio's settings.

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace mc2mk {

class Json {
public:
    enum Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(bool b) : type_(Bool), b_(b) {}
    Json(int v) : type_(Number), n_(v) {}
    Json(unsigned v) : type_(Number), n_(v) {}
    Json(size_t v) : type_(Number), n_(double(v)) {}
    Json(double v) : type_(Number), n_(v) {}
    Json(const char* s) : type_(String), s_(s) {}
    Json(const std::string& s) : type_(String), s_(s) {}
    static Json array() { Json j; j.type_ = Array; return j; }
    static Json object() { Json j; j.type_ = Object; return j; }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Null; }
    bool isNumber() const { return type_ == Number; }
    bool isString() const { return type_ == String; }
    bool isArray() const { return type_ == Array; }
    bool isObject() const { return type_ == Object; }

    double num(double def = 0) const { return type_ == Number ? n_ : def; }
    int integer(int def = 0) const { return type_ == Number ? int(n_) : def; }
    bool boolean(bool def = false) const { return type_ == Bool ? b_ : def; }
    const std::string& str() const { return s_; }

    // Arrays
    size_t size() const { return type_ == Array ? a_.size() : type_ == Object ? o_.size() : 0; }
    const Json& operator[](size_t i) const;
    Json& push(const Json& v);
    const std::vector<Json>& items() const { return a_; }

    // Objects (missing keys read as null)
    const Json& operator[](const std::string& key) const;
    const Json& operator[](const char* key) const { return (*this)[std::string(key)]; }
    Json& set(const std::string& key, const Json& v);
    bool has(const std::string& key) const;
    const std::vector<std::pair<std::string, Json> >& members() const { return o_; }

    std::string dump(bool pretty = false) const;
    static bool parse(const std::string& text, Json* out, std::string* error);

private:
    void write(std::string& out, bool pretty, int indent) const;
    Type type_ = Null;
    bool b_ = false;
    double n_ = 0;
    std::string s_;
    std::vector<Json> a_;
    std::vector<std::pair<std::string, Json> > o_; // keeps insertion order
};

} // namespace mc2mk

#endif

#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Kleiner JSON-Leser für die IDEA-Profile (ohne JUCE, damit der Musik-Kern unabhängig bleibt).
// Kann Objekte, Listen, Zeichenketten, ganze und Dezimalzahlen, true/false/null. Zahlen werden als ganze Zahl
// UND als Dezimalzahl gehalten; die Profile benutzen nur ganze Zahlen (gleiche Ergebnisse auf allen Systemen).
namespace ayx::idea::json
{
    struct Value
    {
        enum class Type { Null, Bool, Number, String, Array, Object };
        Type type = Type::Null;
        bool b = false;
        long long i = 0;
        double d = 0.0;
        std::string s;
        std::vector<Value> arr;
        std::map<std::string, Value> obj;

        bool isObject() const noexcept { return type == Type::Object; }
        bool isArray() const noexcept { return type == Type::Array; }
        bool isNumber() const noexcept { return type == Type::Number; }
        bool isString() const noexcept { return type == Type::String; }

        const Value& operator[] (const std::string& key) const
        {
            static const Value none;
            const auto it = obj.find (key);
            return it == obj.end() ? none : it->second;
        }
        bool has (const std::string& key) const { return obj.find (key) != obj.end(); }
        int asInt (int fallback = 0) const noexcept { return type == Type::Number ? static_cast<int> (i) : (type == Type::Bool ? (b ? 1 : 0) : fallback); }
        std::string asString (const std::string& fallback = {}) const { return type == Type::String ? s : fallback; }
    };

    class Parser
    {
    public:
        explicit Parser (std::string_view text) : t (text) {}

        // false bei Fehler; error() sagt wo
        bool parse (Value& out)
        {
            skip();
            if (! value (out)) return false;
            skip();
            if (p != t.size()) return fail ("Zeichen nach dem Ende");
            return true;
        }
        const std::string& error() const noexcept { return err; }

    private:
        std::string_view t;
        size_t p = 0;
        std::string err;

        bool fail (const char* what)
        {
            size_t line = 1;
            for (size_t k = 0; k < p && k < t.size(); ++k) if (t[k] == '\n') ++line;
            err = std::string (what) + " (Zeile " + std::to_string (line) + ")";
            return false;
        }
        void skip()
        {
            while (p < t.size())
            {
                const char c = t[p];
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { ++p; continue; }
                // Kommentare (// ...) sind erlaubt, damit die Profildatei erklärt werden kann
                if (c == '/' && p + 1 < t.size() && t[p + 1] == '/') { while (p < t.size() && t[p] != '\n') ++p; continue; }
                break;
            }
        }
        bool value (Value& v)
        {
            if (p >= t.size()) return fail ("unerwartetes Ende");
            const char c = t[p];
            if (c == '{') return object (v);
            if (c == '[') return array (v);
            if (c == '"') { v.type = Value::Type::String; return string (v.s); }
            if (c == 't' && t.substr (p, 4) == "true") { p += 4; v.type = Value::Type::Bool; v.b = true; return true; }
            if (c == 'f' && t.substr (p, 5) == "false") { p += 5; v.type = Value::Type::Bool; v.b = false; return true; }
            if (c == 'n' && t.substr (p, 4) == "null") { p += 4; v.type = Value::Type::Null; return true; }
            if (c == '-' || (c >= '0' && c <= '9')) return number (v);
            return fail ("unbekannter Wert");
        }
        bool object (Value& v)
        {
            v.type = Value::Type::Object;
            ++p; skip();
            if (p < t.size() && t[p] == '}') { ++p; return true; }
            for (;;)
            {
                skip();
                std::string key;
                if (p >= t.size() || t[p] != '"') return fail ("Schlüssel erwartet");
                if (! string (key)) return false;
                skip();
                if (p >= t.size() || t[p] != ':') return fail ("':' erwartet");
                ++p; skip();
                Value child;
                if (! value (child)) return false;
                v.obj[key] = std::move (child);
                skip();
                if (p < t.size() && t[p] == ',') { ++p; continue; }
                if (p < t.size() && t[p] == '}') { ++p; return true; }
                return fail ("',' oder '}' erwartet");
            }
        }
        bool array (Value& v)
        {
            v.type = Value::Type::Array;
            ++p; skip();
            if (p < t.size() && t[p] == ']') { ++p; return true; }
            for (;;)
            {
                skip();
                Value child;
                if (! value (child)) return false;
                v.arr.push_back (std::move (child));
                skip();
                if (p < t.size() && t[p] == ',') { ++p; continue; }
                if (p < t.size() && t[p] == ']') { ++p; return true; }
                return fail ("',' oder ']' erwartet");
            }
        }
        bool string (std::string& out)
        {
            ++p;
            while (p < t.size() && t[p] != '"')
            {
                if (t[p] == '\\' && p + 1 < t.size())
                {
                    const char e = t[p + 1];
                    out.push_back (e == 'n' ? '\n' : (e == 't' ? '\t' : e));
                    p += 2;
                    continue;
                }
                out.push_back (t[p++]);
            }
            if (p >= t.size()) return fail ("Zeichenkette ohne Ende");
            ++p;
            return true;
        }
        bool number (Value& v)
        {
            v.type = Value::Type::Number;
            bool neg = false;
            if (t[p] == '-') { neg = true; ++p; }
            long long whole = 0;
            bool any = false;
            while (p < t.size() && t[p] >= '0' && t[p] <= '9') { whole = whole * 10 + (t[p] - '0'); ++p; any = true; }
            if (! any) return fail ("Zahl erwartet");
            double frac = 0.0, scale = 1.0;
            if (p < t.size() && t[p] == '.')
            {
                ++p;
                while (p < t.size() && t[p] >= '0' && t[p] <= '9') { scale *= 0.1; frac += (t[p] - '0') * scale; ++p; }
            }
            v.i = neg ? -whole : whole;
            v.d = (neg ? -1.0 : 1.0) * (static_cast<double> (whole) + frac);
            return true;
        }
    };

    inline bool parse (std::string_view text, Value& out, std::string* error = nullptr)
    {
        Parser ps (text);
        const bool ok = ps.parse (out);
        if (! ok && error != nullptr) *error = ps.error();
        return ok;
    }
}

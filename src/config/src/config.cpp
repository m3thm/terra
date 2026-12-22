#include "terra/config/config.h"
#include "terra/core/fp_env.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <nlohmann/json.hpp>
#include <numeric>
#include <set>
#include <utility>

namespace terra::config {
namespace {
using Json = nlohmann::json;
using Str = std::string;
using View = std::string_view;

template <class F> auto boundary(F run) noexcept -> decltype(run()) {
    try {
        FpEnvGuard guard;
        return run();
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::OutOfMemory, {}};
    } catch (const Json::exception&) {
        return Error{ErrorCode::Parse, {}};
    } catch (...) {
        return Error{ErrorCode::Internal, {}};
    }
}

bool identifier(View s) {
    return !s.empty() && s.size() <= 64 && !(s.front() >= '0' && s.front() <= '9') &&
           s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == View::npos;
}
Str child(const Str& path, const Str& key) {
    if (!identifier(key))
        return path + "[" + Json(key).dump() + "]";
    return path.empty() ? key : path + "." + key;
}
Str indexed(const Str& path, std::size_t i) {
    return path + "[" + std::to_string(i) + "]";
}

struct Site {
    std::size_t key = 0, value = 0;
};

// The SAX parser owns grammar and decoding. This cursor only tracks token starts.
struct Reader final : nlohmann::json_sax<Json>, Editor {
    View text;
    std::size_t pos = 0;
    std::vector<std::size_t> lines{0};
    Json root;
    std::map<Str, Site> sites;
    Str errors;
    struct Frame {
        Json* node;
        Str path;
    };
    std::vector<Frame> stack;
    Str pending;
    std::size_t key_pos = 0;
    bool have_key = false;
    explicit Reader(View input) : text(input) {
        if (text.starts_with("\xef\xbb\xbf"))
            pos = 3;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n')
                ++i;
            if (text[i] == '\n' || text[i] == '\r')
                lines.push_back(i + 1);
        }
    }
    bool issue(std::size_t at, const Str& path, const Str& reason) {
        const auto it = std::upper_bound(lines.begin(), lines.end(), at);
        errors += std::to_string(it - lines.begin()) + ":" + std::to_string(at - *(it - 1) + 1) +
                  " " + (path.empty() ? "$" : path) + " " + reason + "\n";
        return false;
    }
    std::size_t token() {
        while (pos < text.size()) {
            if (text.substr(pos, 2) == "//") {
                pos = std::min(text.size(), text.find_first_of("\r\n", pos + 2));
            } else if (text.substr(pos, 2) == "/*") {
                const auto end = text.find("*/", pos + 2);
                pos = end == View::npos ? text.size() : end + 2;
            } else if (View(" \t\r\n,:").find(text[pos]) != View::npos)
                ++pos;
            else
                break;
        }
        const auto start = pos;
        if (pos == text.size())
            return start;
        const char c = text[pos++];
        if (c == '"') {
            while (pos < text.size()) {
                const char next = text[pos++];
                if (next == '"')
                    break;
                if (next == '\\' && pos < text.size())
                    ++pos;
            }
        } else if (View("{}[]").find(c) == View::npos)
            pos = std::min(text.size(), text.find_first_of(" \t\r\n,]}/", pos));
        return start;
    }
    Str next_path() const {
        if (stack.empty())
            return {};
        const auto& f = stack.back();
        if (f.node->is_array())
            return indexed(f.path, f.node->size());
        return have_key ? child(f.path, pending) : f.path;
    }
    bool key(Str& s) override {
        key_pos = token();
        if (s.size() > 128)
            return issue(key_pos, stack.back().path, "key exceeds 128 bytes");
        pending = s;
        have_key = true;
        if (stack.back().node->contains(s))
            issue(key_pos, next_path(), "duplicate key");
        return true;
    }
    bool put(Json value) {
        const auto at = token();
        auto path = next_path();
        if (stack.size() >= 32 || sites.size() >= 65536 || path.size() > 512)
            return issue(at, path, "document limit exceeded");
        sites[path] = {have_key ? key_pos : at, at};
        Json* dest = &root;
        if (!stack.empty()) {
            auto& parent = *stack.back().node;
            if (parent.is_array()) {
                parent.push_back(nullptr);
                dest = &parent.back();
            } else
                dest = &parent[pending];
        }
        have_key = false;
        *dest = std::move(value);
        // Only ancestors stay on the stack. A child is popped before a sibling is added.
        if (dest->is_structured())
            stack.push_back({dest, std::move(path)});
        return true;
    }
    bool null() override {
        return put(nullptr);
    }
    bool boolean(bool v) override {
        return put(v);
    }
    bool number_integer(number_integer_t v) override {
        return put(v);
    }
    bool number_unsigned(number_unsigned_t v) override {
        return put(v);
    }
    bool number_float(double v, const Str&) override {
        return put(v);
    }
    bool string(Str& v) override {
        return put(std::move(v));
    }
    bool binary(binary_t&) override {
        return issue(pos, next_path(), "binary input");
    }
    bool start_object(std::size_t) override {
        return put(Json::object());
    }
    bool start_array(std::size_t) override {
        return put(Json::array());
    }
    bool end_object() override {
        token();
        stack.pop_back();
        return true;
    }
    bool end_array() override {
        return end_object();
    }
    bool parse_error(std::size_t offset, const Str&, const Json::exception&) override {
        return issue(offset ? offset - 1 : 0, next_path(), "invalid JSON or numeric overflow");
    }
    Result<void> rename(View group, View from, View to) override {
        Json* obj = &root;
        Str prefix;
        while (!group.empty()) {
            const auto dot = group.find('.');
            const Str part(group.substr(0, dot));
            if (!identifier(part))
                return Error{ErrorCode::InvalidArgument, "invalid migration group"};
            if (!obj->contains(part))
                return {};
            obj = &obj->at(part);
            prefix = child(prefix, part);
            if (dot == View::npos)
                break;
            group.remove_prefix(dot + 1);
        }
        if (!identifier(from) || !identifier(to) || from == "schema_version" ||
            to == "schema_version")
            return Error{ErrorCode::InvalidArgument, "invalid migration name"};
        const Str a(from), b(to);
        if (!obj->contains(a))
            return {};
        const Str old = child(prefix, a), fresh = child(prefix, b);
        if (obj->contains(b)) {
            issue(sites.at(old).key, old, "migration conflicts with " + fresh);
            return Error{ErrorCode::Parse, errors};
        }
        (*obj)[b] = std::move(obj->at(a));
        obj->erase(a);
        std::map<Str, Site> moved;
        for (auto it = sites.lower_bound(old); it != sites.end() && it->first.starts_with(old);) {
            const auto suffix = it->first.substr(old.size());
            if (suffix.empty() || suffix[0] == '.' || suffix[0] == '[') {
                moved.emplace(fresh + suffix, it->second);
                it = sites.erase(it);
            } else
                ++it;
        }
        sites.merge(moved);
        return {};
    }
};

struct Branch {
    std::map<Str, Branch> children;
    const Param* leaf = nullptr;
};

Json encode(const Scalar& v) {
    return std::visit([](const auto& x) { return Json(x); }, v);
}

Json defaults(const Param& p) {
    if (!p.array)
        return encode(p.defaults.at(0));
    auto a = Json::array();
    for (const auto& v : p.defaults)
        a.push_back(encode(v));
    return a;
}

Str type(Kind kind) {
    switch (kind) {
    case Kind::Boolean:
        return "boolean";
    case Kind::Integer:
        return "integer";
    case Kind::Real:
        return "number";
    case Kind::Enum:
    case Kind::String:
        return "string";
    }
    return {};
}

bool matches(Kind k, const Scalar& v) {
    switch (k) {
    case Kind::Boolean:
        return std::holds_alternative<bool>(v);
    case Kind::Integer:
        return std::holds_alternative<std::int64_t>(v);
    case Kind::Real:
        return std::holds_alternative<double>(v) && std::isfinite(std::get<double>(v));
    case Kind::Enum:
    case Kind::String:
        return std::holds_alternative<Str>(v);
    }
    return false;
}
Str problem(const Param& p, const Scalar& v) {
    if (p.minimum && v < *p.minimum)
        return "below minimum " + encode(*p.minimum).dump();
    if (p.maximum && v > *p.maximum)
        return "above maximum " + encode(*p.maximum).dump();
    if (p.kind == Kind::Enum &&
        std::find(p.choices.begin(), p.choices.end(), std::get<Str>(v)) == p.choices.end())
        return "expected one of " + Json(p.choices).dump();
    return {};
}

Result<Branch> compile(const Schema& schema) {
    Branch root;
    if (schema.version < 1 || schema.steps.size() != static_cast<std::size_t>(schema.version - 1))
        return Error{ErrorCode::InvalidArgument, "incomplete migration chain"};
    for (const auto& [v, fn] : schema.steps)
        if (v < 1 || v >= schema.version || !fn)
            return Error{ErrorCode::InvalidArgument, "invalid migration"};
    for (const auto& p : schema.params) {
        const Error bad{ErrorCode::InvalidArgument, "invalid parameter " + p.path};
        const bool numeric = p.kind == Kind::Integer || p.kind == Kind::Real;
        if (p.path.size() > 384 || p.unit.empty() || p.doc.empty() || p.effect.empty() ||
            p.since < 1 || p.since > schema.version || (!p.array && p.defaults.size() != 1) ||
            type(p.kind).empty() || (p.kind == Kind::Enum) != (!p.choices.empty()) ||
            std::set<Str>(p.choices.begin(), p.choices.end()).size() != p.choices.size() ||
            (p.minimum && (!numeric || !matches(p.kind, *p.minimum))) ||
            (p.maximum && (!numeric || !matches(p.kind, *p.maximum))) ||
            (p.minimum && p.maximum && *p.minimum > *p.maximum))
            return bad;
        for (const auto& x : p.defaults)
            if (!matches(p.kind, x) || !problem(p, x).empty())
                return bad;
        // Validate registry UTF-8 before it reaches either renderer.
        static_cast<void>(
            Json::array({defaults(p), p.choices, p.unit, p.doc, p.effect, p.deprecated}).dump());
        Branch* node = &root;
        View rest = p.path;
        for (int depth = 1;; ++depth) {
            const auto i = rest.find('.');
            const Str part(rest.substr(0, i));
            if (depth > 24 || !identifier(part) || part == "schema_version" || node->leaf)
                return bad;
            node = &node->children[part];
            if (i == View::npos)
                break;
            rest.remove_prefix(i + 1);
        }
        if (node->leaf || !node->children.empty())
            return bad;
        node->leaf = &p;
    }
    return root;
}

std::size_t edits(View a, View b) {
    std::vector<std::size_t> row(b.size() + 1);
    std::iota(row.begin(), row.end(), std::size_t{0});
    for (char c : a) {
        auto diagonal = row[0]++;
        for (std::size_t i = 1; i <= b.size(); ++i) {
            const auto up = row[i];
            row[i] = std::min({up + 1, row[i - 1] + 1, diagonal + (c == b[i - 1] ? 0U : 1U)});
            diagonal = up;
        }
    }
    return row.at(b.size());
}

Str suggestion(const Branch& group, const Str& key, bool root) {
    Str best;
    std::size_t cost = std::numeric_limits<std::size_t>::max();
    auto consider = [&](const Str& s) {
        const auto n = edits(key, s);
        if (n < cost || (n == cost && s < best)) {
            best = s;
            cost = n;
        }
    };
    if (root)
        consider("schema_version");
    for (const auto& entry : group.children)
        consider(entry.first);
    return "unknown key, did you mean " + best + "?";
}

std::optional<Scalar> convert(const Json& j, Kind k) {
    if (k == Kind::Boolean && j.is_boolean())
        return j.get<bool>();
    if (k == Kind::Integer && j.is_number_integer()) {
        if (j.is_number_unsigned() &&
            j.get<std::uint64_t>() >
                static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return {};
        return j.get<std::int64_t>();
    }
    if (k == Kind::Real && j.is_number())
        return j.get<double>();
    if ((k == Kind::String || k == Kind::Enum) && j.is_string())
        return j.get<Str>();
    return {};
}

using Table = std::map<Str, Values, std::less<>>;
void validate(Reader& r, const Branch& b, Json& j, const Str& path, Table& out) {
    if (const auto* p = b.leaf) {
        if (p->array && !j.is_array()) {
            r.issue(r.sites.at(path).value, path, "expected array");
            return;
        }
        auto& values = out[path];
        auto one = [&](Json& value, const Str& name) {
            auto v = convert(value, p->kind);
            const auto why = v ? problem(*p, *v) : "expected " + type(p->kind);
            if (!why.empty())
                r.issue(r.sites.at(name).value, name, why);
            else {
                value = encode(*v);
                values.push_back(std::move(*v));
            }
        };
        if (p->array) {
            for (std::size_t i = 0; i < j.size(); ++i)
                one(j[i], indexed(path, i));
        } else
            one(j, path);
        return;
    }
    if (!j.is_object()) {
        r.issue(r.sites.at(path).value, path, "expected object");
        return;
    }
    for (auto it = j.begin(); it != j.end(); ++it) {
        if (path.empty() && it.key() == "schema_version")
            continue;
        if (!b.children.contains(it.key())) {
            const auto name = child(path, it.key());
            r.issue(r.sites.at(name).key, name, suggestion(b, it.key(), path.empty()));
        }
    }
    for (const auto& [key, sub] : b.children) {
        const auto name = child(path, key);
        if (!j.contains(key)) {
            if (sub.leaf) {
                j[key] = defaults(*sub.leaf);
                out[name] = sub.leaf->defaults;
                continue;
            }
            j[key] = Json::object();
        }
        validate(r, sub, j[key], name, out);
    }
}

std::size_t nodes(const Json& j) {
    std::size_t count = 1;
    if (j.is_structured())
        for (const auto& x : j)
            count += nodes(x);
    return count;
}

Json editor_schema(const Branch& b) {
    if (const auto* p = b.leaf) {
        Json item = {{"type", type(p->kind)}};
        if (p->minimum)
            item["minimum"] = encode(*p->minimum);
        if (p->maximum)
            item["maximum"] = encode(*p->maximum);
        if (!p->choices.empty())
            item["enum"] = p->choices;
        Json result = p->array ? Json{{"type", "array"}, {"items", item}} : item;
        result["default"] = defaults(*p);
        result["description"] = p->doc + " " + p->effect;
        result["x-unit"] = p->unit;
        result["x-since"] = p->since;
        if (!p->deprecated.empty()) {
            result["deprecated"] = true;
            result["x-deprecation"] = p->deprecated;
        }
        return result;
    }
    Json props = Json::object();
    for (const auto& [name, sub] : b.children)
        props[name] = editor_schema(sub);
    return Json{{"type", "object"}, {"additionalProperties", false}, {"properties", props}};
}
Str cell(View s) {
    Str out;
    for (char c : s) {
        if (c == '\n' || c == '\r')
            out += " ";
        else if (c == '<')
            out += "&lt;";
        else if (c == '&')
            out += "&amp;";
        else {
            if (View("|\\*_[]`").find(c) != View::npos)
                out += '\\';
            out += c;
        }
    }
    return out;
}
} // namespace

Result<ConfigDoc> parse(View text, const Schema& schema) noexcept {
    return boundary([&]() -> Result<ConfigDoc> {
        auto tree = compile(schema);
        if (!tree)
            return tree.error();
        if (text.size() > 1048576)
            return Error{ErrorCode::Parse, "1:1 $ input exceeds 1 MiB"};
        Reader r(text);
        auto fail = [&]() { return Error{ErrorCode::Parse, r.errors}; };
        if (const auto nul = text.find('\0'); nul != View::npos) {
            r.issue(nul, "", "raw NUL");
            return fail();
        }
        if (!Json::sax_parse(text.begin(), text.end(), &r, Json::input_format_t::json, true, true))
            return fail();
        auto& j = r.root;
        if (!j.is_object()) {
            r.issue(r.sites.at("").value, "", "expected object");
            return fail();
        }
        ConfigDoc doc;
        const Str key = "schema_version";
        if (!j.contains(key))
            r.issue(r.sites.at("").value, key, "required");
        else {
            const auto version = convert(j.at(key), Kind::Integer);
            const auto n = version ? std::get<std::int64_t>(*version) : 0;
            if (n < 1 || n > schema.version)
                r.issue(r.sites.at(key).value, key, "expected supported integer version");
            else {
                doc.original_ = static_cast<int>(n);
                for (int v = doc.original_; v < schema.version; ++v) {
                    TERRA_TRY(schema.steps.at(v)(r));
                    j[key] = v + 1;
                }
            }
        }
        validate(r, tree.value(), j, "", doc.values_);
        if (!r.errors.empty())
            return fail();
        if (nodes(j) > 65536)
            return Error{ErrorCode::Parse, "1:1 $ expanded document exceeds node limit"};
        doc.canonical_ = j.dump();
        if (doc.canonical_.size() > 1048576)
            return Error{ErrorCode::Parse, "1:1 $ expanded document exceeds 1 MiB"};
        return doc;
    });
}

Result<Str> export_json_schema(const Schema& schema) noexcept {
    return boundary([&]() -> Result<Str> {
        auto tree = compile(schema);
        if (!tree)
            return tree.error();
        auto j = editor_schema(tree.value());
        j["$schema"] = "https://json-schema.org/draft/2020-12/schema";
        j["required"] = Json::array({"schema_version"});
        j["properties"]["schema_version"] = {{"type", "integer"}, {"const", schema.version}};
        return j.dump(2) + "\n";
    });
}

Result<Str> describe_schema_markdown(const Schema& schema) noexcept {
    return boundary([&]() -> Result<Str> {
        auto tree = compile(schema);
        if (!tree)
            return tree.error();
        Str out =
            "# Terra schema " + std::to_string(schema.version) +
            "\n\nRequired integer `schema_version` = " + std::to_string(schema.version) +
            ".\n\n"
            "| Path | Type | Unit | Default | Range | Description | Effect | Since | Deprecated |\n"
            "| --- | --- | --- | --- | --- | --- | --- | --- | --- |\n";
        for (const auto& p : schema.params) {
            Str name = p.kind == Kind::Enum ? "enum" : type(p.kind);
            if (p.array)
                name += "[]";
            Str range = "-";
            if (!p.choices.empty())
                range = Json(p.choices).dump();
            if (p.minimum || p.maximum)
                range = (p.minimum ? encode(*p.minimum).dump() : "*") + " .. " +
                        (p.maximum ? encode(*p.maximum).dump() : "*");
            out += "| `" + p.path + "` | " + name + " | " + cell(p.unit) + " | " +
                   cell(defaults(p).dump()) + " | " + cell(range) + " | " + cell(p.doc) + " | " +
                   cell(p.effect) + " | " + std::to_string(p.since) + " | " +
                   (p.deprecated.empty() ? "-" : cell(p.deprecated)) + " |\n";
        }
        return out;
    });
}
} // namespace terra::config

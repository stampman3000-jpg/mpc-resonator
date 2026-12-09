// The small JSON parser is adapted from Stampman3000's MIT-licensed OP3000 loader.
// The 32-bit build still needs the full inode numbers on removable drives.
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#include "BankLoader.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <locale>
#include <map>
#include <sstream>
#include <string_view>

#include <dirent.h>
#include <sys/stat.h>

namespace resonator {
namespace {

struct Json {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool boolean = false;
    double number = 0.0;
    std::string string;
    std::vector<Json> array;
    std::map<std::string, Json> object;

    const Json* get(const char* key) const
    {
        const auto found = object.find(key);
        return found == object.end() ? nullptr : &found->second;
    }

    std::string stringOr(const char* key, const std::string& fallback) const
    {
        const auto* value = get(key);
        return value && value->type == String && !value->string.empty() ? value->string : fallback;
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view input) : input_(input) {}

    bool parse(Json& value)
    {
        if (!readValue(value, 0))
            return false;
        skipWhitespace();
        return input_.empty();
    }

private:
    void skipWhitespace()
    {
        while (!input_.empty() && std::string_view(" \t\r\n").find(input_.front()) != std::string_view::npos)
            input_.remove_prefix(1);
    }

    bool take(std::string_view text)
    {
        if (input_.substr(0, text.size()) != text)
            return false;
        input_.remove_prefix(text.size());
        return true;
    }

    bool readValue(Json& value, int depth)
    {
        skipWhitespace();
        if (depth > 32 || input_.empty())
            return false;
        switch (input_.front()) {
        case '{': return readObject(value, depth + 1);
        case '[': return readArray(value, depth + 1);
        case '"': value.type = Json::String; return readString(value.string);
        case 't': value.type = Json::Bool; value.boolean = true; return take("true");
        case 'f': value.type = Json::Bool; return take("false");
        case 'n': return take("null");
        default:  value.type = Json::Number; return readNumber(value.number);
        }
    }

    bool readObject(Json& value, int depth)
    {
        input_.remove_prefix(1);
        value.type = Json::Object;
        skipWhitespace();
        if (take("}"))
            return true;
        do {
            skipWhitespace();
            std::string key;
            if (!readString(key))
                return false;
            skipWhitespace();
            Json entry;
            if (!take(":") || !readValue(entry, depth))
                return false;
            value.object.insert_or_assign(std::move(key), std::move(entry));
            skipWhitespace();
        } while (take(","));
        return take("}");
    }

    bool readArray(Json& value, int depth)
    {
        input_.remove_prefix(1);
        value.type = Json::Array;
        skipWhitespace();
        if (take("]"))
            return true;
        do {
            Json entry;
            if (!readValue(entry, depth))
                return false;
            value.array.push_back(std::move(entry));
            skipWhitespace();
        } while (take(","));
        return take("]");
    }

    bool readString(std::string& text)
    {
        if (!take("\""))
            return false;
        while (!input_.empty()) {
            const unsigned char c = input_.front();
            input_.remove_prefix(1);
            if (c == '"')
                return true;
            if (c < 32)
                return false;
            if (c != '\\')
                text.push_back(static_cast<char>(c));
            else if (!readEscape(text))
                return false;
        }
        return false;
    }

    bool readEscape(std::string& text)
    {
        if (input_.empty())
            return false;
        const char escaped = input_.front();
        input_.remove_prefix(1);
        switch (escaped) {
        case '"': case '\\': case '/': text.push_back(escaped); return true;
        case 'b': text.push_back('\b'); return true;
        case 'f': text.push_back('\f'); return true;
        case 'r': text.push_back('\r'); return true;
        case 'n': text.push_back('\n'); return true;
        case 't': text.push_back('\t'); return true;
        case 'u': return readUnicode(text);
        default: return false;
        }
    }

    bool readHex(unsigned& code)
    {
        if (input_.size() < 4)
            return false;
        code = 0;
        for (unsigned char c : input_.substr(0, 4)) {
            const auto digit = std::string_view("0123456789abcdef").find(std::tolower(c));
            if (digit == std::string_view::npos)
                return false;
            code = (code << 4) | static_cast<unsigned>(digit);
        }
        input_.remove_prefix(4);
        return true;
    }

    bool readUnicode(std::string& text)
    {
        unsigned code;
        if (!readHex(code))
            return false;
        if (code >= 0xd800 && code <= 0xdbff) {
            unsigned low;
            if (!take("\\u") || !readHex(low) || low < 0xdc00 || low > 0xdfff)
                return false;
            code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
        } else if (code >= 0xdc00 && code <= 0xdfff) {
            return false;
        }
        if (code < 0x80) {
            text.push_back(static_cast<char>(code));
        } else {
            const int tails = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
            const unsigned lead = tails == 1 ? 0xc0 : tails == 2 ? 0xe0 : 0xf0;
            text.push_back(static_cast<char>(lead | (code >> (6 * tails))));
            for (int i = tails - 1; i >= 0; --i)
                text.push_back(static_cast<char>(0x80 | ((code >> (6 * i)) & 0x3f)));
        }
        return true;
    }

    bool readDigits()
    {
        const auto end = input_.find_first_not_of("0123456789");
        const auto count = std::min(end, input_.size());
        input_.remove_prefix(count);
        return count > 0;
    }

    bool readNumber(double& number)
    {
        const auto start = input_;
        take("-");
        if (!take("0") && !readDigits())
            return false;
        if (take(".") && !readDigits())
            return false;
        if (take("e") || take("E")) {
            if (!take("+"))
                take("-");
            if (!readDigits())
                return false;
        }
        std::istringstream conversion(std::string(start.substr(0, start.size() - input_.size())));
        conversion.imbue(std::locale::classic());
        return static_cast<bool>(conversion >> number) && std::isfinite(number);
    }

    std::string_view input_;
};

constexpr std::streamoff maxBankBytes = 2 * 1024 * 1024;

bool readBank(const std::string& path, Json& root)
{
    struct stat info {};
    if (::stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
        return false;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size <= 0 || size > maxBankBytes)
        return false;
    std::string contents(static_cast<std::size_t>(size), '\0');
    return file.seekg(0).read(contents.data(), size) && JsonParser(contents).parse(root) && root.type == Json::Object;
}

bool applyParameters(Parameters& values, const Json* dictionary)
{
    if (!dictionary || dictionary->type != Json::Object)
        return false;
    bool valid = false;
    for (std::size_t i = 0; i < values.size(); ++i) {
        const auto& info = parameterInfo[i];
        const auto* value = dictionary->get(info.id);
        if (!value || (value->type != Json::Number && value->type != Json::Bool))
            continue;
        const double plain = value->type == Json::Bool ? static_cast<double>(value->boolean) : value->number;
        values[i] = static_cast<float>(std::clamp(plain, static_cast<double>(info.min), static_cast<double>(info.max)));
        if (info.kind == ParamKind::Choice)
            values[i] = std::round(values[i]);
        valid = true;
    }
    return valid;
}

std::string cleanName(std::string name)
{
    std::replace(name.begin(), name.end(), '_', ' ');
    std::replace(name.begin(), name.end(), '-', ' ');
    return name;
}

void addPreset(std::vector<ExpansionPreset>& presets, const Json& item, const Parameters& base,
               bool hasBase, const std::string& fallbackName, const std::string& category)
{
    if (item.type != Json::Object)
        return;
    const auto* params = item.get("params");
    if (params && params->type != Json::Object)
        return;
    auto values = base;
    if (!applyParameters(values, params) && !hasBase)
        return;
    auto group = item.stringOr("category", category);
    if (group == "Playful" || group == "playful")
        group = "Misc";
    presets.push_back({item.stringOr("name", fallbackName), std::move(group), values});
}

int pick(const Json& item)
{
    const auto* value = item.get("pick");
    return value && value->type == Json::Bool ? static_cast<int>(value->boolean) : -1;
}

void loadFile(std::vector<ExpansionPreset>& presets, const std::string& path, const std::string& filename,
              const std::string& category)
{
    Json root;
    if (!readBank(path, root))
        return;
    const auto* list = root.get("presets");
    const bool candidates = !list;
    if (candidates)
        list = root.get("candidates");

    auto base = defaultParameters();
    if (!list) {
        addPreset(presets, root, base, false, cleanName(filename), category);
        return;
    }
    if (list->type != Json::Array)
        return;
    const bool hasBase = applyParameters(base, root.get("base"));
    const bool anyPicked = candidates && std::any_of(list->array.begin(), list->array.end(),
                                                   [](const Json& item) { return pick(item) == 1; });
    for (const auto& item : list->array) {
        const int selected = pick(item);
        if ((anyPicked && selected != 1) || (!candidates && selected == 0))
            continue;
        addPreset(presets, item, base, hasBase, "Preset", category);
    }
}

std::vector<std::string> sortedEntries(const std::string& path)
{
    std::vector<std::string> entries;
    if (DIR* dir = ::opendir(path.c_str())) {
        while (const auto* entry = ::readdir(dir))
            if (entry->d_name[0] != '.')
                entries.emplace_back(entry->d_name);
        ::closedir(dir);
    }
    std::sort(entries.begin(), entries.end());
    return entries;
}

void scan(std::vector<ExpansionPreset>& presets, const std::string& path, int depth = 0,
          const std::string& category = "User")
{
    if (depth > 8)
        return;
    for (const auto& entry : sortedEntries(path)) {
        const auto child = path + "/" + entry;
        struct stat info {};
        if (::lstat(child.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
            // The first directory is the pack. The next is its category.
            scan(presets, child, depth + 1, depth == 1 ? cleanName(entry) : category);
            continue;
        }
        const auto dot = entry.rfind('.');
        if (dot == std::string::npos)
            continue;
        auto ext = entry.substr(dot);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
        if (ext == ".json")
            loadFile(presets, child, entry.substr(0, dot), category);
    }
}

std::string shorten(std::string text, std::size_t length)
{
    if (text.size() > length) {
        while (length > 0 && (static_cast<unsigned char>(text[length]) & 0xc0) == 0x80)
            --length;
        text.resize(length);
    }
    for (char& c : text)
        if (static_cast<unsigned char>(c) < 32 || c == 127)
            c = ' ';
    return text;
}

} // namespace

std::string ExpansionPreset::programName() const
{
    constexpr std::size_t maxLength = 23;
    if (category.empty() || category == "User")
        return shorten(name, maxLength);
    const auto prefix = shorten(category, category.size() + 2 + name.size() > maxLength ? 3 : maxLength);
    return shorten(prefix + ": " + name, maxLength);
}

std::vector<ExpansionPreset> loadExpansionPresets(const std::string& pluginFolder)
{
    std::vector<ExpansionPreset> presets;
    if (pluginFolder.empty())
        return presets;

    const auto drive = pluginFolder.rfind("/VST2 Plugins/");
    if (drive != std::string::npos)
        scan(presets, pluginFolder.substr(0, drive) + "/MPC Documents/Resonator Banks");
    scan(presets, pluginFolder + "/Content/banks");
    scan(presets, pluginFolder + "/banks");

    std::stable_sort(presets.begin(), presets.end(), [](const auto& a, const auto& b) {
        return a.category < b.category;
    });
    return presets;
}

} // namespace resonator

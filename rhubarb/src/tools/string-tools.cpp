#include "string-tools.h"

#include <fmt/format.h>
#include <simdutf.h>
#include <utf8proc.h>

#include <regex>
#include <stdexcept>

using std::regex;
using std::regex_replace;
using std::string;
using std::u32string;
using std::vector;
using std::wstring;

namespace {

bool isWhitespace(char c) {
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

} // namespace

std::string trim(const std::string& s) {
    return trimIf(s, isWhitespace);
}

std::string trimLeft(const std::string& s) {
    return trimLeftIf(s, isWhitespace);
}

std::string trimRight(const std::string& s) {
    return trimRightIf(s, isWhitespace);
}

string toLowerCase(const string& s) {
    string result = s;
    std::ranges::transform(result, result.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return result;
}

vector<string> splitIntoLines(const string& s) {
    vector<string> lines;
    auto p = &s[0];
    auto lineBegin = p;
    const auto end = p + s.size();
    // Iterate over input string
    while (p <= end) {
        // Add a new result line when we hit a \n character or the end of the string
        if (p == end || *p == '\n') {
            // Trim \r characters
            string line{trimIf(string(lineBegin, p), [](char c) { return c == '\r'; })};
            lines.push_back(line);
            lineBegin = p + 1;
        }
        ++p;
    }

    return lines;
}

vector<string> wrapSingleLineString(const string& s, int lineLength, int hangingIndent) {
    if (lineLength <= 0) throw std::invalid_argument("lineLength must be > 0.");
    if (hangingIndent < 0) throw std::invalid_argument("hangingIndent must be >= 0.");
    if (hangingIndent >= lineLength)
        throw std::invalid_argument("hangingIndent must be < lineLength.");
    if (s.find('\t') != std::string::npos) throw std::invalid_argument("s must not contain tabs.");
    if (s.find('\n') != std::string::npos)
        throw std::invalid_argument("s must not contain line breaks.");

    vector<string> lines;
    auto p = &s[0];
    auto lineBegin = p;
    auto lineEnd = p;
    const auto end = p + s.size();
    // Iterate over input string
    while (p <= end) {
        // If we're at a word boundary: update lineEnd
        if (p == end || *p == ' ' || *p == '|') {
            lineEnd = p;
        }

        // If we've hit lineLength or the end of the string: add a new result line
        const int currentIndent = lines.empty() ? 0 : hangingIndent;
        if (p == end || p - lineBegin == lineLength - currentIndent) {
            if (lineEnd == lineBegin) {
                // The line contains a single word, which is too long. Split mid-word.
                lineEnd = p;
            }

            // Add trimmed line to list
            string line{trimRight(string(lineBegin, lineEnd))};
            lines.push_back(string(currentIndent, ' ') + line);

            // Resume after the last line, skipping spaces
            p = lineEnd;
            while (p != end && *p == ' ')
                ++p;
            lineBegin = lineEnd = p;
        }

        ++p;
    }

    return lines;
}

vector<string> wrapString(const string& s, int lineLength, int hangingIndent) {
    vector<string> lines;
    for (const string& paragraph : splitIntoLines(s)) {
        auto paragraphLines = wrapSingleLineString(paragraph, lineLength, hangingIndent);
        copy(paragraphLines.cbegin(), paragraphLines.cend(), back_inserter(lines));
    }

    return lines;
}

bool isValidUtf8(const string& s) {
    return simdutf::validate_utf8(s.data(), s.size());
}

wstring latin1ToWide(const string& s) {
    wstring result;
    for (unsigned char c : s) {
        result.append(1, c);
    }
    return result;
}

string utf8ToAscii(const string& s) {
    // Normalize string, simplifying it as much as possible
    const NormalizationOptions options = NormalizationOptions::CompatibilityMode
        | NormalizationOptions::Decompose
        | NormalizationOptions::SimplifyLineBreaks
        | NormalizationOptions::SimplifyWhiteSpace
        | NormalizationOptions::StripCharacterMarkings
        | NormalizationOptions::StripIgnorableCharacters;
    string simplified = normalizeUnicode(s, options);

    // Replace common Unicode characters with ASCII equivalents
    static const vector<std::pair<regex, string>> replacements{
        {regex("«|»|“|”|„|‟"), "\""},
        {regex("‘|’|‚|‛|‹|›"), "'"},
        {regex("‐|‑|‒|⁃|⁻|₋|−|➖|–|—|―|﹘|﹣|－"), "-"},
        {regex("…|⋯"), "..."},
        {regex("•"), "*"},
        {regex("†|＋"), "+"},
        {regex("⁄|∕|⧸|／|/"), "/"},
        {regex("×"), "x"},
    };
    for (const auto& replacement : replacements) {
        simplified = regex_replace(simplified, replacement.first, replacement.second);
    }

    // Skip all non-ASCII code points, including multi-byte characters
    string result;
    for (char c : simplified) {
        const bool isAscii = (c & 0x80) == 0;
        if (isAscii) {
            result.append(1, c);
        }
    }

    return result;
}

string normalizeUnicode(const string& s, NormalizationOptions options) {
    char* result;
    const utf8proc_ssize_t charCount = utf8proc_map(
        reinterpret_cast<const uint8_t*>(s.data()),
        s.length(),
        reinterpret_cast<uint8_t**>(&result),
        static_cast<utf8proc_option_t>(options)
    );

    if (charCount < 0) {
        const utf8proc_ssize_t errorCode = charCount;
        const string message = string("Error normalizing string: ") + utf8proc_errmsg(errorCode);
        if (errorCode == UTF8PROC_ERROR_INVALIDOPTS) {
            throw std::invalid_argument(message);
        }
        throw std::runtime_error(message);
    }

    string resultString(result, charCount);
    utf8proc_free(reinterpret_cast<utf8proc_uint8_t*>(result));
    return resultString;
}

string escapeJsonString(const string& s) {
    // JavaScript uses UTF-16 internally. As a result, character escaping in JSON strings is
    // UTF-16-based. Convert string to UTF-16
    std::u16string utf16String(s.size(), u'\0');
    const auto conversion =
        simdutf::convert_utf8_to_utf16_with_errors(s.data(), s.size(), utf16String.data());
    if (conversion.error != simdutf::error_code::SUCCESS) {
        throw std::invalid_argument(
            fmt::format(
                "Cannot escape JSON string: invalid UTF-8 at byte offset {}.", conversion.count
            )
        );
    }
    utf16String.resize(conversion.count);

    string result;
    for (char16_t c : utf16String) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: {
                const bool needsEscaping = c < '\x20' || c >= 0x80;
                if (needsEscaping) {
                    result += fmt::format("\\u{0:04x}", static_cast<int>(c));
                } else {
                    result += static_cast<char>(c);
                }
            }
        }
    }
    return result;
}
